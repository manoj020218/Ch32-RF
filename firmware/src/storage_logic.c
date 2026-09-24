#include "storage.h"

#include <stddef.h>

typedef char storage_record_must_be_64_bytes[
    sizeof(storage_record_t) == STORAGE_SLOT_BYTES ? 1 : -1];

void storage_defaults(storage_record_t *record)
{
    uint8_t index;
    record->magic = STORAGE_MAGIC;
    record->sequence = 0u;
    record->version = STORAGE_SCHEMA_VERSION;
    record->remote_count = 0u;
    record->pulse_index = RELAY_PULSE_DEFAULT_INDEX;
    for (index = 0u; index < STORAGE_MAX_REMOTES; ++index) {
        record->remotes[index] = 0u;
    }
    record->reserved[0] = 0u;
    record->reserved[1] = 0u;
    storage_finalize(record);
}

uint32_t storage_crc32(const void *data, uint32_t length)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = UINT32_MAX;
    uint32_t index;
    uint8_t bit;

    for (index = 0u; index < length; ++index) {
        crc ^= bytes[index];
        for (bit = 0u; bit < 8u; ++bit) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

bool storage_validate(const storage_record_t *record)
{
    uint32_t expected;
    if ((record->magic != STORAGE_MAGIC) ||
        (record->version != STORAGE_SCHEMA_VERSION) ||
        (record->remote_count > STORAGE_MAX_REMOTES) ||
        (record->pulse_index >= RELAY_PULSE_OPTION_COUNT)) {
        return false;
    }
    expected = storage_crc32(record, (uint32_t)offsetof(storage_record_t, crc32));
    return expected == record->crc32;
}

void storage_finalize(storage_record_t *record)
{
    record->crc32 = storage_crc32(record,
                                  (uint32_t)offsetof(storage_record_t, crc32));
}

bool storage_has_remote(const storage_record_t *record, uint32_t code)
{
    uint8_t index;
    for (index = 0u; index < record->remote_count; ++index) {
        if (record->remotes[index] == code) {
            return true;
        }
    }
    return false;
}

bool storage_add_remote(storage_record_t *record, uint32_t code)
{
    if (storage_has_remote(record, code) ||
        (record->remote_count >= STORAGE_MAX_REMOTES)) {
        return false;
    }
    record->remotes[record->remote_count] = code;
    ++record->remote_count;
    storage_finalize(record);
    return true;
}

bool storage_erase_remotes(storage_record_t *record)
{
    uint8_t index;
    if (record->remote_count == 0u) {
        return false;
    }
    record->remote_count = 0u;
    for (index = 0u; index < STORAGE_MAX_REMOTES; ++index) {
        record->remotes[index] = 0u;
    }
    storage_finalize(record);
    return true;
}

bool storage_set_pulse_index(storage_record_t *record, uint8_t index)
{
    if ((index >= RELAY_PULSE_OPTION_COUNT) ||
        (record->pulse_index == index)) {
        return false;
    }
    record->pulse_index = index;
    storage_finalize(record);
    return true;
}
