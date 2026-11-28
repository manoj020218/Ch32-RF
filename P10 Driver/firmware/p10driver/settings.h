// Settings kept in the last 256-byte flash page (0x0800F700).
// Erase + write takes about 6 ms; the display blanks for that moment and any
// byte arriving on the link then is lost (the master just retries).
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdint.h>

typedef struct {
	uint8_t address;      // 1..247
	uint8_t tiles;        // 1..6
	uint8_t brightness;   // 0..255
	uint8_t idle_mode;    // 0 blank, 1 clock, 2 last content
} settings_t;

extern settings_t cfg;

int settings_load(void);      // 1 = read from flash, 0 = defaults used
void settings_defaults(void);
int settings_save(void);      // 1 = written and verified

#endif
