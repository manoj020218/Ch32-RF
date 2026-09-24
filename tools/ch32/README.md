# Project-local CH32 toolchain

The setup script creates all downloaded state below `tools/ch32/`; it does not
use the broken/global PlatformIO package store.

## Audited host

- OS: Microsoft Windows 10.0.17763, x64
- PowerShell: 5.1.17763.316
- Python: 3.11.0 at `C:\Python311\python.exe`
- Git: 2.39.2.windows.1
- PlatformIO found globally: 6.1.19 (its global core directory has an ownership
  error, so it is not used by the scripts)
- CH32 compiler/flasher before setup: not installed

## Pinned components

| Component | Version / revision |
|---|---|
| PlatformIO Core | 6.1.19, installed in `tools/ch32/python` |
| platform-ch32v | `8cf3b51c0ee537756a04c28336f1466e03424020` (`platform.json` 1.1.0) |
| ch32fun framework | `72957fb697fe18c875f09126858c94c2590f9ae9` |
| GCC 12 CH32 RISC-V package | `d2836398c87fdc9832fd04026588c26da199b902` |
| minichlink Windows package | `16f6bb0b9eef991213bd2cecdcced4ec42897999` |
| wlink Windows package | `f8026506d5cab34a5bdb0f0f43938af42ef18309` |
| WCH OpenOCD package | `2.1100.260228` |

The installed cross compiler reports `riscv-wch-elf-gcc 12.2.0`; the packaged
WLink executable reports `wlink 0.1.2` while its distribution package is
versioned `0.23.260911`.

Git revisions were resolved on 2026-09-24. `platformio.ini` pins the same
identifiers, so rerunning setup does not silently move branch tips.
PlatformIO and all of its Python dependencies are pinned in
`tools/ch32/requirements.txt`.

## Install and inspect

```powershell
.\scripts\setup_toolchain.ps1
$env:PLATFORMIO_CORE_DIR = "$PWD\tools\ch32\platformio-core"
.\tools\ch32\python\Scripts\platformio.exe pkg list -e release
```

Downloaded/generated directories are ignored by Git. The scripts and pinned
manifest remain the reproducible source of truth.
