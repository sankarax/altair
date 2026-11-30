
#ifndef ALTAIR_HEALTH_H
#define ALTAIR_HEALTH_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    HEALTH_WAITING,
    HEALTH_OK,
    HEALTH_TIMEOUT
} health_state_t;

typedef struct
{
    uint64_t last_heartbeat_ms;
    uint64_t timeout_ms;
    uint64_t heartbeat_count;
    uint64_t timeout_count;
    health_state_t state;
} health_monitor_t;

bool health_init(health_monitor_t *monitor,
                 uint64_t timeout_ms,
                 uint64_t now_ms);

bool health_heartbeat(health_monitor_t *monitor,
                      uint64_t now_ms);

bool health_check(health_monitor_t *monitor,
                  uint64_t now_ms);

#endif
