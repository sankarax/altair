
#ifndef ALTAIR_ARINC429_H
#define ALTAIR_ARINC429_H

#include <stdbool.h>
#include <stdint.h>

#define ARINC429_LABEL_MASK   0x000000FFu
#define ARINC429_SDI_MASK     0x00000300u
#define ARINC429_DATA_MASK    0x1FFFFC00u
#define ARINC429_SSM_MASK     0x60000000u
#define ARINC429_PARITY_MASK  0x80000000u

typedef struct
{
    uint8_t label;
    uint8_t sdi;
    uint32_t data;
    uint8_t ssm;
} arinc429_message_t;

bool arinc429_encode(const arinc429_message_t *message,
                     uint32_t *word);

bool arinc429_decode(uint32_t word, arinc429_message_t *message);

bool arinc429_check_parity(uint32_t word);

#endif
