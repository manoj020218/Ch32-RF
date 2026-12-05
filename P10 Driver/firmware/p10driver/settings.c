#include "ch32fun.h"
#include <stddef.h>
#include <string.h>
#include "settings.h"
#include "link.h"
#include "p10.h"

#define PAGE_ADDR 0x0800F700u   // last 256 B page of the 62 KB flash
#define MAGIC 0x5031u           // "P1"
#define VERSION 1

typedef struct {
	uint16_t magic;
	uint8_t version, size;
	settings_t s;
	uint16_t pad;
	uint16_t crc;               // CRC-16/CCITT over everything before it
} record_t;                     // 12 bytes = 3 words

settings_t cfg;

void settings_defaults(void)
{
	cfg.address = 1;
	cfg.tiles = 1;
	cfg.brightness = 100;               // indoor default (was 200); the app can raise it
	cfg.idle_mode = 1;
}

static int valid(const settings_t *s)
{
	return s->address >= 1 && s->address <= 247 && s->tiles >= 1 && s->tiles <= P10_MAX_TILES &&
	       s->idle_mode <= 2;
}

int settings_load(void)
{
	const record_t *r = (const record_t *)PAGE_ADDR;
	if (r->magic == MAGIC && r->version == VERSION && r->size == sizeof(settings_t) &&
	    r->crc == crc16_ccitt((const uint8_t *)r, offsetof(record_t, crc), 0xFFFF) && valid(&r->s)) {
		cfg = r->s;
		return 1;
	}
	settings_defaults();
	return 0;
}

int settings_save(void)
{
	record_t r;
	memset(&r, 0xFF, sizeof r);
	r.magic = MAGIC;
	r.version = VERSION;
	r.size = sizeof(settings_t);
	r.s = cfg;
	r.crc = crc16_ccitt((const uint8_t *)&r, offsetof(record_t, crc), 0xFFFF);
	if (!memcmp((const void *)PAGE_ADDR, &r, sizeof r)) return 1;   // nothing changed

	p10_blank(1);                       // a short dark moment instead of one bright row

	FLASH->KEYR = FLASH_KEY1;
	FLASH->KEYR = FLASH_KEY2;
	FLASH->MODEKEYR = FLASH_KEY1;
	FLASH->MODEKEYR = FLASH_KEY2;

	FLASH->CTLR = CR_PAGE_ER;           // fast 256-byte page erase
	FLASH->ADDR = PAGE_ADDR;
	FLASH->CTLR = CR_STRT_Set | CR_PAGE_ER;
	while (FLASH->STATR & FLASH_STATR_BSY) {}

	FLASH->CTLR = CR_PAGE_PG;           // fast page program via the buffer
	FLASH->CTLR = CR_BUF_RST | CR_PAGE_PG;
	FLASH->ADDR = PAGE_ADDR;
	while (FLASH->STATR & FLASH_STATR_BSY) {}
	const uint32_t *w = (const uint32_t *)&r;
	volatile uint32_t *dst = (volatile uint32_t *)PAGE_ADDR;
	for (unsigned i = 0; i < sizeof r / 4; i++) {
		dst[i] = w[i];
		FLASH->CTLR = CR_PAGE_PG | FLASH_CTLR_BUF_LOAD;
		while (FLASH->STATR & FLASH_STATR_BSY) {}
	}
	FLASH->CTLR = CR_PAGE_PG | CR_STRT_Set;
	while (FLASH->STATR & FLASH_STATR_BSY) {}
	FLASH->CTLR = FLASH_CTLR_LOCK | FLASH_CTLR_FLOCK;

	p10_blank(0);
	return !memcmp((const void *)PAGE_ADDR, &r, sizeof r);
}
