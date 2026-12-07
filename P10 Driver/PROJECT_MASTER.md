# P10 Driver — CH32V006F8P6 (Project Master Document)

Owner: Jenix (Smart Token Display product line)
Status: **design ready, firmware not started** (2026-11-27)
Audience: the IoT/firmware developer who writes the MCU firmware. Read this
top to bottom once; sections 7 and 8 are the work plan.

---

## 1. Intent and final goal

**Intent.** Build a very low-cost **P10 LED display driver** around the WCH
**CH32V006F8P6** (RISC-V, TSSOP-20). It replaces the Huidu W2 controller and
the 74HCT245 level shifter in our token displays.

**Final goal.** One small board that:

1. **Drives 1 to 6 P10 tiles** (single colour, 32x16 each, HUB12, 1/4 scan),
   chained in one row — up to 192x16 pixels — flicker-free, with brightness
   control.
2. Shows what the **master** tells it: token numbers (A045), static or
   scrolling messages, pictures drawn by the phone app (Hindi, phone fonts),
   and a clock.
3. Keeps **real time** with an **RTC chip** (DS3231 on I2C, 2 pins), so it
   shows the clock by itself, also when the master is off.
4. Talks to the master over **one serial link (2 pins)**, used one at a time:
   - **RS485** (MAX485-type module) for slave displays in other halls, long
     cable, up to 32 slaves on one pair; or
   - **direct TTL serial** to an ESP32-C3 sitting next to it (the C3 is then
     the "brain" with Wi-Fi/Bluetooth/app, and this board is its display
     driver).
5. Runs the MCU at **5 V** so its pins drive the P10 at 5 V levels **without
   a 74HCT245**.

Not in scope for this MCU: audio, Wi-Fi, Bluetooth, the phone app. Those stay
on the ESP32-C3 master (repo `D:\IOT Device\que mgmt system\Smart Tken Display
and Audio`). The master sends this board ready-to-show content.

### Where it fits

```
 Phone app ──BLE/Wi-Fi──► ESP32-C3 master box (voice, chime, app link)
                              │  serial (TTL, same board)  or  RS485 (cable)
                              ▼
                     CH32V006 P10 driver  ──HUB12──► 1..32 P10 tiles (one row, 1024x16)
                              │
                              └─I2C─► DS3231 RTC (battery backed)
```

---

## 2. Why CH32V006F8P6

| Need | CH32V006F8P6 (datasheet V1.8, `docs/`) |
|---|---|
| 5 V I/O for P10 without a buffer | VDD **2.0–5.5 V**; all I/O are powered from VDD. At VDD = 5 V, VOH ≥ VDD−0.4 V at 8 mA |
| Fast shifting of P10 data | SPI master, I/O up to 30 MHz; DMA (7 ch) |
| Brightness | TIM1 / TIM2 PWM on OE |
| RTC | software I2C on PA1/PA2 (hardware I2C pins are used by the P10 row) |
| Master link | USART1 (PD5/PD6); debug log goes over the SWIO wire, no UART needed |
| Memory | 62 KB flash (fonts, code), **8 KB SRAM** (frame buffers, a 2.5 KB picture) |
| Clock | internal 24 MHz RC, system 48 MHz, no crystal needed |
| Programming | 1-wire SDI on **PD1**, WCH-LinkE |
| Package | TSSOP-20, 18 I/O |

Important chip facts (from the datasheet — do not skip):

- **PD7 is the reset pin (NRST)** on the F8P6, and **PD7 is tied to PA4 inside
  the chip** (note 4 of table 2-1-1). Do not use PD7 as an output. Leave it as
  reset with a 10 kΩ pull-up (most dev boards already have it).
- **Pins are NOT 5 V tolerant above VDD** (VIN max = VDD + 0.3 V). Running at
  VDD = 5 V is what makes them accept/drive 5 V.
- Input high level VIH = 0.3·VDD + 0.7 V → **2.2 V at 5 V**, so a 3.3 V signal
  from an ESP32-C3 or a 3.3 V RTC is read correctly.
- **PA1/PA2** are the crystal pins (XI/XO) — free as GPIO because we use the
  internal RC.

---

## 3. Hardware

### 3.1 Bill of materials (per display)

| Part | Note |
|---|---|
| CH32V006F8P6 dev board (etstore H6665) | **must run at 5 V** — see 3.4 |
| WCH-LinkE programmer (etstore A2160) | one for the bench, not per display |
| P10 tile(s), single colour, HUB12, 1/4 scan | 1–6 in one row |
| DS3231 RTC module (with CR2032) | I2C, 0x68; works at 5 V |
| RS485 module | MAX485 with **manual** direction (DE/RE pin) or the SmartElex breakout (RTS pin). Auto-direction modules also work at ≤115200 (leave DE unconnected) |
| 5 V supply | logic + panels; ~2 A per tile worst case (all LEDs on). 6 tiles: 5 V 10 A SMPS, thick wires to each tile |
| 1× 1000 µF + 100 nF near the P10 power input; 100 µF + 100 nF at the MCU | |

### 3.2 Pin map (TSSOP-20 chip pins)

Pin numbers and alternate functions are from **datasheet table 2-1-1, column
"V006F8P"**. The dev board header is labelled with the port names (PD5, PC6…);
use the port name, not the chip pin number, when wiring to the board.

