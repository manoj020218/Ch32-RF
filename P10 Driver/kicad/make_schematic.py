"""Generate the KiCad schematic of the Jenix Token Display Lite box (JTD-L1).

    python kicad/make_schematic.py      -> kicad/LiteBox/LiteBox.kicad_sch (+ project + lib tables)

Parts: ESP32-C3 SuperMini, CH32V006 module (P10 driver), MAX98357A, HUB12 to the P10 tiles,
RX divider R1/R2, DC-in and reset-button headers. Connections are made with net labels and
power symbols on short wire stubs, so the drawing stays readable and ERC can check every pin.
"""
import re
import uuid
from datetime import date
from pathlib import Path

HERE = Path(__file__).resolve().parent
import os
OUT = HERE / os.environ.get("LITEBOX_DIR", "LiteBox")   # rev 2 (DS1302 RTC): LITEBOX_DIR=LiteBox_rev2
STOCK = Path(r"C:/Program Files/KiCad/10.0/share/kicad/symbols")
ROOT_UUID = "6a1c3e0b-8f1d-4f8e-9c55-0d3b1e2a7c10"
PROJECT = OUT.name          # files: LiteBox/LiteBox.*, LiteBox_rev2/LiteBox_rev2.*
G = 2.54


def uid(): return str(uuid.uuid4())
def f(v): return f"{v:.4f}".rstrip("0").rstrip(".")


def block(text, name):
    i = text.find(f'(symbol "{name}"')
    d = 0
    for j in range(i, len(text)):
        if text[j] == "(":
            d += 1
        elif text[j] == ")":
            d -= 1
            if d == 0:
                return text[i:j + 1]
    raise KeyError(name)


