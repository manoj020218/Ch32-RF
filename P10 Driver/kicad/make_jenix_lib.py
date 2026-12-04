"""Generate the KiCad library for the Jenix Lite box modules (KiCad 7/8/9).

    python kicad/make_jenix_lib.py

Writes kicad/Jenix_Modules.pretty/*.kicad_mod (footprints) and kicad/Jenix_Modules.kicad_sym
(symbols, pin names = what the module is labelled). Footprint pad numbers = symbol pin numbers.

Dimensions marked MEASURE were read from photos (Images/) and must be checked with a caliper on
the real part before ordering a PCB: change them below and run the script again.
All footprints are drawn TOP VIEW, module sitting on the carrier board, pins through it.
"""
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIB = "Jenix_Modules"
P = 2.54                      # header pitch
DRILL, PAD = 1.0, 1.7         # 0.64 mm square pins

# ---- MEASURE: centre-to-centre distance between the two pin rows ----
CH32_ROW_SPACING = 17.78      # owner, perfboard: rows at hole 1 and hole 8 (7 x 2.54)
C3_ROW_SPACING = 15.24        # owner, perfboard: rows at hole 1 and hole 7 (6 x 2.54)
SPK_ROW = 0.51 * 25.4        # MAX98357A (Adafruit fab print, Images/adafruit_products_fabprint.png): pin row 0.10",
                              # speaker pads 0.61", mounting holes 0.65" above the bottom edge; holes 0.50" apart
AMP_HOLE_ROW = 0.55 * 25.4    # pin row -> the module's two mounting holes
AMP_HOLE_DX = 0.25 * 25.4     # each hole left / right of the board centre (= GAIN pin)
AMP_HOLE_DRILL = 3.2          # our PCB: M3 (or M2.5) spacer holes, no copper

# ------------------------------------------------------------------ parts
PARTS = [
    dict(
        name="CH32V006F8P6_Module_etstore",
        descr="etstore CH32V006F8P6 breakout, 2x10 pins 2.54 mm. P10 driver board MCU. "
              "Prog header VCC/GND/D1 sticks out of the LEFT short edge (keep clear).",
        rows=[["VCC", "GND", "D1", "C7", "C6", "C5", "C4", "C3", "C2", "C1"],     # top row, left->right
              ["D2", "D3", "D4", "D5", "D6", "D7", "A1", "A2", "D0", "C0"]],      # bottom row
        row_spacing=CH32_ROW_SPACING, body=(25.9, CH32_ROW_SPACING + 4.6), body_dx=-1.68,
        extra=[("1", "VCC", 0, 2 * P), ("2", "GND", 0, 3 * P), ("3", "D1", 0, 4 * P)],   # prog header
        no_hole={3},      # top-row D1 pin not soldered: a track runs through its place (owner's trick)
        note="PROG", note_xy=(-3.4, None),
        sym_left=["VCC", "GND", "D1", "D0", "D2", "D3", "D4", "D5", "D6", "D7"],
        sym_right=["C0", "C1", "C2", "C3", "C4", "C5", "C6", "C7", "A1", "A2"],
        pin_func={"D1": "SWIO", "D5": "TX", "D6": "RX", "D4": "DE", "C2": "OE", "C3": "A", "C4": "B",
                  "C5": "CLK", "C6": "R", "C7": "LAT", "D0": "BTN", "C0": "LED", "A1": "SCL", "A2": "SDA",
                  "D7": "NRST"},
    ),
    dict(
        name="ESP32-C3_SuperMini",
        descr="ESP32-C3 SuperMini 22.5x18 mm, 2x8 pins 2.54 mm, USB-C on the RIGHT. "
              "Antenna at the LEFT end: no copper pour / metal under or near it.",
        rows=[["IO21", "IO20", "IO10", "IO9", "IO8", "IO7", "IO6", "IO5"],
              ["IO0", "IO1", "IO2", "IO3", "IO4", "3V3", "GND", "5V"]],   # owner 2026-11-29: IO0 = corner pin opposite IO21, IO1 opposite IO20
        row_spacing=C3_ROW_SPACING, body=(22.52, 18.0), body_dx=-0.85, antenna=5.0,
        note="USB", note_xy=(19.6, None),
        sym_left=["5V", "3V3", "GND", "IO0", "IO1", "IO2", "IO3", "IO4"],
        sym_right=["IO5", "IO6", "IO7", "IO8", "IO9", "IO10", "IO20", "IO21"],
        pin_func={"IO21": "TX", "IO20": "RX", "IO1": "DE", "IO3": "RST", "IO4": "LED", "IO5": "BCLK",
                  "IO6": "LRC", "IO7": "DIN", "IO8": "strap", "IO9": "BOOT", "IO2": "strap"},
    ),
    dict(
        name="MAX98357A_Breakout",
        descr="Adafruit MAX98357A I2S amplifier breakout 0.70x0.75 in, 1x7 pins 2.54 mm 0.1 in above the bottom edge. "
              "Speaker terminal 0.51 in and two mounting holes 0.55 in above the pin row (spacer holes on our PCB).",
        rows=[["LRC", "BCLK", "DIN", "GAIN", "SD", "GND", "VIN"]],
        row_spacing=0, body=(0.70 * 25.4, 0.75 * 25.4), body_dx=3 * P - 0.35 * 25.4, body_dy=-0.65 * 25.4,
        # owner 2026-12-04: speaker terminal row 12-13 mm from the pin row (was 15.4, read from a photo);
        # exact values from the Adafruit fab print (see SPK_ROW).
        note="SPK - +", note_xy=(7.62, -10.2),
        extra=[("8", "SPK-", 3 * P - 1.75, -SPK_ROW), ("9", "SPK+", 3 * P + 1.75, -SPK_ROW)],
        holes=[(3 * P - AMP_HOLE_DX, -AMP_HOLE_ROW, AMP_HOLE_DRILL), (3 * P + AMP_HOLE_DX, -AMP_HOLE_ROW, AMP_HOLE_DRILL)],
        sym_left=["VIN", "GND", "SD", "GAIN"], sym_right=["LRC", "BCLK", "DIN", "SPK+", "SPK-"],
        pin_func={},
    ),
]

