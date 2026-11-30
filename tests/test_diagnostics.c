
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>

#include "altair/diagnostics.h"

typedef struct
{
    health_state_t sensor;
    health_state_t communication;
    health_state_t receiver;

    diagnostic_state_t expected_state;
    bool expected_data_loss;
} diagnostic_test_case_t;

static const diagnostic_test_case_t test_cases[] = {
    /* sensor waiting */
    {HEALTH_WAITING, HEALTH_WAITING, HEALTH_WAITING,
     DIAG_INITIALIZING, false},

    {HEALTH_WAITING, HEALTH_WAITING, HEALTH_OK,
     DIAG_INITIALIZING, false},

    {HEALTH_WAITING, HEALTH_WAITING, HEALTH_TIMEOUT,
     DIAG_RECEIVER_DATA_LOSS, false},

    {HEALTH_WAITING, HEALTH_OK, HEALTH_WAITING,
     DIAG_INITIALIZING, false},

    {HEALTH_WAITING, HEALTH_OK, HEALTH_OK,
     DIAG_INITIALIZING, false},

    {HEALTH_WAITING, HEALTH_OK, HEALTH_TIMEOUT,
     DIAG_RECEIVER_DATA_LOSS, false},

    {HEALTH_WAITING, HEALTH_TIMEOUT, HEALTH_WAITING,
     DIAG_COMMUNICATION_FAULT, false},

    {HEALTH_WAITING, HEALTH_TIMEOUT, HEALTH_OK,
     DIAG_COMMUNICATION_FAULT, false},

    {HEALTH_WAITING, HEALTH_TIMEOUT, HEALTH_TIMEOUT,
     DIAG_COMMUNICATION_FAULT, true},

    /* sensor healthy */
    {HEALTH_OK, HEALTH_WAITING, HEALTH_WAITING,
     DIAG_INITIALIZING, false},

    {HEALTH_OK, HEALTH_WAITING, HEALTH_OK,
     DIAG_INITIALIZING, false},

    {HEALTH_OK, HEALTH_WAITING, HEALTH_TIMEOUT,
     DIAG_RECEIVER_DATA_LOSS, false},

    {HEALTH_OK, HEALTH_OK, HEALTH_WAITING,
     DIAG_INITIALIZING, false},

    {HEALTH_OK, HEALTH_OK, HEALTH_OK,
     DIAG_NOMINAL, false},

    {HEALTH_OK, HEALTH_OK, HEALTH_TIMEOUT,
     DIAG_RECEIVER_DATA_LOSS, false},

    {HEALTH_OK, HEALTH_TIMEOUT, HEALTH_WAITING,
     DIAG_COMMUNICATION_FAULT, false},

    {HEALTH_OK, HEALTH_TIMEOUT, HEALTH_OK,
     DIAG_COMMUNICATION_FAULT, false},

    {HEALTH_OK, HEALTH_TIMEOUT, HEALTH_TIMEOUT,
     DIAG_COMMUNICATION_FAULT, true},

    /* sensor timeout */
    {HEALTH_TIMEOUT, HEALTH_WAITING, HEALTH_WAITING,
     DIAG_SENSOR_FAULT, false},

    {HEALTH_TIMEOUT, HEALTH_WAITING, HEALTH_OK,
     DIAG_SENSOR_FAULT, false},

    {HEALTH_TIMEOUT, HEALTH_WAITING, HEALTH_TIMEOUT,
     DIAG_SENSOR_FAULT, true},

    {HEALTH_TIMEOUT, HEALTH_OK, HEALTH_WAITING,
     DIAG_SENSOR_FAULT, false},

    {HEALTH_TIMEOUT, HEALTH_OK, HEALTH_OK,
     DIAG_SENSOR_FAULT, false},

    {HEALTH_TIMEOUT, HEALTH_OK, HEALTH_TIMEOUT,
     DIAG_SENSOR_FAULT, true},

    {HEALTH_TIMEOUT, HEALTH_TIMEOUT, HEALTH_WAITING,
     DIAG_MULTIPLE_FAULTS, false},

    {HEALTH_TIMEOUT, HEALTH_TIMEOUT, HEALTH_OK,
     DIAG_MULTIPLE_FAULTS, false},

    {HEALTH_TIMEOUT, HEALTH_TIMEOUT, HEALTH_TIMEOUT,
     DIAG_MULTIPLE_FAULTS, true}
};

static void test_all_combinations(void)
{
    size_t count = sizeof(test_cases) /
                   sizeof(test_cases[0]);

    assert(count == 27u);

    for (size_t i = 0u; i < count; i++)
    {
        const diagnostic_test_case_t *test =
            &test_cases[i];

        diagnostic_result_t result =
            diagnostics_evaluate(
                test->sensor,
                test->communication,
                test->receiver);

        if (result.state != test->expected_state ||
            result.downstream_data_loss !=
                test->expected_data_loss)
        {
            fprintf(stderr,
                    "Diagnostic case %zu failed\n",
                    i + 1u);
        }

        assert(result.state == test->expected_state);

        assert(result.downstream_data_loss ==
               test->expected_data_loss);
    }

    printf("All %zu diagnostic combinations passed\n",
           count);
}

static void test_state_names(void)
{
    assert(strcmp(
        diagnostics_state_name(DIAG_INITIALIZING),
        "INITIALIZING") == 0);

    assert(strcmp(
        diagnostics_state_name(DIAG_NOMINAL),
        "NOMINAL") == 0);

    assert(strcmp(
        diagnostics_state_name(DIAG_SENSOR_FAULT),
        "SENSOR_FAULT") == 0);

    assert(strcmp(
        diagnostics_state_name(DIAG_COMMUNICATION_FAULT),
        "COMMUNICATION_FAULT") == 0);

    assert(strcmp(
        diagnostics_state_name(DIAG_RECEIVER_DATA_LOSS),
        "RECEIVER_DATA_LOSS") == 0);

    assert(strcmp(
        diagnostics_state_name(DIAG_MULTIPLE_FAULTS),
        "MULTIPLE_FAULTS") == 0);

    assert(strcmp(
        diagnostics_state_name((diagnostic_state_t)99),
        "UNKNOWN") == 0);

    printf("All 7 diagnostic state name checks passed\n");
}

int main(void)
{
    test_all_combinations();
    test_state_names();

    printf("All diagnostic tests passed\n");

    return 0;
}
