"""Rev 2 board update (2026-12-04), run with KiCad's Python after make_schematic.py + netlist export:

    "C:/Program Files/KiCad/10.0/bin/python.exe" kicad/update_rev2_board.py
    then: LITEBOX_DIR=LiteBox_rev2 ... route_pcb.py, then export_fab.py

The rev 2 board has hand-placed parts the generator does not make (C1, H1-H3, moved U3), so it is
updated in place instead of regenerated:
- R3 100k (MAX98357A GAIN -> GND = 15 dB) placed under the amplifier's pin row, GAIN pad 4 on the new net.
- U3 reloaded from Jenix_Modules.pretty (Adafruit fab print: speaker pads 12.95 mm from the pin row, 2 x 3.2 mm spacer holes).
- every pad takes its net from LiteBox_rev2.net, every footprint links to its new schematic symbol.
- all tracks are removed and a fresh DSN is written: route_pcb.py re-routes at the 0.4 mm clearance
  the PCB supplier asked for (net class in LiteBox_rev2.kicad_pro).
"""
import re
from pathlib import Path

import pcbnew

D = Path(__file__).resolve().parent / "LiteBox_rev2"
PCB = D / "LiteBox_rev2.kicad_pcb"
STD = Path(r"C:/Program Files/KiCad/10.0/share/kicad/footprints")
R3_PAD1 = (93.52, 66.0)          # below U3 pad 4 (GAIN), clear of the U3 outline (ends y 63.3) and U1 (starts y 71.8)


def mm(v): return pcbnew.FromMM(v)


def main():
    net_txt = (D / "LiteBox_rev2.net").read_text(encoding="utf-8")
    pin_net = {}
    for blk in re.split(r"\(net\s*\(code", net_txt[net_txt.find("(nets"):])[1:]:
        name = re.search(r'\(name "([^"]+)"\)', blk).group(1)
        for ref, pin in re.findall(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', blk):
            pin_net[(ref, pin)] = name
    sch = (D / "LiteBox_rev2.kicad_sch").read_text(encoding="utf-8")
    sym_uuid = {ref: u for u, ref in re.findall(r'\(uuid "([^"]+)"\)\s*\(property "Reference" "([^"#][^"]*)"', sch)}

    board = pcbnew.LoadBoard(str(PCB))
    if board.FindFootprintByReference("R3") is None:
        fp = pcbnew.FootprintLoad(str(STD / "Resistor_THT.pretty"), "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal")
        fp.SetFPID(pcbnew.LIB_ID("Resistor_THT", "R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal"))
        fp.SetReference("R3")
        fp.SetValue("100k")
        fp.SetPosition(pcbnew.VECTOR2I(mm(R3_PAD1[0]), mm(R3_PAD1[1])))
        board.Add(fp)
    board.FindFootprintByReference("R3").SetPosition(pcbnew.VECTOR2I(mm(R3_PAD1[0]), mm(R3_PAD1[1])))
    r3 = board.FindFootprintByReference("R3")        # label under the body: U3's outline is just above
    r3.Reference().SetPosition(pcbnew.VECTOR2I(mm(R3_PAD1[0] + 3.81), mm(R3_PAD1[1] + 2.4)))
    # Library footprints changed (MAX98357A speaker pads 15.4 -> 12.7 mm from the pin row): reload them in place.
    for ref, name in [("U3", "MAX98357A_Breakout")]:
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
    board.Save(str(PCB))
    ok = pcbnew.ExportSpecctraDSN(board, str(PCB.with_suffix(".dsn")))
    missing = sorted(set(sym_uuid) - refs)
    print(f"R3 placed, nets from netlist, tracks removed, DSN {'ok' if ok else 'FAILED'}; "
          f"symbols with no footprint: {missing or 'none'}")


if __name__ == "__main__":
    main()
