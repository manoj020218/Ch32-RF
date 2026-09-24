#include "storage.h"

#include <string.h>

#include "ch32fun.h"

static int8_t g_active_slot = -1;

static const storage_record_t *slot_address(uint8_t slot)
{
    uintptr_t address = slot == 0u ? STORAGE_SLOT_A_ADDRESS
                                   : STORAGE_SLOT_B_ADDRESS;
    return (const storage_record_t *)address;
}

static bool sequence_newer(uint32_t left, uint32_t right)
{
    return (int32_t)(left - right) > 0;
}

void storage_load(storage_record_t *record)
{
    const storage_record_t *slot_a = slot_address(0u);
    const storage_record_t *slot_b = slot_address(1u);
    bool valid_a = storage_validate(slot_a);
    bool valid_b = storage_validate(slot_b);

    if (valid_a && (!valid_b || sequence_newer(slot_a->sequence,
                                                slot_b->sequence))) {
        memcpy(record, slot_a, sizeof(*record));
        g_active_slot = 0;
    } else if (valid_b) {
        memcpy(record, slot_b, sizeof(*record));
        g_active_slot = 1;
    } else {
        storage_defaults(record);
        g_active_slot = -1;
    }
}

static void flash_unlock(void)
{
    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;
    FLASH->MODEKEYR = FLASH_KEY1;
    FLASH->MODEKEYR = FLASH_KEY2;
}

static bool flash_write_page(uint32_t address, const storage_record_t *record)
{
    volatile uint32_t *destination = (volatile uint32_t *)(uintptr_t)address;
    const uint32_t *source = (const uint32_t *)record;
    uint8_t index;

    flash_unlock();
    if ((FLASH->CTLR & (FLASH_CTLR_LOCK | FLASH_CTLR_FLOCK)) != 0u) {
        return false;
    }

    FLASH->CTLR = CR_PAGE_ER;
    FLASH->ADDR = address;
    FLASH->CTLR = CR_STRT_Set | CR_PAGE_ER;
    while ((FLASH->STATR & FLASH_STATR_BSY) != 0u) {
    }
    if ((FLASH->STATR & FLASH_STATR_WRPRTERR) != 0u) {
        FLASH->CTLR = CR_LOCK_Set;
        return false;
    }

    FLASH->CTLR = CR_PAGE_PG;
    FLASH->CTLR = CR_BUF_RST | CR_PAGE_PG;
    FLASH->ADDR = address;
    while ((FLASH->STATR & FLASH_STATR_BSY) != 0u) {
    }

    for (index = 0u; index < (STORAGE_SLOT_BYTES / 4u); ++index) {
        destination[index] = source[index];
        FLASH->CTLR = CR_PAGE_PG | FLASH_CTLR_BUF_LOAD;
        while ((FLASH->STATR & FLASH_STATR_BSY) != 0u) {
        }
    }
    FLASH->CTLR = CR_PAGE_PG | CR_STRT_Set;
    while ((FLASH->STATR & FLASH_STATR_BSY) != 0u) {
    }
    FLASH->CTLR = CR_LOCK_Set;
    return storage_validate((const storage_record_t *)(uintptr_t)address) &&
           (memcmp((const void *)(uintptr_t)address,
                   record,
                   sizeof(*record)) == 0);
}

bool storage_commit(storage_record_t *record)
{
    storage_record_t pending = *record;
    uint8_t destination = g_active_slot == 0 ? 1u : 0u;
    bool success;

    ++pending.sequence;
    storage_finalize(&pending);
    __disable_irq();
    success = flash_write_page(destination == 0u ? STORAGE_SLOT_A_ADDRESS
                                                : STORAGE_SLOT_B_ADDRESS,
                               &pending);
    __enable_irq();
    if (success) {
        *record = pending;
        g_active_slot = (int8_t)destination;
    }
    return success;
}
