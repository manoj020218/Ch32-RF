#!/usr/bin/env bash
# Build / flash / log the CH32V006 p10test test (Git Bash on Windows).
#   ./build.sh          build p10test.bin
#   ./build.sh flash    build and write it with the WCH-LinkE (must be in RISC-V mode)
#   ./build.sh log      show the chip's printf output (Ctrl+C to stop)
set -euo pipefail
cd "$(dirname "$0")"
TOOLS="../../tools"
GCC_BIN="$(cd "$TOOLS" && pwd)/$(cd "$TOOLS" && ls -d xpack-riscv-none-elf-gcc-*)/bin"
LINK="$TOOLS/ch32fun/minichlink/minichlink.exe"
export PATH="$GCC_BIN:/c/ProgramData/mingw64/mingw64/bin:$PATH"

mingw32-make PREFIX=riscv-none-elf p10test.bin
riscv-none-elf-size p10test.elf

case "${1:-}" in
  flash) "$LINK" -w p10test.bin flash -b ;;
  log)   "$LINK" -T ;;
esac