# HUB12 input of a single-colour P10 tile: 2x8 IDC box header, odd pins top row.
HUB12 = ["OE", "A", "GND", "B", "GND", "C", "GND", "CLK", "GND", "LAT", "GND", "R", "GND", "G", "GND", "D"]


def f(v): return f"{v:.4f}".rstrip("0").rstrip(".")


def fp_text(kind, text, x, y, layer, size=1.0, hide=False):
    h = " hide" if hide else ""
    return (f'  (fp_text {kind} "{text}" (at {f(x)} {f(y)}) (layer "{layer}"){h}\n'
            f'    (effects (font (size {f(size)} {f(size)}) (thickness {f(size * 0.15)}))))\n')


def rect(x0, y0, x1, y1, layer, w=0.12):
    return (f'  (fp_rect (start {f(x0)} {f(y0)}) (end {f(x1)} {f(y1)}) (stroke (width {f(w)}) (type solid)) '
            f'(fill none) (layer "{layer}"))\n')


def line(x0, y0, x1, y1, layer, w=0.12):
    return f'  (fp_line (start {f(x0)} {f(y0)}) (end {f(x1)} {f(y1)}) (stroke (width {f(w)}) (type solid)) (layer "{layer}"))\n'


def pad(num, x, y, square):
    shape = "rect" if square else "circle"
    return (f'  (pad "{num}" thru_hole {shape} (at {f(x)} {f(y)}) (size {f(PAD)} {f(PAD)}) (drill {f(DRILL)}) '
            f'(layers "*.Cu" "*.Mask"))\n')


