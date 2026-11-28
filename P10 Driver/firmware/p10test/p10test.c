// CH32V006F8P6 - first P10 (HUB12, 1/4 scan, 32x16) light test.
// Pins (PROJECT_MASTER.md 3.2): OE=C2 A=C3 B=C4 CLK=C5 R=C6 LAT=C7, LED=C0.
// Data is bit-banged here on purpose: this test only proves the wiring and
// the data order. Hardware SPI + timer refresh come in the real driver.
// Watch the log with ./build.sh log - each step prints what you should see.
#include "ch32fun.h"
#include <stdio.h>
#include <string.h>

#define P_OE  PC2
#define P_A   PC3
#define P_B   PC4
#define P_CLK PC5
#define P_R   PC6
#define P_LAT PC7
#define P_LED PC0

static int oe_on = 1;            // level of OE that lights the LEDs (step 1 finds it)
static uint8_t fb[64];           // 16 rows x 4 bytes, MSB = left pixel, 1 = LED on

static void px(int x, int y) { fb[y * 4 + (x >> 3)] |= 0x80 >> (x & 7); }

static void shift_byte(uint8_t b)
{
	b = ~b;                      // HUB12 data is inverted: 0 = LED on
	for (int i = 0; i < 8; i++) {
		funDigitalWrite(P_R, (b & 0x80) ? 1 : 0);
		funDigitalWrite(P_CLK, 1);
		b <<= 1;
		funDigitalWrite(P_CLK, 0);
	}
}

// One scan phase p (0..3) lights rows p, p+4, p+8, p+12.
static void scan_phase(int p)
{
	for (int col = 0; col < 4; col++) {
		shift_byte(fb[(p + 12) * 4 + col]);
		shift_byte(fb[(p + 8) * 4 + col]);
		shift_byte(fb[(p + 4) * 4 + col]);
		shift_byte(fb[p * 4 + col]);
	}
	funDigitalWrite(P_OE, !oe_on);           // blank while switching rows
	funDigitalWrite(P_LAT, 1);
	funDigitalWrite(P_LAT, 0);
	funDigitalWrite(P_A, p & 1);
	funDigitalWrite(P_B, (p >> 1) & 1);
	funDigitalWrite(P_OE, oe_on);
}

// Keep refreshing the frame buffer for ms milliseconds.
static void show(int ms)
{
	for (int t = 0; t < ms; t++)
		for (int p = 0; p < 4; p++) { scan_phase(p); Delay_Us(240); }
	funDigitalWrite(P_OE, !oe_on);
}

static void step(const char *what)
{
	static int n;
	funDigitalWrite(P_LED, (++n) & 1);       // board LED toggles every step
	printf("STEP: %s\n", what);
}

int main(void)
{
	SystemInit();
	funGpioInitAll();
	const int pins[] = { P_OE, P_A, P_B, P_CLK, P_R, P_LAT, P_LED };
	for (unsigned i = 0; i < sizeof pins / sizeof pins[0]; i++) {
		funPinMode(pins[i], GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
		funDigitalWrite(pins[i], 0);
	}
	Delay_Ms(500);
	printf("P10 test start\n");

	for (int round = 1;; round++) {
		printf("--- round %d ---\n", round);

		// 1. OE polarity: whole tile on, first with OE high, then OE low.
		memset(fb, 0xFF, sizeof fb);
		oe_on = 1; step("1a all ON with OE=HIGH (2 s)"); show(2000);
		oe_on = 0; step("1b all ON with OE=LOW (2 s)");  show(2000);
		oe_on = 1;

		// 2. All off.
		memset(fb, 0, sizeof fb);
		step("2 all OFF (1 s)"); show(1000);

		// 3. Checkerboard and its inverse.
		for (int y = 0; y < 16; y++)
			for (int c = 0; c < 4; c++) fb[y * 4 + c] = (y & 1) ? 0x55 : 0xAA;
		step("3a checkerboard (2 s)"); show(2000);
		for (int i = 0; i < 64; i++) fb[i] ^= 0xFF;
		step("3b checkerboard inverted (2 s)"); show(2000);

		// 4. Corner pixels: confirms left/right and top/bottom.
		const struct { int x, y; const char *n; } corner[] = {
			{ 0, 0, "4a TOP-LEFT pixel" }, { 31, 0, "4b TOP-RIGHT pixel" },
			{ 0, 15, "4c BOTTOM-LEFT pixel" }, { 31, 15, "4d BOTTOM-RIGHT pixel" } };
		for (int i = 0; i < 4; i++) {
			memset(fb, 0, sizeof fb); px(corner[i].x, corner[i].y);
			step(corner[i].n); show(1500);
		}

		// 5. One row at a time, top to bottom: confirms the A/B row order.
		step("5 row sweep top -> bottom");
		for (int y = 0; y < 16; y++) {
			memset(fb, 0, sizeof fb); memset(&fb[y * 4], 0xFF, 4);
			show(250);
		}

		// 6. One column at a time, left to right: confirms the bit order.
		step("6 column sweep left -> right");
		for (int x = 0; x < 32; x++) {
			memset(fb, 0, sizeof fb);
			for (int y = 0; y < 16; y++) px(x, y);
			show(120);
		}

		// 7. Border box.
		memset(fb, 0, sizeof fb);
		for (int x = 0; x < 32; x++) { px(x, 0); px(x, 15); }
		for (int y = 0; y < 16; y++) { px(0, y); px(31, y); }
		step("7 border box (3 s)"); show(3000);
	}
}
