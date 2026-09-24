#include "test.h"

#include <stdint.h>

#include "remote.h"
#include "rf_decoder.h"

static bool pair(rf_decoder_t *decoder,
                 uint16_t high_us,
                 uint16_t low_us,
                 uint32_t *frame)
{
    (void)rf_decoder_feed(decoder, false, high_us, frame);
    return rf_decoder_feed(decoder, true, low_us, frame);
}

static bool send_frame(rf_decoder_t *decoder,
                       uint32_t code,
                       uint16_t unit_us,
                       uint32_t *frame)
{
    int bit;
    bool produced = pair(decoder, unit_us, (uint16_t)(unit_us * 31u), frame);
    for (bit = 23; bit >= 0; --bit) {
        bool one = ((code >> (unsigned)bit) & 1u) != 0u;
        produced |= pair(decoder,
                         one ? (uint16_t)(unit_us * 3u) : unit_us,
                         one ? unit_us : (uint16_t)(unit_us * 3u),
                         frame);
    }
    return produced;
}

bool test_rf_decoder(void)
{
    rf_decoder_t decoder;
    rf_repeat_t repeat;
    uint32_t frame = 0u;
    const uint32_t code = 0x00A53C7Du;

    rf_decoder_init(&decoder);
    TEST_CHECK(!send_frame(&decoder, code, 280u, &frame));
    TEST_CHECK(send_frame(&decoder, code, 420u, &frame));
    TEST_CHECK(frame == (code & 0x00FFFFFFu));

    rf_decoder_init(&decoder);
    TEST_CHECK(!pair(&decoder, 300u, 9300u, &frame));
    TEST_CHECK(!pair(&decoder, 300u, 350u, &frame));
    TEST_CHECK(!send_frame(&decoder, code, 350u, &frame));

    rf_repeat_init(&repeat);
    TEST_CHECK(!rf_repeat_push(&repeat, code, 10u));
    TEST_CHECK(!rf_repeat_push(&repeat, code, 40u));
    TEST_CHECK(rf_repeat_push(&repeat, code, 70u));
    TEST_CHECK(!rf_repeat_push(&repeat, code ^ 1u, 80u));
    TEST_CHECK(!rf_repeat_push(&repeat, code, 300u));
    return true;
}
