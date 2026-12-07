#!/usr/bin/env python3
"""PC test tool for the P10 driver link (PROJECT_MASTER.md section 6).

Wire a USB-serial adapter to the board: adapter TX -> D6, adapter RX -> D5,
adapter GND -> board GND (its own wire, next to TX/RX).

  python p10link.py COM42 ping
  python p10link.py COM42 token A045 [--blink]
  python p10link.py COM42 msg "PLEASE WAIT" [--scroll] [--speed 3] [--size 1]
  python p10link.py COM42 two "TOKEN A045" "COUNTER 3" [--speed 3]   (two lines)
  python p10link.py COM42 pic [--tiles 4] [--scroll] [--stay 10]     (test picture)
  python p10link.py COM42 clock [--mode 0] [--tz 330]                 (PC time)
  python p10link.py COM42 bright 120
  python p10link.py COM42 clear
  python p10link.py COM42 idle 1
  python p10link.py COM42 config --tiles 4 [--addr 2]
  python p10link.py COM42 pattern 2      (0 all on, 1 checker, 2 tile numbers, 3 column walk)
  python p10link.py COM42 reset [--factory]
  python p10link.py COM42 test           (runs everything and checks every reply)

--dst N picks the board address (default 1, 255 = all boards, no reply).
"""
import argparse
import struct
import sys
import time

import serial

PING, TOKEN, MESSAGE, PICTURE, CLOCK, BRIGHT, CLEAR, CONFIG, IDLE = 0x01, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17
PICTURE_MORE, TWO_LINES, TEST, RESET = 0x18, 0x19, 0x1A, 0x1B
CHUNK = 1000          # PICTURE / PICTURE_MORE data bytes per frame (board takes 1024 payload)


def crc16(data, crc=0xFFFF):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


class Link:
    def __init__(self, port, dst=1, retries=3):
        self.s = serial.Serial(port, 115200, timeout=0.02)
        self.dst = dst
        self.seq = 0
        self.retries = retries

    def frame(self, cmd, payload=b""):
        self.seq = (self.seq + 1) & 0xFF
        body = struct.pack("<BBBBBH", 1, self.dst, 0, self.seq, cmd, len(payload)) + payload
        return b"\x7e" + body + struct.pack("<H", crc16(body))

    def read_reply(self, timeout=0.5):
        end = time.time() + timeout
        buf = b""
        while time.time() < end:
            buf += self.s.read(256)
            i = buf.find(b"\x7e")
            if i >= 0 and len(buf) >= i + 8:
                n = struct.unpack_from("<H", buf, i + 6)[0]
                if len(buf) >= i + 8 + n + 2:
                    body = buf[i + 1:i + 8 + n]
                    crc = struct.unpack_from("<H", buf, i + 8 + n)[0]
                    if crc != crc16(body):
                        raise RuntimeError("reply CRC wrong: " + buf.hex())
                    ver, dst, src, seq, cmd, _ = struct.unpack_from("<BBBBBH", body)
                    return dict(src=src, seq=seq, cmd=cmd, status=body[7], data=body[8:])
        return None

    def send_once(self, cmd, payload=b""):
        self.s.reset_input_buffer()
        self.s.write(self.frame(cmd, payload))
        if self.dst == 0xFF:
            return None
        r = self.read_reply(0.3 + len(payload) / 8000)
        if r is None:
            raise RuntimeError("no reply (check TX/RX wiring, GND, address)")
        if r["cmd"] != cmd | 0x80 or r["seq"] != self.seq:
            raise RuntimeError("reply does not match: %r" % r)
        return r

    def send(self, cmd, payload=b""):
        """Send with retries, like the master box must."""
        err = None
        for _ in range(self.retries):
            try:
                return self.send_once(cmd, payload)
            except RuntimeError as e:
                err = e
        raise err

    def picture(self, bitmap, scroll=0, speed=3, stay=0):
        """Send a picture of any length (1..40 tiles) in PICTURE + PICTURE_MORE parts."""
        tiles = len(bitmap) // 64
        r = self.send(PICTURE, bytes([tiles, scroll, speed, stay]) + bitmap[:CHUNK])
        off = CHUNK
        while r and r["status"] == 0 and off < len(bitmap):
            r = self.send(PICTURE_MORE, struct.pack("<H", off) + bitmap[off:off + CHUNK])
            off += CHUNK
        return r


