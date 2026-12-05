#include "ch32fun.h"
#include <string.h>
#include "p10.h"

#define P_OE  PC2
#define P_A   PC3
#define P_B   PC4
#define P_CLK PC5
#define P_R   PC6
#define P_LAT PC7

#define PERIOD_US    1000       // one scan phase; 4 phases = 4 ms = 250 Hz
#define P10_BLANK_US 15         // OE low at each phase start (latch + row change)
#define SPI_BR       (SPI_CTLR1_BR_1)   // 48 MHz / 8 = 6 MHz shift clock; use BR_1|BR_0 (3 MHz) for long cables

uint8_t p10_tiles = 1;
// Frame buffer pool, sized for 32 tiles in ONE copy (2 KB). Chosen per tile count:
//  - up to 16 tiles: TWO copies fit -> draw in the back copy, swap at frame start.
//  - 17..32 tiles: ONE copy, changed in place. Drawing code changes bytes straight
//    from the old to the new value (see p10_shift_left), so the scan never shows a
//    half-cleared image while scrolling.
static uint8_t pool[P10_MAX_TILES * 64];
static uint8_t *volatile fb;            // copy being shown (read by the DMA)
static uint8_t *volatile draw;          // copy being drawn (== fb with one copy); volatile: the ISR swaps it
static volatile uint8_t swap_req;
static volatile uint32_t ms, frames, isr_max;
static uint16_t oe_ccr = PERIOD_US;
static uint16_t on_user = PERIOD_US - P10_BLANK_US;   // on-time asked for by p10_brightness()
static uint16_t on_now  = PERIOD_US - P10_BLANK_US;   // on-time in use (lowered by the power cap)
static uint8_t blanked;
static uint8_t phase;                   // phase whose data is in the shift registers

// Frame buffer layout = the order the tile wants the bits (so DMA can send a
// whole scan phase with no CPU work), already inverted (bit 0 = LED on):
//   phase p (rows p, p+4, p+8, p+12) is a block of 16 * tiles bytes;
//   inside it, for each 8-pixel column c: bytes for rows p+12, p+8, p+4, p.
#define PHASE_BYTES (P10_ROW_BYTES * 4)

static inline uint8_t *byte_at(uint8_t *buf, int x, int y)
{
	return &buf[(y & 3) * PHASE_BYTES + (x >> 3) * 4 + (3 - (y >> 2))];
}

void TIM2_IRQHandler(void) __attribute__((interrupt));
void TIM2_IRQHandler(void)
{
	TIM2->INTFR = (uint16_t)~TIM2_INTFR_UIF;
	uint32_t t0 = TIM2->CNT;

	// OE is low here (blank window). The DMA started last period finished long
	// ago (16 bytes per tile at 6 MHz = 21 us/tile); latch it and select its rows.
	while (SPI1->STATR & SPI_STATR_BSY) {}
	GPIOC->BSHR = 1 << 7;                                   // LAT high
	GPIOC->BSHR = (phase & 1) ? (1 << 3) : (1 << (3 + 16));  // A
	GPIOC->BSHR = (phase & 2) ? (1 << 4) : (1 << (4 + 16));  // B
	GPIOC->BSHR = 1 << (7 + 16);                            // LAT low

	ms++;
	phase = (phase + 1) & 3;
	if (phase == 0) {
		frames++;
		if (swap_req) { uint8_t *t = fb; fb = draw; draw = t; swap_req = 0; }
	}
	// Shift the next phase in the background while this one is lit.
	DMA1_Channel3->CFGR &= ~DMA_CFGR1_EN;
	DMA1_Channel3->MADDR = (uint32_t)&fb[phase * PHASE_BYTES];
	DMA1_Channel3->CNTR = PHASE_BYTES;
	DMA1_Channel3->CFGR |= DMA_CFGR1_EN;

	uint32_t t = TIM2->CNT - t0;
	if (t > isr_max) isr_max = t;
}

static void apply_on(uint16_t on)
{
	on_now = on;
	oe_ccr = PERIOD_US - on;            // PWM mode 2: OE high while CNT >= CH2CVR
	if (!blanked) TIM2->CH2CVR = oe_ccr;
}