| Chip pin | Port (board label) | Use | Peripheral |
|---|---|---|---|
| 1 | PD4 (D4) | RS485 **DE/RE** (direction: high = send) | GPIO out |
| 2 | PD5 (D5) | Link **TX** → MAX485 DI, or → C3 RX (via divider, 3.3) | USART1_TX (default) |
| 3 | PD6 (D6) | Link **RX** ← MAX485 RO, or ← C3 TX | USART1_RX (default) |
| 4 | PD7 (D7) | **NRST** — leave as reset (tied to PA4 inside) | — |
| 5 | PA1 (A1) | RTC **SCL** | software I2C (open-drain) |
| 6 | PA2 (A2) | RTC **SDA** | software I2C (open-drain) |
| 7 | VSS | GND | |
| 8 | PD0 (D0) | Button: test pattern / set address / factory reset | GPIO in, pull-up |
| 9 | VDD | **5 V** | |
| 10 | PC0 (C0) | **Status LED** — the board's own LED, high = on | GPIO out |
| 11 | PC1 (C1) | spare | |
| 12 | PC2 (C2) | P10 **OE** (brightness PWM) | TIM2_CH2, remap 2 (`TIM2_CH2_2`) |
| 13 | PC3 (C3) | P10 **A** | GPIO out |
| 14 | PC4 (C4) | P10 **B** | GPIO out |
| 15 | PC5 (C5) | P10 **CLK** (shift clock) | SPI_SCK (default) |
| 16 | PC6 (C6) | P10 **R** (data) | SPI_MOSI (default) |
| 17 | PC7 (C7) | P10 **LAT** (latch / STB) | GPIO out (SPI MISO not used) |
| 18 | PD1 (D1) | **SWIO** — WCH-LinkE, keep free | SDI debug + `printf` log |
| 19 | PD2 (D2) | spare | |
| 20 | PD3 (D3) | spare | |

Grouping on the dev board headers (asked for by the wireman, 2026-11-27):

```
Top row:     VCC  GND  D1 | C7   C6   C5   C4   C3   C2 | C1
                    prog  | LAT  R    CLK  B    A    OE | spare
                          '------ P10 HUB12 group ------'
Bottom row:  D2   D3 | D4   D5   D6 | D7  | A1   A2  | D0     C0
             spare   | DE   TX   RX | RST | SDA  SCL | button LED
                     '-- link ----'       '- RTC -'
```

- **CLK and R must stay on C5/C6** (hardware SPI; no SPI remap reaches the
  top row elsewhere). Because LAT sits between CLK and R on the HUB12
  connector, **the R and LAT wires cross once** (C6 ↔ C7); all other P10
  wires run straight.
- The RTC uses **software I2C on A1/A2** (the hardware I2C pins C1/C2 are in
  the P10 row). A DS3231 read once per second is trivial in software;
  configure both pins open-drain, the module's 4.7 kΩ pull-ups do the rest.
- The debug log goes over the SWIO programming wire (`./build.sh log`), so
  no UART pins are needed for debugging; D2/D3/C1 are spare.
- OE uses TIM2 with partial remap 2: enable **only** channel 2's output
  (remap 2 also routes TIM2_CH1/ETR to PC5, which must stay SPI SCK).

Pin budget: P10 6 + link 3 + RTC 2 + button 1 + LED 1 + SWIO 1 + reset 1 =
15 of 20 pins; spare C1, D2, D3.

> Pin plan history: 2026-11-27 the board LED was found on **PC0**; later the
> same day the P10 group was moved to the top row in sequence (C2–C7) and the
> RTC to software I2C on A1/A2 so the wiring runs straight.

### 3.3 Wiring

**P10 HUB12 input connector** (2×8, 16 pins; standard single-colour P10 —
check the silkscreen on your tile, some label LAT as "SCLK" or "STB"):

```
 pin 1  OE   ◄── C2 (PC2)   pin 2  A    ◄── C3 (PC3)
 pin 3  GND                 pin 4  B    ◄── C4 (PC4)
 pin 5  GND                 pin 6  C    (not used, 1/4 scan)
 pin 7  GND                 pin 8  CLK  ◄── C5 (PC5)
 pin 9  GND                 pin 10 LAT  ◄── C7 (PC7)   (a.k.a. SCLK / STB)
 pin 11 GND                 pin 12 R    ◄── C6 (PC6)   (data)
 pin 13 GND                 pin 14 G    (not used)
 pin 15 GND                 pin 16 D    (not used)
```
Connect **all GND pins** of the connector together to the MCU GND. Chain more
tiles with the 16-way ribbon from each tile's output to the next tile's input.
Keep the first ribbon short (< 30 cm).

**RTC (DS3231 module):** VCC → 5 V, GND → GND, SCL → **A1 (PA1)**, SDA → **A2 (PA2)** (matches the KiCad library, 2026-12-01).
The module has its own 4.7 kΩ pull-ups (software I2C, pins open-drain).

**Link option A — RS485 (MAX485, manual direction):**

| MAX485 module | MCU |
|---|---|
| VCC | 5 V |
| GND | GND |
| DI (TXD) | PD5 |
| RO (RXD) | PD6 (no divider needed — MCU is at 5 V) |
| DE + /RE joined | PD4, plus **10 kΩ to GND** (listen at power-up) |
| A / B / G | the bus pair + ground to all other boards; 120 Ω across A–B only at the two far ends |

**Link option B — direct TTL to an ESP32-C3 (one board, short wires):**

| ESP32-C3 | CH32V006 |
|---|---|
| TX (e.g. GPIO21) | PD6 (RX) — 3.3 V is read as high at VDD 5 V |
| RX (e.g. GPIO20) | PD5 (TX) **through a divider**: PD5 → 2 kΩ → C3 RX → 3.3 kΩ → GND (the C3 is not 5 V tolerant) |
| GND | GND |

Only one link is connected at a time. Same firmware, same protocol (section 6).

### 3.4 Power — the board must run at 5 V

