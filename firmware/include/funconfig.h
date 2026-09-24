#ifndef FUNCONFIG_H
#define FUNCONFIG_H

#include "config.h"

#define FUNCONF_USE_HSI              1
#define FUNCONF_USE_HSE              0
#define FUNCONF_USE_PLL              1
#define FUNCONF_SYSTEM_CORE_CLOCK    48000000
#define FUNCONF_USE_DEBUGPRINTF      CONFIG_DEBUG
#define FUNCONF_NULL_PRINTF          (!CONFIG_DEBUG)
#define FUNCONF_SYSTICK_USE_HCLK     0
#define FUNCONF_USE_UARTPRINTF       0
#define FUNCONF_USE_USBPRINTF        0
#define FUNCONF_CUSTOM_MTVEC         0
#define FUNCONF_HSE_BYPASS           0

#endif
