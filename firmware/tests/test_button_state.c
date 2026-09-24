#include "test.h"

#include <stdint.h>

#include "buttons.h"
#include "config.h"

bool test_buttons(void)
{
    button_state_t button;
    uint32_t held = 0u;

    button_init(&button, false, 0u);
    TEST_CHECK(button_update(&button, true, 10u, &held) == BUTTON_EVENT_NONE);
    TEST_CHECK(button_update(&button, false, 20u, &held) == BUTTON_EVENT_NONE);
    TEST_CHECK(button_update(&button, true, 30u, &held) == BUTTON_EVENT_NONE);
    TEST_CHECK(button_update(&button, true, 60u, &held) == BUTTON_EVENT_PRESSED);
    TEST_CHECK(button_update(&button, false, 100u, &held) == BUTTON_EVENT_NONE);
    TEST_CHECK(button_update(&button, false, 130u, &held) == BUTTON_EVENT_RELEASED);
    TEST_CHECK(held == 70u);
    TEST_CHECK(button_update(&button, false, 200u, &held) == BUTTON_EVENT_NONE);

    TEST_CHECK(learn_button_classify(BUTTON_MIN_PRESS_MS - 1u) ==
               LEARN_ACTION_NONE);
    TEST_CHECK(learn_button_classify(200u) == LEARN_ACTION_SHORT);
    TEST_CHECK(learn_button_classify(LEARN_LONG_PRESS_MS) ==
               LEARN_ACTION_DELAY_CONFIG);
    TEST_CHECK(learn_button_classify(LEARN_ERASE_PRESS_MS) ==
               LEARN_ACTION_ERASE_ALL);
    return true;
}