def footprint(part):
    name, rows = part["name"], part["rows"]
    out = f'(footprint "{name}" (version 20240108) (generator "jenix_make_lib")\n  (layer "F.Cu")\n'
    out += f'  (descr "{part["descr"]}")\n  (tags "module header 2.54")\n'
    n = 1
    for r, row in enumerate(rows):
        y = r * part["row_spacing"]
        for i, label in enumerate(row):
            x = i * P
            ly = y + (1.6 if r == 0 and len(rows) > 1 else -1.6)
            if n in part.get("no_hole", set()):
                out += fp_text("user", f"({label})", x, ly, "F.Fab", 0.5)   # pin cut / not soldered
            else:
                out += pad(n, x, y, n == 1)
                out += fp_text("user", label, x, ly, "F.Fab", 0.5)
            n += 1
    for num, label, ex, ey in part.get("extra", []):
        out += pad(num, ex, ey, False)
        out += fp_text("user", label, ex + 1.6, ey, "F.Fab", 0.5)
    for hx, hy, hd in part.get("holes", []):     # mounting holes for spacers (no copper)
        out += (f'  (pad "" np_thru_hole circle (at {f(hx)} {f(hy)}) (size {f(hd)} {f(hd)}) (drill {f(hd)}) '
                f'(layers "*.Cu" "*.Mask"))\n')
        out += f'  (fp_circle (center {f(hx)} {f(hy)}) (end {f(hx + hd / 2 + 0.3)} {f(hy)}) (stroke (width 0.12) (type solid)) (fill none) (layer "F.SilkS"))\n'
    bw, bh = part["body"]
    x0 = part.get("body_dx", 0)
    y0 = part.get("body_dy", -(bh - part["row_spacing"]) / 2)
    out += rect(x0, y0, x0 + bw, y0 + bh, "F.Fab", 0.1)
    out += rect(x0 - 0.12, y0 - 0.12, x0 + bw + 0.12, y0 + bh + 0.12, "F.SilkS")
    out += rect(x0 - 0.5, y0 - 0.5, x0 + bw + 0.5, y0 + bh + 0.5, "F.CrtYd", 0.05)
    # pin 1 mark
    out += line(-1.6, -1.2, -1.6, 1.2, "F.SilkS", 0.2)
    rs = part["row_spacing"]
    if part.get("antenna"):
        a = part["antenna"]
        out += line(x0 + a, y0, x0 + a, y0 + bh, "F.SilkS", 0.12)
        out += fp_text("user", "ANT", x0 + a / 2, y0 + bh / 2, "F.SilkS", 0.8)
        out += (f'  (zone (net 0) (net_name "") (layers "F.Cu" "B.Cu") (hatch edge 0.5)\n'
                f'    (connect_pads (clearance 0)) (min_thickness 0.25) (filled_areas_thickness no)\n'
                f'    (keepout (tracks not_allowed) (vias not_allowed) (pads allowed) (copperpour not_allowed) (footprints allowed))\n'
                f'    (fill (thermal_gap 0.5) (thermal_bridge_width 0.5))\n'
                f'    (polygon (pts (xy {f(x0)} 1.6) (xy {f(x0 + a)} 1.6) (xy {f(x0 + a)} {f(rs - 1.6)}) (xy {f(x0)} {f(rs - 1.6)}))))\n')
    if part.get("note"):
        nx, ny = part["note_xy"]
        out += fp_text("user", part["note"], nx, ny if ny is not None else y0 + bh / 2, "F.SilkS", 0.8)
    out += fp_text("reference", "REF**", x0 + bw / 2, y0 - 1.4, "F.SilkS")
    out += fp_text("value", name, x0 + bw / 2, y0 + bh + 1.4, "F.Fab")
    out += fp_text("user", "${REFERENCE}", x0 + bw / 2, y0 + bh / 2 + 1.5, "F.Fab", 0.8)
    return out + ")\n"