void p10_brightness(uint8_t level)
{
	// Rough gamma (level^2) so low levels stay usable; max leaves the blank window.
	uint32_t on = ((uint32_t)level * level * (PERIOD_US - P10_BLANK_US)) / (255u * 255u);
	if (level && !on) on = 1;
	on_user = (uint16_t)on;
	apply_on(on_user);                  // the next p10_power_tick() lowers it again if needed
	p10_power_tick();
}

// Power cap: the tiles' 5 V current ~ (LEDs lit) x (on-time). Keep that product at or below
// P10_POWER_CAP_PCT of "every LED on at full brightness": a token or short message keeps the
// brightness the owner set, a mostly-lit screen (fill, big picture, test) is dimmed, so the
// C3 Wi-Fi and the amplifier always have supply headroom. Lowered at once, raised gently.
static const uint8_t pop4[16] = {0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};
static uint8_t cap_pct = P10_POWER_CAP_PCT;

void p10_power_tick(void)
{
	const uint8_t *b = fb;
	uint32_t lit = 0, n = P10_FB_BYTES;
	for (uint32_t i = 0; i < n; i++) {
		uint8_t v = (uint8_t)~b[i];               // inverted: 0 bit = LED on
		lit += pop4[v & 15] + pop4[v >> 4];
	}
	uint32_t target = on_user;
	if (lit) {
		uint32_t max_on = (uint32_t)cap_pct * (PERIOD_US - P10_BLANK_US) * (n * 8) / (100u * lit);
		if (max_on < 1) max_on = 1;
		if (max_on < target) target = max_on;
	}
	uint32_t on = on_now;
	if (target < on) on = target;                     // too much current: drop now
	else if (target > on) on += (target - on + 7) / 8;  // back up over ~10 ticks (no flash)
	if (on != on_now) apply_on((uint16_t)on);
}

uint8_t p10_power_percent(void)                       // on-time in use vs asked, 100 = not capped
{
	return on_user ? (uint8_t)((uint32_t)on_now * 100 / on_user) : 100;
}

void p10_blank(int on)
{
	blanked = on;
	TIM2->CH2CVR = on ? PERIOD_US : oe_ccr;
	if (on) p10_delay(2);               // takes effect at the next period
}

static void setup_buffers(void)
{
	memset(pool, 0xFF, sizeof pool);        // all off (data is inverted)
	swap_req = 0;
	fb = pool;
	draw = (2 * P10_FB_BYTES <= (int)sizeof pool) ? pool + P10_FB_BYTES : pool;
}

int p10_double_buffered(void) { return draw != fb; }

