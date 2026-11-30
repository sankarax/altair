
#ifndef ALTAIR_ARINC429_TX_H
#define ALTAIR_ARINC429_TX_H

#include <stdbool.h>
#include <stdint.h>

#include "altair/arinc429_channel.h"
#include "altair/arinc429_timing.h"

typedef enum
{
    ARINC429_TX_IDLE,
    ARINC429_TX_TRANSMITTING,
    ARINC429_TX_GAP
} arinc429_tx_state_t;

typedef struct
{
    arinc429_tx_state_t state;
    arinc429_speed_t speed;

    uint32_t active_word;

    uint64_t completion_us;
    uint64_t ready_us;
    uint64_t last_update_us;

    uint64_t words_delivered;
    uint64_t words_dropped;

    arinc429_channel_t *channel;
} arinc429_tx_t;

bool arinc429_tx_init(arinc429_tx_t *tx,
                      arinc429_speed_t speed,
                      arinc429_channel_t *channel);

bool arinc429_tx_start(arinc429_tx_t *tx,
                       uint32_t word,
                       uint64_t now_us);

bool arinc429_tx_update(arinc429_tx_t *tx,
                        uint64_t now_us);

#endif
