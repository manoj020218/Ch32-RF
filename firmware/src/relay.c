#include "relay.h"

static bool deadline_reached(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}

void relay_init(relay_state_t *state, uint32_t pulse_ms)
{
    state->active = false;
    state->pulse_ms = pulse_ms;
    state->deadline_ms = 0u;
}

bool relay_trigger(relay_state_t *state, uint32_t now_ms)
{
    bool changed = !state->active;
    state->active = true;
    state->deadline_ms = now_ms + state->pulse_ms;
    return changed;
}

bool relay_update(relay_state_t *state, uint32_t now_ms)
{
    if (state->active && deadline_reached(now_ms, state->deadline_ms)) {
        state->active = false;
        return true;
    }
    return false;
}
