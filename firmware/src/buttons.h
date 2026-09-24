#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_PRESSED,
    BUTTON_EVENT_RELEASED
} button_event_t;

typedef enum {
    LEARN_ACTION_NONE = 0,
    LEARN_ACTION_SHORT,
    LEARN_ACTION_DELAY_CONFIG,
    LEARN_ACTION_ERASE_ALL
} learn_action_t;

typedef struct {
    bool stable_pressed;
    bool sampled_pressed;
    uint32_t sample_changed_ms;
    uint32_t pressed_at_ms;
} button_state_t;

void button_init(button_state_t *state, bool pressed, uint32_t now_ms);
button_event_t button_update(button_state_t *state,
                             bool pressed,
                             uint32_t now_ms,
                             uint32_t *held_ms);
learn_action_t learn_button_classify(uint32_t held_ms);

#endif
