"""Rev 2 board update, run with KiCad's Python after make_schematic.py + netlist export:

    "C:/Program Files/KiCad/10.0/bin/python.exe" kicad/update_rev2_board.py          # parts + nets, strip tracks, DSN
    LITEBOX_DIR=LiteBox_rev2 ROUTE_LAYERS=2 ... kicad/route_pcb.py                     # re-route at 0.4 mm
    "C:/Program Files/KiCad/10.0/bin/python.exe" kicad/update_rev2_board.py pour     # GND pour (bottom) + fill
    LITEBOX_DIR=LiteBox_rev2 ... kicad/export_fab.py

The rev 2 board has hand-placed parts the generator does not make (C1, H1-H3, moved U3), so it is
updated in place instead of regenerated:
- 2026-12-04: R3 100k (MAX98357A GAIN -> GND = 15 dB). U3 reloaded from Jenix_Modules.pretty
  (Adafruit fab print: speaker pads 0.51 in from the pin row, 2 x 3.2 mm spacer holes).
- rev 2.1 (2026-12-04, 100 pc production, now 2 layers - route with ROUTE_LAYERS=2): R4 10k amp mute (SD <- C3 IO10), C2-C4 100nF decoupling,
  D2 SMBJ6.0A TVS on 5 V (bottom side), R5-R7 33R in the HUB12 CLK/LAT/R lines, SW1 6x6 reset button
  next to the J3 header, J7 6-pin expansion header (5V 3V3 GND TX RX IO4), GND pour on the bottom layer, rev 2.1 + S/N / date / QC box on the silkscreen.
- every pad takes its net from LiteBox_rev2.net, every footprint links to its schematic symbol;
  all tracks are removed and a fresh DSN is written for route_pcb.py (0.4 mm clearance, net class
  in LiteBox_rev2.kicad_pro).
"""
import re
import sys
from pathlib import Path

import pcbnew

D = Path(__file__).resolve().parent / "LiteBox_rev2"
PCB = D / "LiteBox_rev2.kicad_pcb"
STD = Path(r"C:/Program Files/KiCad/10.0/share/kicad/footprints")
R0207 = ("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal")
CDISC = ("Capacitor_THT", "C_Disc_D5.0mm_W2.5mm_P2.50mm")
# ref: (library, footprint, pad 1 x, pad 1 y (mm, board), rotation, bottom side)
ADD = {
    "R3": (*R0207, 93.52, 66.0, 0, False),      # GAIN 100k: below U3 pad 4, clear of U3 (to y 63.5) and U1 (from 71.8)
    "R4": (*R0207, 93.12, 69.6, 180, False),    # SD 10k pull-down: pad 1 (AMP_SD) right, pad 2 (GND) at x 85.5
    "C2": (*CDISC, 70.2, 69.6, 180, False),     # 100nF at the C3 5V (pin 16) / GND (pin 15)
    "C3": (*CDISC, 99.5, 97.8, 180, False),     # 100nF under the CH32 VCC (pin 1) / GND (pin 2)
    "C4": (*CDISC, 101.2, 69.6, 180, False),    # 100nF under the amp VIN / GND pins
    "R5": (*R0207, 57.6, 89.8, 270, False),     # 33R CLK, standing over the HUB12 signal row (pad 2 down)
    "R6": (*R0207, 61.42, 89.8, 270, False),    # 33R LAT
    "R7": (*R0207, 65.25, 89.8, 270, False),    # 33R R (data)
    "SW1": ("Button_Switch_THT", "SW_PUSH_6mm", 42.0, 72.0, 0, False),   # reset 6x6, free left edge
    "D2": ("Diode_SMD", "D_SMB_Handsoldering", 113.4, 80.0, 90, True),   # TVS on 5 V, copper side next to D1
    "J7": ("Connector_PinHeader_2.54mm", "PinHeader_1x06_P2.54mm_Vertical", 41.6, 80.2, 90, False),  # expansion, left edge
    # 2026-12-06: bulk + ceramic for the CH32 (bench restarts when the tile lights), free strip under U1
    "C5": ("Capacitor_THT", "CP_Radial_D8.0mm_P3.50mm", 93.0, 99.6, 180, False),   # 470uF: pad 1 (+5V) right, toward U1 VCC
    "C6": (*CDISC, 83.6, 99.6, 180, False),
    # 2026-12-07: SMD 1206 on the bottom side, under the module's RX (pin 15) / NRST (pin 16) pads
    "R8": ("Resistor_SMD", "R_1206_3216Metric_Pad1.30x1.75mm_HandSolder", 93.34, 79.6, 90, True),   # 1k C3 TX -> CH32 RX
    "C7": ("Capacitor_SMD", "C_1206_3216Metric_Pad1.33x1.80mm_HandSolder", 90.8, 79.6, 90, True),  # 100nF NRST -> GND
    "R9": ("Resistor_SMD", "R_1206_3216Metric_Pad1.30x1.75mm_HandSolder", 88.26, 79.6, 90, True),  # 10k NRST -> 5V                                         # 100nF beside C5
}
VALUES = {"R3": "100k", "R4": "10k", "C2": "100nF", "C3": "100nF", "C4": "100nF", "R5": "33", "R6": "33", "R7": "33",
          "SW1": "RESET 6x6", "D2": "SMBJ6.0A", "J7": "EXPANSION",
          "C5": "470uF 16V", "C6": "100nF", "R8": "1k", "C7": "100nF", "R9": "10k"}
