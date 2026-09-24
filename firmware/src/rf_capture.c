#include "rf_capture.h"

#include "board.h"
#include "ch32fun.h"
#include "system_time.h"

#define RF_CAPTURE_CAPACITY 32u
#define RF_CAPTURE_MASK     (RF_CAPTURE_CAPACITY - 1u)

static volatile rf_pulse_t g_pulses[RF_CAPTURE_CAPACITY];
static volatile uint8_t g_head;
static volatile uint8_t g_tail;
static volatile bool g_overflow;
static uint32_t g_last_tick;

void EXTI7_0_IRQHandler(void) INTERRUPT_DECORATOR;
void EXTI7_0_IRQHandler(void)
{
    uint32_t now = system_time_ticks();
    uint32_t elapsed = now - g_last_tick;
    uint8_t next = (uint8_t)((g_head + 1u) & RF_CAPTURE_MASK);
    g_last_tick = now;

    if (next == g_tail) {
        g_overflow = true;
    } else {
        g_pulses[g_head].duration_ticks =
            elapsed > UINT16_MAX ? UINT16_MAX : (uint16_t)elapsed;
        g_pulses[g_head].level_after_edge = board_rf_level();
        g_head = next;
    }
    EXTI->INTFR = EXTI_Line4;
}

void rf_capture_init(void)
{
    g_head = 0u;
    g_tail = 0u;
    g_overflow = false;
    g_last_tick = system_time_ticks();

    AFIO->EXTICR = (AFIO->EXTICR & ~AFIO_EXTICR_EXTI4) |
                   AFIO_EXTICR_EXTI4_PC;
    EXTI->INTFR = EXTI_Line4;
    EXTI->INTENR |= EXTI_INTENR_MR4;
    EXTI->RTENR |= EXTI_RTENR_TR4;
    EXTI->FTENR |= EXTI_FTENR_TR4;
    NVIC_EnableIRQ(EXTI7_0_IRQn);
}

bool rf_capture_pop(rf_pulse_t *pulse)
{
    uint8_t tail = g_tail;
    if (tail == g_head) {
        return false;
    }
    *pulse = g_pulses[tail];
    g_tail = (uint8_t)((tail + 1u) & RF_CAPTURE_MASK);
    return true;
}

bool rf_capture_take_overflow(void)
{
    bool overflow;
    __disable_irq();
    overflow = g_overflow;
    g_overflow = false;
    __enable_irq();
    return overflow;
}
