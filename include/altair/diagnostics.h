
#ifndef ALTAIR_DIAGNOSTICS_H
#define ALTAIR_DIAGNOSTICS_H

#include <stdbool.h>
#include "altair/health.h"

typedef enum
{
    DIAG_INITIALIZING,
    DIAG_NOMINAL,
    DIAG_SENSOR_FAULT,
    DIAG_COMMUNICATION_FAULT,
    DIAG_RECEIVER_DATA_LOSS,
    DIAG_MULTIPLE_FAULTS
} diagnostic_state_t;

typedef struct
{
    diagnostic_state_t state;
    bool downstream_data_loss;
} diagnostic_result_t;

diagnostic_result_t diagnostics_evaluate(
    health_state_t sensor,
    health_state_t communication,
    health_state_t receiver);

const char *diagnostics_state_name(
    diagnostic_state_t state);

#endif