The whole "no 74HCT245" idea depends on **VDD = 5 V**. Many CH32 dev boards
put a 3.3 V regulator after USB. **Before wiring the P10, measure VDD (chip
pin 9) on the dev board.** If it is 3.3 V, either power the board through its
5 V/VCC pin bypassing the regulator (check the board schematic), or use the
WCH-LinkE set to 5 V during development, or change the regulator link/jumper
if the board has one. At 3.3 V the panel may still work, but out of spec.

**Dev board (etstore, from the photos in this folder):**
- Top row: **VCC · GND · D1 · C7 · C6 · C5 · C4 · C3 · C2 · C1**
- Bottom row: **D2 · D3 · D4 · D5 · D6 · D7 · A1 · A2 · D0 · C0**
- 3-pin right-angle programming header **VCC · GND · D1**, **RST** button
  (on D7/NRST), two small LEDs near C1/C2.
- No USB and no voltage regulator visible: **VCC goes straight to the chip's
  VDD**, so feeding 5 V on VCC runs the chip at 5 V — exactly what we want.
  Still measure VCC once at chip pin 9 to confirm, and check what the two
  LEDs are wired to (power LED? an LED on a port pin?) — record in section 10.

---

## 4. Toolchain

### 4.0 Working setup on the Jenix PC (2026-11-27) — use this

Command line, no IDE, everything inside this folder:

| Piece | Where |
|---|---|
| RISC-V GCC (xPack 15.2.0-1, SHA-256 checked) | `tools/xpack-riscv-none-elf-gcc-15.2.0-1/` |
| ch32fun framework + `minichlink.exe` flasher | `tools/ch32fun/` (git clone of github.com/cnlohr/ch32fun) |
| make | `C:\ProgramData\mingw64\mingw64\bin\mingw32-make` (already on the PC) |
| Example project | `firmware/blink/` — `blink.c`, `Makefile`, `funconfig.h`, `build.sh` |

In Git Bash: `./build.sh` (build), `./build.sh flash` (build + write via
WCH-LinkE), `./build.sh log` (the chip's `printf` over the SWIO wire —
no UART needed). Copy `firmware/blink` to start a new program.

One-time PC setup that was needed:
1. WCH-LinkE switched to **RISC-V mode**: unplug, hold **ModeS**, plug in.
   Windows then shows USB ID `1A86:8010` (ARM mode was `1A86:8012`).
2. **WinUSB driver** on "WCH-Link (Interface 0)" with Zadig
   (zadig.akeo.ie → Options → List All Devices). Interface 1 stays the
   COM port.

Paths: the folder name contains spaces, so the Makefile includes ch32fun
with a **relative** path; always build from inside the project folder.

### 4.1 Alternative: MounRiver Studio II (official WCH IDE, Windows)

1. Download **MounRiver Studio II** from <https://www.mounriver.com> (includes
   the RISC-V GCC for WCH's QingKe V2C core, the WCH-LinkE driver and the
   flasher).
2. Download the **CH32V006 EVT** (official examples + peripheral library) from
   <https://www.wch-ic.com> → search "CH32V006" → `CH32V006EVT.ZIP`.
   It has ready projects for GPIO, USART, SPI, I2C, TIM PWM, DMA, FLASH.
3. New project → chip **CH32V006F8P6** (or open an EVT example and copy it).
4. Build → Download (it uses the WCH-LinkE automatically).
5. Keep the reference manual **CH32V006RM** (also on wch-ic.com) next to the
   datasheet in `docs/`.

### 4.2 Alternative: ch32fun (command line, very small binaries)

<https://github.com/cnlohr/ch32fun> supports the CH32V006. GCC RISC-V +
`make`, flashing with its `minichlink` tool through the WCH-LinkE. Good for a
tiny, fast scan loop; fewer ready-made examples than the EVT. Pick one
toolchain for the project and stay with it — **MounRiver + EVT is the default**.

### 4.3 WCH-LinkE (programmer)

- It must be in **RISC-V mode** (it also has an ARM mode). MounRiver switches it
  when needed; WCH-LinkUtility (wch-ic.com) can set it manually.
- Our WCH-LinkE (board marking **WCH-LinkE-R0-1v3**) has a 2×5 header:
  one row **RX · TX · TDO · TDI · RST**, the other row
  **SWCLK/TCK · SWDIO/TMS · GND · 3V3 · 5V**. Buttons: **ModeS** (RISC-V/ARM
  mode) and **IAP** (LinkE firmware update).
- The dev board (etstore, confirmed from photos) has a **3-pin programming
  header "VCC · GND · D1"** next to the RST button. D1 = PD1 = SWIO.
- Wiring (1-wire SDI — only SWDIO is used, SWCLK stays unconnected):

| WCH-LinkE pin | Dev board pin | Note |
|---|---|---|
| **SWDIO/TMS** | **D1** (programming header) | the only signal needed |
| **GND** | **GND** (programming header) | |
| **5V** | **VCC** (programming header) | powers the board at 5 V — **only when no other supply is connected** |
| SWCLK, TDO, TDI, RST, RX, TX, 3V3 | — | not used (the debug log comes over SWDIO: `./build.sh log`) |

- **Once the board runs from the main 5 V supply (panels connected), connect
  only SWDIO and GND** from the LinkE — never two supplies on VCC. The LinkE's
  USB 5 V can power the board and RTC, but not P10 tiles.

- The LinkE also enumerates as a **USB serial port** (TX/RX pins). Not needed
  for debugging: the firmware's `printf` comes over the SWIO wire
  (`./build.sh log`). Handy later to play the "master" on USART1 from the PC.
