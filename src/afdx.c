
#include "altair/afdx.h"
#include <stddef.h>


static bool valid_bag(uint16_t bag_ms)
{
    switch (bag_ms)
    {
        case 1u:
        case 2u:
        case 4u:
        case 8u:
        case 16u:
        case 32u:
        case 64u:
        case 128u:
            return true;

        default:
            return false;
    }
}


bool afdx_vl_init(afdx_vl_t *vl,
                  uint16_t vl_id,
                  uint16_t bag_ms,
                  uint16_t max_frame_size)
{
    if (vl == NULL)
    {
        return false;
    }

    // validate the bandwidth allocation gap

    if (!valid_bag(bag_ms))
    {
        return false;
    }

    // validate the maximum frame size

    if (max_frame_size < AFDX_MIN_FRAME_SIZE ||
        max_frame_size > AFDX_MAX_FRAME_SIZE)
    {
        return false;
    }

    // initialize the virtual link

    vl->vl_id = vl_id;
    vl->bag_ms = bag_ms;
    vl->max_frame_size = max_frame_size;

    vl->last_tx_ms = 0u;
    vl->frames_sent = 0u;
    vl->frames_rejected = 0u;

    vl->sequence = 1u;
    vl->has_transmitted = false;

    return true;
}


afdx_tx_result_t afdx_vl_transmit(
    afdx_vl_t *vl,
    uint16_t frame_size,
    uint64_t now_ms,
    uint8_t *sequence)
{
    if (vl == NULL || sequence == NULL)
    {
        return AFDX_TX_INVALID_ARGUMENT;
    }

    // reject a backward clock

    if (vl->has_transmitted)
    {
        if (now_ms < vl->last_tx_ms)
        {
            return AFDX_TX_INVALID_ARGUMENT;
        }
    }

    // validate the frame size

    if (frame_size < AFDX_MIN_FRAME_SIZE ||
        frame_size > vl->max_frame_size)
    {
        vl->frames_rejected++;

        return AFDX_TX_INVALID_SIZE;
    }

    // enforce the bandwidth allocation gap

    if (vl->has_transmitted)
    {
        uint64_t elapsed_ms =
            now_ms - vl->last_tx_ms;

        if (elapsed_ms < vl->bag_ms)
        {
            vl->frames_rejected++;

            return AFDX_TX_BAG_VIOLATION;
        }
    }

    // assign the current sequence number

    *sequence = vl->sequence;

    // prepare the next sequence number

    if (vl->sequence == 255u)
    {
        vl->sequence = 1u;
    }
    else
    {
        vl->sequence++;
    }

    // record the successful transmission

    vl->last_tx_ms = now_ms;
    vl->has_transmitted = true;
    vl->frames_sent++;

    return AFDX_TX_OK;
}
