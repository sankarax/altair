
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stdlib.h>
#include <stdint.h>

/* Scheduler configuration */
#define configUSE_PREEMPTION                1
#define configUSE_TIME_SLICING              1
#define configTICK_RATE_HZ                  1000
#define configMAX_PRIORITIES                5
#define configUSE_16_BIT_TICKS              0

/* Task configuration */
#define configMINIMAL_STACK_SIZE            1024
#define configMAX_TASK_NAME_LEN             16
#define configIDLE_SHOULD_YIELD             1
#define configUSE_TASK_NOTIFICATIONS        1

/* Memory management */
#define configSUPPORT_DYNAMIC_ALLOCATION    1
#define configSUPPORT_STATIC_ALLOCATION     0
#define configTOTAL_HEAP_SIZE               (1024u * 1024u)

/* Synchronization */
#define configUSE_MUTEXES                   1
#define configUSE_RECURSIVE_MUTEXES         1
#define configUSE_COUNTING_SEMAPHORES       1

/* Software timers */
#define configUSE_TIMERS                    0

/* Hooks and diagnostics */
#define configUSE_IDLE_HOOK                 0
#define configUSE_TICK_HOOK                 0
#define configUSE_MALLOC_FAILED_HOOK        0
#define configCHECK_FOR_STACK_OVERFLOW      0

/* Enabled task APIs */
#define INCLUDE_vTaskDelay                  1
#define INCLUDE_xTaskDelayUntil             1
#define INCLUDE_vTaskDelete                 1
#define INCLUDE_vTaskSuspend                1
#define INCLUDE_xTaskGetSchedulerState      1

#define configASSERT(condition)             \
    do                                      \
    {                                       \
        if (!(condition))                   \
        {                                   \
            abort();                        \
        }                                   \
    } while (0)

#endif
