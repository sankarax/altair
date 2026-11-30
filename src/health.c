
#include "altair/health.h"
#include <stddef.h>


bool health_init(health_monitor_t *monitor,
                 uint64_t timeout_ms,
                 uint64_t now_ms)
{
    if (monitor == NULL)
    {
        return false;
    }

    if (timeout_ms == 0u)
    {
        return false;
    }

    // initialize the health monitor

    monitor->last_heartbeat_ms = now_ms;
    monitor->timeout_ms = timeout_ms;

    monitor->heartbeat_count = 0u;
    monitor->timeout_count = 0u;

    monitor->state = HEALTH_WAITING;

    return true;
}


bool health_check(health_monitor_t *monitor,
                  uint64_t now_ms)
{
    if (monitor == NULL)
    {
        return false;
    }

    // reject a backward clock

    if (now_ms < monitor->last_heartbeat_ms)
    {
        return false;
    }

    // calculate time since the last heartbeat

    uint64_t elapsed_ms =
        now_ms - monitor->last_heartbeat_ms;

    // check whether the timeout has been reached

    if (elapsed_ms >= monitor->timeout_ms)
    {
        if (monitor->state != HEALTH_TIMEOUT)
        {
            monitor->timeout_count++;
        }

        monitor->state = HEALTH_TIMEOUT;
    }

    return true;
}


bool health_heartbeat(health_monitor_t *monitor,
                      uint64_t now_ms)
{
    // check for a missed deadline before accepting
    // the new heartbeat

    bool check_successful = health_check(monitor, now_ms);

    if (!check_successful)
    {
        return false;
    }

    // record the new heartbeat

    monitor->last_heartbeat_ms = now_ms;
    monitor->heartbeat_count++;

    monitor->state = HEALTH_OK;

    return true;
}
