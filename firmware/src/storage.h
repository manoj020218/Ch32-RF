#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

typedef struct {
    uint32_t magic;
    uint32_t sequence;
    uint16_t version;
    uint8_t remote_count;
    uint8_t pulse_index;
    uint32_t remotes[STORAGE_MAX_REMOTES];
    uint32_t reserved[2];
    uint32_t crc32;
} storage_record_t;

void storage_defaults(storage_record_t *record);
uint32_t storage_crc32(const void *data, uint32_t length);
bool storage_validate(const storage_record_t *record);
void storage_finalize(storage_record_t *record);
bool storage_has_remote(const storage_record_t *record, uint32_t code);
bool storage_add_remote(storage_record_t *record, uint32_t code);
bool storage_erase_remotes(storage_record_t *record);
bool storage_set_pulse_index(storage_record_t *record, uint8_t index);

void storage_load(storage_record_t *record);
bool storage_commit(storage_record_t *record);

#endif