void p10_init(uint8_t tiles)
{
	p10_tiles = (tiles >= 1 && tiles <= P10_MAX_TILES) ? tiles : 1;
	RCC->APB2PCENR |= RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOC | RCC_APB2Periph_SPI1;
	RCC->APB1PCENR |= RCC_APB1Periph_TIM2;

	// TIM2 remap 2 puts CH2 on PC2. (It also maps CH1->PC5, CH3->PD2, CH4->PC1,
	// but only CH2's output is enabled, so PC5 stays the SPI clock.)
	AFIO->PCFR1 = (AFIO->PCFR1 & ~AFIO_PCFR1_TIM2_RM) | AFIO_PCFR1_TIM2_RM_1;

	funPinMode(P_A,   GPIO_Speed_50MHz | GPIO_CNF_OUT_PP);
	funPinMode(P_B,   GPIO_Speed_50MHz | GPIO_CNF_OUT_PP);
	funPinMode(P_LAT, GPIO_Speed_50MHz | GPIO_CNF_OUT_PP);
	funDigitalWrite(P_LAT, 0);
	funPinMode(P_CLK, GPIO_Speed_50MHz | GPIO_CNF_OUT_PP_AF);
	funPinMode(P_R,   GPIO_Speed_50MHz | GPIO_CNF_OUT_PP_AF);
	funPinMode(P_OE,  GPIO_Speed_50MHz | GPIO_CNF_OUT_PP_AF);

	// SPI1 master, mode 0 (595 shifts on the rising edge), MSB first, 8 bit, TX only.
	SPI1->CTLR1 = SPI_CTLR1_MSTR | SPI_CTLR1_SSM | SPI_CTLR1_SSI | SPI_BR;
	SPI1->CTLR2 = SPI_CTLR2_TXDMAEN;
	SPI1->CTLR1 |= SPI_CTLR1_SPE;

	// DMA1 channel 3 = SPI1 TX: memory -> SPI data register, 8 bit, memory increments.
	RCC->AHBPCENR |= RCC_AHBPeriph_DMA1;
	DMA1_Channel3->PADDR = (uint32_t)&SPI1->DATAR;
	DMA1_Channel3->CFGR = DMA_CFGR1_DIR | DMA_CFGR1_MINC | DMA_CFGR1_PL;

	setup_buffers();

	// TIM2: 1 MHz tick, 1 ms period, CH2 = PWM mode 2 with preload.
	TIM2->PSC = (FUNCONF_SYSTEM_CORE_CLOCK / 1000000) - 1;
	TIM2->ATRLR = PERIOD_US - 1;
	TIM2->CHCTLR1 = TIM2_CHCTLR1_OC2M_2 | TIM2_CHCTLR1_OC2M_1 | TIM2_CHCTLR1_OC2M_0 | TIM2_CHCTLR1_OC2PE;
	TIM2->CCER = TIM2_CCER_CC2E;
	p10_brightness(255);
	TIM2->CTLR1 = TIM2_CTLR1_ARPE;
	TIM2->SWEVGR = TIM2_SWEVGR_UG;       // load PSC/ARR/CCR now
	TIM2->INTFR = 0;
	TIM2->DMAINTENR = TIM2_DMAINTENR_UIE;
	NVIC_EnableIRQ(TIM2_IRQn);
	TIM2->CTLR1 |= TIM2_CTLR1_CEN;
}

void p10_set_tiles(uint8_t tiles)
{
	if (tiles < 1 || tiles > P10_MAX_TILES || tiles == p10_tiles) return;
	NVIC_DisableIRQ(TIM2_IRQn);
	p10_tiles = tiles;
	setup_buffers();
	NVIC_EnableIRQ(TIM2_IRQn);
}

uint32_t p10_millis(void) { return ms; }
uint32_t p10_frames(void) { return frames; }
uint32_t p10_isr_max_us(void) { return isr_max; }

void p10_delay(uint32_t n)
{
	uint32_t start = ms;
	while (ms - start < n) {}
}

static uint8_t *back(void) { return draw; }
void p10_clear(void) { memset(back(), 0xFF, P10_FB_BYTES); }   // inverted: 1 = off
void p10_fill(void)  { memset(back(), 0x00, P10_FB_BYTES); }

void p10_byte(int bx, int y, uint8_t v)
{
	if (bx < 0 || y < 0 || bx >= P10_ROW_BYTES || y >= P10_H) return;
	*byte_at(back(), bx * 8, y) = (uint8_t)~v;
}

void p10_pixel(int x, int y, int on)
{
	if (x < 0 || y < 0 || x >= P10_W || y >= P10_H) return;
	uint8_t *b = byte_at(back(), x, y);
	uint8_t m = 0x80 >> (x & 7);                // MSB = left pixel
	if (on) *b &= ~m; else *b |= m;
}

void p10_show(void)
{
	if (draw == fb) return;                  // one copy: changes are already visible
	swap_req = 1;
	while (swap_req) {}                      // swapped at the next frame start (<= 4 ms)
	memcpy(draw, fb, P10_FB_BYTES);          // keep drawing on top of what is shown
}

// Move rows y0..y1 one pixel to the left; the right-most column becomes off.
// Each byte goes straight from its old to its new value (no blank moment).
void p10_shift_left(int y0, int y1)
{
	if (y0 < 0) y0 = 0;
	if (y1 >= P10_H) y1 = P10_H - 1;
	for (int y = y0; y <= y1; y++) {
		uint8_t *b = byte_at(draw, 0, y);         // same row: next 8-pixel column is 4 bytes on
		int n = P10_ROW_BYTES;
		for (int i = 0; i < n; i++, b += 4) {
			uint8_t next = (i + 1 < n) ? b[4] : 0xFF;   // inverted: 1 = off
			*b = (uint8_t)((*b << 1) | (next >> 7));
		}
	}
}