def test_picture(tiles):
    """Tile t: a border box with t+1 dots inside (up to 5, then a bar), so tile order is visible."""
    out = bytearray(tiles * 64)

    def px(t, x, y):
        out[t * 64 + y * 4 + (x >> 3)] |= 0x80 >> (x & 7)
    for t in range(tiles):
        for x in range(32):
            px(t, x, 0); px(t, x, 15)
        for y in range(16):
            px(t, 0, y); px(t, 31, y)
        for k in range(min(t + 1, 5)):
            for dx in range(2):
                for dy in range(2):
                    px(t, 4 + k * 5 + dx, 7 + dy)
    return bytes(out)


def describe_ping(r):
    d = r["data"]
    up = struct.unpack_from("<I", d, 4)[0]
    ok, crc_err = struct.unpack_from("<HH", d, 9)
    s = ("fw %d.%d.%d, %d tile(s), up %d s, clock %s, frames ok %d, CRC errors %d"
         % (d[0], d[1], d[2], d[3], up, "set" if d[8] & 1 else "not set", ok, crc_err))
    if len(d) >= 28:
        s += ", %s" % ("two copies" if d[8] & 2 else "one copy")
    if len(d) >= 19:   # fw 0.3.1+
        isr, ovr, tmo = struct.unpack_from("<HHH", d, 13)
        s += ", refresh irq max %d us, RX overruns %d, cut frames %d" % (isr, ovr, tmo)
    if len(d) >= 28:   # fw 0.4.0+
        mx, br, idle, addr, picmax = d[19:24]
        frame_max, stack = struct.unpack_from("<HH", d, 24)
        s += ("\n  max tiles %d, brightness %d, idle %d, address %d, picture max %d tiles, "
              "frame max %d B, stack never used %d B" % (mx, br, idle, addr, picmax, frame_max, stack))
    return s


def clock_payload(mode, tz):
    return struct.pack("<IhB", int(time.time()), tz, mode)


