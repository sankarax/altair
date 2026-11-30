
#include "altair/arinc429_tx.h"
#include "altair/arinc429.h"

#include <assert.h>
#include <stdio.h>

static void test_transmission_timing(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    assert(arinc429_tx_start(&tx, 0x1234u, 0u));
    assert(tx.state == ARINC429_TX_TRANSMITTING);

    uint32_t word = 0u;

    assert(arinc429_tx_update(&tx, 319u));
    assert(!arinc429_channel_receive(&channel, &word));

    assert(arinc429_tx_update(&tx, 320u));
    assert(arinc429_channel_receive(&channel, &word));

    assert(word == 0x1234u);
    assert(tx.words_delivered == 1u);
    assert(tx.state == ARINC429_TX_GAP);

    printf("[PASS] Transmission timing\n");
}

static void test_busy_transmitter(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    assert(arinc429_tx_start(&tx, 0x1111u, 0u));
    assert(!arinc429_tx_start(&tx, 0x2222u, 100u));

    assert(tx.active_word == 0x1111u);
    assert(tx.state == ARINC429_TX_TRANSMITTING);

    printf("[PASS] Busy transmitter rejection\n");
}

static void test_interword_gap(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    assert(arinc429_tx_start(&tx, 0x1111u, 0u));

    assert(arinc429_tx_update(&tx, 320u));
    assert(tx.state == ARINC429_TX_GAP);

    assert(!arinc429_tx_start(&tx, 0x2222u, 359u));

    assert(arinc429_tx_start(&tx, 0x2222u, 360u));
    assert(tx.state == ARINC429_TX_TRANSMITTING);

    assert(arinc429_tx_update(&tx, 680u));

    uint32_t word = 0u;

    assert(arinc429_channel_receive(&channel, &word));
    assert(word == 0x1111u);

    assert(arinc429_channel_receive(&channel, &word));
    assert(word == 0x2222u);

    assert(tx.words_delivered == 2u);

    printf("[PASS] Interword gap enforcement\n");
}

static void test_receiver_overflow(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    for (size_t i = 0u; i < ARINC429_CHANNEL_CAPACITY; i++)
    {
        assert(arinc429_channel_send(&channel, (uint32_t)i));
    }

    assert(arinc429_tx_start(&tx, 0xABCDu, 0u));
    assert(arinc429_tx_update(&tx, 320u));

    assert(tx.words_dropped == 1u);
    assert(tx.words_delivered == 0u);
    assert(channel.count == ARINC429_CHANNEL_CAPACITY);

    assert(arinc429_tx_update(&tx, 360u));
    assert(tx.state == ARINC429_TX_IDLE);
    assert(tx.words_dropped == 1u);

    printf("[PASS] Receiver overflow detection\n");
}

static void test_clock_validation(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    assert(arinc429_tx_start(&tx, 0x1234u, 1000u));

    assert(arinc429_tx_update(&tx, 1100u));
    assert(!arinc429_tx_update(&tx, 900u));

    assert(tx.last_update_us == 1100u);
    assert(tx.state == ARINC429_TX_TRANSMITTING);

    printf("[PASS] Backward clock rejection\n");
}

static void test_invalid_inputs(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(!arinc429_tx_init(
        NULL, ARINC429_HIGH_SPEED, &channel));

    assert(!arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, NULL));

    assert(!arinc429_tx_init(
        &tx, (arinc429_speed_t)50000, &channel));

    assert(!arinc429_tx_update(NULL, 0u));
    assert(!arinc429_tx_start(NULL, 0u, 0u));

    assert(arinc429_tx_init(
        &tx, ARINC429_HIGH_SPEED, &channel));

    assert(!arinc429_tx_start(
        &tx, 0x1234u, UINT64_MAX - 100u));

    assert(tx.state == ARINC429_TX_IDLE);

    printf("[PASS] Invalid inputs and timestamp overflow\n");
}

static void test_low_speed_integration(void)
{
    arinc429_channel_t channel;
    arinc429_tx_t tx;

    arinc429_channel_init(&channel);

    assert(arinc429_tx_init(
        &tx, ARINC429_LOW_SPEED, &channel));

    arinc429_message_t transmitted = {
        .label = 0xCB,
        .sdi = 1,
        .data = 12000,
        .ssm = 0
    };

    uint32_t word = 0u;

    assert(arinc429_encode(&transmitted, &word));
    assert(arinc429_tx_start(&tx, word, 0u));

    uint32_t received_word = 0u;

    assert(arinc429_tx_update(&tx, 2559u));
    assert(!arinc429_channel_receive(
        &channel, &received_word));

    assert(arinc429_tx_update(&tx, 2560u));
    assert(arinc429_channel_receive(
        &channel, &received_word));

    arinc429_message_t received = {0};

    assert(arinc429_decode(received_word, &received));

    assert(received.label == transmitted.label);
    assert(received.sdi == transmitted.sdi);
    assert(received.data == transmitted.data);
    assert(received.ssm == transmitted.ssm);

    assert(arinc429_tx_update(&tx, 2880u));
    assert(tx.state == ARINC429_TX_IDLE);
    assert(tx.words_delivered == 1u);

    printf("[PASS] Low-speed end-to-end integration\n");
}

int main(void)
{
    test_transmission_timing();
    test_busy_transmitter();
    test_interword_gap();
    test_receiver_overflow();
    test_clock_validation();
    test_invalid_inputs();
    test_low_speed_integration();

    printf("\nAll ARINC 429 transmitter tests passed.\n");

    return 0;
}
