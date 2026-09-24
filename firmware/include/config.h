#ifndef CONFIG_H
#define CONFIG_H

#define FIRMWARE_VERSION_MAJOR 0u
#define FIRMWARE_VERSION_MINOR 9u
#define FIRMWARE_VERSION_PATCH 0u

#ifndef CONFIG_DEBUG
#define CONFIG_DEBUG                0
#endif

#define SYSTEM_TICK_HZ              6000000u
#define SYSTEM_TICKS_PER_MS         (SYSTEM_TICK_HZ / 1000u)

#define BUTTON_DEBOUNCE_MS          30u
#define BUTTON_MIN_PRESS_MS         50u
#define LEARN_LONG_PRESS_MS         4000u
#define LEARN_ERASE_PRESS_MS        10000u
#define LEARN_TIMEOUT_MS            15000u
#define DELAY_CONFIG_TIMEOUT_MS     5000u

#define RF_FRAME_BITS               24u
#define RF_REPEAT_REQUIRED          3u
#define RF_REPEAT_MAX_GAP_MS        120u
#define RF_RELEASE_TIMEOUT_MS       250u
#define RF_SHORT_MIN_US             150u
#define RF_SHORT_MAX_US             800u
#define RF_LONG_RATIO_MIN_X10       20u
#define RF_LONG_RATIO_MAX_X10       55u
#define RF_SYNC_LOW_MIN_US          5000u
#define RF_SYNC_LOW_MAX_US          20000u

#define RELAY_PULSE_DEFAULT_INDEX   1u
#define RELAY_PULSE_OPTION_COUNT    6u

#define STORAGE_MAX_REMOTES         10u
#define STORAGE_SCHEMA_VERSION      1u
#define STORAGE_MAGIC               0x52463433u
#define STORAGE_SLOT_A_ADDRESS      0x08003F80u
#define STORAGE_SLOT_B_ADDRESS      0x08003FC0u
#define STORAGE_SLOT_BYTES          64u

#define WATCHDOG_RELOAD             2000u

#endif
