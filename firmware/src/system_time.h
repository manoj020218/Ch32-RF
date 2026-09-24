#ifndef SYSTEM_TIME_H
#define SYSTEM_TIME_H

#include <stdbool.h>
#include <stdint.h>

void system_time_init(void);
uint32_t system_time_ms(void);
uint32_t system_time_ticks(void);
bool time_reached(uint32_t now, uint32_t deadline);

#endif
