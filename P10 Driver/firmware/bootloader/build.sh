#!/usr/bin/env bash
# Build / flash / log the CH32V006 bootloader test (Git Bash on Windows).
#   ./build.sh          build bootloader.bin
#   ./build.sh flash    build and write it with the WCH-LinkE (must be in RISC-V mode)
#   ./build.sh log      show the chip's printf output (Ctrl+C to stop)
set -euo pipefail
cd "$(dirname "$0")"
TOOLS="../../tools"
GCC_BIN="$(cd "$TOOLS" && pwd)/$(cd "$TOOLS" && ls -d xpack-riscv-none-elf-gcc-*)/bin"
LINK="$TOOLS/ch32fun/minichlink/minichlink.exe"
export PATH="$GCC_BIN:/c/ProgramData/mingw64/mingw64/bin:$PATH"

mingw32-make PREFIX=riscv-none-elf bootloader.bin
riscv-none-elf-size bootloader.elf

case "${1:-}" in
  flash) "$LINK" -w bootloader.bin flash -b ;;
  log)   "$LINK" -T ;;
esac