# reference text positions (board mm, horizontal) where the default spot overlaps a neighbour
REF_POS = {"R3": (91.0, 66.0), "R4": (89.3, 67.6), "C4": (104.2, 69.6),
           "R5": (57.6, 87.9), "R6": (61.42, 87.9), "R7": (65.25, 87.9), "D2": (113.4, 74.6),
           "J7": (47.95, 84.5), "R9": (85.8, 79.6), "C7": (90.8, 83.0), "R8": (95.8, 79.6)}
RELOAD = [("U3", "MAX98357A_Breakout")]          # Jenix_Modules footprints changed in the library
QC_BOX = (40.2, 51.5, 50.2, 68.5)                # S/N / date / QC box on the free left strip (top silk)


def mm(v): return pcbnew.FromMM(v)
def pt(x, y): return pcbnew.VECTOR2I(mm(x), mm(y))


def silk_line(board, x0, y0, x1, y1, w=0.15):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetLayer(pcbnew.F_SilkS)
    s.SetWidth(mm(w))
    s.SetStart(pt(x0, y0))
    s.SetEnd(pt(x1, y1))
    board.Add(s)


def silk_text(board, txt, x, y, size=0.9, left=True):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetLayer(pcbnew.F_SilkS)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(0.15))
    if left:
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    t.SetPosition(pt(x, y))
    board.Add(t)


def silkscreen(board):
    gone = []
    for d in list(board.GetDrawings()):
        if isinstance(d, pcbnew.PCB_TEXT):
            if d.GetText().startswith("Jenix Token Display Lite JTD-L1"):
                d.SetText("Jenix Token Display Lite JTD-L1  rev 2.1")
            elif d.GetText() in ("S/N", "DATE", "QC", "5V", "3V3", "GND", "TX", "RX", "IO4", "EXPANSION", "EXPANSION J7"):
                gone.append(d)                     # old QC box (re-run)
        elif d.GetLayer() == pcbnew.F_SilkS:
            s = d.GetStart()
            x, y = pcbnew.ToMM(s.x), pcbnew.ToMM(s.y)
            if QC_BOX[0] - 0.1 <= x <= QC_BOX[2] + 0.1 and QC_BOX[1] - 0.1 <= y <= QC_BOX[3] + 0.1:
                gone.append(d)
    for d in gone:
        board.Delete(d)
    x0, y0, x1, y1 = QC_BOX
    for a, b in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        silk_line(board, *a, *b)
    rows = [("S/N", y0 + 4.0), ("DATE", y0 + 9.0)]
    for name, y in rows:
        silk_text(board, name, x0 + 0.6, y - 0.9, 0.8)
        silk_line(board, x0 + 0.6, y + 0.6, x1 - 0.6, y + 0.6, 0.12)   # write-on line
    silk_text(board, "QC", x0 + 0.6, y1 - 2.4, 0.9)
    j7 = sorted(board.FindFootprintByReference("J7").Pads(), key=lambda p: int(p.GetNumber()))
    for name, p in zip(["5V", "3V3", "GND", "TX", "RX", "IO4"], j7):    # pin names under the J7 row
        q = p.GetPosition()
        silk_text(board, name, pcbnew.ToMM(q.x), pcbnew.ToMM(q.y) + 2.3, 0.8, left=False)
    silk_text(board, "EXPANSION", 47.95, 86.3, 0.8, left=False)
    silk_line(board, x1 - 4.6, y1 - 4.0, x1 - 1.0, y1 - 4.0)           # tick box
    silk_line(board, x1 - 1.0, y1 - 4.0, x1 - 1.0, y1 - 0.8)
    silk_line(board, x1 - 1.0, y1 - 0.8, x1 - 4.6, y1 - 0.8)
    silk_line(board, x1 - 4.6, y1 - 0.8, x1 - 4.6, y1 - 4.0)


