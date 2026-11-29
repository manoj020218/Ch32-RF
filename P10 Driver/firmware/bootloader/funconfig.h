#ifndef _FUNCONFIG_H
#define _FUNCONFIG_H

// ch32fun settings for this project (full list in tools/ch32fun/ch32fun/ch32fun.h).
// Chip is selected in the Makefile (TARGET_MCU / TARGET_MCU_PACKAGE).

#define FUNCONF_USE_DEBUGPRINTF 0  // bootloader: no printf (keeps it under 4 KB)

#endif
