"""Place the Lite box parts on a PCB (run with KiCad's own Python):

    "C:/Program Files/KiCad/10.0/bin/python.exe" kicad/make_pcb.py

Reads the nets from LiteBox/LiteBox.net (kicad-cli sch export netlist), places every part on a
2.54 mm grid like the perfboard build, draws the board outline and writes
LiteBox/LiteBox.kicad_pcb + LiteBox/LiteBox.dsn (for the Freerouting autorouter).
Tracks are wide (0.8 mm, 0.5 mm min) and the board is single-sided friendly:
B.Cu = copper; anything the router puts on F.Cu becomes a wire link on a home-made board.
"""
import re
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
import os
OUT = HERE / os.environ.get("LITEBOX_DIR", "LiteBox")   # rev 2 (DS1302 RTC): LITEBOX_DIR=LiteBox_rev2
RTC = OUT.name != "LiteBox"
STD = Path(r"C:/Program Files/KiCad/10.0/share/kicad/footprints")
G = 2.54

# ref: (library dir, footprint, x mm, y mm, rotation deg)   - pad 1 lands at (x, y)
PLACE = {   # owner's single-layer drawing (Images/hand drawn.jpg): C3 top, CH32 middle, HUB12 bottom
    "U2": (HERE / "Jenix_Modules.pretty", "ESP32-C3_SuperMini", 5 * G, 4 * G, 0),
    "U1": (HERE / "Jenix_Modules.pretty", "CH32V006F8P6_Module_etstore", 25 * G, 20 * G, 180),
    "J1": (HERE / "Jenix_Modules.pretty", "P10_HUB12_IDC_2x08_P2.54mm_Vertical", 17 * G, 23 * G, 0),   # owner: OE side turned -> straight routes
    "U3": (HERE / "Jenix_Modules.pretty", "MAX98357A_Breakout", 16 * G, 10 * G, 0),
    "R1": (STD / "Resistor_THT.pretty", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal", 2 * G, 1 * G, 0),
    "R2": (STD / "Resistor_THT.pretty", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal", 8 * G, 1 * G, 0),
    "J3": (STD / "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x02_P2.54mm_Vertical", 8 * G, 12 * G, 0),
    "J4": (STD / "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x02_P2.54mm_Vertical", 24 * G, 0 * G, 90),
    "J2": (STD / "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x02_P2.54mm_Vertical", 28 * G, 23 * G, 0),
    "J5": (STD / "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x02_P2.54mm_Vertical", 27 * G, 4 * G, 0),   # SWIO + GND
    "F1": (HERE / "Jenix_Modules.pretty", "PTC_Radial_P5.08mm", 28 * G, 14 * G, 90),
    "D1": (STD / "Diode_SMD.pretty", "D_SMA_Handsoldering", 28 * G, 19 * G, 90),
}
FLIP = {"D1"}      # SS34 sits on the copper (bottom) side
if RTC:   # rev 2 (owner 2026-12-02): only the 5-pin RTC header J6 on the board - the DS1302 breakout
    # (all its parts on its own PCB) plugs in standing up or on a short cable. J6 sits in the free
    # area left of U1/J1, next to the CH32 A1/A2/C1 pins. Board back to the rev 1 size.
    PLACE["J6"] = (STD / "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x05_P2.54mm_Vertical", 9 * G, 16 * G, 90)   # row; tried column/lower: more links
    # HUB12 (footprint fixed 2026-12-02, was mirrored): notch row (OE + 7 GND) along the board edge,
    # signal row A B C CLK STB R G D facing U1 in U1's own order; OE at the left, under U1's OE pin.
    PLACE["J1"] = (PLACE["J1"][0], PLACE["J1"][1], 17 * G, 24 * G, 180)
ORIGIN = (40.0, 40.0) if RTC else (0.0, 0.0)   # keep the board on the KiCad sheet
import json, os
for ref, (x, y, rot) in json.loads(os.environ.get("PLACE_JSON", "{}")).items():   # layout experiments
    lib, name = PLACE[ref][0], PLACE[ref][1]
    PLACE[ref] = (lib, name, x * G, y * G, rot)
if os.environ.get("BOARD_JSON"):
    BOARD_OVERRIDE = json.loads(os.environ["BOARD_JSON"])
else:
    BOARD_OVERRIDE = None
VALUES = {"U1": "CH32V006 module", "J1": "HUB12 to P10", "U2": "ESP32-C3 SuperMini", "U3": "MAX98357A",
          "R1": "2k", "R2": "3.3k", "J2": "DC 5V IN", "J3": "RESET BTN", "J4": "SPK / RCA", "F1": "PTC", "D1": "SS34", "J5": "PROG SWIO/GND",
          "J6": "RTC DS1302"}
BOARD = (-0.5 * G, -1.5 * G, 30 * G, 28 * G)       # x0, y0, x1, y1 (mm): 77.5 x 74.9


def nets_from_netlist():
    t = (OUT / f"{OUT.name}.net").read_text(encoding="utf-8")
    pin_net = {}
    for blk in re.split(r"\(net\s*\(code", t[t.find("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]+)"\)', blk).group(1)
        if "unconnected" in name and not RTC:   # rev 2 keeps them: schematic parity in DRC
            continue
        for ref, pin in re.findall(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            pin_net[(ref, pin)] = name if RTC else name.lstrip("/")   # rev 2: schematic names (DRC parity)
    return pin_net


def values_from_netlist():
    t = (OUT / f"{OUT.name}.net").read_text(encoding="utf-8")
    return dict(re.findall(r'\(comp\s*\(ref "([^"]+)"\)\s*\(value "([^"]*)"\)', t))


def mm(v): return pcbnew.FromMM(v)
def at(x, y): return pcbnew.VECTOR2I(mm(x + ORIGIN[0]), mm(y + ORIGIN[1]))


def silk_rect(board, x0, y0, x1, y1, width=0.15):
    for (ax, ay), (bx, by) in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetLayer(pcbnew.F_SilkS)
        s.SetWidth(mm(width))
        s.SetStart(at(ax, ay))
        s.SetEnd(at(bx, by))
        board.Add(s)


def silk_text(board, txt, x, y, size=1.0, layer=pcbnew.F_SilkS):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetLayer(layer)
    t.SetPosition(at(x, y))
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(max(0.12, size * 0.15)))
    if layer == pcbnew.B_SilkS:
        t.SetMirrored(True)
    board.Add(t)


def main():
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    ds.m_TrackMinWidth = mm(0.5)
    ds.m_MinClearance = mm(0.4)
    nc = ds.m_NetSettings.GetDefaultNetclass()
    nc.SetTrackWidth(mm(0.8))
    nc.SetClearance(mm(0.4))
    nc.SetViaDiameter(mm(1.8))
    nc.SetViaDrill(mm(0.9))

    pin_net = nets_from_netlist()
    global SCH_VALUES
    SCH_VALUES = values_from_netlist()
    nets = {}
    for name in sorted(set(pin_net.values())):
        n = pcbnew.NETINFO_ITEM(board, name)
        board.Add(n)
        nets[name] = n

    for ref, (lib, name, x, y, rot) in PLACE.items():
        fp = pcbnew.FootprintLoad(str(lib), name)
        if fp is None:
            raise SystemExit(f"footprint not found: {lib}/{name}")
        fp.SetReference(ref)
        fp.SetValue(SCH_VALUES.get(ref, VALUES[ref]) if RTC else VALUES[ref])
        if RTC:   # library nickname, as the schematic gives it (DRC parity)
            nick = "Jenix_Modules" if Path(lib) == HERE / "Jenix_Modules.pretty" else Path(lib).stem
            fp.SetFPID(pcbnew.LIB_ID(nick, name))
        fp.SetPosition(at(x, y))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        if ref in FLIP:
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        for pad in fp.Pads():
            net = pin_net.get((ref, pad.GetNumber()))
            if net:
                pad.SetNet(nets[net])
        if RTC and ref == "J1":       # turned 180 deg: put its label left of the body, not on U1's
            fp.Reference().SetPosition(at(x - 3.5 * G, y + 0.5 * G))
            fp.Reference().SetTextAngleDegrees(0)

    x0, y0, x1, y1 = [v * G for v in BOARD_OVERRIDE] if BOARD_OVERRIDE else BOARD
    for (ax, ay), (bx, by) in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        s.SetStart(at(ax, ay))
        s.SetEnd(at(bx, by))
        board.Add(s)

    if RTC:   # J6 only (the DS1302 breakout plugs in standing up, or on a 5-wire cable): pin names
        fpj = board.FindFootprintByReference("J6")
        pads = sorted(fpj.Pads(), key=lambda p: int(p.GetNumber()))
        xs = [pcbnew.ToMM(p.GetPosition().x) - ORIGIN[0] for p in pads]
        ys = [pcbnew.ToMM(p.GetPosition().y) - ORIGIN[1] for p in pads]
        vertical = abs(xs[0] - xs[-1]) < 0.1
        for name, x, y in zip(["VCC", "GND", "CLK", "DAT", "RST"], xs, ys):
            silk_text(board, name, x - 3.4, y, 0.8) if vertical else silk_text(board, name, x, y + 2.3, 0.8)
        cx, cy = (xs[0] + xs[-1]) / 2, (ys[0] + ys[-1]) / 2
        if vertical:
            silk_text(board, "RTC", cx - 3.4, ys[0] - 2.6, 0.9)
            silk_text(board, "DS1302", cx - 3.4, ys[-1] + 2.4, 0.9)
        else:
            silk_text(board, "RTC DS1302 module", cx, cy - 2.4, 0.9)

    t = pcbnew.PCB_TEXT(board)
    t.SetText(f"Jenix Token Display Lite JTD-L1  rev {2 if RTC else 1}")
    t.SetLayer(pcbnew.F_SilkS)
    t.SetPosition(at((x0 + x1) / 2, y1 - 1.5))
    t.SetTextSize(pcbnew.VECTOR2I(mm(1.2), mm(1.2)))
    board.Add(t)

    OUT.mkdir(exist_ok=True)
    pcb = OUT / os.environ.get("PCB_NAME", f"{OUT.name}.kicad_pcb")
    board.Save(str(pcb))
    ok = pcbnew.ExportSpecctraDSN(board, str(pcb.with_suffix(".dsn")))
    print(f"wrote {pcb.name}, {len(board.GetFootprints())} parts, {len(nets)} nets, DSN {'ok' if ok else 'FAILED'}")


if __name__ == "__main__":
    main()
