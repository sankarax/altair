
#ifndef ALTAIR_SUPERVISOR_H
#define ALTAIR_SUPERVISOR_H

#include <stdbool.h>
#include "altair/health.h"

typedef enum
{
    COMPONENT_SENSOR,
    COMPONENT_COMMUNICATION,
    COMPONENT_RECEIVER,
    COMPONENT_COUNT
} component_id_t;

bool supervisor_init(void);

bool supervisor_heartbeat(component_id_t component);

bool supervisor_check(void);

bool supervisor_get_health(component_id_t component,
                           health_monitor_t *snapshot);

const char *supervisor_component_name(component_id_t component);

bool supervisor_get_all_health(
    health_monitor_t snapshots[COMPONENT_COUNT]);
    
#endif
