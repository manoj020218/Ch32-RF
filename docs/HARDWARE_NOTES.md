# Hardware notes

- Power the CH32V003J4M6 and LC126-RM-5V from the regulated 5 V rail.
- Fit 100 nF directly between MCU pins 4 (`VDD`) and 2 (`VSS`).
- Fit 10 uF bulk capacitance on the child-board 5 V rail.
- Fit 1 kOhm in series between `PA2` and the parent board's relay-data input.
- Fit a 10 kOhm pulldown at the relay-data receiving input so reset/startup
  cannot appear as an active HIGH pulse while the MCU pin is high impedance.
- Keep the 433 MHz receiver and antenna away from fast digital traces and the
  programmer lead. Provide an uninterrupted ground reference beneath logic,
  while following the RF module vendor's antenna keep-out guidance.
- Expose GND and `PD1/SWIO` as labelled production test pads.

## Firmware-related BOM recommendations

- 1 x 100 nF X7R ceramic, placed at MCU VDD/VSS.
- 1 x 10 uF ceramic or low-ESR electrolytic on the local 5 V rail.
- 1 x 1 kOhm series resistor on relay logic output.
- 1 x 10 kOhm pulldown on the parent-board relay-data input.
- 2 x 10 kOhm external pull-ups for Learn and Manual are recommended where
  wiring leaves the PCB; firmware also enables internal pull-ups.
- Optional 47-100 kOhm RF DATA pulldown only if the LC126-RM-5V output is found
  to float during startup; verify on the actual module first.

The MCU output drives logic only. It is not sized or protected to drive a relay
coil directly.
