#include "system_time.h"

#include <stdbool.h>

#include "ch32fun.h"
#include "config.h"

static volatile uint32_t g_milliseconds;

void SysTick_Handler(void) INTERRUPT_DECORATOR;
void SysTick_Handler(void)
{
    do {
        SysTick->CMP += SYSTEM_TICKS_PER_MS;
        ++g_milliseconds;
    } while ((int32_t)(SysTick->CNT - SysTick->CMP) >= 0);
    SysTick->SR = 0u;
}

void system_time_init(void)
{
    g_milliseconds = 0u;
    SysTick->CTLR = SYSTICK_CTLR_STE | SYSTICK_CTLR_STIE;
    SysTick->CMP = SysTick->CNT + SYSTEM_TICKS_PER_MS;
    SysTick->SR = 0u;
    NVIC_EnableIRQ(SysTick_IRQn);
}

uint32_t system_time_ms(void)
{
    return g_milliseconds;
}

uint32_t system_time_ticks(void)
{
    return SysTick->CNT;
}

bool time_reached(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}
