#ifndef ALTAIR_VOTER_H
#define ALTAIR_VOTER_H

#include <stdbool.h>
#include <stdint.h>

#define VOTER_CHANNEL_COUNT 3u

typedef enum
{
    VOTER_NOMINAL,
    VOTER_DEGRADED,
    VOTER_FAILED
} voter_state_t;

typedef struct
{
    uint32_t value;
    bool valid;
} voter_input_t;

typedef struct
{
    voter_state_t state;
    bool output_valid;
    uint32_t output;
    uint8_t accepted_mask;
} voter_result_t;

voter_result_t voter_evaluate(
    const voter_input_t inputs[VOTER_CHANNEL_COUNT],
    uint32_t tolerance);

const char *voter_state_name(voter_state_t state);

#endif