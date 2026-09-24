#include "board.h"

#include "ch32fun.h"

void board_init(void)
{
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA |
                      RCC_APB2Periph_GPIOC |
                      RCC_APB2Periph_AFIO;

    /* Load LOW before changing PA2 to output mode: no startup pulse. */
    funDigitalWrite(PA2, FUN_LOW);
    funPinMode(PA2, GPIO_CFGLR_OUT_10Mhz_PP);

    funDigitalWrite(PC1, FUN_HIGH);
    funPinMode(PC1, GPIO_CFGLR_IN_PUPD);
    funDigitalWrite(PC2, FUN_HIGH);
    funPinMode(PC2, GPIO_CFGLR_IN_PUPD);
    funPinMode(PC4, GPIO_CFGLR_IN_FLOAT);
}

bool board_learn_pressed(void)
{
    return funDigitalRead(PC1) == 0;
}

bool board_manual_pressed(void)
{
    return funDigitalRead(PC2) == 0;
}

bool board_rf_level(void)
{
    return funDigitalRead(PC4) != 0;
}

void board_relay_set(bool active)
{
    funDigitalWrite(PA2, active ? FUN_HIGH : FUN_LOW);
}
