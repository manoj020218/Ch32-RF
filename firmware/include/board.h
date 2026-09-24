#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>

void board_init(void);
bool board_learn_pressed(void);
bool board_manual_pressed(void);
bool board_rf_level(void);
void board_relay_set(bool active);

#endif