- If the chip ever becomes unreachable (e.g. SDI pin reconfigured), power-cycle
  it while MounRiver / WCH-LinkUtility does "erase all" — so **never configure
  PD1 as GPIO in the firmware**.

---

## 5. How a P10 tile works (what the firmware must do)

Proven on our earlier ESP32 project with the FansElectronics_DMD32 library
(`D:\IOT Device\IOT_Platform\jenix One\IOT_Device\P10 LED token Display`).

- A tile is 32x16 LEDs = 4 groups of 4 rows. **1/4 scan**: at any moment one
  "phase" p (0..3) is lit: rows p, p+4, p+8, p+12.
- Each tile has 16 shift-register bytes per phase. For one phase you shift,
  for every byte column across the whole chain (left to right),
  the 4 bytes for rows **p+12, p+8, p+4, p** in that order.
- **Data polarity is inverted on these panels: bit 0 = LED on.**
- **OE: high = lit, low = blanked** on our tile (bench test 2026-11-27; some tiles are the
  other way, `firmware/p10test` step 1 tells). Brightness = PWM on OE (high time).
- Per phase: `OE low` → shift all bytes on SPI → `LAT` pulse → set `A = p&1`,
  `B = p&2` → `OE` PWM on → next phase on the next timer tick.
- As built (`firmware/p10driver/p10.c`): TIM2 runs 1 MHz with a 1 ms period (250 Hz frame).
  CH2 is PWM mode 2, so OE is low for the first 15 µs of every period; the update interrupt
  latches the data shifted last time and moves A/B inside that window, then shifts the
  *next* phase by SPI (6 MHz) while the current one is lit. Double buffer, swapped at frame start.
- A timer interrupt every **~1 ms** shows one phase → **250 Hz** full refresh.
  6 tiles = 96 bytes per phase; at SPI 12 MHz that is ~70 µs (7 % CPU).
  Use DMA for the SPI later if needed.
- Framebuffer: 1 bpp, row-major, MSB = left pixel. 192x16 = **384 bytes**.
  Use **two** buffers (draw in one, show the other, swap at a phase-0 tick) to
  avoid tearing while scrolling.

If the picture comes out shifted, mirrored or in the wrong tile, the shift
order is the only thing to change — do it with the test patterns in step 3 of
section 7, not by guessing.

---

## 6. Link protocol (master ⇄ P10 driver)

Same on RS485 and on direct TTL. **115200 baud, 8N1** (RS485 can go faster
later with manual-direction modules).

### 6.1 Frame

```
0x7E | ver | dst | src | seq | cmd | len_lo | len_hi | payload[len] | crc_lo | crc_hi
```

- `ver` = 1. `dst`: 1..247 = one display, **0xFF = all** (no reply).
  `src`: master = 0. `seq`: increments per frame, echoed in the reply.
- CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over `ver … payload`.
- Receiver: wait for 0x7E, read header, read `len` bytes (max 3000), check CRC;
  on any error drop the frame and hunt for the next 0x7E. Gap > 20 ms inside a
  frame = abort.
