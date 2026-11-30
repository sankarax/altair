
#include "altair/voter.h"

#include <stddef.h>


static uint32_t difference(uint32_t a, uint32_t b)
{
    if (a >= b)
    {
        return a - b;
    }

    return b - a;
}


voter_result_t voter_evaluate(
    const voter_input_t inputs[VOTER_CHANNEL_COUNT],
    uint32_t tolerance)
{
    voter_result_t result;

    // assume failure until agreement is found

    result.state = VOTER_FAILED;
    result.output_valid = false;
    result.output = 0u;
    result.accepted_mask = 0u;

    if (inputs == NULL)
    {
        return result;
    }

    unsigned int agreeing_pairs = 0u;

    unsigned int best_first = 0u;
    unsigned int best_second = 0u;

    uint32_t best_difference = UINT32_MAX;

    // compare every possible pair of channels

    for (unsigned int first = 0u;
         first < VOTER_CHANNEL_COUNT;
         first++)
    {
        if (!inputs[first].valid)
        {
            continue;
        }

        for (unsigned int second = first + 1u;
             second < VOTER_CHANNEL_COUNT;
             second++)
        {
            if (!inputs[second].valid)
            {
                continue;
            }

            uint32_t first_value = inputs[first].value;
            uint32_t second_value = inputs[second].value;

            uint32_t delta = difference(
                first_value,
                second_value
            );

            if (delta <= tolerance)
            {
                agreeing_pairs++;

                bool first_agreement = agreeing_pairs == 1u;
                bool closer_pair = delta < best_difference;

                if (first_agreement || closer_pair)
                {
                    best_difference = delta;

                    best_first = first;
                    best_second = second;
                }
            }
        }
    }

    // no agreeing channels

    if (agreeing_pairs == 0u)
    {
        return result;
    }

    result.output_valid = true;

    // all three channels agree

    if (agreeing_pairs == 3u)
    {
        result.state = VOTER_NOMINAL;

        uint64_t sum = inputs[0].value;

        sum = sum + inputs[1].value;
        sum = sum + inputs[2].value;

        uint64_t average = sum / 3u;

        result.output = (uint32_t)average;
        result.accepted_mask = 0x07u;
    }
    else
    {
        // use the closest agreeing pair

        result.state = VOTER_DEGRADED;

        uint64_t sum = inputs[best_first].value;

        sum = sum + inputs[best_second].value;

        uint64_t average = sum / 2u;

        result.output = (uint32_t)average;

        // identify the accepted channels

        uint32_t first_mask = 1u << best_first;
        uint32_t second_mask = 1u << best_second;

        uint32_t combined_mask = first_mask | second_mask;

        result.accepted_mask = (uint8_t)combined_mask;
    }

    return result;
}


const char *voter_state_name(voter_state_t state)
{
    switch (state)
    {
        case VOTER_NOMINAL:
            return "NOMINAL";

        case VOTER_DEGRADED:
            return "DEGRADED";

        case VOTER_FAILED:
            return "FAILED";

        default:
            return "UNKNOWN";
    }
}