def hub12_footprint():
    name = "P10_HUB12_IDC_2x08_P2.54mm_Vertical"
    out = f'(footprint "{name}" (version 20240108) (generator "jenix_make_lib")\n  (layer "F.Cu")\n'
    out += ('  (descr "HUB12 input of a single-colour P10 tile: 2x8 IDC box header 2.54 mm, key (notch) on the '
            'OE / odd-pin row. Pin 1 OE, 2 A, 4 B, 8 CLK, 10 LAT, 12 R; odd 3-15 GND.")\n  (tags "HUB12 P10 IDC 2x8")\n')
    for i, label in enumerate(HUB12):
        num = i + 1
        col, row = i // 2, i % 2          # odd pins row 0, even pins row 1 (IDC numbering)
        # Matches the real top view (Images/HUb12 TOP View.png): looking from the top with the two
        # rows horizontal and A (2) below OE (1), the GND pins 3, 5 ... run to the LEFT of OE.
        # Fixed 2026-12-02 - it was a mirror image before.
        x, y = -col * P, row * P
        out += pad(num, x, y, num == 1)
        out += fp_text("user", label, x, y + (-1.6 if row == 0 else 1.6), "F.Fab", 0.5)
    L, W = 30.48, 8.85                 # standard 2x8 box header body
    x0, y0 = -7 * P / 2 - L / 2, P / 2 - W / 2
    out += rect(x0, y0, x0 + L, y0 + W, "F.Fab", 0.1)
    out += rect(x0 - 0.12, y0 - 0.12, x0 + L + 0.12, y0 + W + 0.12, "F.SilkS")
    out += rect(x0 - 0.5, y0 - 0.5, x0 + L + 0.5, y0 + W + 0.5, "F.CrtYd", 0.05)
    kx = -7 * P / 2                    # key notch on the OE side (odd pins row) - owner 2026-11-30
    out += line(kx - 2.25, y0 - 0.12, kx - 2.25, y0 + 1.0, "F.SilkS")
    out += line(kx - 2.25, y0 + 1.0, kx + 2.25, y0 + 1.0, "F.SilkS")
    out += line(kx + 2.25, y0 + 1.0, kx + 2.25, y0 - 0.12, "F.SilkS")
    out += fp_text("user", "OE", 1.9, -2.3, "F.SilkS", 0.8)
    out += line(1.8, -1.0, 1.8, 1.0, "F.SilkS", 0.2)
    out += fp_text("reference", "REF**", kx, y0 + W + 1.4, "F.SilkS")
    out += fp_text("value", name, kx, y0 + W + 2.8, "F.Fab")
    return name, out + ")\n"


# ------------------------------------------------------------------ symbols
def sym_pin(name, num, x, y, angle, etype="passive", length=2.54):
    return (f'      (pin {etype} line (at {f(x)} {f(y)} {angle}) (length {f(length)})\n'
            f'        (name "{name}" (effects (font (size 1.27 1.27))))\n'
            f'        (number "{num}" (effects (font (size 1.27 1.27)))))\n')


def etype_of(name):
    if name == "GAIN":                 # strap pin: may be tied to GND (rev 2) or left open
        return "passive"
    if name in ("GND",):
        return "power_in"
    if name in ("VCC", "VIN", "5V", "3V3"):
        return "power_in"
    return "bidirectional"


