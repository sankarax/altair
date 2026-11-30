
#include "altair/diagnostics.h"


diagnostic_result_t diagnostics_evaluate(
    health_state_t sensor,
    health_state_t communication,
    health_state_t receiver)
{
    diagnostic_result_t result;

    result.state = DIAG_NOMINAL;
    result.downstream_data_loss = false;

    // identify failed components

    bool sensor_failed = sensor == HEALTH_TIMEOUT;

    bool communication_failed =
        communication == HEALTH_TIMEOUT;

    bool receiver_failed = receiver == HEALTH_TIMEOUT;

    // identify components that are still initializing

    bool sensor_waiting = sensor == HEALTH_WAITING;

    bool communication_waiting =
        communication == HEALTH_WAITING;

    bool receiver_waiting = receiver == HEALTH_WAITING;

    // identify the primary fault

    if (sensor_failed && communication_failed)
    {
        result.state = DIAG_MULTIPLE_FAULTS;
    }
    else if (sensor_failed)
    {
        result.state = DIAG_SENSOR_FAULT;
    }
    else if (communication_failed)
    {
        result.state = DIAG_COMMUNICATION_FAULT;
    }
    else if (receiver_failed)
    {
        result.state = DIAG_RECEIVER_DATA_LOSS;
    }
    else if (sensor_waiting ||
             communication_waiting ||
             receiver_waiting)
    {
        result.state = DIAG_INITIALIZING;
    }

    // identify downstream data loss

    if (sensor_failed || communication_failed)
    {
        result.downstream_data_loss = receiver_failed;
    }

    return result;
}


const char *diagnostics_state_name(
    diagnostic_state_t state)
{
    switch (state)
    {
        case DIAG_INITIALIZING:
            return "INITIALIZING";

        case DIAG_NOMINAL:
            return "NOMINAL";

        case DIAG_SENSOR_FAULT:
            return "SENSOR_FAULT";

        case DIAG_COMMUNICATION_FAULT:
            return "COMMUNICATION_FAULT";

        case DIAG_RECEIVER_DATA_LOSS:
            return "RECEIVER_DATA_LOSS";

        case DIAG_MULTIPLE_FAULTS:
            return "MULTIPLE_FAULTS";

        default:
            return "UNKNOWN";
    }
}
