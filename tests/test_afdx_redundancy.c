#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "altair/afdx_redundancy.h"

static void test_initialization(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(system.networks[AFDX_NETWORK_A].operational);
    assert(system.networks[AFDX_NETWORK_B].operational);

    assert(system.receiver.frames_accepted == 0u);
    assert(system.receiver.duplicates_discarded == 0u);

    assert(afdx_redundancy_get_state(&system)
           == AFDX_REDUNDANCY_NOMINAL);
}

static void test_nominal_delivery(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_redundancy_send(
        &system, 128u, 10000u, 0u) == AFDX_TX_OK);

    assert(system.networks[AFDX_NETWORK_A]
           .frames_delivered == 1u);

    assert(system.networks[AFDX_NETWORK_B]
           .frames_delivered == 1u);

    assert(system.receiver.frames_accepted == 1u);
    assert(system.receiver.duplicates_discarded == 1u);
    assert(system.receiver.last_payload == 10000u);
}

static void test_network_a_failure(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, false));

    assert(afdx_redundancy_send(
        &system, 128u, 12000u, 0u) == AFDX_TX_OK);

    assert(system.networks[AFDX_NETWORK_A]
           .frames_dropped == 1u);

    assert(system.networks[AFDX_NETWORK_B]
           .frames_delivered == 1u);

    assert(system.receiver.frames_accepted == 1u);
    assert(system.receiver.duplicates_discarded == 0u);
    assert(system.receiver.last_payload == 12000u);

    assert(afdx_redundancy_get_state(&system)
           == AFDX_REDUNDANCY_DEGRADED);
}

static void test_network_b_failure(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_B, false));

    assert(afdx_redundancy_send(
        &system, 128u, 13000u, 0u) == AFDX_TX_OK);

    assert(system.networks[AFDX_NETWORK_A]
           .frames_delivered == 1u);

    assert(system.networks[AFDX_NETWORK_B]
           .frames_dropped == 1u);

    assert(system.receiver.frames_accepted == 1u);
    assert(system.receiver.last_payload == 13000u);

    assert(afdx_redundancy_get_state(&system)
           == AFDX_REDUNDANCY_DEGRADED);
}

static void test_dual_network_failure(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, false));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_B, false));

    assert(afdx_redundancy_send(
        &system, 128u, 14000u, 0u) == AFDX_TX_OK);

    assert(system.networks[AFDX_NETWORK_A]
           .frames_dropped == 1u);

    assert(system.networks[AFDX_NETWORK_B]
           .frames_dropped == 1u);

    assert(system.receiver.frames_accepted == 0u);
    assert(!system.receiver.has_received);

    assert(afdx_redundancy_get_state(&system)
           == AFDX_REDUNDANCY_FAILED);
}

static void test_network_recovery(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_redundancy_send(
        &system, 128u, 10000u, 0u) == AFDX_TX_OK);

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, false));

    assert(afdx_redundancy_send(
        &system, 128u, 11000u, 8u) == AFDX_TX_OK);

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, true));

    assert(afdx_redundancy_send(
        &system, 128u, 12000u, 16u) == AFDX_TX_OK);

    assert(system.receiver.frames_accepted == 3u);
    assert(system.receiver.duplicates_discarded == 2u);
    assert(system.receiver.sequence_errors == 0u);

    assert(system.networks[AFDX_NETWORK_A]
           .frames_delivered == 2u);

    assert(system.networks[AFDX_NETWORK_B]
           .frames_delivered == 3u);

    assert(afdx_redundancy_get_state(&system)
           == AFDX_REDUNDANCY_NOMINAL);
}

static void test_sequence_discontinuity(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_redundancy_send(
        &system, 128u, 10000u, 0u) == AFDX_TX_OK);

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, false));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_B, false));

    assert(afdx_redundancy_send(
        &system, 128u, 11000u, 8u) == AFDX_TX_OK);

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_B, true));

    assert(afdx_redundancy_send(
        &system, 128u, 12000u, 16u) == AFDX_TX_OK);

    assert(system.receiver.frames_accepted == 2u);
    assert(system.receiver.sequence_errors == 1u);
    assert(system.receiver.last_sequence == 3u);
    assert(system.receiver.last_payload == 12000u);
}

