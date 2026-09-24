#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool active;
    uint32_t pulse_ms;
    uint32_t deadline_ms;
} relay_state_t;

void relay_init(relay_state_t *state, uint32_t pulse_ms);
bool relay_trigger(relay_state_t *state, uint32_t now_ms);
bool relay_update(relay_state_t *state, uint32_t now_ms);

#endif
