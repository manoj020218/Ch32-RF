#ifndef RF_CAPTURE_H
#define RF_CAPTURE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t duration_ticks;
    bool level_after_edge;
} rf_pulse_t;

void rf_capture_init(void);
bool rf_capture_pop(rf_pulse_t *pulse);
bool rf_capture_take_overflow(void);

#endif
