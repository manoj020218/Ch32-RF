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
OUT = HERE / "LiteBox"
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
import json, os
for ref, (x, y, rot) in json.loads(os.environ.get("PLACE_JSON", "{}")).items():   # layout experiments
    lib, name = PLACE[ref][0], PLACE[ref][1]
    PLACE[ref] = (lib, name, x * G, y * G, rot)
if os.environ.get("BOARD_JSON"):
    BOARD_OVERRIDE = json.loads(os.environ["BOARD_JSON"])
else:
    BOARD_OVERRIDE = None
VALUES = {"U1": "CH32V006 module", "J1": "HUB12 to P10", "U2": "ESP32-C3 SuperMini", "U3": "MAX98357A",
          "R1": "2k", "R2": "3.3k", "J2": "DC 5V IN", "J3": "RESET BTN", "J4": "SPK / RCA", "F1": "PTC", "D1": "SS34", "J5": "PROG SWIO/GND"}
BOARD = (-0.5 * G, -1.5 * G, 30 * G, 28 * G)       # x0, y0, x1, y1 (mm)


def nets_from_netlist():
    t = (OUT / "LiteBox.net").read_text(encoding="utf-8")
    pin_net = {}
    for blk in re.split(r"\(net\s*\(code", t[t.find("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]+)"\)', blk).group(1)
        if "unconnected" in name:
            continue
        for ref, pin in re.findall(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            pin_net[(ref, pin)] = name.lstrip("/")
    return pin_net


def mm(v): return pcbnew.FromMM(v)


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
        fp.SetValue(VALUES[ref])
        fp.SetPosition(pcbnew.VECTOR2I(mm(x), mm(y)))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        if ref in FLIP:
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        for pad in fp.Pads():
            net = pin_net.get((ref, pad.GetNumber()))
            if net:
                pad.SetNet(nets[net])

    x0, y0, x1, y1 = [v * G for v in BOARD_OVERRIDE] if BOARD_OVERRIDE else BOARD
    for (ax, ay), (bx, by) in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        s.SetStart(pcbnew.VECTOR2I(mm(ax), mm(ay)))
        s.SetEnd(pcbnew.VECTOR2I(mm(bx), mm(by)))
        board.Add(s)

    t = pcbnew.PCB_TEXT(board)
    t.SetText("Jenix Token Display Lite JTD-L1  rev 1")
    t.SetLayer(pcbnew.F_SilkS)
    t.SetPosition(pcbnew.VECTOR2I(mm((x0 + x1) / 2), mm(y1 - 1.5)))
    t.SetTextSize(pcbnew.VECTOR2I(mm(1.2), mm(1.2)))
    board.Add(t)

    OUT.mkdir(exist_ok=True)
    pcb = OUT / os.environ.get("PCB_NAME", "LiteBox.kicad_pcb")
    board.Save(str(pcb))
    ok = pcbnew.ExportSpecctraDSN(board, str(pcb.with_suffix(".dsn")))
    print(f"wrote {pcb.name}, {len(board.GetFootprints())} parts, {len(nets)} nets, DSN {'ok' if ok else 'FAILED'}")


if __name__ == "__main__":
    main()