def run_test(link):
    steps = [
        ("PING", PING, b"", 0, None),
        ("TOKEN 045", TOKEN, b"\x00045", 0, 2),
        ("TOKEN A045 blinking", TOKEN, b"\x01A045", 0, 3),
        ("MESSAGE static PLEASE", MESSAGE, b"\x00\x03\x01PLEASE", 0, 2),
        ("MESSAGE scroll size 2", MESSAGE, b"\x01\x04\x02TOKEN A045 COUNTER 3", 0, 6),
        ("TWO_LINES", TWO_LINES, b"\x03TOKEN A045\nCOUNTER 3", 0, 4),
        ("TEST tile numbers", TEST, b"\x02", 0, 3),
        ("BRIGHTNESS 40", BRIGHT, b"\x28", 0, 2),
        ("BRIGHTNESS 200", BRIGHT, b"\xc8", 0, 0),
        ("CLOCK time+date", CLOCK, clock_payload(2, 330), 0, 3),
        ("CLEAR", CLEAR, b"", 0, 1),
        ("bad TOKEN (empty) -> status 1", TOKEN, b"", 1, 0),
        ("unknown cmd 0x55 -> status 2", 0x55, b"", 2, 0),
        ("PICTURE_MORE out of order -> 3", PICTURE_MORE, b"\x10\x00" + b"\x00" * 8, 3, 0),
    ]
    fails = 0
    for name, cmd, payload, want, hold in steps:
        try:
            r = link.send(cmd, payload)
            ok = r["status"] == want
            extra = describe_ping(r) if cmd == PING else ""
        except Exception as e:
            ok, extra = False, str(e)
        fails += not ok
        print("%-34s %s %s" % (name, "PASS" if ok else "FAIL", extra))
        if hold:
            time.sleep(hold)
    # Long picture (24 tiles = 1536 B) sent in parts, scrolling.
    try:
        r = link.picture(test_picture(24), scroll=1, speed=5)
        ok = r["status"] == 0 and struct.unpack_from("<H", r["data"])[0] == 24 * 64
    except Exception as e:
        ok = False
        print(e)
    fails += not ok
    print("%-34s %s" % ("PICTURE 24 tiles in parts, scroll", "PASS" if ok else "FAIL"))
    time.sleep(6)
    # A frame with a broken CRC must be ignored (no reply) and counted.
    f = bytearray(link.frame(PING))
    f[-1] ^= 0xFF
    link.s.reset_input_buffer()
    link.s.write(f)
    ok = link.read_reply(0.5) is None
    fails += not ok
    print("%-34s %s" % ("bad CRC is ignored", "PASS" if ok else "FAIL"))
    r = link.send(PING)
    print("%-34s %s" % ("PING after", describe_ping(r)))
    print("\n%d failed" % fails if fails else "\nall passed")
    return fails


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port")
    ap.add_argument("what", choices=["ping", "token", "msg", "two", "pic", "clock", "bright", "clear",
                                     "idle", "config", "pattern", "reset", "test"])
    ap.add_argument("text", nargs="*", default=[])
    ap.add_argument("--dst", type=int, default=1)
    ap.add_argument("--blink", action="store_true")
    ap.add_argument("--scroll", action="store_true")
    ap.add_argument("--factory", action="store_true")
    ap.add_argument("--speed", type=int, default=3)
    ap.add_argument("--size", type=int, default=1)
    ap.add_argument("--tiles", type=int, default=4)
    ap.add_argument("--stay", type=int, default=0)
    ap.add_argument("--mode", type=int, default=0)
    ap.add_argument("--tz", type=int, default=330, help="minutes from UTC (India = 330)")
    ap.add_argument("--addr", type=int, default=0)
    a = ap.parse_args()

    link = Link(a.port, a.dst)
    if a.what == "test":
        sys.exit(1 if run_test(link) else 0)

    t = " ".join(a.text).encode("ascii")
    w = a.what
    if w == "pic":
        r = link.picture(test_picture(a.tiles), 1 if a.scroll else 0, a.speed, a.stay)
    else:
        cmd, payload = {
            "ping": (PING, b""),
            "token": (TOKEN, bytes([1 if a.blink else 0]) + t),
            "msg": (MESSAGE, bytes([1 if a.scroll else 0, a.speed, a.size]) + t),
            "two": (TWO_LINES, bytes([a.speed]) + "\n".join(a.text[:2]).encode("ascii")),
            "clock": (CLOCK, clock_payload(a.mode, a.tz)),
            "bright": (BRIGHT, (lambda: bytes([int(t or 200)]))),
            "clear": (CLEAR, b""),
            "idle": (IDLE, (lambda: bytes([int(t or 1)]))),
            "config": (CONFIG, bytes([a.tiles, a.addr])),
            "pattern": (TEST, (lambda: bytes([int(t or 2)]))),
            "reset": (RESET, bytes([1 if a.factory else 0])),
        }[w]
        if callable(payload):                         # number commands: parse only the one asked for
            payload = payload()
        r = link.send(cmd, payload)
    if r is None:
        print("sent (broadcast, no reply)")
    elif w == "ping":
        print("status %d: %s" % (r["status"], describe_ping(r)))
    else:
        print("status %d%s" % (r["status"], " (OK)" if r["status"] == 0 else ""))


if __name__ == "__main__":
    main()
