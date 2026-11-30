
#include "altair/arinc429_tx.h"

#include <stddef.h>

bool arinc429_tx_init(arinc429_tx_t *tx,
                     arinc429_speed_t speed,
                     arinc429_channel_t *channel)
{
    if (tx == NULL || channel == NULL)
    {
        return false;
    }

    uint32_t bit_time = arinc429_bit_time_us(speed);

    if (bit_time == 0u)
    {
        return false;
    }

    // initialize transmitter fields

    tx->state = ARINC429_TX_IDLE;
    tx->speed = speed;
    tx->channel = channel;

    tx->active_word = 0u;

    tx->completion_us = 0u;
    tx->ready_us = 0u;
    tx->last_update_us = 0u;

    tx->words_delivered = 0u;
    tx->words_dropped = 0u;

    return true;
}


bool arinc429_tx_update(arinc429_tx_t *tx,
                       uint64_t now_us)
{
    if (tx == NULL)
    {
        return false;
    }

    // reject a backward clock

    if (now_us < tx->last_update_us)
    {
        return false;
    }

    tx->last_update_us = now_us;

    // check whether transmission has finished

    bool transmitting =
        tx->state == ARINC429_TX_TRANSMITTING;

    bool transmission_complete =
        now_us >= tx->completion_us;

    if (transmitting && transmission_complete)
    {
        bool delivered = arinc429_channel_send(
            tx->channel,
            tx->active_word
        );

        if (delivered)
        {
            tx->words_delivered++;
        }
        else
        {
            tx->words_dropped++;
        }

        tx->state = ARINC429_TX_GAP;
    }

    // check whether the interword gap has finished

    bool waiting_in_gap =
        tx->state == ARINC429_TX_GAP;

    bool gap_complete =
        now_us >= tx->ready_us;

    if (waiting_in_gap && gap_complete)
    {
        tx->state = ARINC429_TX_IDLE;
    }

    return true;
}


bool arinc429_tx_start(arinc429_tx_t *tx,
                      uint32_t word,
                      uint64_t now_us)
{
    bool updated = arinc429_tx_update(tx, now_us);

    if (!updated)
    {
        return false;
    }

    if (tx->state != ARINC429_TX_IDLE)
    {
        return false;
    }

    // calculate transmission timing

    uint32_t word_time =
        arinc429_word_time_us(tx->speed);

    uint32_t interval =
        arinc429_interval_us(tx->speed);

    // prevent timestamp overflow

    uint64_t latest_start_time = UINT64_MAX - interval;

    if (now_us > latest_start_time)
    {
        return false;
    }

    // start transmission

    tx->active_word = word;

    tx->completion_us = now_us + word_time;
    tx->ready_us = now_us + interval;

    tx->state = ARINC429_TX_TRANSMITTING;

    return true;
}
