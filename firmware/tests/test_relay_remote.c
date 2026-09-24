#include "test.h"

#include <stdint.h>

#include "config.h"
#include "relay.h"
#include "remote.h"

bool test_relay_remote(void)
{
    relay_state_t relay;
    remote_release_t remote;

    relay_init(&relay, 500u);
    TEST_CHECK(relay_trigger(&relay, 100u));
    TEST_CHECK(!relay_trigger(&relay, 300u));
    TEST_CHECK(!relay_update(&relay, 799u));
    TEST_CHECK(relay_update(&relay, 800u));
    TEST_CHECK(!relay_update(&relay, 900u));

    relay_init(&relay, 20u);
    TEST_CHECK(relay_trigger(&relay, UINT32_MAX - 10u));
    TEST_CHECK(!relay_update(&relay, 5u));
    TEST_CHECK(relay_update(&relay, 9u));

    remote_release_init(&remote);
    remote_release_seen(&remote, 0x111111u, 100u);
    TEST_CHECK(!remote_release_poll(&remote,
                                    100u + RF_RELEASE_TIMEOUT_MS - 1u));
    remote_release_seen(&remote, 0x111111u, 200u);
    TEST_CHECK(!remote_release_poll(&remote,
                                    200u + RF_RELEASE_TIMEOUT_MS - 1u));
    TEST_CHECK(remote_release_poll(&remote,
                                   200u + RF_RELEASE_TIMEOUT_MS));
    TEST_CHECK(!remote_release_poll(&remote,
                                    200u + RF_RELEASE_TIMEOUT_MS + 1u));

    remote_release_seen(&remote, 0x222222u, 1000u);
    remote_release_suppress_current(&remote);
    TEST_CHECK(!remote_release_poll(&remote,
                                    1000u + RF_RELEASE_TIMEOUT_MS));
    TEST_CHECK(!remote_release_poll(&remote,
                                    1000u + RF_RELEASE_TIMEOUT_MS + 1u));
    return true;
}
