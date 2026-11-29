// P10 driver board bootloader (CH32V006F8P6), 4 KB at the start of flash.
//
// Lets the C3 box replace the panel firmware over the normal serial link
// (USART1 PD5/PD6, 115200 8N1, RS485 DE on PD4) - no programmer, no taking the
// MCU out. Same frame as the app (PROJECT_MASTER.md section 6):
//   0x7E ver dst src seq cmd len_lo len_hi payload crc_lo crc_hi   (CRC-16/CCITT-FALSE)
//
// Flash map (62 KB):
//   0x0000-0x0FFF  this bootloader
//   0x1000-0xF5FF  panel app (linked at 0x1000, see ../p10driver/app.ld), max 58880 B
//   0xF600         "app OK" record: 'JBL1', size, CRC-32, ~CRC-32 (written last)
//   0xF700         panel settings (address, tiles, ...), never touched here
//
// Start-up: if the app is OK, listen for BL_HELLO (1.5 s after power-up, 300 ms after a
// software reset), else start the app. The C3 probes at its own start-up, so a board
// whose app does not run can always be reinstalled.
// No OK app (never installed, or an update was cut off): stay here and wait.
// The C3 enters with: RESET (0x1B, to the app) then BL_HELLO every 20 ms.
//
// Commands (reply = cmd | 0x80, first payload byte = status, 0 = OK):
//   0x2F BL_HELLO   -> 'B','L', version, app_ok, app_max u32, page u16
//   0x01 PING       -> status 4 = "in the bootloader" (+ the same data)
//   0x30 BL_ERASE   size u32           erase the OK record, then the app pages
//   0x31 BL_WRITE   offset u32 + 256 B program one page (offset multiple of 256)
//   0x32 BL_DONE    size u32, crc32 u32 check the app, write the OK record
//   0x33 BL_RUN     reply, then restart into the app
// Status: 1 bad request, 2 unknown command, 5 check failed (CRC / not erased).
#include "ch32fun.h"
#include <stdint.h>
#include <string.h>

#define BL_VERSION   2
#define APP_ADDR     0x08001000u
#define APP_MAX      (0x0800F600u - APP_ADDR)
#define OK_ADDR      0x0800F600u
#define SET_ADDR     0x0800F700u
#define OK_MAGIC     0x314C424Au     // "JBL1"
#define PAGE         256
#define WINDOW_MS    300             // after a software reset (C3 asked for it)
#define WINDOW_POR_MS 1500           // after power-up: the C3 needs ~1 s to start and ask
#define P_DE         PD4
#define P_OE         PC2             // panel OE: low = dark

static uint8_t my_addr = 1;
static uint8_t rx[8 + 4 + PAGE + 2 + 8];

