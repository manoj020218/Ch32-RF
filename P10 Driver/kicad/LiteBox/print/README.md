# Jenix Token Display Lite (JTD-L1) – first PCB, single-sided

Board **77.6 x 75.0 mm**. All copper on the **bottom**; parts on the top except the SS34 (D1, SMD, bottom).
Tracks 0.8 mm, gaps 0.4 mm, no vias. KiCad DRC: only the 2 wire links below are open (by design).

## Files
| File | Use |
|---|---|
| `1_bottom_copper_1to1.pdf` | Toner-transfer print of the bottom copper. **Print at 100 % / Actual size** (no "fit to page"), laser printer. Do **not** mirror it: it is drawn as seen from the top, the transfer flips it onto the underside. Holes have small centre marks for the drill. |
| `2_top_parts_placement.pdf` | Where every part goes (top view), with the two wire links W1/W2. |
| `3_check_copper_with_parts.pdf` | Colour check: copper + parts together. |

Check the scale before etching: the board outline must measure **77.6 mm x 75.0 mm** on paper.

## Wire links (top side, insulated wire)
| Link | Net | From | To |
|---|---|---|---|
| **W1** | P10_R | CH32 **C6** (U1 pin 5) | HUB12 **pin 12** |
| **W2** | VIN_RAW | DC in **J2 pin 1** | PTC **F1 pin 1** - input power, use thick wire (>= 0.5 mm2) |

HUB12 (J1) sits at **0 deg** (OE side turned, owner's fix): OE, A, B, CLK, LAT, R all run straight on the
bottom copper from the CH32 C2..C7 row.

## Parts
| Ref | Part | Notes |
|---|---|---|
| U2 | ESP32-C3 SuperMini | USB end is boxed in: flash it before plugging in, later updates over Wi-Fi. Antenna end: no copper under it. |
| U1 | CH32V006F8P6 module | Top-row **D1 pin: no hole** (cut or bend it). Prog header VCC/GND/D1 goes in its own 3 holes. |
| U3 | MAX98357A | 7-pin row + 2 speaker holes (15.4 mm across, 3.5 mm apart). |
| J1 | HUB12 2x8 box header | Ribbon to the first P10 tile (tiles get 5 V straight from the SMPS). |
| J2 | DC 5 V in (2 pin) | -> F1 PTC (5.08 mm) -> D1 SS34 (bottom, SMA) -> +5 V. |
| J3 | Reset button (2 pin) | To C3 IO3 + GND; hold 30 s = factory reset. |
| J4 | Speaker / RCA out (2 pin) | 2 wires to the RCA jack. |
| J5 | PROG (2 pin): SWIO, GND | Flash the CH32 on the board: WCH-LinkE SWDIO -> pin 1, GND -> pin 2 (board on its own 5 V). |
| R1, R2 | 2k, 3.3k (1/4 W) | RX divider CH32 TX (5 V) -> C3 RX. |

Remake everything: `kicad/make_jenix_lib.py`, `make_schematic.py`, `make_pcb.py`, then route `LiteBox_1side.dsn`
with `tools/freerouting` (see the scripts' headers).