def pins_of(blk):
    """{number: (name, x, y, angle)} from a symbol block (connection point, symbol coords, y up)."""
    out = {}
    for m in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) (\d+)\).*?\(name "([^"]*)".*?\(number "([^"]*)"', blk, re.S):
        x, y, a, name, num = m.groups()
        out[num] = (name, float(x), float(y), int(a))
    return out


# ---------------- library symbols ----------------
jenix = (HERE / "Jenix_Modules.kicad_sym").read_text(encoding="utf-8")
LIBS = {}
for n in ["CH32V006F8P6_Module_etstore", "ESP32-C3_SuperMini", "MAX98357A_Breakout", "P10_HUB12"]:
    LIBS[f"Jenix_Modules:{n}"] = block(jenix, n)
for lib, n in [("Device", "R"), ("Device", "C_Polarized"), ("Device", "Polyfuse"), ("Device", "D_Schottky"), ("Connector_Generic", "Conn_01x02"), ("Connector_Generic", "Conn_01x05"),
               ("power", "+5V"), ("power", "GND"), ("power", "PWR_FLAG")]:
    LIBS[f"{lib}:{n}"] = block((STOCK / f"{lib}.kicad_sym").read_text(encoding="utf-8"), n)
PINS = {k: pins_of(v) for k, v in LIBS.items()}

items = []          # schematic body s-expressions
pwr_count = [0]


def place(lib_id, ref, value, x, y, footprint="", fields_dy=None, fx=0.0):
    """Place a symbol (rotation 0) at (x, y) schematic coords (y down)."""
    pins = PINS[lib_id]
    ys = [p[2] for p in pins.values()] or [0]
    top, bot = y - max(ys) - 3.81, y - min(ys) + 3.81
    if fields_dy:
        top, bot = y + fields_dy[0], y + fields_dy[1]
    hide_ref = ref.startswith("#")
    s = (f'  (symbol (lib_id "{lib_id}") (at {f(x)} {f(y)} 0) (unit 1)\n'
         f'    (exclude_from_sim no) (in_bom {"no" if hide_ref else "yes"}) (on_board {"no" if hide_ref else "yes"}) (dnp no)\n'
         f'    (uuid "{uid()}")\n'
         f'    (property "Reference" "{ref}" (at {f(x + fx)} {f(top)} 0) (effects (font (size 1.27 1.27)){" hide" if hide_ref else ""}))\n'
         f'    (property "Value" "{value}" (at {f(x + fx)} {f(bot)} 0) (effects (font (size 1.27 1.27))))\n'
         f'    (property "Footprint" "{footprint}" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))\n'
         f'    (property "Datasheet" "" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)) hide))\n')
    for num in pins:
        s += f'    (pin "{num}" (uuid "{uid()}"))\n'
    s += (f'    (instances (project "{PROJECT}" (path "/{ROOT_UUID}" (reference "{ref}") (unit 1))))\n  )\n')
    items.append(s)
    return {num: (x + px, y - py, a) for num, (name, px, py, a) in pins.items()}


def wire(x1, y1, x2, y2):
    items.append(f'  (wire (pts (xy {f(x1)} {f(y1)}) (xy {f(x2)} {f(y2)})) (stroke (width 0) (type default)) (uuid "{uid()}"))\n')


def stub_end(pt, length=5.08):
    """Wire stub pointing away from the symbol body; returns its free end and direction."""
    x, y, a = pt
    # pin angle = direction from the connection point toward the body; go the other way
    dx, dy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[a]   # schematic y down: angle 90 = body above
    ex, ey = x + dx * length, y + dy * length
    wire(x, y, ex, ey)
    return ex, ey, (dx, dy)


def label(pt, net):
    ex, ey, (dx, dy) = stub_end(pt)
    angle = {(-1, 0): 180, (1, 0): 0, (0, -1): 90, (0, 1): 270}[(dx, dy)]
    just = "right" if angle in (180, 270) else "left"
    items.append(f'  (label "{net}" (at {f(ex)} {f(ey)} {angle}) (fields_autoplaced yes)\n'
                 f'    (effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid "{uid()}"))\n')


def power(pt, net):
    ex, ey, _ = stub_end(pt, 2.54 if net == "GND" else 2.54)
    pwr_count[0] += 1
    lib = "power:GND" if net == "GND" else "power:+5V"
    place(lib, f"#PWR0{pwr_count[0]:02d}", net, ex, ey, fields_dy=(-3.81 if net == "+5V" else 5.08, 3.81 if net == "+5V" else 6.35))


def flag(pt):
    pwr_count[0] += 1
    x, y, _ = pt
    place("power:PWR_FLAG", f"#FLG0{pwr_count[0]:02d}", "PWR_FLAG", x, y, fields_dy=(-5.08, -3.81))


def nc(pt):
    items.append(f'  (no_connect (at {f(pt[0])} {f(pt[1])}) (uuid "{uid()}"))\n')


def junction(x, y):
    items.append(f'  (junction (at {f(x)} {f(y)}) (diameter 0) (color 0 0 0 0) (uuid "{uid()}"))\n')


def gnd_bus(pts):
    """Several GND pins on one side: stubs to a vertical bus, one GND symbol below it."""
    ends = [stub_end(pt, 2.54) for pt in sorted(pts, key=lambda p: p[1])]
    bx = ends[0][0]
    top, bottom = ends[0][1], ends[-1][1]
    wire(bx, top, bx, bottom + 2.54)
    for ex, ey, _ in ends[1:]:
        junction(ex, ey)
    pwr_count[0] += 1
    place("power:GND", f"#PWR0{pwr_count[0]:02d}", "GND", bx, bottom + 2.54, fields_dy=(5.08, 6.35))


def text(s, x, y, size=1.27):
    s = s.replace('"', "'")
    items.append(f'  (text "{s}" (exclude_from_sim no) (at {f(x)} {f(y)} 0)\n'
                 f'    (effects (font (size {f(size)} {f(size)})) (justify left bottom)) (uuid "{uid()}"))\n')


def connect(pins, mapping):
    for num, pt in pins.items():
        net = mapping.get(num)
        if net is None:
            nc(pt)
        elif net in ("GND", "+5V"):
            power(pt, net)
        else:
            label(pt, net)


FP = "Jenix_Modules:"
RTC = OUT.name != "LiteBox"          # rev 2 adds the DS1302 header
CE_PAD = {"C1": "10", "D2": "11"}[os.environ.get("RTC_CE", "C1")]   # DS1302 CE/RST: C1 (PC1) by default
# ---------------- ESP32-C3 SuperMini (the box's brain) ----------------
u2 = place("Jenix_Modules:ESP32-C3_SuperMini", "U2", "ESP32-C3 SuperMini", 33 * G, 34 * G, FP + "ESP32-C3_SuperMini")
MCU = "MCU1" if RTC else "CH32"      # rev 2: the panel MCU is not named on the board / Gerbers
connect(u2, {"1": f"{MCU}_RX", "2": "C3_RX", "6": "I2S_DIN", "7": "I2S_LRC", "8": "I2S_BCLK",
             "12": "RESET_BTN", "15": "GND", "16": "+5V"})
text("ESP32-C3 SuperMini (Wi-Fi, BLE, web page, voice)", 24 * G, 23 * G, 1.5)

# ---------------- CH32V006 module (P10 driver) ----------------
u1 = place("Jenix_Modules:CH32V006F8P6_Module_etstore", "U1", "MCU1" if RTC else "CH32V006F8P6 module", 92 * G, 34 * G,
           FP + "CH32V006F8P6_Module_etstore")
connect(u1, {"1": "+5V", "2": "GND", "3": "SWIO", "4": "P10_LAT", "5": "P10_R", "6": "P10_CLK", "7": "P10_B",
             "8": "P10_A", "9": "P10_OE", "14": f"{MCU}_TX", "15": f"{MCU}_RX",
             **({CE_PAD: "RTC_CE", "17": "RTC_CLK", "18": "RTC_DAT"} if RTC else {})})
text("CH32V006 P10 driver (fw 0.6.0 + bootloader, updates through the C3)", 82 * G, 21 * G, 1.5)
text("Module prog header VCC/GND/D1 sits in the VCC column (holes C1/D1/E1) - same nets as pins 1/2/3", 82 * G, 52 * G)

# ---------------- RX divider: CH32 TX (5 V) -> C3 RX (3.3 V) ----------------
RX, RY = 62 * G, 26 * G
r1 = place("Device:R", "R1", "2k", RX, RY, "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
           fields_dy=(-1.27, 1.27), fx=3.81)
r2 = place("Device:R", "R2", "3.3k", RX, RY + 4 * G, "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
           fields_dy=(4 * G - 1.27, 4 * G + 1.27), fx=3.81)
label(r1["1"], f"{MCU}_TX")
wire(r1["2"][0], r1["2"][1], r2["1"][0], r2["1"][1])
jy = RY + 2 * G
junction(RX, jy)
label((RX, jy, 180), "C3_RX")
power(r2["2"], "GND")
text("R1/R2: 5 V TX of the CH32 -> 3.1 V for the C3 RX", 55 * G, 37 * G)

# ---------------- MAX98357A amplifier ----------------
u3 = place("Jenix_Modules:MAX98357A_Breakout", "U3", "MAX98357A", 33 * G, 66 * G, FP + "MAX98357A_Breakout")
connect(u3, {"1": "I2S_LRC", "2": "I2S_BCLK", "3": "I2S_DIN", "4": "AMP_GAIN" if RTC else None, "6": "GND", "7": "+5V", "8": "SPK-", "9": "SPK+"})
text("Speaker out (module terminal, 15.4 mm from the pin row) -> J4 -> 2 wires to the RCA", 24 * G, 76 * G)
j4 = place("Connector_Generic:Conn_01x02", "J4", "SPEAKER / RCA OUT", 58 * G, 66 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j4["1"], "SPK+")
label(j4["2"], "SPK-")
if RTC:                                  # owner 2026-12-04: GAIN through 100k to GND = 15 dB (was 12 dB, tied to GND)
    r3 = place("Device:R", "R3", "100k", 46 * G, 72 * G, "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal",
               fx=3.81)
    label(r3["1"], "AMP_GAIN")
    power(r3["2"], "GND")
text("GAIN 100k to GND (R3) = 15 dB, SD open = on" if RTC else "GAIN open = 9 dB, SD open = on", 24 * G, 78 * G)

# ---------------- HUB12 to the first P10 tile ----------------
j1 = place("Jenix_Modules:P10_HUB12", "J1", "P10 HUB12 (to tile 1)", 132 * G, 34 * G, FP + "P10_HUB12_IDC_2x08_P2.54mm_Vertical")
connect({k: v for k, v in j1.items() if k not in {str(n) for n in range(3, 16, 2)}},
        {"1": "P10_OE", "2": "P10_A", "4": "P10_B", "8": "P10_CLK", "10": "P10_LAT", "12": "P10_R"})
gnd_bus([j1[str(n)] for n in range(3, 16, 2)])
text("P10 tiles: 5 V straight from the SMPS (not through this board). Only signals + GND here.", 120 * G, 21 * G, 1.5)
text("Tie all HUB12 GND pins; keep the ribbon to tile 1 short (< 30 cm).", 120 * G, 52 * G)

# ---------------- DC in + reset button ----------------
j2 = place("Connector_Generic:Conn_01x02", "J2", "DC 5V IN", 92 * G, 66 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j2["1"], "VIN_RAW")
gnd_pt = j2["2"]
power(gnd_pt, "GND")
f1 = place("Device:Polyfuse", "F1", "PTC 1A", 100 * G, 58 * G, "Jenix_Modules:PTC_Radial_P5.08mm", fx=3.81)
label(f1["1"], "VIN_RAW")
label(f1["2"], "VIN_F")
d1 = place("Device:D_Schottky", "D1", "SS34", 108 * G, 58 * G, "Diode_SMD:D_SMA_Handsoldering")
label(d1["2"], "VIN_F")
power(d1["1"], "+5V")
flag(d1["1"])
text("DC in -> PTC (top) -> SS34 Schottky (SMD, bottom side) -> +5V: short / reverse protection", 98 * G, 54 * G)
if RTC:                                  # rev 2: bulk cap right after the SS34 (audio peaks, cable drop)
    c1 = place("Device:C_Polarized", "C1", "1000uF 16V", 114 * G, 60 * G, "Capacitor_THT:CP_Radial_D10.0mm_P5.00mm",
               fx=3.81)
    power(c1["1"], "+5V")
    power(c1["2"], "GND")
    text("C1 1000uF 16V bulk. Supply: 5 V SMPS / adaptor only (not a constant-current LED driver)", 98 * G, 52 * G)
wire(j2["2"][0] - 2.54, j2["2"][1], j2["2"][0] - 2.54, j2["2"][1] + 2 * G)
pwr_count[0] += 1
place("power:PWR_FLAG", f"#FLG0{pwr_count[0]:02d}", "PWR_FLAG", j2["2"][0] - 2.54 - 0, j2["2"][1] + 2 * G,
      fields_dy=(1.27, 2.54))
text("CH32 top-row D1 pin has no hole (a track passes there); D1/SWIO is on the prog-header hole.", 82 * G, 54 * G)
text("5 V from the SMPS (logic + amplifier, well under 1 A)", 84 * G, 72 * G)

j3 = place("Connector_Generic:Conn_01x02", "J3", "RESET BUTTON", 92 * G, 80 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j3["1"], "RESET_BTN")
power(j3["2"], "GND")
text("Push button to GND (C3 pull-up). Hold 30 s = factory reset (panel counts down).", 84 * G, 86 * G)
j5 = place("Connector_Generic:Conn_01x02", "J5", "PROG SWIO/GND", 120 * G, 66 * G, "Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical")
label(j5["1"], "SWIO")
power(j5["2"], "GND")
text("J5: WCH-LinkE SWDIO -> pin 1, GND -> pin 2 (board powered by its own 5 V) - flash the CH32 in place", 112 * G, 72 * G)

# ---------------- DS1302 RTC module (rev 2) ----------------
if RTC:
    j6 = place("Connector_Generic:Conn_01x05", "J6", "RTC DS1302 module", 120 * G, 84 * G,
               "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical")
    connect(j6, {"1": "+5V", "2": "GND", "3": "RTC_CLK", "4": "RTC_DAT", "5": "RTC_CE"})
    text("J6: DS1302 module (23 x 43 mm, lies flat on the board) VCC GND CLK DAT RST", 112 * G, 94 * G)
    text("CH32 software 3-wire: CLK = A1 (PA1), DAT = A2 (PA2), RST/CE = C1 (PC1)", 112 * G, 96 * G)

# ---------------- write ----------------
lib_symbols = ""
for name, blk in LIBS.items():
    short = name.split(":", 1)[1]
    lib_symbols += "    " + blk.replace(f'(symbol "{short}"', f'(symbol "{name}"', 1) + "\n"

sch = (f'(kicad_sch (version 20231120) (generator "eeschema") (generator_version "8.0")\n'
       f'  (uuid "{ROOT_UUID}")\n  (paper "A3")\n'
       f'  (title_block (title "Jenix Token Display Lite (JTD-L1)") (date "{date.today()}") (rev "{2 if RTC else 1}")\n'
       f'    (company "Jenix") (comment 1 "ESP32-C3 SuperMini + CH32V006 P10 driver + MAX98357A")\n'
       f'    (comment 2 "Generated by kicad/make_schematic.py - edit the script, not this file"))\n'
       f'  (lib_symbols\n{lib_symbols}  )\n' + "".join(items) +
       '  (sheet_instances (path "/" (page "1")))\n)\n')

OUT.mkdir(exist_ok=True)
(OUT / f"{PROJECT}.kicad_sch").write_text(sch, encoding="utf-8")
# KiCad keeps the net classes in the project file: keep the one KiCad saved and set the PCB supplier's
# minimum gap there (0.4 mm copper to copper, owner 2026-12-04), or DRC and routing fall back to 0.2 mm.
import json
pro = OUT / f"{PROJECT}.kicad_pro"
pj = json.loads(pro.read_text(encoding="utf-8")) if pro.exists() else {"meta": {"filename": f"{PROJECT}.kicad_pro", "version": 1}}
classes = pj.setdefault("net_settings", {}).setdefault("classes", [])
default = next((c for c in classes if c.get("name") == "Default"), None)
if default is None:
    default = {"name": "Default", "priority": 2147483647}
    classes.append(default)
default.update({"clearance": 0.4, "track_width": 0.8, "via_diameter": 1.8, "via_drill": 0.9})
pj.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {}).update(
    {"min_clearance": 0.4, "min_track_width": 0.5})
pro.write_text(json.dumps(pj, indent=2) + "\n", encoding="utf-8")
(OUT / "sym-lib-table").write_text('(sym_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../Jenix_Modules.kicad_sym")(options "")(descr "Lite box modules"))\n)\n', encoding="utf-8")
(OUT / "fp-lib-table").write_text('(fp_lib_table\n  (version 7)\n  (lib (name "Jenix_Modules")(type "KiCad")(uri "${KIPRJMOD}/../Jenix_Modules.pretty")(options "")(descr "Lite box modules"))\n)\n', encoding="utf-8")
print(f"wrote {OUT / (PROJECT + '.kicad_sch')}")
