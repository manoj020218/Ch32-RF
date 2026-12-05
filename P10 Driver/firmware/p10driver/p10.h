// P10 (HUB12, 32x16, 1/4 scan) display core for the CH32V006F8P6.
//
// Pins (PROJECT_MASTER.md 3.2):
//   C2 OE  - TIM2_CH2 (remap 2) PWM, high = LEDs on (checked on the bench 2026-11-27)
//   C3 A, C4 B - row select, GPIO
//   C5 CLK, C6 R - SPI1 SCK / MOSI (hardware SPI, default mapping)
//   C7 LAT - GPIO
//
// How it runs: TIM2 counts 1 MHz with a 1 ms period. Each period shows one of
// the 4 scan phases (rows p, p+4, p+8, p+12), so the whole tile refreshes at
// 250 Hz. At the start of every period OE is held low for P10_BLANK_US while
// the interrupt latches the rows shifted last time and moves A/B; then the PWM
// raises OE for the brightness time. The next phase is sent by SPI + DMA while
// the current one is lit (no CPU time, so the serial link never loses bytes),
// and the LEDs never show half-shifted data.
//
// Drawing: up to 16 tiles there are two copies (draw, then p10_show() swaps at
// the frame start); 17..32 tiles use one copy changed in place. Scrolling shifts
// the image one pixel (p10_shift_left) and draws only what is new, so neither
// mode shows a blank or half-drawn frame.
#ifndef P10_DRIVER_H
#define P10_DRIVER_H
#include <stdint.h>

#ifndef P10_MAX_TILES
#define P10_MAX_TILES 32        // tiles chained side by side (1 row) = 1024x16; limited by the 8 KB RAM
#endif
#define P10_H 16
#ifndef P10_POWER_CAP_PCT
#define P10_POWER_CAP_PCT 20    // most current allowed, % of "all LEDs on at full brightness" (p10_power_tick)
#endif

extern uint8_t p10_tiles;       // current tile count (1..P10_MAX_TILES)
#define P10_W (32 * p10_tiles)
#define P10_ROW_BYTES (4 * p10_tiles)
#define P10_FB_BYTES (P10_ROW_BYTES * P10_H)

void p10_init(uint8_t tiles);
void p10_set_tiles(uint8_t tiles);      // clears the display
void p10_brightness(uint8_t level);     // 0 = off .. 255 = full
void p10_power_tick(void);              // call every ~20 ms: dims a mostly-lit screen (power cap)
uint8_t p10_power_percent(void);        // brightness kept by the cap, % (100 = not capped)
void p10_blank(int on);                 // 1 = dark (keeps the brightness), 0 = back on
uint32_t p10_millis(void);              // ms since p10_init (counted by the refresh timer)
void p10_delay(uint32_t ms);

// Drawing goes to the back buffer (stored in tile scan order, see p10.c).
void p10_clear(void);
void p10_fill(void);
void p10_pixel(int x, int y, int on);   // off-screen coordinates are ignored
void p10_byte(int bx, int y, uint8_t v); // 8 pixels at x = bx*8, MSB = left, 1 = on
void p10_show(void);                    // frame done: swap (<= 16 tiles) or nothing (one copy)
int p10_double_buffered(void);          // 1 when two copies are used (<= 16 tiles)
void p10_shift_left(int y0, int y1);    // rows y0..y1 one pixel left, right column off

// Statistics for the log.
uint32_t p10_frames(void);
uint32_t p10_isr_max_us(void);          // longest refresh interrupt so far

#endif
