
#include <assert.h>
#include <stdio.h>

#include "altair/health.h"

static void test_initialization(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));
    assert(monitor.state == HEALTH_WAITING);
    assert(monitor.timeout_ms == 150u);
    assert(monitor.heartbeat_count == 0u);
    assert(monitor.timeout_count == 0u);
}

static void test_normal_heartbeats(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));

    for (uint64_t time = 100u; time <= 1000u; time += 100u)
    {
        assert(health_heartbeat(&monitor, time));
        assert(monitor.state == HEALTH_OK);
    }

    assert(monitor.heartbeat_count == 10u);
    assert(monitor.timeout_count == 0u);
    assert(monitor.last_heartbeat_ms == 1000u);
}

static void test_timeout_boundary(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));
    assert(health_heartbeat(&monitor, 100u));

    assert(health_check(&monitor, 249u));
    assert(monitor.state == HEALTH_OK);

    assert(health_check(&monitor, 250u));
    assert(monitor.state == HEALTH_TIMEOUT);
    assert(monitor.timeout_count == 1u);
}

static void test_startup_failure(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));

    assert(health_check(&monitor, 149u));
    assert(monitor.state == HEALTH_WAITING);

    assert(health_check(&monitor, 150u));
    assert(monitor.state == HEALTH_TIMEOUT);
    assert(monitor.heartbeat_count == 0u);
    assert(monitor.timeout_count == 1u);
}

static void test_persistent_timeout(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));
    assert(health_heartbeat(&monitor, 100u));

    for (uint64_t time = 250u; time <= 500u; time += 10u)
    {
        assert(health_check(&monitor, time));
        assert(monitor.state == HEALTH_TIMEOUT);
        assert(monitor.timeout_count == 1u);
    }
}

static void test_recovery(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));
    assert(health_heartbeat(&monitor, 100u));

    assert(health_check(&monitor, 250u));
    assert(monitor.state == HEALTH_TIMEOUT);

    assert(health_heartbeat(&monitor, 300u));
    assert(monitor.state == HEALTH_OK);
    assert(monitor.timeout_count == 1u);

    assert(health_check(&monitor, 450u));
    assert(monitor.state == HEALTH_TIMEOUT);
    assert(monitor.timeout_count == 2u);
}

static void test_late_heartbeat(void)
{
    health_monitor_t monitor;

    assert(health_init(&monitor, 150u, 0u));
    assert(health_heartbeat(&monitor, 100u));

    assert(health_heartbeat(&monitor, 300u));

    assert(monitor.state == HEALTH_OK);
    assert(monitor.timeout_count == 1u);
    assert(monitor.heartbeat_count == 2u);
}

static void test_invalid_inputs(void)
{
    health_monitor_t monitor;

    assert(!health_init(NULL, 150u, 0u));
    assert(!health_init(&monitor, 0u, 0u));

    assert(health_init(&monitor, 150u, 100u));

    assert(!health_check(NULL, 200u));
    assert(!health_heartbeat(NULL, 200u));

    assert(!health_check(&monitor, 99u));
    assert(!health_heartbeat(&monitor, 99u));

    assert(monitor.last_heartbeat_ms == 100u);
    assert(monitor.state == HEALTH_WAITING);
    assert(monitor.heartbeat_count == 0u);
    assert(monitor.timeout_count == 0u);
}

int main(void)
{
    test_initialization();
    test_normal_heartbeats();
    test_timeout_boundary();
    test_startup_failure();
    test_persistent_timeout();
    test_recovery();
    test_late_heartbeat();
    test_invalid_inputs();

    printf("All 8 health monitor tests passed\n");

    return 0;
}