- Reply (only when `dst` is this board's address): same frame with
  `cmd | 0x80`, `src` = own address, payload `[status]` (0 = OK) + data.
- RS485: raise DE (PD4) before sending, keep it high until the **last stop bit
  has left** (wait for USART "transmission complete", not "TX empty"), then
  drop DE. Reply no earlier than 1 ms after the request.

### 6.2 Commands

| cmd | Name | Payload | Shows |
|---|---|---|---|
| 0x01 | PING | — | reply: fw version (3 bytes), tiles, uptime s (u32), status flags |
| 0x10 | TOKEN | `flags` (bit0 blink 3x), `text` (ASCII, ≤ 8) | big centred token, e.g. A045 |
| 0x11 | MESSAGE | `scroll` (0/1), `speed` 1..5, `size` 1..3 (5x7, 8x11, 10x14), `text` | static or scrolling text |
| 0x12 | PICTURE | `tiles` (1..40), `scroll`, `speed`, `stay` s, `bitmap[tiles*64]` | bitmap drawn by the phone app |
| 0x13 | CLOCK | `epoch` u32 (UTC), `tz_min` i16, `mode` (0 time, 1 date, 2 both) | sets the RTC and shows the clock |
| 0x14 | BRIGHTNESS | 0..255 | OE duty |
| 0x15 | CLEAR | — | blank |
| 0x16 | CONFIG | `tiles` 1..32, `new_address` 1..247 (0 = keep) | saved in flash; reply data `[1]` |
| 0x17 | IDLE | `mode` (0 blank, 1 clock, 2 last content) | what to show when a PICTURE's `stay` ends (and after boot) |
| 0x18 | PICTURE_MORE | `offset` u16, `data` | next part of a PICTURE whose bitmap did not fit one frame; shows when complete; reply data = bytes received (u16). Status 3 = out of order / no PICTURE started → resend from PICTURE |
| 0x19 | TWO_LINES | `speed` 1..5, `text` = `top
bottom` | two 5x7 lines, each centred; a line too wide scrolls on its own |
| 0x1A | TEST | `pattern` 0 all on, 1 checkerboard, 2 tile numbers, 3 column walk | for installers |
| 0x1B | RESET | 0 = reboot, 1 = factory defaults + reboot | reply first, then reboots |

Status codes in every reply: 0 OK, 1 bad payload, 2 unknown command, 3 picture part out of order.
**Max frame payload is 1024 bytes** (fw 0.4.0): a picture over 15 tiles goes as PICTURE with
the first ≤ 1000 bitmap bytes, then PICTURE_MORE parts (`tools/p10link.py` `Link.picture()` shows how).
PING reply data (fw 0.4.0): fw (3), tiles, uptime u32, flags (bit0 clock set), frames ok u16,
CRC errors u16, refresh irq max µs u16, RX overruns u16, cut frames u16, max tiles, brightness,
idle mode, address, picture max tiles, frame max u16, stack never used u16.

**PICTURE bitmap format = the phone app's format** (already used by the C3
firmware's `/api/v1/picture`): tiles one after another, each tile 32x16 =
64 bytes, byte index `t*64 + y*4 + (x>>3)`, MSB = left pixel, **1 = LED on**
(invert when copying to the panel framebuffer). A 40-tile picture is 2560
bytes — fits in RAM; scroll it through the 1..32-tile window.

Defaults: address 1, tiles 1, brightness 200, idle = clock. Stored in the
last flash page with a CRC; button (D0 / PD0) held at power-up = factory defaults.

### 6.3 As built (firmware 0.2.0, `firmware/p10driver`)

- `link.c`: USART1 RX interrupt → 256-byte ring → frame parser in the main loop
  (20 ms gap abort, 3000-byte max, CRC check). Replies wait 2 ms, DE high until TC.
- `p10driver.c`: all 9 commands. Fonts: size 1 = 5x7, size 2 = tall 5x14, size 3 = 10x14
  (an 8x11 font is not made yet). TOKEN picks the biggest that fits (3 digits = 10x14,
  A045 on one tile = tall 5x14). Boot shows `ID <address>` for 2 s.
- PING reply data: fw (3), tiles, uptime u32, flags (bit0 clock set, bit1 settings not
  saved), frames ok u16, CRC errors u16.
- CLOCK runs from the CPU until the RTC milestone; CONFIG applies in RAM only until the
  flash milestone.
- PC tester: `python tools/p10link.py COMx test` (runs every command, checks replies and
  that a bad-CRC frame is ignored).

---

## 7. Work plan (milestones, each one testable)

| # | Milestone | Done when |
|---|---|---|
| 0 | Toolchain + LinkE | ✅ **done 2026-11-27**: `firmware/blink` flashed (2.6 KB), chip reports 48 MHz, log over SWIO, all 16 free pins toggle; board LED found on PC0 |
| 1 | 5 V check | VDD = 5 V measured on pin 9; PC5/PC6 toggling show ~5 V on a meter/scope |
| 2 | Clock + SysTick | 48 MHz system clock, 1 ms tick, log prints uptime every second |
| 3 | P10 first light | ✅ **done 2026-11-27** (`firmware/p10test`): all on/off, checkerboard, corners, row and column sweeps all correct; OE high = lit. One tile: all LEDs on / off / checkerboard / one pixel at (0,0) and (31,15) with **no** flicker. Fix shift order here |
| 4 | Multi-tile + framebuffer | ✅ **done 2026-11-27** (fw 0.4.0): 1x4 on the bench, tile order and line walk correct. Refresh now by SPI DMA (irq 3 µs, was ~130 µs and lost serial bytes at 4 tiles). Max **24 tiles** (8 KB RAM: 2 x 64 B per tile frame buffers + 40-tile picture store); 24-tile load tested: 300/300 pings while scrolling, 40-tile picture in parts OK, ~520 B stack left. **fw 0.5.0: max 32 tiles** (= W2 controller class, 1024x16): a 2 KB frame-buffer pool holds two copies up to 16 tiles (draw + swap) and one copy for 17..32 tiles, changed in place (scroll = shift 1 px + draw the new column, pictures overwrite each byte), so no blank/half frame is ever shown. 32-tile load: 300/300 pings while scrolling, 40-tile picture OK, 1540 B stack never used. PING flags bit1 = two copies. Goal was: 2..6 tiles: a vertical line walks from x=0 to the last column without jumping tiles |
| 5 | Brightness | OE PWM 0..255 visibly dims, no flicker at low levels |
| 6 | Fonts + text | 5x7, 8x11, 10x14 fonts (port from the C3 project); "A045" centred; text clipped to width |
| 7 | Scroll | smooth scroll at 5 speeds, double buffer, no tearing |
| 8 | Link RX | ✅ **done 2026-11-27**: `tools/p10link.py COM42 test` over USB-TTL, 13/13 replies correct, bad CRC ignored and counted. Protocol parser + CRC; PING from a PC USB-serial (or C3) gets a correct reply |
| 9 | Commands | TOKEN, MESSAGE, PICTURE (40-tile Hindi test), CLEAR, BRIGHTNESS work from a PC script |
| 10 | RTC | DS3231 read/write; CLOCK sets it; clock keeps running after power-off; idle shows HH:MM |
| 11 | RS485 | two boards on 20+ m twisted pair, address 1 and 2; broadcast and addressed frames; DE timing clean (no collisions) |
| 12 | Flash settings | ✅ **done 2026-11-27** (fw 0.3.0, `settings.c`): address/tiles/brightness/idle in the last 256 B page (0x0800F700) with CRC; CONFIG saves at once, BRIGHTNESS/IDLE 2 s after the last change, only when the link has been quiet 300 ms (the chip cannot receive during the ~6 ms write). Address 2 survived a reboot. D0 held at power-up = factory reset (not yet pressed on the bench). Goal: address / tiles / brightness survive power-off; factory reset button. |
| 13 | Soak test | 24 h with a token every 10 s and a scroll message: no lock-up, no flicker, no lost frames (log counters) |

Put a small **PC test script** (Python + pyserial) in `tools/` that sends every
command — it is the "master" until the C3 side is written, and later the
regression test.

Suggested source layout (MounRiver project):

```
P10 Driver/
  PROJECT_MASTER.md      this file
  docs/                  datasheet, reference manual, panel photos
  firmware/
    User/main.c          init + main loop (state machine)
    User/board.h         pin map from section 3.2 — the only place pins live
    User/p10.c/.h        framebuffers, scan ISR, brightness
    User/gfx.c/.h        pixels, fonts, text, picture blit, scroll
    User/fonts/          5x7, 8x11, 10x14
    User/link.c/.h       USART1 + DE, frame parser, replies
    User/rtc.c/.h        DS3231 over I2C
    User/settings.c/.h   flash page with CRC
    User/log.c/.h        printf log over SWIO (ch32fun debugprintf, compile-time switch)
  tools/link_test.py     PC-side master for tests
```

Rules: no blocking delays in the scan path; the scan ISR only shifts a ready
buffer; all drawing happens in the main loop. Keep `board.h` as the single
source of pin assignments.

---

## 8. Acceptance (what "done" means)

- 1 and 6 tiles: no visible flicker (also on a phone camera at 1/1000 s), even
  brightness, no ghosting on the row above/below.
- Token update visible < 100 ms after the frame ends.
- 40-tile picture received at 115200 in < 0.4 s and scrolls smoothly.
- RTC drift < 2 s/day; clock correct after 24 h without power.
- RS485: 10 000 frames over 50 m, 0 lost addressed frames (retries counted).
- Flash < 48 KB, RAM < 6 KB (leave room).

---

## 9. Master side (for reference — done by the C3 team)

**Built 2026-11-27 (not yet run on hardware):** C3 firmware **2.0.0**, a separate build of the
token-display firmware: `pio run -e esp32-c3-ch32` in
`D:\IOT Device\que mgmt system\Smart Tken Display and Audioirmware` (guide: `firmware/CH32_PANEL.md`,
link code `src/ch32_link.cpp`). C3 TX GPIO21 → D6, D5 → 2k/3.3k divider → C3 RX GPIO20,
own GND wire, RS485 DE on GPIO1. The W2 build (1.x) is unchanged.

The ESP32-C3 master firmware (repo above) will get an "RS485 / P10 driver"
link that sends exactly section 6's frames when the app calls a token, sends a
message/picture or sets the clock. Until then, `tools/link_test.py` plays the
master. Pin plan on the existing C3 master box: TX GPIO21, RX GPIO20 (divider
if the RS485 module runs at 5 V), direction GPIO1.

---

## 10. Open items / verify on the bench (fill in as you go)

- [x] Dev board header labels and programming header (VCC · GND · D1) — from photos, see 3.4.
- [ ] Dev board: VCC = chip VDD confirmed with a meter (no regulator); what the
      two LEDs near C1/C2 are connected to.
- [x] WCH-LinkE header labels (WCH-LinkE-R0-1v3) — see 4.3.
- [x] WCH-LinkE in RISC-V mode, firmware 2.16; minichlink reads the chip:
      CH32V006, 62 kB flash, part type 00-63-06-20, read protection off.
- [x] Board LEDs: one on **PC0** (high = on, used as status LED); the other
      never blinks = power LED.
- Note: board VCC currently fed with **3.3 V** from the LinkE (bench only).
  Switch to the LinkE **5V** pin (or the main 5 V supply) before the P10 tests.
- [x] OE polarity: **high = lit**. Shift order: per phase, for each byte column send rows
      p+12, p+8, p+4, p; MSB = left pixel; data inverted (0 = on). Verified on one tile.
- [ ] P10 tile model + connector silkscreen (LAT labelled SCLK/STB?).
- [ ] Chain order with 2+ tiles (milestone 4): which tile shows the first bytes sent.
- [ ] Max tiles tested; current draw per tile at full white.
- [ ] RS485 module used and its max reliable baud on our cable. Plan (2026-11-27): a **5 V** module,
      so its TX/RX connect straight to D5/D6 (no divider: the board runs at 5 V).
- [ ] RTC: a **DS1307** module is ordered (not DS3231). Same I2C address 0x68 and the same
      time registers 0x00..0x06, so the driver covers both. DS1307 needs 5 V on VCC and a
      32.768 kHz crystal (on the module); it drifts more than a DS3231 (a few s/day), so the
      master should send CLOCK once a day.
- [x] Link errors on the bench (2026-11-27): ~1.5% of board→PC replies were corrupted while the
      USB-TTL (CH9102, COM42) had no GND wire of its own and shared the programmer's ground over
      two long USB cables. With **USB-TTL GND → board GND** and the programmer unplugged:
      **900/900 pings clean** (tile blank, scrolling, all on). Rule: every serial adapter or
      master gets its own GND wire next to TX/RX. Chip clock measured +0.48% (fine).

## 11. References

- `docs/CH32V006_Datasheet_V1.8_EN.pdf` — pin table 2-1-1 (column V006F8P),
  I/O levels table 3-16/3-17, notes 4 and 5 on PD7/PA4/reset.
- WCH product page / EVT / reference manual: <https://www.wch-ic.com>
- MounRiver Studio: <https://www.mounriver.com>
- ch32fun: <https://github.com/cnlohr/ch32fun>
- Earlier P10 work (ESP32 + DMD32, shift order proven):
  `D:\IOT Device\IOT_Platform\jenix One\IOT_Device\P10 LED token Display`
- Master firmware + app (picture format, fonts, token rules):
  `D:\IOT Device\que mgmt system\Smart Tken Display and Audio`

When stuck: write what you tried and what you saw (photo of the panel, log
output, scope shot) in section 10 and hand it back — the next person (or
Claude) continues from there.

## 2026-11-29 — bootloader + firmware 0.6.0 (updates through the C3)

- **Flash map:** 0x0000 bootloader (4 KB, `firmware/bootloader`) · 0x1000 panel app (`p10driver`, linked by
  `app.ld`) · 0xF600 "app OK" record (`JBL1`, size, CRC-32) · 0xF700 settings (untouched by updates).
- **One-time programmer flash:** `python tools/make_full_image.py` then
  `tools/ch32fun/minichlink/minichlink.exe -w firmware/p10driver-full.bin flash -b` (read back with `-r` to verify).
- **After that, no programmer:** the C3 Lite firmware carries the panel app (`src/panel_fw.h`, made by
  `firmware/tools/ch32/pack_panel_fw.py`) and installs it through the bootloader: automatically when the board is
  older or has no app, or from the web page (Settings › About › Update panel board). 9.8 KB in 7.7 s on the bench.
- **Bootloader protocol** (same frame + CRC as the app): 0x2F HELLO, 0x30 ERASE, 0x31 WRITE (256 B page),
  0x32 DONE (size + CRC-32), 0x33 RUN; PING answers status 4 while in the bootloader. Listens 1.5 s after power-up,
  300 ms after a software reset; stays when there is no OK app. The C3 probes it first thing at start-up and
  reinstalls when the app is missing or did not answer during the last run, so a board can always be recovered.
- **Bugs fixed:** 0.5.1 scroll trails with two frame copies (`draw` pointer now `volatile`, the ISR swaps it);
  bootloader v1 jumped to 0x08001000 instead of the linked 0x1000 (app crashed, panel dark) - v2 fixed.
- **0.5.2:** scroll speeds 1..5 = 6/10/15/22/30 px/s (half of before); default 3 (owner: keep normal).

## 2026-12-04 — Lite box PCB rev 2: 0.4 mm clearance + GAIN resistor

- PCB supplier's minimum copper gap is 0.4 mm. The rev 2 board had been routed at KiCad's default 0.2 mm,
  because `make_schematic.py` rewrote `LiteBox_rev2.kicad_pro` and lost the 0.4 mm net class (10 spots at
  0.20–0.35 mm). Fixed: the generator now keeps the project file and sets Default clearance 0.4 mm,
  track 0.8 mm. The whole board was re-routed at 0.4 mm (single-sided, no wire links).
- MAX98357A GAIN (U3 pin 4) now goes to GND through **R3 100k** (15 dB; it was tied to GND = 12 dB).
  R3 sits just below U3's pin row.
- `kicad/update_rev2_board.py` updates the board in place (keeps the hand-placed C1, H1–H3, U3):
  R3, nets from the netlist, then `route_pcb.py` and `export_fab.py`.
- DRC 0 violations (with schematic parity), ERC 0. Gerbers: `kicad/LiteBox_rev2/fab/JTD-L1_rev2_gerber.zip`.
- MAX98357A footprint from the Adafruit fab print (`Images/adafruit_products_fabprint.png`, owner confirmed):
  board 0.70 × 0.75 in, speaker pads **0.51 in (12.95 mm)** from the pin row (was 15.4 mm, read from a photo),
  and **two 3.2 mm spacer holes** (no copper) 0.55 in from the pin row, 0.50 in apart, left and right of the
  speaker terminal, so the module can be held on M3/M2.5 spacers. Values at the top of `make_jenix_lib.py`.
  Board re-routed at 0.4 mm: DRC 0 with schematic parity, no wire links.

## 2026-12-05 — Lite box PCB rev 2.1 (production, 100 pcs): 2 layers + provisions

The owner chose 2 layers because the single-sided board could not route the additions (tracks can't cross).
Gerbers: `kicad/LiteBox_rev2/fab/JTD-L1_rev2_gerber.zip` (**order as 2 layers**, 1.6 mm FR4, 1 oz).
DRC 0 with schematic parity, ERC 0, 0.4 mm clearance, 0.8 mm tracks, vias 1.2/0.6 mm, GND pour on the bottom.

| Added | Part | Why |
|---|---|---|
| Amp mute | R4 10k SD → GND, SD ↔ C3 **IO10** | Amp OFF at boot; firmware sets IO10 HIGH to play, LOW when silent (no idle hiss) |
| 5 V protection | D2 SMBJ6.0A TVS (SMD, bottom, next to D1) | Spikes from the adaptor |
| Decoupling | C2 / C3 / C4 100nF ceramic | At the C3 5V, CH32 VCC and amp VIN pins |
| HUB12 damping | R5 / R6 / R7 33 Ω in CLK / LAT / R | Ringing on the ribbon; fit 0 Ω links if the panel works better without |
| Reset button | SW1 6×6 mm, parallel with J3 | On-board button; J3 stays for a panel button |
| Expansion | J7 1×6: 1 5V, 2 3V3, 3 GND, 4 TX (IO0), 5 RX (IO1), 6 IO4 | HC-12 / LoRa E32-E220 / Zigbee UART (3V3 only) / 433 MHz EV1527 receiver (DATA on IO4): nurse / waiter / remote call pads by firmware only |
| Silkscreen | rev 2.1, S/N, DATE, QC tick box | Production tracking |

**C3 firmware must follow these pin rules:**
- IO10: output. LOW at start, HIGH while audio plays. HIGH = 3.3 V puts the MAX98357A on the LEFT I2S slot, so send mono audio on the left slot (or the same sample on both).
- UART1: TX = IO0, RX = IO1 (J7). IO4 is a free GPIO (HC-12 SET, LoRa M0, 433 MHz DATA).
- Don't use IO0, IO1, IO4 or IO10 for anything else.
- J7 3V3 comes from the SuperMini's regulator (about 200 mA spare). Power an HC-12 from 3V3 so its UART levels stay at 3.3 V.

Tooling: `route_pcb.py` takes `ROUTE_LAYERS=2`. Freerouting 2.1 ignores its pass limit when a connection
stays open, so each run is stopped after `ROUTE_TIMEOUT` s (the whole process tree is killed).

## 2026-12-05 — panel fw 0.7.0 (power cap) + C3 Lite fw 2.1.0 (rev 2.1 pins)

- **Power cap (CH32, `p10_power_tick()` every 20 ms):** counts the lit LEDs in the shown frame and keeps
  lit × on-time ≤ `P10_POWER_CAP_PCT` (20 %) of "all LEDs on at full brightness". Tokens / short messages keep
  the set brightness; a mostly-lit screen (fill, test, big picture) is dimmed. Drops at once, rises over ~0.2 s.
  Leaves 5 V headroom for the C3 Wi-Fi and the amplifier.
- **Default brightness 100** (was 200) for indoor use: only for new boards / factory reset; boards keep their saved
  value - lower it from the app. (100 = ~15 % on-time with the level² curve.)
- **C3 Lite 2.1.0:** GPIO10 = amp SD (LOW at boot, HIGH only while audio plays); no status pixel (GPIO4 = J7 IO4);
  W2 relay code only in the W2 build. Carries panel fw 0.7.0 and installs it on the panel by itself.
- **Box restarting on NEXT (solved 2026-12-05):** `resetReason: brownout` the moment the voice started; the CH32
  kept running (runs on 5 V direct), the C3's 3.3 V regulator dropped out. Zero-PCB prototype had no bulk capacitor;
  adding one at the 5 V input fixed it. Rev 2.1 PCB already has C1 1000 uF 16 V on 5 V - always fit it.

## 2026-12-06 — panel "ID 1" blinking: CH32 restarts when the tile lights (power, not firmware)

- **Symptom:** "ID 1" comes and goes; CH32 log (WCH-LinkE `minichlink -T`) shows a fresh "P10 driver x.y.z" boot
  line every few seconds. Twice a C3 install was cut off by a restart and left the panel app erased (LED stopped blinking).
- **Cause:** 5 V at the CH32 module dips when the P10 tile draws its row pulses. Measured: PCB rail after SS34
  5.5 V, module VCC-GND 3.6-4 V with "ID 1" lit (bad joint), 4.5-4.7 V average after resoldering (pulses deeper).
  Same restarts with the C3 held in reset (nothing sent) and with 0.6.0 code: not firmware.
- **Panel fw 0.7.1** = the 0.6.0 code with a new number (0.7.0 power cap is left out until it is re-tested on
  clean power). **C3 Lite 2.1.3** carries 0.7.1 and no longer erases the panel for silence alone: it reinstalls only
  a missing app, starts a good app found waiting in the bootloader, and needs 3 clean replies before any erase.
- **PCB rev 2.1:** C5 470 uF 16 V (CP D8 P3.5) + C6 100 nF next to the CH32 module (U1 VCC/GND), on the free strip
  under U1. Existing C3 100 nF stays under the module pins.
- **Wiring rule:** P10 tile on its own 5 V adaptor (thick wires), control board on another; GNDs joined with one
  short thick wire; never join the two +5 V; switch both on together. Keep the box rail 5.0-5.2 V (MAX98357A max 5.5 V).

## 2026-12-07 — real cause of "ID 1": every C3 message reset the CH32

- Bench: LinkE as the link (`tools/p10link.py COM41`), tile lit, all LEDs on at brightness 200: no restart. With the C3
  (box 346C) it then ran 28 min (uptime 1692 s, 361 frames, 0 CRC errors), then "ID 1" again.
- Listening on the panel TX (LinkE RX on D5, read-only) next to the CH32 debug log: the CH32 boots ~0.7 s after
  **every** C3 ping (every 5.0 s), and its TX line drops to 0 at the ping. The C3 TX on D6 (RX) is reaching D7
  (NRST), the next module pin (suspect a bridge / flux leak / wire touching). The LinkE's weaker TX did not trip it.
  Note: attaching `minichlink -T` itself restarts the CH32 once - read the panel status passively instead.
- **PCB rev 2.1:** R8 1k in series C3 TX (U2 pin 1, net C3_TX) -> CH32 RX (U1 pin 15), C7 100nF NRST (U1 pin 16,
  net MCU1_NRST) -> GND. Both SMD 1206 on the bottom side under the module pins (hand-solder pads).
- Follow-up 2026-12-07: the first CH32 module was damaged at D6/D7 (LinkE pings reset it too; replacement module
  does not reset). Bench fix on the replacement: 690R C3 IO21 -> D6, 100nF D7 -> GND - working, endurance run started.
- **PCB rev 2.1 (owner):** + **R9 10k NRST (U1 pin 16) -> +5V** (SMD 1206, bottom, next to C7): holds NRST firmly
  high (~5x the internal pull-up), with C7 ~1 ms clean power-on reset.
- Bench rule: switch the board supply on before plugging in the WCH-LinkE (its SWIO line back-powers an unpowered
  board through the CH32 - LEDs of the CH32 and C3 glow dimly).
- **PCB rev 2.1 (owner, all through-hole for hand assembly):** R8 1k THT right at the C3 IO21 (between H1 and R2);
  C7 100nF disc + R9 10k THT in the strip between U2/U3 and the CH32 top row, ~8 mm above D7 (NRST).
  (AMP SD checked: R4 10k AMP_SD -> GND, AMP_SD = U3 pin 5 + C3 IO10; R2 is the RX divider, unrelated.)
