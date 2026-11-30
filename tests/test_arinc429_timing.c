
#include "altair/arinc429_timing.h"

#include <assert.h>
#include <stdio.h>

static void test_low_speed(void)
{
    assert(arinc429_bit_time_us(ARINC429_LOW_SPEED) == 80u);
    assert(arinc429_word_time_us(ARINC429_LOW_SPEED) == 2560u);
    assert(arinc429_gap_time_us(ARINC429_LOW_SPEED) == 320u);
    assert(arinc429_interval_us(ARINC429_LOW_SPEED) == 2880u);

    printf("[PASS] Low-speed transmission timing\n");
}

static void test_high_speed(void)
{
    assert(arinc429_bit_time_us(ARINC429_HIGH_SPEED) == 10u);
    assert(arinc429_word_time_us(ARINC429_HIGH_SPEED) == 320u);
    assert(arinc429_gap_time_us(ARINC429_HIGH_SPEED) == 40u);
    assert(arinc429_interval_us(ARINC429_HIGH_SPEED) == 360u);

    printf("[PASS] High-speed transmission timing\n");
}

static void test_invalid_speed(void)
{
    arinc429_speed_t invalid = (arinc429_speed_t)50000;

    assert(arinc429_bit_time_us(invalid) == 0u);
    assert(arinc429_word_time_us(invalid) == 0u);
    assert(arinc429_gap_time_us(invalid) == 0u);
    assert(arinc429_interval_us(invalid) == 0u);

    printf("[PASS] Invalid speed rejection\n");
}

int main(void)
{
    test_low_speed();
    test_high_speed();
    test_invalid_speed();

    printf("\nAll ARINC 429 timing tests passed.\n");

    return 0;
}
