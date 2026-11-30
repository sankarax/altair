
#ifndef ALTAIR_ARINC429_TIMING_H
#define ALTAIR_ARINC429_TIMING_H

#include <stdint.h>

#define ARINC429_WORD_BITS 32u
#define ARINC429_GAP_BITS  4u

typedef enum
{
    ARINC429_LOW_SPEED  = 12500,
    ARINC429_HIGH_SPEED = 100000
} arinc429_speed_t;

uint32_t arinc429_bit_time_us(arinc429_speed_t speed);

uint32_t arinc429_word_time_us(arinc429_speed_t speed);

uint32_t arinc429_gap_time_us(arinc429_speed_t speed);

uint32_t arinc429_interval_us(arinc429_speed_t speed);

#endif
