"""Try several part arrangements, autoroute each on the BOTTOM side only, keep the best.

    "C:/Program Files/KiCad/10.0/bin/python.exe" kicad/layout_search.py

Score = unrouted connections (each becomes a top-side wire link) first, then track length.
Writes LiteBox/search.json with all results; the winner is used by make_pcb.py (PLACE_JSON).
"""
import itertools
import json
import re
import subprocess
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
OUT = HERE / "LiteBox"
JAR = HERE.parent / "tools" / "freerouting" / "freerouting-2.1.0.jar"
G = 2.54
import sys
sys.path.insert(0, str(HERE))
from make_pcb import PLACE, FLIP, nets_from_netlist   # noqa: E402
BASE = {k: (v[2] / G, v[3] / G, v[4]) for k, v in PLACE.items()}
BOARD_G = (-0.5, -1.5, 30, 28)


def build(place):
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)
    nc = ds.m_NetSettings.GetDefaultNetclass()
    nc.SetTrackWidth(pcbnew.FromMM(0.8))
    nc.SetClearance(pcbnew.FromMM(0.4))
    pin_net = nets_from_netlist()
    nets = {}
    for name in sorted(set(pin_net.values())):
        n = pcbnew.NETINFO_ITEM(board, name)
        board.Add(n)
        nets[name] = n
    boxes = []
    for ref, (x, y, rot) in place.items():
        lib, name = PLACE[ref][0], PLACE[ref][1]
        fp = pcbnew.FootprintLoad(str(lib), name)
        fp.SetReference(ref)
        fp.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(x * G), pcbnew.FromMM(y * G)))
        fp.SetOrientationDegrees(rot)
        board.Add(fp)
        if ref in FLIP:
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        for pad in fp.Pads():
            net = pin_net.get((ref, pad.GetNumber()))
            if net:
                pad.SetNet(nets[net])
        bb = fp.GetBoundingBox(False)
        boxes.append((ref, pcbnew.ToMM(bb.GetLeft()), pcbnew.ToMM(bb.GetTop()), pcbnew.ToMM(bb.GetRight()), pcbnew.ToMM(bb.GetBottom())))
    for a, b in itertools.combinations(boxes, 2):
        if a[1] < b[3] - 0.3 and b[1] < a[3] - 0.3 and a[2] < b[4] - 0.3 and b[2] < a[4] - 0.3:
            return None, f"overlap {a[0]}/{b[0]}"
    x0, y0, x1, y1 = [v * G for v in BOARD_G]
    for r in boxes:
        if r[1] < x0 or r[2] < y0 or r[3] > x1 or r[4] > y1:
            return None, f"outside {r[0]}"
    for (ax, ay), (bx, by) in [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]:
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetStart(pcbnew.VECTOR2I(pcbnew.FromMM(ax), pcbnew.FromMM(ay)))
        s.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(bx), pcbnew.FromMM(by)))
        board.Add(s)
    return board, "ok"


def route(board, tag):
    dsn = OUT / f"s_{tag}.dsn"
    pcbnew.ExportSpecctraDSN(board, str(dsn))
    t = dsn.read_text(encoding="utf-8").replace("(layer F.Cu\n      (type signal)", "(layer F.Cu\n      (type power)", 1)
    dsn.write_text(t, encoding="utf-8")
    ses = dsn.with_suffix(".ses")
    try:
        log = subprocess.run(["java", "-jar", str(JAR), "-de", str(dsn), "-do", str(ses), "-mp", "8",
                              "--gui.enabled=false"], capture_output=True, text=True, timeout=120).stdout
    except subprocess.TimeoutExpired:
        return 99, 1e9
    unrouted = re.findall(r"\((\d+) unrouted\)", log)
    length = re.search(r'"total_length": ([\d.]+)', log)
    return (int(unrouted[-1]) if unrouted else 99), (float(length.group(1)) if length else 1e9)


def main():
    variants = [dict(BASE)]
    # small moves around the owner's drawing
    for ref, moves in {"J1": [(23, 25, 180), (24, 26, 180), (24, 25, 0)],
                       "U3": [(16, 9, 0), (17, 10, 0)],
                       "R1": [(13, 1, 0), (2, 12, 0)],
                       "R2": [(19, 13, 90), (14, 13, 0)],
                       "J3": [(10, 12, 0), (5, 12, 0)],
                       "U2": [(4, 4, 0), (5, 5, 0)]}.items():
        for m in moves:
            p = dict(BASE)
            p[ref] = m
            variants.append(p)
    results = []
    for i, p in enumerate(variants):
        board, why = build(p)
        if board is None:
            results.append({"i": i, "place": p, "skip": why})
            continue
        u, length = route(board, i)
        results.append({"i": i, "place": p, "unrouted": u, "length": length})
        print(f"{i:2d} J1{p['J1']} U3{p['U3']} U2{p['U2']}: {u} unrouted, {length:.0f}", flush=True)
    (OUT / "search.json").write_text(json.dumps(results, indent=1), encoding="utf-8")
    ok = sorted([r for r in results if "unrouted" in r], key=lambda r: (r["unrouted"], r["length"]))
    print("best:", ok[0] if ok else None)


if __name__ == "__main__":
    main()
