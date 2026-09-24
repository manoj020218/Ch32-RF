#include "test.h"

#include <stdint.h>

#include "config.h"
#include "storage.h"

bool test_storage(void)
{
    storage_record_t record;
    storage_record_t corrupt;
    uint8_t index;

    TEST_CHECK(sizeof(record) == STORAGE_SLOT_BYTES);
    storage_defaults(&record);
    TEST_CHECK(storage_validate(&record));
    TEST_CHECK(record.remote_count == 0u);
    TEST_CHECK(record.pulse_index == RELAY_PULSE_DEFAULT_INDEX);

    TEST_CHECK(storage_add_remote(&record, 0x123456u));
    TEST_CHECK(!storage_add_remote(&record, 0x123456u));
    TEST_CHECK(storage_has_remote(&record, 0x123456u));
    for (index = 1u; index < STORAGE_MAX_REMOTES; ++index) {
        TEST_CHECK(storage_add_remote(&record, (uint32_t)index));
    }
    TEST_CHECK(!storage_add_remote(&record, 0xABCDEFu));
    TEST_CHECK(storage_validate(&record));

    corrupt = record;
    corrupt.remotes[0] ^= 1u;
    TEST_CHECK(!storage_validate(&corrupt));
    TEST_CHECK(storage_set_pulse_index(&record, 5u));
    TEST_CHECK(!storage_set_pulse_index(&record, 5u));
    TEST_CHECK(!storage_set_pulse_index(&record, RELAY_PULSE_OPTION_COUNT));
    TEST_CHECK(storage_erase_remotes(&record));
    TEST_CHECK(!storage_erase_remotes(&record));
    TEST_CHECK(storage_validate(&record));
    return true;
}
