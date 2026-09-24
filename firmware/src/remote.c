#include "remote.h"

#include "config.h"

void rf_repeat_init(rf_repeat_t *state)
{
    state->candidate = 0u;
    state->last_frame_ms = 0u;
    state->repeat_count = 0u;
    state->have_candidate = false;
}

bool rf_repeat_push(rf_repeat_t *state, uint32_t code, uint32_t now_ms)
{
    bool same = state->have_candidate &&
                (state->candidate == code) &&
                ((uint32_t)(now_ms - state->last_frame_ms) <=
                 RF_REPEAT_MAX_GAP_MS);

    if (!same) {
        state->candidate = code;
        state->repeat_count = 1u;
        state->have_candidate = true;
    } else if (state->repeat_count < UINT8_MAX) {
        ++state->repeat_count;
    }
    state->last_frame_ms = now_ms;
    return state->repeat_count >= RF_REPEAT_REQUIRED;
}

void remote_release_init(remote_release_t *state)
{
    state->active_code = 0u;
    state->last_seen_ms = 0u;
    state->active = false;
    state->suppress_release = false;
}

void remote_release_seen(remote_release_t *state,
                         uint32_t code,
                         uint32_t now_ms)
{
    if (!state->active) {
        state->active = true;
        state->active_code = code;
        state->last_seen_ms = now_ms;
    } else if (state->active_code == code) {
        state->last_seen_ms = now_ms;
    }
}

void remote_release_suppress_current(remote_release_t *state)
{
    if (state->active) {
        state->suppress_release = true;
    }
}

bool remote_release_poll(remote_release_t *state, uint32_t now_ms)
{
    if (state->active &&
        ((uint32_t)(now_ms - state->last_seen_ms) >= RF_RELEASE_TIMEOUT_MS)) {
        state->active = false;
        if (state->suppress_release) {
            state->suppress_release = false;
            return false;
        }
        return true;
    }
    return false;
}
