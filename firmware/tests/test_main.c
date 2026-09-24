#include "test.h"

int main(void)
{
    unsigned passed = 0u;

    if (!test_rf_decoder()) {
        return 1;
    }
    ++passed;
    if (!test_buttons()) {
        return 1;
    }
    ++passed;
    if (!test_storage()) {
        return 1;
    }
    ++passed;
    if (!test_relay_remote()) {
        return 1;
    }
    ++passed;

    printf("PASS: %u test groups\n", passed);
    return 0;
}
