# CH32V003J4M6 SOP-8 pinout
Verified against the WCH CH32V003 datasheet, revision 1.3, Chapter 2. The
package drawing is a top view. Keep pin 8 available as `PD1/SWIO`.

| SOP-8 pin | WCH GPIO / supply | Board function | Mode | Pull / hardware | Notes |
|---:|---|---|---|---|---|
| 1 | `PA1/PD6` | Optional factory/status pad | Input by default | Do not fit a pull until the function is defined | Two MCU pads share this package lead. Firmware must never drive both. Not required for the product. |
| 2 | `VSS` | GND | Power | Ground plane | Common ground for MCU, RF receiver, parent board, and programmer. |
| 3 | `PA2` | Relay logic output | Push-pull output, active HIGH | 1 kOhm series resistor; add 10 kOhm pulldown at the receiving input | `PA2` is also `OSCO`; GPIO use is legal because firmware uses HSI and no external crystal. Initialize LOW before other application logic. |
| 4 | `VDD` | +5 V | Power | 100 nF at pins 4/2 and 10 uF on board rail | MCU operating supply. |
| 5 | `PC1` | Learn / Delay button | Input with pull-up | Internal pull-up; external 10 kOhm pull-up is recommended for long/noisy wiring | Active LOW; firmware debounces it. |
| 6 | `PC2` | Manual Trigger input | Input with pull-up | Internal pull-up; external 10 kOhm pull-up is recommended for long/noisy wiring | External contact connects to GND. Action occurs on LOW-to-HIGH release. |
| 7 | `PC4` | RF receiver DATA | Digital input, EXTI4 | Receiver should drive the line; optional 47-100 kOhm pulldown if its output can float | Both-edge interrupt; timestamps come from a hardware timer. |
| 8 | `PD1/SWIO` | Programming/debug | SWIO default function | Route to a labelled test pad; no application pull | This package lead also exposes `PD4/PD5` functions. They are not used so SWIO remains recoverable. |

## Assignment rationale

- `PC4` provides a distinct EXTI line for RF edge capture.
- Buttons are polled and debounced, so `PC1` and `PC2` need no timer channel.
- `PA2` is a dedicated package lead and is safe as the output when HSI is used.
- Physical pin 1 remains optional because WCH bonds both `PA1` and `PD6` to it
  in SOP-8; leaving it unused avoids accidental output contention.
- There is no permanent UART assignment. A production debug build can use SWIO
  printf while the programmer is attached.

## Primary sources

- [WCH CH32V003 datasheet download page](https://www.wch-ic.com/downloads/CH32V003DS0_PDF.html), revision 1.3 used for this mapping.
- [WCH official CH32V003 repository](https://github.com/openwch/ch32v003).
- [WCH-Link user manual](https://img.wch.cn/uploads/file/20240302/1709344347108943.pdf), Table 6 identifies CH32V003 `PD1` as the single-wire debug connection.
