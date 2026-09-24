#ifndef TEST_H
#define TEST_H

#include <stdbool.h>
#include <stdio.h>

#define TEST_CHECK(condition)                                                \
    do {                                                                     \
        if (!(condition)) {                                                  \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);     \
            return false;                                                    \
        }                                                                    \
    } while (0)

bool test_rf_decoder(void);
bool test_buttons(void);
bool test_storage(void);
bool test_relay_remote(void);

#endif
