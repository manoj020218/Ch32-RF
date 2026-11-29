"""Build the one-time programmer image: bootloader + panel app + "app OK" record.

    python tools/make_full_image.py            -> firmware/p10driver-full.bin
    tools/ch32fun/minichlink/minichlink.exe -w firmware/p10driver-full.bin flash -b

Layout (see firmware/bootloader/bootloader.c):
    0x0000 bootloader (<= 4 KB) | 0x1000 app | 0xF600 OK record ('JBL1', size, crc32, ~crc32)
The settings page at 0xF700 is not in the image, so tiles/brightness/address survive.
After this, panel updates go through the C3 (web page / app), no programmer needed.
"""
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "firmware"
boot = (ROOT / "bootloader" / "bootloader.bin").read_bytes()
app = (ROOT / "p10driver" / "p10driver.bin").read_bytes()
APP_OFF, OK_OFF = 0x1000, 0xF600
if len(boot) > APP_OFF:
    sys.exit(f"bootloader is {len(boot)} B, must fit {APP_OFF}")
if len(app) > OK_OFF - APP_OFF:
    sys.exit(f"app is {len(app)} B, must fit {OK_OFF - APP_OFF}")
crc = zlib.crc32(app) & 0xFFFFFFFF
img = bytearray(b"\xff" * (OK_OFF + 16))
img[:len(boot)] = boot
img[APP_OFF:APP_OFF + len(app)] = app
img[OK_OFF:OK_OFF + 16] = struct.pack("<IIII", 0x314C424A, len(app), crc, crc ^ 0xFFFFFFFF)
out = ROOT / "p10driver-full.bin"
out.write_bytes(img)
print(f"{out.name}: bootloader {len(boot)} B + app {len(app)} B (crc32 {crc:08x}) = {len(img)} B")
