#include "rf_decoder.h"

#include "config.h"

static bool short_pulse(uint16_t width_us)
{
    return (width_us >= RF_SHORT_MIN_US) &&
           (width_us <= RF_SHORT_MAX_US);
}

static bool sync_pair(uint16_t high_us, uint16_t low_us)
{
    return short_pulse(high_us) &&
           (low_us >= RF_SYNC_LOW_MIN_US) &&
           (low_us <= RF_SYNC_LOW_MAX_US);
}

static bool classify_bit(uint16_t high_us, uint16_t low_us, bool *bit)
{
    uint16_t short_us = high_us < low_us ? high_us : low_us;
    uint16_t long_us = high_us < low_us ? low_us : high_us;
    uint32_t scaled_long = (uint32_t)long_us * 10u;

    if (!short_pulse(short_us) ||
        (scaled_long < ((uint32_t)short_us * RF_LONG_RATIO_MIN_X10)) ||
        (scaled_long > ((uint32_t)short_us * RF_LONG_RATIO_MAX_X10))) {
        return false;
    }

    *bit = high_us > low_us;
    return true;
}

void rf_decoder_init(rf_decoder_t *decoder)
{
    rf_decoder_reset(decoder);
    decoder->high_us = 0u;
    decoder->have_high = false;
}

void rf_decoder_reset(rf_decoder_t *decoder)
{
    decoder->code = 0u;
    decoder->bit_count = 0u;
    decoder->collecting = false;
}

bool rf_decoder_feed(rf_decoder_t *decoder,
                     bool level_after_edge,
                     uint16_t duration_us,
                     uint32_t *frame)
{
    bool produced = false;

    if (!level_after_edge) {
        decoder->high_us = duration_us;
        decoder->have_high = true;
        return false;
    }
    if (!decoder->have_high) {
        return false;
    }

    decoder->have_high = false;
    if (sync_pair(decoder->high_us, duration_us)) {
        if (decoder->collecting && (decoder->bit_count == RF_FRAME_BITS)) {
            *frame = decoder->code;
            produced = true;
        }
        decoder->code = 0u;
        decoder->bit_count = 0u;
        decoder->collecting = true;
        return produced;
    }

    if (decoder->collecting) {
        bool bit;
        if (!classify_bit(decoder->high_us, duration_us, &bit) ||
            (decoder->bit_count >= RF_FRAME_BITS)) {
            rf_decoder_reset(decoder);
            return false;
        }
        decoder->code = (decoder->code << 1u) | (bit ? 1u : 0u);
        ++decoder->bit_count;
    }
    return false;
}
