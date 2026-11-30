#ifndef ALTAIR_AFDX_REDUNDANCY_H
#define ALTAIR_AFDX_REDUNDANCY_H

#include <stdbool.h>
#include <stdint.h>

#include "altair/afdx.h"

typedef enum
{
    AFDX_NETWORK_A,
    AFDX_NETWORK_B,
    AFDX_NETWORK_COUNT
} afdx_network_id_t;

typedef enum
{
    AFDX_REDUNDANCY_NOMINAL,
    AFDX_REDUNDANCY_DEGRADED,
    AFDX_REDUNDANCY_FAILED
} afdx_redundancy_state_t;

typedef struct
{
    uint16_t vl_id;
    uint16_t frame_size;
    uint8_t sequence;
    uint32_t payload;
} afdx_frame_t;

typedef struct
{
    bool operational;

    uint64_t frames_delivered;
    uint64_t frames_dropped;
} afdx_network_t;

typedef struct
{
    uint16_t vl_id;

    bool has_received;
    uint8_t last_sequence;

    uint64_t frames_accepted;
    uint64_t duplicates_discarded;
    uint64_t invalid_frames;
    uint64_t sequence_errors;

    uint32_t last_payload;
} afdx_receiver_t;

typedef struct
{
    afdx_vl_t vl;

    afdx_network_t networks[AFDX_NETWORK_COUNT];

    afdx_receiver_t receiver;
} afdx_redundancy_t;

bool afdx_redundancy_init(
    afdx_redundancy_t *system,
    uint16_t vl_id,
    uint16_t bag_ms,
    uint16_t max_frame_size);

bool afdx_network_set_state(
    afdx_redundancy_t *system,
    afdx_network_id_t network,
    bool operational);

bool afdx_receiver_accept(
    afdx_receiver_t *receiver,
    const afdx_frame_t *frame);

afdx_tx_result_t afdx_redundancy_send(
    afdx_redundancy_t *system,
    uint16_t frame_size,
    uint32_t payload,
    uint64_t now_ms);

afdx_redundancy_state_t afdx_redundancy_get_state(
    const afdx_redundancy_t *system);

const char *afdx_redundancy_state_name(
    afdx_redundancy_state_t state);

#endif