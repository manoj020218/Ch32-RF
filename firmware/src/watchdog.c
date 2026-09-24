#include "watchdog.h"

#include "ch32fun.h"
#include "config.h"

void watchdog_init(void)
{
    IWDG->CTLR = 0x5555u;
    IWDG->PSCR = IWDG_Prescaler_128;
    IWDG->CTLR = 0x5555u;
    IWDG->RLDR = WATCHDOG_RELOAD & 0x0fffu;
    IWDG->CTLR = 0xCCCCu;
}

void watchdog_feed(void)
{
    IWDG->CTLR = 0xAAAAu;
}