def update():
    net_txt = (D / "LiteBox_rev2.net").read_text(encoding="utf-8")
    pin_net = {}
    for blk in re.split(r"\(net\s*\(code", net_txt[net_txt.find("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]+)"\)', blk).group(1)
        for ref, pin in re.findall(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            pin_net[(ref, pin)] = name
    sch = (D / "LiteBox_rev2.kicad_sch").read_text(encoding="utf-8")
    sym_uuid = {ref: u for u, ref in re.findall(r'\(uuid "([^"]+)"\)\s*\(property "Reference" "([^"#][^"]*)"', sch)}

    board = pcbnew.LoadBoard(str(PCB))
    for ref, (lib, name, x, y, rot, bottom) in ADD.items():
        fp = board.FindFootprintByReference(ref)
        if fp is None:
            fp = pcbnew.FootprintLoad(str(STD / f"{lib}.pretty"), name)
            fp.SetFPID(pcbnew.LIB_ID(lib, name))
            fp.SetReference(ref)
            board.Add(fp)
            if bottom:
                fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        fp.SetValue(VALUES[ref])
        fp.SetOrientationDegrees(rot)
        fp.SetPosition(pt(x, y))
    for ref, (x, y) in REF_POS.items():
        r = board.FindFootprintByReference(ref).Reference()
        r.SetTextAngleDegrees(0)
        r.SetPosition(pt(x, y))
    for ref, name in RELOAD:
        old = board.FindFootprintByReference(ref)
        new = pcbnew.FootprintLoad(str(D.parent / "Jenix_Modules.pretty"), name)
        new.SetFPID(pcbnew.LIB_ID("Jenix_Modules", name))
        new.SetReference(ref)
        new.SetValue(old.GetValue())
        new.SetPosition(old.GetPosition())
        new.SetOrientation(old.GetOrientation())
        board.Remove(old)
        board.Add(new)

    refs = {fp.GetReference() for fp in board.GetFootprints()}
    nets = {n.GetNetname(): n for n in board.GetNetsByName().values()}
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        if ref in sym_uuid:
            fp.SetPath(pcbnew.KIID_PATH(f"/{sym_uuid[ref]}"))
        for pad in fp.Pads():
            name = pin_net.get((ref, pad.GetNumber()))
            if not name:
                continue
            if name not in nets:
                nets[name] = pcbnew.NETINFO_ITEM(board, name)
                board.Add(nets[name])
            pad.SetNet(nets[name])
    for t in list(board.GetTracks()):
        board.Delete(t)
    for z in list(board.Zones()):                  # the GND pour is added again after routing
        if not z.GetIsRuleArea():
            board.Remove(z)
    silkscreen(board)
    board.Save(str(PCB))
    ok = pcbnew.ExportSpecctraDSN(board, str(PCB.with_suffix(".dsn")))
    missing = sorted(set(sym_uuid) - refs)
    print(f"parts placed, nets from netlist, tracks removed, DSN {'ok' if ok else 'FAILED'}; "
          f"symbols with no footprint: {missing or 'none'}")


def pour():
    """GND pour on the bottom copper over the whole board (U2 antenna keep-out stays empty)."""
    board = pcbnew.LoadBoard(str(PCB))
    gnd = board.GetNetsByName()["GND"].GetNetCode()
    for z in [z for z in board.Zones() if not z.GetIsRuleArea()]:
        board.Delete(z)
    bb = board.GetBoardEdgesBoundingBox()
    for layer in (pcbnew.B_Cu,):                  # top pour left out: it only made isolated islands
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNetCode(gnd)
        z.SetLocalClearance(mm(0.5))               # a little more than the 0.4 mm minimum
        z.SetMinThickness(mm(0.3))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.6))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        o = z.Outline()
        o.NewOutline()
        for x, y in [(bb.GetLeft(), bb.GetTop()), (bb.GetRight(), bb.GetTop()), (bb.GetRight(), bb.GetBottom()),
                     (bb.GetLeft(), bb.GetBottom())]:
            o.Append(x, y)
        board.Add(z)
    for pad in board.FindFootprintByReference("J1").Pads():   # HUB12 GND pins: solid to the pour (signal return)
        if pad.GetNetname() == "GND":
            pad.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(str(PCB))
    print("GND pour added on B.Cu and filled")


if __name__ == "__main__":
    pour() if sys.argv[1:] == ["pour"] else update()
