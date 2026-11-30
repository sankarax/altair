#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "altair/voter.h"

static void test_nominal(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10020u, true},
        {10040u, true}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_NOMINAL);
    assert(result.output_valid);
    assert(result.output == 10020u);
    assert(result.accepted_mask == 0x07u);
}

static void test_single_fault(void)
{
    for (unsigned int failed = 0u;
         failed < VOTER_CHANNEL_COUNT;
         failed++)
    {
        voter_input_t inputs[] = {
            {10000u, true},
            {10000u, true},
            {10000u, true}
        };

        inputs[failed].value = 15000u;

        voter_result_t result =
            voter_evaluate(inputs, 50u);

        assert(result.state == VOTER_DEGRADED);
        assert(result.output_valid);
        assert(result.output == 10000u);

        assert(result.accepted_mask ==
               (uint8_t)(0x07u & ~(1u << failed)));
    }
}

static void test_invalid_channel(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10020u, true},
        {15000u, false}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_DEGRADED);
    assert(result.output_valid);
    assert(result.output == 10010u);
    assert(result.accepted_mask == 0x03u);
}

static void test_no_agreement(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {12000u, true},
        {15000u, true}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_FAILED);
    assert(!result.output_valid);
    assert(result.accepted_mask == 0u);
}

static void test_insufficient_channels(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10000u, false},
        {10000u, false}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_FAILED);
    assert(!result.output_valid);

    inputs[0].valid = false;

    result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_FAILED);
    assert(!result.output_valid);
}

static void test_tolerance_boundary(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10050u, true},
        {15000u, true}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.output_valid);
    assert(result.output == 10025u);

    result = voter_evaluate(inputs, 49u);

    assert(!result.output_valid);
}

static void test_closest_pair(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10040u, true},
        {10060u, true}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_DEGRADED);
    assert(result.output == 10050u);
    assert(result.accepted_mask == 0x06u);
}

static void test_equal_pair_distance(void)
{
    voter_input_t inputs[] = {
        {10000u, true},
        {10040u, true},
        {10080u, true}
    };

    voter_result_t result = voter_evaluate(inputs, 50u);

    assert(result.state == VOTER_DEGRADED);
    assert(result.output == 10020u);
    assert(result.accepted_mask == 0x03u);
}

static void test_overflow_protection(void)
{
    voter_input_t inputs[] = {
        {UINT32_MAX, true},
        {UINT32_MAX, true},
        {UINT32_MAX, true}
    };

    voter_result_t result = voter_evaluate(inputs, 0u);

    assert(result.state == VOTER_NOMINAL);
    assert(result.output == UINT32_MAX);

    inputs[2].valid = false;

    result = voter_evaluate(inputs, 0u);

    assert(result.state == VOTER_DEGRADED);
    assert(result.output == UINT32_MAX);
}

static void test_invalid_argument(void)
{
    voter_result_t result = voter_evaluate(NULL, 50u);

    assert(result.state == VOTER_FAILED);
    assert(!result.output_valid);
}

static void test_state_names(void)
{
    assert(strcmp(
        voter_state_name(VOTER_NOMINAL),
        "NOMINAL") == 0);

    assert(strcmp(
        voter_state_name(VOTER_DEGRADED),
        "DEGRADED") == 0);

    assert(strcmp(
        voter_state_name(VOTER_FAILED),
        "FAILED") == 0);

    assert(strcmp(
        voter_state_name((voter_state_t)99),
        "UNKNOWN") == 0);
}

int main(void)
{
    test_nominal();
    test_single_fault();
    test_invalid_channel();
    test_no_agreement();
    test_insufficient_channels();
    test_tolerance_boundary();
    test_closest_pair();
    test_equal_pair_distance();
    test_overflow_protection();
    test_invalid_argument();
    test_state_names();

    printf("All 11 voter tests passed\n");

    return 0;
}