static uint16_t crc16(const uint8_t *d, uint32_t n, uint16_t c)
{
	while (n--) {
		c ^= (uint16_t)(*d++) << 8;
		for (int i = 0; i < 8; i++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
	}
	return c;
}

static uint32_t crc32(const uint8_t *d, uint32_t n)
{
	uint32_t c = 0xFFFFFFFFu;
	while (n--) {
		c ^= *d++;
		for (int i = 0; i < 8; i++) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
	}
	return ~c;
}

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int app_ok(void)
{
	const uint32_t *r = (const uint32_t *)OK_ADDR;
	return r[0] == OK_MAGIC && r[1] >= 64 && r[1] <= APP_MAX && r[3] == ~r[2] &&
	       crc32((const uint8_t *)APP_ADDR, r[1]) == r[2];
}

// ---------- flash ----------
static void flash_unlock(void)
{
	FLASH->KEYR = FLASH_KEY1;
	FLASH->KEYR = FLASH_KEY2;
	FLASH->MODEKEYR = FLASH_KEY1;
	FLASH->MODEKEYR = FLASH_KEY2;
}
static void flash_lock(void) { FLASH->CTLR = FLASH_CTLR_LOCK | FLASH_CTLR_FLOCK; }
static void wait_busy(void) { while (FLASH->STATR & FLASH_STATR_BSY) {} }

static void page_erase(uint32_t addr)
{
	FLASH->CTLR = CR_PAGE_ER;
	FLASH->ADDR = addr;
	FLASH->CTLR = CR_STRT_Set | CR_PAGE_ER;
	wait_busy();
}

static void page_write(uint32_t addr, const uint8_t *src)   // 256 B, page already erased
{
	FLASH->CTLR = CR_PAGE_PG;
	FLASH->CTLR = CR_BUF_RST | CR_PAGE_PG;
	FLASH->ADDR = addr;
	wait_busy();
	volatile uint32_t *dst = (volatile uint32_t *)addr;
	for (int i = 0; i < PAGE / 4; i++) {
		uint32_t w;
		memcpy(&w, src + i * 4, 4);
		dst[i] = w;
		FLASH->CTLR = CR_PAGE_PG | FLASH_CTLR_BUF_LOAD;
		wait_busy();
	}
	FLASH->CTLR = CR_PAGE_PG | CR_STRT_Set;
	wait_busy();
}

// ---------- serial ----------
static void uart_init(void)
{
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1 | RCC_APB2Periph_AFIO;
	funPinMode(P_OE, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
	funDigitalWrite(P_OE, 0);                                  // panel dark while updating
	funPinMode(P_DE, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
	funDigitalWrite(P_DE, 0);
	funPinMode(PD5, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF);   // TX
	funPinMode(PD6, GPIO_CNF_IN_PUPD);                        // RX
	funDigitalWrite(PD6, 1);                                   // pull-up
	USART1->BRR = (FUNCONF_SYSTEM_CORE_CLOCK + 115200 / 2) / 115200;
	USART1->CTLR1 = USART_CTLR1_TE | USART_CTLR1_RE | USART_CTLR1_UE;
}

static void uart_put(uint8_t b)
{
	while (!(USART1->STATR & USART_STATR_TXE)) {}
	USART1->DATAR = b;
}

static void reply(uint8_t seq, uint8_t cmd, uint8_t status, const uint8_t *data, uint16_t n)
{
	uint8_t h[9] = { 0x7E, 1, 0, my_addr, seq, (uint8_t)(cmd | 0x80), (uint8_t)(n + 1), (uint8_t)((n + 1) >> 8), status };
	uint16_t c = crc16(h + 1, 8, 0xFFFF);
	c = crc16(data, n, c);
	Delay_Ms(2);                                               // let the master turn its line around
	funDigitalWrite(P_DE, 1);
	for (int i = 0; i < 9; i++) uart_put(h[i]);
	for (uint16_t i = 0; i < n; i++) uart_put(data[i]);
	uart_put((uint8_t)c);
	uart_put((uint8_t)(c >> 8));
	while (!(USART1->STATR & USART_STATR_TC)) {}
	funDigitalWrite(P_DE, 0);
}

// One frame for us, or 0 after timeout_ms (0 = wait forever). Returns payload length + 1.
static int get_frame(uint32_t timeout_ms)
{
	uint32_t start = SysTick->CNT, last = start;
	int got = 0;
	for (;;) {
		uint32_t now = SysTick->CNT;
		if (timeout_ms && now - start > timeout_ms * DELAY_MS_TIME) return 0;
		if (USART1->STATR & USART_STATR_ORE) (void)USART1->DATAR;
		if (!(USART1->STATR & USART_STATR_RXNE)) {
			if (got && now - last > 20 * DELAY_MS_TIME) got = 0;   // gap: drop the half frame
			continue;
		}
		uint8_t b = (uint8_t)USART1->DATAR;
		last = now;
		if (got == 0 && b != 0x7E) continue;
		rx[got++] = b;
		if (got < 8) continue;
		uint16_t n = rx[6] | rx[7] << 8;
		if (n > sizeof rx - 10) { got = 0; continue; }
		if (got < 8 + n + 2) continue;
		uint16_t c = rx[8 + n] | rx[9 + n] << 8;
		got = 0;
		if (c != crc16(rx + 1, 7 + n, 0xFFFF) || rx[1] != 1 || rx[2] != my_addr) continue;
		return n + 1;
	}
}

static void hello_data(uint8_t *d)
{
	d[0] = 'B'; d[1] = 'L'; d[2] = BL_VERSION; d[3] = (uint8_t)app_ok();
	uint32_t m = APP_MAX;
	memcpy(d + 4, &m, 4);
	d[8] = PAGE & 0xFF; d[9] = PAGE >> 8;
}

// Returns 1 when the app should start.
static int handle(void)
{
	uint8_t seq = rx[4], cmd = rx[5], *p = rx + 8;
	uint16_t n = rx[6] | rx[7] << 8;
	uint8_t d[10];
	switch (cmd) {
	case 0x2F: hello_data(d); reply(seq, cmd, 0, d, sizeof d); return 0;
	case 0x01: hello_data(d); reply(seq, cmd, 4, d, sizeof d); return 0;
	case 0x30: {
		uint32_t size = n >= 4 ? rd32(p) : 0;
		if (!size || size > APP_MAX) { reply(seq, cmd, 1, 0, 0); return 0; }
		flash_unlock();
		page_erase(OK_ADDR);                                   // not OK any more until BL_DONE
		for (uint32_t a = 0; a < size; a += PAGE) page_erase(APP_ADDR + a);
		flash_lock();
		reply(seq, cmd, 0, 0, 0);
		return 0;
	}
	case 0x31: {
		uint32_t off = n == 4 + PAGE ? rd32(p) : 1;
		if (off % PAGE || off + PAGE > APP_MAX) { reply(seq, cmd, 1, 0, 0); return 0; }
		const uint32_t *w = (const uint32_t *)(APP_ADDR + off);
		for (int i = 0; i < PAGE / 4; i++)
			if (w[i] != 0xFFFFFFFFu) { reply(seq, cmd, 5, 0, 0); return 0; }   // not erased
		flash_unlock();
		page_write(APP_ADDR + off, p + 4);
		flash_lock();
		reply(seq, cmd, memcmp((const void *)(APP_ADDR + off), p + 4, PAGE) ? 5 : 0, 0, 0);
		return 0;
	}
	case 0x32: {
		if (n != 8) { reply(seq, cmd, 1, 0, 0); return 0; }
		uint32_t size = rd32(p), crc = rd32(p + 4);
		if (!size || size > APP_MAX || crc32((const uint8_t *)APP_ADDR, size) != crc) { reply(seq, cmd, 5, 0, 0); return 0; }
		uint8_t rec[PAGE];
		memset(rec, 0xFF, sizeof rec);
		uint32_t r[4] = { OK_MAGIC, size, crc, ~crc };
		memcpy(rec, r, sizeof r);
		flash_unlock();
		page_erase(OK_ADDR);
		page_write(OK_ADDR, rec);
		flash_lock();
		reply(seq, cmd, app_ok() ? 0 : 5, 0, 0);
		return 0;
	}
	case 0x33:
		reply(seq, cmd, app_ok() ? 0 : 5, 0, 0);
		return app_ok();
	default:
		reply(seq, cmd, 2, 0, 0);
		return 0;
	}
}

static void start_app(void)
{
	while (!(USART1->STATR & USART_STATR_TC)) {}
	USART1->CTLR1 = 0;
	RCC->APB2PRSTR |= RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOC;
	RCC->APB2PRSTR &= ~(RCC_APB2Periph_USART1 | RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOC);
	SysTick->CTLR = 0;
	RCC->CFGR0 &= ~RCC_SW;                                     // back to HSI, PLL off: the app's
	while (RCC->CFGR0 & RCC_SWS) {}                            // SystemInit starts from reset state
	RCC->CTLR &= ~RCC_PLLON;
	// no interrupts until the app sets them up
	__asm__ volatile(".option push\n.option arch, +zicsr\ncsrw mstatus, zero\n.option pop");
	// Jump to the address the app is LINKED at (0x1000, the boot alias of 0x08001000):
	// its start-up code works out addresses from where it runs.
	((void (*)(void))(APP_ADDR - 0x08000000u))();
	for (;;) {}
}

int main(void)
{
	SystemInit();
	const uint8_t *s = (const uint8_t *)SET_ADDR;              // settings record: magic 'P1' at 0, address at 4
	if (s[0] == 0x31 && s[1] == 0x50 && s[4] >= 1 && s[4] <= 247) my_addr = s[4];
	uart_init();

	const uint32_t window = (RCC->RSTSCKR & RCC_PORRSTF) ? WINDOW_POR_MS : WINDOW_MS;
	RCC->RSTSCKR |= RCC_RMVF;
	if (app_ok()) {
		// Window: does the C3 want to update? (BL_HELLO to our address)
		uint32_t start = SysTick->CNT;
		int stay = 0;
		while (!stay && SysTick->CNT - start < window * DELAY_MS_TIME) {
			int left = (int)window - (int)((SysTick->CNT - start) / DELAY_MS_TIME);
			if (left < 1) break;
			if (get_frame((uint32_t)left) && rx[5] == 0x2F) { stay = 1; handle(); }
		}
		if (!stay) start_app();
	}
	for (;;) {
		if (get_frame(0) && handle()) start_app();
	}
}
