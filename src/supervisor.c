
#include "altair/supervisor.h"

#include <stddef.h>

#include "FreeRTOS.h"
#include "task.h"


static health_monitor_t monitors[COMPONENT_COUNT];

static bool initialized = false;

static TickType_t previous_tick;
static uint64_t elapsed_ticks;


static bool valid_component(component_id_t component)
{
    return (unsigned int)component <
           (unsigned int)COMPONENT_COUNT;
}


// call only inside a critical section

static uint64_t current_time_ms(void)
{
    TickType_t current_tick = xTaskGetTickCount();

    TickType_t delta = current_tick - previous_tick;

    elapsed_ticks += (uint64_t)delta;

    previous_tick = current_tick;

    uint64_t milliseconds =
        elapsed_ticks * 1000u / configTICK_RATE_HZ;

    return milliseconds;
}


bool supervisor_init(void)
{
    previous_tick = xTaskGetTickCount();
    elapsed_ticks = 0u;
    initialized = false;

    // initialize the sensor health monitor

    bool sensor_initialized = health_init(
        &monitors[COMPONENT_SENSOR],
        150u,
        0u
    );

    if (!sensor_initialized)
    {
        return false;
    }

    // initialize the communication health monitor

    bool communication_initialized = health_init(
        &monitors[COMPONENT_COMMUNICATION],
        10u,
        0u
    );

    if (!communication_initialized)
    {
        return false;
    }

    // initialize the receiver health monitor

    bool receiver_initialized = health_init(
        &monitors[COMPONENT_RECEIVER],
        200u,
        0u
    );

    if (!receiver_initialized)
    {
        return false;
    }

    initialized = true;

    return true;
}


bool supervisor_heartbeat(component_id_t component)
{
    if (!initialized)
    {
        return false;
    }

    if (!valid_component(component))
    {
        return false;
    }

    taskENTER_CRITICAL();

    uint64_t now_ms = current_time_ms();

    bool result = health_heartbeat(
        &monitors[component],
        now_ms
    );

    taskEXIT_CRITICAL();

    return result;
}


bool supervisor_check(void)
{
    if (!initialized)
    {
        return false;
    }

    bool result = true;

    taskENTER_CRITICAL();

    uint64_t now_ms = current_time_ms();

    for (unsigned int i = 0u; i < COMPONENT_COUNT; i++)
    {
        bool checked = health_check(
            &monitors[i],
            now_ms
        );

        if (!checked)
        {
            result = false;
        }
    }

    taskEXIT_CRITICAL();

    return result;
}


bool supervisor_get_health(
    component_id_t component,
    health_monitor_t *snapshot)
{
    if (!initialized)
    {
        return false;
    }

    if (!valid_component(component))
    {
        return false;
    }

    if (snapshot == NULL)
    {
        return false;
    }

    taskENTER_CRITICAL();

    *snapshot = monitors[component];

    taskEXIT_CRITICAL();

    return true;
}


const char *supervisor_component_name(
    component_id_t component)
{
    switch (component)
    {
        case COMPONENT_SENSOR:
            return "Sensor";

        case COMPONENT_COMMUNICATION:
            return "Communication";

        case COMPONENT_RECEIVER:
            return "Receiver";

        default:
            return "Unknown";
    }
}


bool supervisor_get_all_health(
    health_monitor_t snapshots[COMPONENT_COUNT])
{
    if (!initialized)
    {
        return false;
    }

    if (snapshots == NULL)
    {
        return false;
    }

    taskENTER_CRITICAL();

    for (unsigned int i = 0u; i < COMPONENT_COUNT; i++)
    {
        snapshots[i] = monitors[i];
    }

    taskEXIT_CRITICAL();

    return true;
}
