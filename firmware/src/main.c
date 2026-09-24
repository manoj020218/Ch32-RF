#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "buttons.h"
#include "ch32fun.h"
#include "config.h"
#include "debug.h"
#include "relay.h"
#include "remote.h"
#include "rf_capture.h"
#include "rf_decoder.h"
#include "storage.h"
#include "system_time.h"
#include "watchdog.h"
typedef enum {
    APP_MODE_NORMAL = 0,
    APP_MODE_LEARN,
    APP_MODE_DELAY_CONFIG
} app_mode_t;

static const uint16_t g_pulse_options_ms[RELAY_PULSE_OPTION_COUNT] = {
    200u, 500u, 1000u, 2000u, 5000u, 10000u
};

static storage_record_t g_storage;
static button_state_t g_learn_button;
static button_state_t g_manual_button;
static relay_state_t g_relay;
static rf_decoder_t g_decoder;
static rf_repeat_t g_repeat;
static remote_release_t g_remote_release;
static app_mode_t g_mode;
static uint32_t g_mode_deadline_ms;
static bool g_delay_dirty;

static void trigger_relay(uint32_t now_ms)
{
    if (relay_trigger(&g_relay, now_ms)) {
        board_relay_set(true);
    }
}

static void normal_mode(void)
{
    g_mode = APP_MODE_NORMAL;
    g_delay_dirty = false;
    remote_release_init(&g_remote_release);
}

static void handle_learn_action(learn_action_t action, uint32_t now_ms)
{
    if (action == LEARN_ACTION_ERASE_ALL) {
        if (storage_erase_remotes(&g_storage)) {
            (void)storage_commit(&g_storage);
        }
        DEBUG_EVENT("erase-all");
        normal_mode();
    } else if (action == LEARN_ACTION_DELAY_CONFIG) {
        g_mode = APP_MODE_DELAY_CONFIG;
        g_mode_deadline_ms = now_ms + DELAY_CONFIG_TIMEOUT_MS;
        g_delay_dirty = false;
        remote_release_init(&g_remote_release);
        DEBUG_EVENT("delay-config");
    } else if (action == LEARN_ACTION_SHORT) {
        if (g_mode == APP_MODE_DELAY_CONFIG) {
            uint8_t next = (uint8_t)(g_storage.pulse_index + 1u);
            if (next >= RELAY_PULSE_OPTION_COUNT) {
                next = 0u;
            }
            g_delay_dirty |= storage_set_pulse_index(&g_storage, next);
            g_relay.pulse_ms = g_pulse_options_ms[next];
            g_mode_deadline_ms = now_ms + DELAY_CONFIG_TIMEOUT_MS;
            DEBUG_EVENT("delay-next");
        } else if (g_mode == APP_MODE_LEARN) {
            normal_mode();
        } else {
            g_mode = APP_MODE_LEARN;
            g_mode_deadline_ms = now_ms + LEARN_TIMEOUT_MS;
            remote_release_init(&g_remote_release);
            DEBUG_EVENT("learn");
        }
    }
}

static void buttons_task(uint32_t now_ms)
{
    uint32_t held_ms = 0u;
    button_event_t event;

    event = button_update(&g_manual_button,
                          board_manual_pressed(),
                          now_ms,
                          &held_ms);
    if (event == BUTTON_EVENT_RELEASED) {
        trigger_relay(now_ms);
    }

    event = button_update(&g_learn_button,
                          board_learn_pressed(),
                          now_ms,
                          &held_ms);
    if (event == BUTTON_EVENT_RELEASED) {
        handle_learn_action(learn_button_classify(held_ms), now_ms);
    }
}

static void validated_frame(uint32_t code, uint32_t now_ms)
{
    DEBUG_FRAME(code);
    if (g_mode == APP_MODE_LEARN) {
        bool added = storage_add_remote(&g_storage, code);
        if (added) {
            (void)storage_commit(&g_storage);
        }
        DEBUG_EVENT(added ? "learned" : "known-or-full");
        normal_mode();
        remote_release_seen(&g_remote_release, code, now_ms);
        remote_release_suppress_current(&g_remote_release);
    } else if ((g_mode == APP_MODE_NORMAL) &&
               storage_has_remote(&g_storage, code)) {
        remote_release_seen(&g_remote_release, code, now_ms);
    }
}

static void rf_task(uint32_t now_ms)
{
    rf_pulse_t pulse;
    uint8_t budget = 16u;

    if (rf_capture_take_overflow()) {
        rf_decoder_init(&g_decoder);
        rf_repeat_init(&g_repeat);
    }

    while ((budget > 0u) && rf_capture_pop(&pulse)) {
        uint16_t duration_us = (uint16_t)(((uint32_t)pulse.duration_ticks + 3u) /
                                          (SYSTEM_TICK_HZ / 1000000u));
        uint32_t frame;
        if (rf_decoder_feed(&g_decoder,
                            pulse.level_after_edge,
                            duration_us,
                            &frame) &&
            rf_repeat_push(&g_repeat, frame, now_ms)) {
            validated_frame(frame, now_ms);
        }
        --budget;
    }
}

static void mode_task(uint32_t now_ms)
{
    if ((g_mode == APP_MODE_LEARN) && time_reached(now_ms, g_mode_deadline_ms)) {
        normal_mode();
    } else if ((g_mode == APP_MODE_DELAY_CONFIG) &&
               time_reached(now_ms, g_mode_deadline_ms)) {
        if (g_delay_dirty) {
            (void)storage_commit(&g_storage);
        }
        normal_mode();
    }
}

int main(void)
{
    uint32_t now_ms;

    SystemInit();
    board_init();
    board_relay_set(false);
    system_time_init();
    now_ms = system_time_ms();

    storage_load(&g_storage);
    button_init(&g_learn_button, board_learn_pressed(), now_ms);
    button_init(&g_manual_button, board_manual_pressed(), now_ms);
    relay_init(&g_relay, g_pulse_options_ms[g_storage.pulse_index]);
    rf_decoder_init(&g_decoder);
    rf_repeat_init(&g_repeat);
    remote_release_init(&g_remote_release);
    normal_mode();
    rf_capture_init();
    watchdog_init();

    for (;;) {
        now_ms = system_time_ms();
        buttons_task(now_ms);
        rf_task(now_ms);
        mode_task(now_ms);

        if ((g_mode == APP_MODE_NORMAL) &&
            remote_release_poll(&g_remote_release, now_ms)) {
            trigger_relay(now_ms);
        }
        if (relay_update(&g_relay, now_ms)) {
            board_relay_set(false);
        }
        watchdog_feed();
    }
}
