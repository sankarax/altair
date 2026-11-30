
#ifndef ALTAIR_ARINC429_CHANNEL_H
#define ALTAIR_ARINC429_CHANNEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ARINC429_CHANNEL_CAPACITY 16u

typedef struct
{
    uint32_t words[ARINC429_CHANNEL_CAPACITY];
    size_t head;
    size_t tail;
    size_t count;
} arinc429_channel_t;

void arinc429_channel_init(arinc429_channel_t *channel);

bool arinc429_channel_send(arinc429_channel_t *channel,
                           uint32_t word);

bool arinc429_channel_receive(arinc429_channel_t *channel,
                              uint32_t *word);

#endif
