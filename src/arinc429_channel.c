
#include "altair/arinc429_channel.h"

void arinc429_channel_init(arinc429_channel_t *channel)
{
    if (channel == NULL)
    {
        return;
    }

    channel->head = 0u;
    channel->tail = 0u;
    channel->count = 0u;
}


bool arinc429_channel_send(arinc429_channel_t *channel,
                           uint32_t word)
{
    if (channel == NULL)
    {
        return false;
    }

    //reject the word if the buffer is full

    if (channel->count >= ARINC429_CHANNEL_CAPACITY)
    {
        return false;
    }

    // store the word at the current write position

    channel->words[channel->tail] = word;

    //advance the write position

    channel->tail++;

    if (channel->tail == ARINC429_CHANNEL_CAPACITY)
    {
        channel->tail = 0u;
    }

    channel->count++;

    return true;
}


bool arinc429_channel_receive(arinc429_channel_t *channel,
                              uint32_t *word)
{
    if (channel == NULL || word == NULL)
    {
        return false;
    }

    // reject the request if the buffer is empty

    if (channel->count == 0u)
    {
        return false;
    }

    // retrieve the oldest word

    *word = channel->words[channel->head];

    // advance the read position

    channel->head++;

    if (channel->head == ARINC429_CHANNEL_CAPACITY)
    {
        channel->head = 0u;
    }

    channel->count--;

    return true;
}
