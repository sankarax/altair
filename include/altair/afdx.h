#ifndef ALTAIR_AFDX_H
#define ALTAIR_AFDX_H

#include <stdbool.h>
#include <stdint.h>

#define AFDX_MIN_FRAME_SIZE 64u
#define AFDX_MAX_FRAME_SIZE 1518u

typedef enum
{
    AFDX_TX_OK,
    AFDX_TX_BAG_VIOLATION,
    AFDX_TX_INVALID_SIZE,
    AFDX_TX_INVALID_ARGUMENT
} afdx_tx_result_t;

typedef struct
{
    uint16_t vl_id;
    uint16_t bag_ms;
    uint16_t max_frame_size;

    uint64_t last_tx_ms;
    uint64_t frames_sent;
    uint64_t frames_rejected;

    uint8_t sequence;
    bool has_transmitted;
} afdx_vl_t;

bool afdx_vl_init(afdx_vl_t *vl,
                  uint16_t vl_id,
                  uint16_t bag_ms,
                  uint16_t max_frame_size);

afdx_tx_result_t afdx_vl_transmit(
    afdx_vl_t *vl,
    uint16_t frame_size,
    uint64_t now_ms,
    uint8_t *sequence);

#endif