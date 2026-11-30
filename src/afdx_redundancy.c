
#include "altair/afdx_redundancy.h"

#include <stddef.h>


bool afdx_redundancy_init(
    afdx_redundancy_t *system,
    uint16_t vl_id,
    uint16_t bag_ms,
    uint16_t max_frame_size)
{
    if (system == NULL)
    {
        return false;
    }

    // initialize the virtual link

    afdx_vl_t vl;

    bool initialized = afdx_vl_init(
        &vl,
        vl_id,
        bag_ms,
        max_frame_size
    );

    if (!initialized)
    {
        return false;
    }

    system->vl = vl;

    // initialize both networks

    for (unsigned int i = 0u;
         i < AFDX_NETWORK_COUNT;
         i++)
    {
        system->networks[i].operational = true;

        system->networks[i].frames_delivered = 0u;
        system->networks[i].frames_dropped = 0u;
    }

    // initialize the receiver

    system->receiver.vl_id = vl_id;

    system->receiver.has_received = false;
    system->receiver.last_sequence = 0u;
    system->receiver.last_payload = 0u;

    system->receiver.frames_accepted = 0u;
    system->receiver.duplicates_discarded = 0u;
    system->receiver.invalid_frames = 0u;
    system->receiver.sequence_errors = 0u;

    return true;
}


bool afdx_network_set_state(
    afdx_redundancy_t *system,
    afdx_network_id_t network,
    bool operational)
{
    if (system == NULL)
    {
        return false;
    }

    if ((unsigned int)network >= AFDX_NETWORK_COUNT)
    {
        return false;
    }

    system->networks[network].operational = operational;

    return true;
}


bool afdx_receiver_accept(
    afdx_receiver_t *receiver,
    const afdx_frame_t *frame)
{
    if (receiver == NULL || frame == NULL)
    {
        return false;
    }

    // validate the received frame

    bool wrong_vl =
        frame->vl_id != receiver->vl_id;

    bool invalid_sequence =
        frame->sequence == 0u;

    bool invalid_size =
        frame->frame_size < AFDX_MIN_FRAME_SIZE ||
        frame->frame_size > AFDX_MAX_FRAME_SIZE;

    if (wrong_vl || invalid_sequence || invalid_size)
    {
        receiver->invalid_frames++;

        return false;
    }

    if (receiver->has_received)
    {
        // reject duplicate frames

        if (frame->sequence == receiver->last_sequence)
        {
            receiver->duplicates_discarded++;

            return false;
        }

        // calculate the expected sequence number

        uint8_t expected_sequence;

        if (receiver->last_sequence == 255u)
        {
            expected_sequence = 1u;
        }
        else
        {
            expected_sequence =
                (uint8_t)(receiver->last_sequence + 1u);
        }

        // detect sequence discontinuities

        if (frame->sequence != expected_sequence)
        {
            receiver->sequence_errors++;
        }
    }

    // accept the received frame

    receiver->last_sequence = frame->sequence;
    receiver->last_payload = frame->payload;

    receiver->has_received = true;
    receiver->frames_accepted++;

    return true;
}


afdx_tx_result_t afdx_redundancy_send(
    afdx_redundancy_t *system,
    uint16_t frame_size,
    uint32_t payload,
    uint64_t now_ms)
{
    if (system == NULL)
    {
        return AFDX_TX_INVALID_ARGUMENT;
    }

    // request transmission through the virtual link

    uint8_t sequence;

    afdx_tx_result_t result = afdx_vl_transmit(
        &system->vl,
        frame_size,
        now_ms,
        &sequence
    );

    if (result != AFDX_TX_OK)
    {
        return result;
    }

    // construct the frame

    afdx_frame_t frame;

    frame.vl_id = system->vl.vl_id;
    frame.frame_size = frame_size;
    frame.sequence = sequence;
    frame.payload = payload;

    // transmit the same frame over both networks

    for (unsigned int i = 0u;
         i < AFDX_NETWORK_COUNT;
         i++)
    {
        if (system->networks[i].operational)
        {
            system->networks[i].frames_delivered++;

            afdx_receiver_accept(
                &system->receiver,
                &frame
            );
        }
        else
        {
            system->networks[i].frames_dropped++;
        }
    }

    return AFDX_TX_OK;
}


afdx_redundancy_state_t afdx_redundancy_get_state(
    const afdx_redundancy_t *system)
{
    if (system == NULL)
    {
        return AFDX_REDUNDANCY_FAILED;
    }

    bool network_a =
        system->networks[AFDX_NETWORK_A].operational;

    bool network_b =
        system->networks[AFDX_NETWORK_B].operational;

    if (network_a && network_b)
    {
        return AFDX_REDUNDANCY_NOMINAL;
    }

    if (network_a || network_b)
    {
        return AFDX_REDUNDANCY_DEGRADED;
    }

    return AFDX_REDUNDANCY_FAILED;
}


const char *afdx_redundancy_state_name(
    afdx_redundancy_state_t state)
{
    switch (state)
    {
        case AFDX_REDUNDANCY_NOMINAL:
            return "NOMINAL";

        case AFDX_REDUNDANCY_DEGRADED:
            return "DEGRADED";

        case AFDX_REDUNDANCY_FAILED:
            return "FAILED";

        default:
            return "UNKNOWN";
    }
}
