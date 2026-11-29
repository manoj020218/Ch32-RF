# P10 driver bootloader (4 KB at 0x0000) - ch32fun build. See bootloader.c.
all : bootloader.bin

TARGET:=bootloader
TARGET_MCU:=CH32V006
TARGET_MCU_PACKAGE:=CH32V006F8P6
LINKER_SCRIPT:=bootloader.ld

include ../../tools/ch32fun/ch32fun/ch32fun.mk

clean : cv_clean
