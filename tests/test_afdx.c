#include <assert.h>
#include <stdio.h>

#include "altair/afdx.h"

static void test_initialization(void)
{
    afdx_vl_t vl;

    assert(afdx_vl_init(&vl, 100u, 8u, 512u));

    assert(vl.vl_id == 100u);
    assert(vl.bag_ms == 8u);
    assert(vl.max_frame_size == 512u);
    assert(vl.frames_sent == 0u);
    assert(vl.sequence == 1u);
    assert(!vl.has_transmitted);
}

static void test_valid_bag_values(void)
{
    afdx_vl_t vl;

    for (unsigned int bag = 1u;
         bag <= 128u;
         bag *= 2u)
    {
        assert(afdx_vl_init(
            &vl, 100u, (uint16_t)bag, 512u));
    }

    assert(!afdx_vl_init(&vl, 100u, 0u, 512u));
    assert(!afdx_vl_init(&vl, 100u, 3u, 512u));
    assert(!afdx_vl_init(&vl, 100u, 10u, 512u));
    assert(!afdx_vl_init(&vl, 100u, 256u, 512u));
}

static void test_bag_enforcement(void)
{
    afdx_vl_t vl;
    uint8_t sequence;

    assert(afdx_vl_init(&vl, 100u, 8u, 512u));

    assert(afdx_vl_transmit(&vl, 128u, 0u, &sequence)
           == AFDX_TX_OK);

    assert(sequence == 1u);

    assert(afdx_vl_transmit(&vl, 128u, 7u, &sequence)
           == AFDX_TX_BAG_VIOLATION);

    assert(afdx_vl_transmit(&vl, 128u, 8u, &sequence)
           == AFDX_TX_OK);

    assert(sequence == 2u);
    assert(vl.frames_sent == 2u);
    assert(vl.frames_rejected == 1u);
}

static void test_frame_size(void)
{
    afdx_vl_t vl;
    uint8_t sequence;

    assert(afdx_vl_init(&vl, 100u, 8u, 512u));

    assert(afdx_vl_transmit(&vl, 63u, 0u, &sequence)
           == AFDX_TX_INVALID_SIZE);

    assert(afdx_vl_transmit(&vl, 513u, 0u, &sequence)
           == AFDX_TX_INVALID_SIZE);

    assert(afdx_vl_transmit(&vl, 64u, 0u, &sequence)
           == AFDX_TX_OK);

    assert(afdx_vl_transmit(&vl, 512u, 8u, &sequence)
           == AFDX_TX_OK);

    assert(vl.frames_sent == 2u);
    assert(vl.frames_rejected == 2u);
}

static void test_sequence_wrap(void)
{
    afdx_vl_t vl;
    uint8_t sequence;

    assert(afdx_vl_init(&vl, 100u, 1u, 512u));

    for (uint64_t i = 0u; i < 256u; i++)
    {
        assert(afdx_vl_transmit(
            &vl, 128u, i, &sequence) == AFDX_TX_OK);

        assert(sequence == (uint8_t)((i % 255u) + 1u));
    }

    assert(vl.frames_sent == 256u);
}

static void test_independent_links(void)
{
    afdx_vl_t first;
    afdx_vl_t second;
    uint8_t sequence;

    assert(afdx_vl_init(&first, 100u, 8u, 512u));
    assert(afdx_vl_init(&second, 200u, 16u, 512u));

    assert(afdx_vl_transmit(&first, 128u, 0u, &sequence)
           == AFDX_TX_OK);

    assert(afdx_vl_transmit(&second, 128u, 0u, &sequence)
           == AFDX_TX_OK);

    assert(afdx_vl_transmit(&first, 128u, 8u, &sequence)
           == AFDX_TX_OK);

    assert(afdx_vl_transmit(&second, 128u, 8u, &sequence)
           == AFDX_TX_BAG_VIOLATION);

    assert(first.frames_sent == 2u);
    assert(second.frames_sent == 1u);
}

static void test_invalid_arguments(void)
{
    afdx_vl_t vl;
    uint8_t sequence;

    assert(!afdx_vl_init(NULL, 100u, 8u, 512u));
    assert(!afdx_vl_init(&vl, 100u, 8u, 63u));
    assert(!afdx_vl_init(&vl, 100u, 8u, 1519u));

    assert(afdx_vl_init(&vl, 100u, 8u, 512u));

    assert(afdx_vl_transmit(NULL, 128u, 0u, &sequence)
           == AFDX_TX_INVALID_ARGUMENT);

    assert(afdx_vl_transmit(&vl, 128u, 0u, NULL)
           == AFDX_TX_INVALID_ARGUMENT);

    assert(afdx_vl_transmit(&vl, 128u, 100u, &sequence)
           == AFDX_TX_OK);

    assert(afdx_vl_transmit(&vl, 128u, 99u, &sequence)
           == AFDX_TX_INVALID_ARGUMENT);
}

int main(void)
{
    test_initialization();
    test_valid_bag_values();
    test_bag_enforcement();
    test_frame_size();
    test_sequence_wrap();
    test_independent_links();
    test_invalid_arguments();

    printf("All 7 AFDX virtual link tests passed\n");

    return 0;
}