/*
 * CH32V006F8P6 blink test (milestone 0 of PROJECT_MASTER.md).
 *
 * 1. All free pins blink together 5 times (0.5 s on / 0.5 s off), so the
 *    board LED blinks wherever it is wired, and any pin can be checked with
 *    a meter or an LED + 1 kOhm to GND.
 * 2. Then a "chase": one pin at a time is high for 1 s and its name is
 *    printed over the programming wire (view it with: minichlink -T).
 *    Watch which name is printed when the board LED lights up.
 * 3. Repeats forever.
 *
 * Not touched: PD1 (SWIO - programming wire, never use as GPIO) and
 * PD7 (reset pin, tied to PA4 inside the chip).
 */
#include "ch32fun.h"
#include <stdio.h>

typedef struct {
	int pin;
	const char *name;
} TestPin;

static const TestPin kPins[] = {
	{ PA1, "PA1 (board A1)" }, { PA2, "PA2 (board A2)" },
	{ PC0, "PC0 (board C0)" }, { PC1, "PC1 (board C1)" },
	{ PC2, "PC2 (board C2)" }, { PC3, "PC3 (board C3)" },
	{ PC4, "PC4 (board C4)" }, { PC5, "PC5 (board C5)" },
	{ PC6, "PC6 (board C6)" }, { PC7, "PC7 (board C7)" },
	{ PD0, "PD0 (board D0)" }, { PD2, "PD2 (board D2)" },
	{ PD3, "PD3 (board D3)" }, { PD4, "PD4 (board D4)" },
	{ PD5, "PD5 (board D5)" }, { PD6, "PD6 (board D6)" },
};
#define PIN_COUNT (sizeof(kPins) / sizeof(kPins[0]))

static void allPins(int level) {
	for (unsigned i = 0; i < PIN_COUNT; i++) funDigitalWrite(kPins[i].pin, level);
}

int main(void) {
	SystemInit();
	funGpioInitAll();
	for (unsigned i = 0; i < PIN_COUNT; i++) {
		funPinMode(kPins[i].pin, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
	}
	allPins(FUN_LOW);
	printf("\nCH32V006 blink test running at %lu Hz\n", (unsigned long)FUNCONF_SYSTEM_CORE_CLOCK);

	for (unsigned round = 1;; round++) {
		printf("round %u: all pins blink 5x\n", round);
		for (int n = 0; n < 5; n++) {
			allPins(FUN_HIGH);
			Delay_Ms(500);
			allPins(FUN_LOW);
			Delay_Ms(500);
		}
		printf("chase: one pin at a time\n");
		for (unsigned i = 0; i < PIN_COUNT; i++) {
			printf("  HIGH: %s\n", kPins[i].name);
			funDigitalWrite(kPins[i].pin, FUN_HIGH);
			Delay_Ms(1000);
			funDigitalWrite(kPins[i].pin, FUN_LOW);
		}
	}
}
