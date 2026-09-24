#ifndef REMOTE_H
#define REMOTE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t candidate;
    uint32_t last_frame_ms;
    uint8_t repeat_count;
    bool have_candidate;
} rf_repeat_t;

typedef struct {
    uint32_t active_code;
    uint32_t last_seen_ms;
    bool active;
    bool suppress_release;
} remote_release_t;

void rf_repeat_init(rf_repeat_t *state);
bool rf_repeat_push(rf_repeat_t *state, uint32_t code, uint32_t now_ms);
void remote_release_init(remote_release_t *state);
void remote_release_seen(remote_release_t *state,
                         uint32_t code,
                         uint32_t now_ms);
void remote_release_suppress_current(remote_release_t *state);
bool remote_release_poll(remote_release_t *state, uint32_t now_ms);

#endif
