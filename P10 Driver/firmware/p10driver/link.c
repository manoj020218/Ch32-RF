#include "ch32fun.h"
#include "link.h"
#include "p10.h"

#define P_DE PD4               // RS485 DE/RE: high = send
#define BAUD 115200
#define GAP_MS 20              // silence inside a frame longer than this = abort
#define RING 256
#define REPLY_MAX 64

static volatile uint8_t ring[RING];
static volatile uint16_t r_head, r_tail;
static volatile uint32_t overruns;

static uint8_t frame[7 + LINK_MAX_PAYLOAD + 2];   // ver..crc (without the 0x7E)
static uint16_t got, need;
static uint8_t hunting = 1;
static uint32_t last_byte_ms;

static uint8_t my_addr;
static link_handler_t on_frame;
static link_stats_t st;

uint16_t crc16_ccitt(const uint8_t *d, uint32_t n, uint16_t crc)
{
	while (n--) {
		crc ^= (uint16_t)(*d++) << 8;
		for (int i = 0; i < 8; i++)
			crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
	}
	return crc;
}

void USART1_IRQHandler(void) __attribute__((interrupt));
void USART1_IRQHandler(void)
{
	uint32_t s = USART1->STATR;
	if (s & USART_STATR_ORE) overruns++;
	if (s & (USART_STATR_RXNE | USART_STATR_ORE)) {
		uint8_t b = USART1->DATAR;      // reading DATAR also clears ORE
		uint16_t n = (r_head + 1) % RING;
		if (n != r_tail) { ring[r_head] = b; r_head = n; }
		else overruns++;
	}
}

void link_init(uint8_t address, link_handler_t handler)
{
	my_addr = address;
	on_frame = handler;
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1 | RCC_APB2Periph_AFIO;
	funPinMode(P_DE, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
	funDigitalWrite(P_DE, 0);
	funPinMode(PD5, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP_AF);   // TX
	funPinMode(PD6, GPIO_CNF_IN_PUPD);                       // RX, pull-up
	funDigitalWrite(PD6, 1);
	USART1->BRR = (FUNCONF_SYSTEM_CORE_CLOCK + BAUD / 2) / BAUD;
	USART1->CTLR1 = USART_CTLR1_TE | USART_CTLR1_RE | USART_CTLR1_RXNEIE | USART_CTLR1_UE;
	NVIC_EnableIRQ(USART1_IRQn);
}

void link_set_address(uint8_t a) { my_addr = a; }
uint32_t link_quiet_ms(void) { return r_tail != r_head ? 0 : p10_millis() - last_byte_ms; }
const link_stats_t *link_stats(void) { st.overrun = overruns; return &st; }

static void tx(const uint8_t *d, uint16_t n)
{
	for (uint16_t i = 0; i < n; i++) {
		while (!(USART1->STATR & USART_STATR_TXE)) {}
		USART1->DATAR = d[i];
	}
}

static void send_reply(uint8_t seq, uint8_t cmd, uint8_t status, const uint8_t *data, uint16_t n)
{
	uint8_t h[8] = { 0x7E, LINK_VER, 0 /* master */, my_addr, seq, cmd | 0x80,
	                 (uint8_t)(n + 1), (uint8_t)((n + 1) >> 8) };
	uint16_t crc = crc16_ccitt(&h[1], 7, 0xFFFF);
	crc = crc16_ccitt(&status, 1, crc);
	crc = crc16_ccitt(data, n, crc);
	uint8_t c[2] = { (uint8_t)crc, (uint8_t)(crc >> 8) };

	p10_delay(2);                                  // >= 1 ms after the request
	funDigitalWrite(P_DE, 1);
	tx(h, 8); tx(&status, 1); tx(data, n); tx(c, 2);
	while (!(USART1->STATR & USART_STATR_TC)) {}   // last stop bit has left
	funDigitalWrite(P_DE, 0);
}

static void handle(void)
{
	uint16_t len = frame[5] | (frame[6] << 8);
	uint16_t crc = crc16_ccitt(frame, 7 + len, 0xFFFF);
	if ((frame[7 + len] | (frame[8 + len] << 8)) != crc || frame[0] != LINK_VER) { st.crc_err++; return; }
	uint8_t dst = frame[1], seq = frame[3], cmd = frame[4];
	if (dst != my_addr && dst != LINK_BROADCAST) { st.not_mine++; return; }
	st.ok++;

	static uint8_t reply[REPLY_MAX];
	uint16_t rlen = 0;
	uint8_t addr_before = my_addr;
	uint8_t status = on_frame(cmd, &frame[7], len, reply, &rlen);
	if (dst == LINK_BROADCAST) return;
	uint8_t a = my_addr;
	my_addr = addr_before;                         // reply from the address that was asked
	send_reply(seq, cmd, status, reply, rlen);
	my_addr = a;
}

void link_poll(void)
{
	if (!hunting && p10_millis() - last_byte_ms > GAP_MS) { st.timeout++; hunting = 1; }
	while (r_tail != r_head) {
		uint8_t b = ring[r_tail];
		r_tail = (r_tail + 1) % RING;
		last_byte_ms = p10_millis();
		if (hunting) {
			if (b == 0x7E) { hunting = 0; got = 0; need = 7; }
			continue;
		}
		frame[got++] = b;
		if (got == 7) {                            // header done: know the length
			uint16_t len = frame[5] | (frame[6] << 8);
			if (len > LINK_MAX_PAYLOAD) { st.len_err++; hunting = 1; continue; }
			need = 7 + len + 2;
		}
		if (need > 7 && got == need) {
			hunting = 1;
			handle();
		}
	}
}
