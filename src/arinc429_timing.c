
#include "altair/arinc429_timing.h"

uint32_t arinc429_bit_time_us(arinc429_speed_t speed)
{
    if (speed != ARINC429_LOW_SPEED &&
        speed != ARINC429_HIGH_SPEED)
    {
        return 0u;
    }

    return 1000000u / (uint32_t)speed;
}

uint32_t arinc429_word_time_us(arinc429_speed_t speed)
{
    return ARINC429_WORD_BITS *
           arinc429_bit_time_us(speed);
}

uint32_t arinc429_gap_time_us(arinc429_speed_t speed)
{
    return ARINC429_GAP_BITS *
           arinc429_bit_time_us(speed);
}

uint32_t arinc429_interval_us(arinc429_speed_t speed)
{
    return arinc429_word_time_us(speed) +
           arinc429_gap_time_us(speed);
}
