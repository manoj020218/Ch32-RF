# Jenix_Modules – KiCad library for the Lite box (JTD-L1)

Made by `make_jenix_lib.py` from the part photos in `../Images` and the pin notes in
`../PROJECT_MASTER.md`. Checked with KiCad 10 (`kicad-cli` renders every part; previews in `preview/`).

## Add it to KiCad
Preferences › Manage Footprint Libraries › add `Jenix_Modules.pretty` (nickname **Jenix_Modules**).
Preferences › Manage Symbol Libraries › add `Jenix_Modules.kicad_sym` (nickname **Jenix_Modules**).
Each symbol already points at its footprint, and pin numbers match pad numbers.

## Parts in this library

| Symbol / footprint | Pins (as printed on the module) | Notes |
|---|---|---|
| `CH32V006F8P6_Module_etstore` | top 1-10: VCC GND D1 C7 C6 C5 C4 C3 C2 C1 · bottom 11-20: D2 D3 D4 D5 D6 D7 A1 A2 D0 C0 | 2x10, 2.54 mm. Right-angle prog header (VCC/GND/D1) sticks out of the left short edge: keep it clear (or skip it, updates go through the C3 now). |
| `ESP32-C3_SuperMini` | top 1-8: IO21 IO20 IO10 IO9 IO8 IO7 IO6 IO5 · bottom 9-16: IO0 IO1 IO2 IO3 IO4 3V3 GND 5V | USB-C on the right. **Antenna end (left 5 mm) has a copper keep-out zone** - no ground pour, tracks or metal there; let it overhang the board edge if you can (Wi-Fi range). |
| `MAX98357A_Breakout` | 1-7: LRC BCLK DIN GAIN SD GND VIN | 1x7 on the module's bottom edge. Speaker/RCA output stays on the module's screw terminal (2 wires to the RCA jack). |
| `P10_HUB12` / `P10_HUB12_IDC_2x08_P2.54mm_Vertical` | 1 OE, 2 A, 4 B, 6 C, 8 CLK, 10 LAT, 12 R, 14 G, 16 D, odd 3-15 GND | 2x8 box header, **notch (key) on the OE / odd-pin side**. Tie **all** GND pins. |

Symbol pin names also carry their job in this box, e.g. `IO21 TX to CH32 D6`, `C2 P10 OE`.

## Other parts: use KiCad's own library (exact standard parts)

| Part | Symbol | Footprint |
|---|---|---|
| 2 resistors (2k / 3.3k RX divider, 1/4 W) | `Device:R` | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P7.62mm_Horizontal` (or `..._P10.16mm_` for more room) |
| DC 5 V in, 2 pin 2.54 mm | `Connector_Generic:Conn_01x02` | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` |
| Reset button, 2 pin 2.54 mm (to C3 IO3 + GND) | `Connector_Generic:Conn_01x02` | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` |
| Speaker / RCA out, 2 wire (if wired via the carrier) | `Connector_Generic:Conn_01x02` | `Connector_PinHeader_2.54mm:PinHeader_1x02_P2.54mm_Vertical` |

**Power note:** a 2.54 mm pin is rated about 2-3 A. The C3 + CH32 + amplifier need well under 1 A,
but if the **P10 tiles take their 5 V through this board** (up to ~2 A per tile at full white),
use a 5.08 mm screw terminal (`TerminalBlock:TerminalBlock_bornier-2_P5.08mm`) or feed the tiles
straight from the adapter.

## Check before ordering a PCB (MEASURE in the script)
Read from photos, so confirm with a caliper, change at the top of `make_jenix_lib.py`, run it again:
1. CH32 module: centre-to-centre distance between its two pin rows (set 15.24 mm).
2. ESP32-C3 SuperMini: distance between its two pin rows (set 15.24 mm).
3. MAX98357A: distance from the pin row to the board's top edge (set 16.25 mm; only moves the outline).
4. MAX98357A: from the Adafruit fab print (`Images/adafruit_products_fabprint.png`): speaker pads 0.51 in, spacer holes 0.55 in from the pin row (`SPK_ROW`, `AMP_HOLE_*`).