def symbol(sname, numbers, left, right, footprint_name, descr, funcs):
    h = max(len(left), len(right)) * 2.54 + 2.54
    def lab(n): return f"{n} {funcs[n]}" if n in funcs else n
    chars = max(len(lab(n)) for n in left) + max(len(lab(n)) for n in right)
    w = -(-(chars * 1.15 + 5) // 5.08) * 5.08          # wide enough that left and right names never meet
    out = f'  (symbol "{sname}" (in_bom yes) (on_board yes)\n'
    props = [("Reference", "U", 0, h / 2 + 1.27), ("Value", sname, 0, -h / 2 - 1.27),
             ("Footprint", f"{LIB}:{footprint_name}", 0, -h / 2 - 3.81), ("Datasheet", "", 0, 0),
             ("Description", descr, 0, 0)]
    for key, val, x, y in props:
        hide = " hide" if key in ("Footprint", "Datasheet", "Description") else ""
        out += f'    (property "{key}" "{val}" (at {f(x)} {f(y)} 0) (effects (font (size 1.27 1.27)){hide}))\n'
    out += f'    (symbol "{sname}_0_1"\n      (rectangle (start {f(-w / 2)} {f(h / 2)}) (end {f(w / 2)} {f(-h / 2)}) (stroke (width 0.254) (type default)) (fill (type background)))\n    )\n'
    out += f'    (symbol "{sname}_1_1"\n'
    top = h / 2 - 2.54
    for i, name in enumerate(left):
        label = f"{name} {funcs[name]}" if name in funcs else name
        out += sym_pin(label, numbers[name], -w / 2 - 2.54, top - i * 2.54, 0, etype_of(name))
    for i, name in enumerate(right):
        label = f"{name} {funcs[name]}" if name in funcs else name
        out += sym_pin(label, numbers[name], w / 2 + 2.54, top - i * 2.54, 180, etype_of(name))
    return out + "    )\n  )\n"


def main():
    pretty = HERE / f"{LIB}.pretty"
    pretty.mkdir(exist_ok=True)
    syms = []
    for part in PARTS:
        (pretty / f"{part['name']}.kicad_mod").write_text(footprint(part), encoding="utf-8")
        numbers, n = {}, 1
        for row in part["rows"]:
            for label in row:
                numbers.setdefault(label, n)    # duplicate names (none here) keep the first
                n += 1
        for num, label, _, _ in part.get("extra", []):
            numbers.setdefault(label, int(num))
        syms.append(symbol(part["name"], numbers, part["sym_left"], part["sym_right"], part["name"],
                           part["descr"], part["pin_func"]))
    # PTC resettable fuse, radial, legs 5.08 mm apart (owner's part)
    ptc = ('(footprint "PTC_Radial_P5.08mm" (version 20240108) (generator "jenix_make_lib")\n  (layer "F.Cu")\n'
           '  (descr "PTC resettable fuse, radial disc, 2 legs 5.08 mm apart")\n  (tags "PTC polyfuse 5.08")\n'
           + pad("1", 0, 0, True) + pad("2", 5.08, 0, False)
           + rect(-1.4, -1.6, 6.48, 1.6, "F.Fab", 0.1) + rect(-1.52, -1.72, 6.6, 1.72, "F.SilkS")
           + rect(-1.9, -2.1, 6.98, 2.1, "F.CrtYd", 0.05)
           + fp_text("reference", "REF**", 2.54, -2.8, "F.SilkS") + fp_text("value", "PTC", 2.54, 2.8, "F.Fab") + ")\n")
    (pretty / "PTC_Radial_P5.08mm.kicad_mod").write_text(ptc, encoding="utf-8")
    hub_name, hub_fp = hub12_footprint()
    (pretty / f"{hub_name}.kicad_mod").write_text(hub_fp, encoding="utf-8")
    # HUB12 symbol: every pin (the GND pins all listed; KiCad stacks same-name power pins fine)
    hub = '  (symbol "P10_HUB12" (in_bom yes) (on_board yes)\n'
    hub += '    (property "Reference" "J" (at 0 13.97 0) (effects (font (size 1.27 1.27))))\n'
    hub += '    (property "Value" "P10_HUB12" (at 0 -13.97 0) (effects (font (size 1.27 1.27))))\n'
    hub += f'    (property "Footprint" "{LIB}:{hub_name}" (at 0 -16.51 0) (effects (font (size 1.27 1.27)) hide))\n'
    hub += '    (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))\n'
    hub += '    (property "Description" "HUB12 input of a single-colour P10 tile (2x8 IDC)" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))\n'
    hub += '    (symbol "P10_HUB12_0_1"\n      (rectangle (start -7.62 11.43) (end 7.62 -11.43) (stroke (width 0.254) (type default)) (fill (type background)))\n    )\n'
    hub += '    (symbol "P10_HUB12_1_1"\n'
    for i, label in enumerate(HUB12):
        num = i + 1
        row = i // 2
        if num % 2:   # odd pins on the left
            hub += sym_pin(label, num, -10.16, 8.89 - row * 2.54, 0, "power_in" if label == "GND" else "input")
        else:
            hub += sym_pin(label, num, 10.16, 8.89 - row * 2.54, 180, "input")
    hub += "    )\n  )\n"
    syms.append(hub)
    (HERE / f"{LIB}.kicad_sym").write_text(
        '(kicad_symbol_lib (version 20231120) (generator "jenix_make_lib")\n' + "".join(syms) + ")\n",
        encoding="utf-8")
    print(f"wrote {LIB}.kicad_sym ({len(syms)} symbols) and {len(PARTS) + 1} footprints in {pretty.name}")


if __name__ == "__main__":
    main()
