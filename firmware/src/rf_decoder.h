#ifndef RF_DECODER_H
#define RF_DECODER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t code;
    uint16_t high_us;
    uint8_t bit_count;
    bool have_high;
    bool collecting;
} rf_decoder_t;

void rf_decoder_init(rf_decoder_t *decoder);
void rf_decoder_reset(rf_decoder_t *decoder);
bool rf_decoder_feed(rf_decoder_t *decoder,
                     bool level_after_edge,
                     uint16_t duration_us,
                     uint32_t *frame);

#endif
