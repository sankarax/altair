
#include "altair/arinc429.h"
#include <stddef.h>

static uint8_t count_set_bits(uint32_t value)
{
    uint8_t count = 0u;

    while (value != 0u)
    {
        uint32_t lowest_bit = value & 1u;

        if (lowest_bit == 1u)
        {
            count++;
        }

        value = value >> 1;
    }

    return count;
}


bool arinc429_check_parity(uint32_t word)
{
    uint8_t bit_count = count_set_bits(word);

    bool odd_parity = (bit_count % 2u) == 1u;

    return odd_parity;
}


bool arinc429_encode(const arinc429_message_t *message,
                     uint32_t *word)
{
    if (message == NULL || word == NULL)
    {
        return false;
    }

    // validate the input fields

    if (message->sdi > 3u)
    {
        return false;
    }

    if (message->data > 0x7FFFFu)
    {
        return false;
    }

    if (message->ssm > 3u)
    {
        return false;
    }

    // position each field within the 32-bit word

    uint32_t label_bits = message->label;

    uint32_t sdi_bits = (uint32_t)message->sdi;
    sdi_bits = sdi_bits << 8;

    uint32_t data_bits = message->data;
    data_bits = data_bits << 10;

    uint32_t ssm_bits = (uint32_t)message->ssm;
    ssm_bits = ssm_bits << 29;

    // combine the fields

    uint32_t encoded = 0u;

    encoded = encoded | label_bits;
    encoded = encoded | sdi_bits;
    encoded = encoded | data_bits;
    encoded = encoded | ssm_bits;

    // set the parity bit if required

    if (!arinc429_check_parity(encoded))
    {
        encoded = encoded | ARINC429_PARITY_MASK;
    }

    *word = encoded;

    return true;
}


bool arinc429_decode(uint32_t word,
                     arinc429_message_t *message)
{
    if (message == NULL)
    {
        return false;
    }

    if (!arinc429_check_parity(word))
    {
        return false;
    }

    // extract the label

    uint32_t label_bits = word & ARINC429_LABEL_MASK;

    message->label = (uint8_t)label_bits;

    // extract the sdi

    uint32_t sdi_bits = word & ARINC429_SDI_MASK;
    sdi_bits = sdi_bits >> 8;

    message->sdi = (uint8_t)sdi_bits;

    // extract the data

    uint32_t data_bits = word & ARINC429_DATA_MASK;
    data_bits = data_bits >> 10;

    message->data = data_bits;

    // extract the ssm

    uint32_t ssm_bits = word & ARINC429_SSM_MASK;
    ssm_bits = ssm_bits >> 29;

    message->ssm = (uint8_t)ssm_bits;

    return true;
}
