# CH32V003 RF Relay Daughter Board

Production-oriented firmware for a 5 V CH32V003J4M6 (SOP-8) board with an
LC126-RM-5V 433 MHz ASK/OOK receiver and EV1527/EV1537-compatible remotes.

## Project status

Firmware version 0.9.0 builds for the CH32V003J4M6 using only the internal HSI
and PLL. RF decoding, release-trigger behavior, learning, delay selection,
dual-slot CRC-protected flash storage, and watchdog handling are implemented.
Host-side logic tests pass. Physical RF timing and programmer operation still
require confirmation on the production PCB; no hardware-flash success is
claimed without a connected programmer response.

## Commands

```powershell
.\scripts\setup_toolchain.ps1
.\scripts\test.ps1
.\scripts\build.ps1
.\scripts\build.ps1 -Environment debug
.\scripts\flash.ps1
.\scripts\clean.ps1
```

Read [docs/PINOUT.md](docs/PINOUT.md) before laying out the PCB and
[docs/FLASHING.md](docs/FLASHING.md) before connecting a programmer. Flash
journaling is described in [docs/STORAGE.md](docs/STORAGE.md).

## Layout

- `firmware/src`: target firmware modules
- `firmware/include`: product configuration and board mapping
- `firmware/tests`: host-side unit tests
- `docs`: hardware, protocol, operation, and programming documentation
- `scripts`: Windows PowerShell setup/build/flash/clean entry points
- `tools/ch32`: local toolchain state and version documentation

## Current resource/configuration summary

- Target flash: 16 KiB; final 128 bytes reserved as two storage pages
- Maximum learned full 24-bit codes: 10
- Default relay pulse: 500 ms
- Remote release timeout: 250 ms
- Firmware version: 0.9.0
- Verified release image: 3,080 bytes flash and 300 bytes RAM

The latest measured image usage is recorded in `release/size.txt` after
each build. Generated `.bin`, `.hex`, and `.elf` files are placed in
`release` and are kept with the repository for factory/hardware testing.
