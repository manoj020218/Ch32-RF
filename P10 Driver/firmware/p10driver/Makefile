# CH32V006F8P6 P10 driver (display core + demo) - ch32fun build.
# Build: ./build.sh   Flash: ./build.sh flash   Log: ./build.sh log
# Relative paths on purpose: the project path contains spaces.

all : p10driver.bin

TARGET:=p10driver
TARGET_MCU:=CH32V006
TARGET_MCU_PACKAGE:=CH32V006F8P6
ADDITIONAL_C_FILES:=p10.c font.c link.c settings.c
# Linked at 0x1000, after the 4 KB bootloader (../bootloader). Flash both with
# ../../tools/make_full_image.py; updates then go through the C3.
LINKER_SCRIPT:=app.ld

include ../../tools/ch32fun/ch32fun/ch32fun.mk

clean : cv_clean
