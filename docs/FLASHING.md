# Programming and flashing

## WCH-LinkE mode

Use the WCH-LinkE in **RISC-V / LinkRV** mode. The official WCH-Link manual
states that CH32V003 uses a one-wire debug connection: target `PD1` connects to
the programmer's `SWDIO`; there is no target `SWCLK` connection.

## Wiring

With the child board powered from its own regulated 5 V supply:

| WCH-LinkE label | CH32V003J4M6 | Required |
|---|---|---|
| `GND` | Pin 2 `VSS` | Yes |
| `SWDIO` (sometimes combined with `TMS` on multi-mode hardware) | Pin 8 `PD1/SWIO` | Yes |
| `3V3` / `5V` | Not connected | No; avoid joining two power sources |
| `SWCLK/TCK`, `TDI`, `TDO`, `RX`, `TX`, `RST` | Not connected | No |

Do not infer SWIO from a `TDI`, `TDO`, `RX`, or `TX` label. If the received
programmer has no clearly labelled `SWDIO` or `SWDIO/TMS` contact, identify its
exact board revision or provide a clear photo before connecting it.

WCH documents controllable 3.3 V/5 V output on WCH-LinkE, but independently
powering this 5 V target and sharing GND is the least ambiguous initial setup.
Keep programming leads at or below the manual's 30 cm recommendation.

## Command-line flow

After Phase 2 produces a firmware image:

```powershell
.\scripts\setup_toolchain.ps1
.\scripts\build.ps1
.\scripts\flash.ps1
```

The flash script uses `minichlink` through PlatformIO and programs
`.pio/build/release/firmware.bin`. A successful programmer response is required
before claiming that hardware flashing worked.

The equivalent direct command from the repository root is:

```powershell
.\tools\ch32\platformio-core\packages\tool-minichlink\minichlink.exe `
  -w .\release\firmware.bin flash -b
```

Do not use `-3` or `-5` when the target has its own 5 V supply.

## If programming fails

- Confirm the Link is in RISC-V/LinkRV mode and its blue status behavior
  matches the official manual.
- Confirm the wire goes to the contact explicitly labelled `SWDIO` or
  `SWDIO/TMS`, not merely `TDI`, `TDO`, `RX`, or `TX`.
- Shorten leads below 30 cm and reduce adapter speed if supported.
- Close WCH-LinkUtility before using `minichlink`; only one program can own the
  USB probe.
- Query/update WCH-LinkE firmware with the official WCH-LinkUtility if an older
  probe cannot program; the pinned CH32 platform expects current probe firmware.
- Do not configure target pin 8 as `PD4` or `PD5` in product firmware.

## References

- [Official WCH-Link manual](https://img.wch.cn/uploads/file/20240302/1709344347108943.pdf), sections 1.2, 2, and 5.2.5.
- [Community CH32V PlatformIO platform](https://github.com/Community-PIO-CH32V/platform-ch32v), providing the pinned `minichlink` integration.