static void test_bag_enforcement(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_redundancy_send(
        &system, 128u, 10000u, 0u) == AFDX_TX_OK);

    assert(afdx_redundancy_send(
        &system, 128u, 11000u, 4u)
        == AFDX_TX_BAG_VIOLATION);

    assert(system.receiver.frames_accepted == 1u);
    assert(system.receiver.duplicates_discarded == 1u);
    assert(system.vl.frames_rejected == 1u);

    assert(afdx_redundancy_send(
        &system, 128u, 12000u, 8u) == AFDX_TX_OK);

    assert(system.receiver.last_sequence == 2u);
    assert(system.receiver.frames_accepted == 2u);
}

static void test_sequence_wrap(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 1u, 512u));

    for (uint64_t i = 0u; i < 256u; i++)
    {
        assert(afdx_redundancy_send(
            &system,
            128u,
            (uint32_t)i,
            i) == AFDX_TX_OK);
    }

    assert(system.receiver.frames_accepted == 256u);
    assert(system.receiver.duplicates_discarded == 256u);
    assert(system.receiver.sequence_errors == 0u);
    assert(system.receiver.last_sequence == 1u);
}

static void test_invalid_frames(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    afdx_frame_t frame = {
        .vl_id = 200u,
        .frame_size = 128u,
        .sequence = 1u,
        .payload = 10000u
    };

    assert(!afdx_receiver_accept(
        &system.receiver, &frame));

    frame.vl_id = 100u;
    frame.sequence = 0u;

    assert(!afdx_receiver_accept(
        &system.receiver, &frame));

    frame.sequence = 1u;
    frame.frame_size = 63u;

    assert(!afdx_receiver_accept(
        &system.receiver, &frame));

    frame.frame_size = 1519u;

    assert(!afdx_receiver_accept(
        &system.receiver, &frame));

    assert(system.receiver.invalid_frames == 4u);
    assert(system.receiver.frames_accepted == 0u);
}

static void test_invalid_arguments(void)
{
    afdx_redundancy_t system;

    assert(!afdx_redundancy_init(
        NULL, 100u, 8u, 512u));

    assert(!afdx_redundancy_init(
        &system, 100u, 3u, 512u));

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(!afdx_network_set_state(
        NULL, AFDX_NETWORK_A, false));

    assert(!afdx_network_set_state(
        &system, AFDX_NETWORK_COUNT, false));

    assert(!afdx_receiver_accept(
        &system.receiver, NULL));

    assert(!afdx_receiver_accept(NULL, NULL));

    assert(afdx_redundancy_send(
        NULL, 128u, 10000u, 0u)
        == AFDX_TX_INVALID_ARGUMENT);

    assert(afdx_redundancy_get_state(NULL)
           == AFDX_REDUNDANCY_FAILED);
}

static void test_state_names(void)
{
    assert(strcmp(
        afdx_redundancy_state_name(
            AFDX_REDUNDANCY_NOMINAL),
        "NOMINAL") == 0);

    assert(strcmp(
        afdx_redundancy_state_name(
            AFDX_REDUNDANCY_DEGRADED),
        "DEGRADED") == 0);

    assert(strcmp(
        afdx_redundancy_state_name(
            AFDX_REDUNDANCY_FAILED),
        "FAILED") == 0);

    assert(strcmp(
        afdx_redundancy_state_name(
            (afdx_redundancy_state_t)99),
        "UNKNOWN") == 0);
}

int main(void)
{
    test_initialization();
    test_nominal_delivery();
    test_network_a_failure();
    test_network_b_failure();
    test_dual_network_failure();
    test_network_recovery();
    test_sequence_discontinuity();
    test_bag_enforcement();
    test_sequence_wrap();
    test_invalid_frames();
    test_invalid_arguments();
    test_state_names();

    printf("All 12 AFDX redundancy tests passed\n");

    return 0;
}