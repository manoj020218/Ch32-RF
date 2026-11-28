# CH32V006F8P6 p10test test - ch32fun build.
# Build:  ./build.sh        (sets PATH to the xPack GCC in ../../tools and runs make)
# Flash:  ./build.sh flash
# Log:    ./build.sh log    (debug printf over the SWIO programming wire)
#
# Paths are relative on purpose: "Ch32 RF PCB/P10 Driver" contains spaces,
# which make cannot handle in absolute paths.

all : p10test.bin

TARGET:=p10test
TARGET_MCU:=CH32V006
TARGET_MCU_PACKAGE:=CH32V006F8P6

include ../../tools/ch32fun/ch32fun/ch32fun.mk

clean : cv_clean
