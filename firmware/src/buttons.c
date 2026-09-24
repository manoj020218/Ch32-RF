#include "buttons.h"

#include "config.h"

void button_init(button_state_t *state, bool pressed, uint32_t now_ms)
{
    state->stable_pressed = pressed;
    state->sampled_pressed = pressed;
    state->sample_changed_ms = now_ms;
    state->pressed_at_ms = now_ms;
}

button_event_t button_update(button_state_t *state,
                             bool pressed,
                             uint32_t now_ms,
                             uint32_t *held_ms)
{
    if (pressed != state->sampled_pressed) {
        state->sampled_pressed = pressed;
        state->sample_changed_ms = now_ms;
    }

    if ((state->sampled_pressed == state->stable_pressed) ||
        ((uint32_t)(now_ms - state->sample_changed_ms) < BUTTON_DEBOUNCE_MS)) {
        return BUTTON_EVENT_NONE;
    }

    state->stable_pressed = state->sampled_pressed;
    if (state->stable_pressed) {
        state->pressed_at_ms = now_ms;
        return BUTTON_EVENT_PRESSED;
    }

    *held_ms = now_ms - state->pressed_at_ms;
    return BUTTON_EVENT_RELEASED;
}

learn_action_t learn_button_classify(uint32_t held_ms)
{
    if (held_ms < BUTTON_MIN_PRESS_MS) {
        return LEARN_ACTION_NONE;
    }
    if (held_ms < LEARN_LONG_PRESS_MS) {
        return LEARN_ACTION_SHORT;
    }
    if (held_ms < LEARN_ERASE_PRESS_MS) {
        return LEARN_ACTION_DELAY_CONFIG;
    }
    return LEARN_ACTION_ERASE_ALL;
}
