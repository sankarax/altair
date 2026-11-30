
#include "altair/arinc429.h"
#include "altair/arinc429_channel.h"

#include <assert.h>
#include <stdio.h>

static void test_end_to_end_message(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    arinc429_message_t transmitted = {
        .label = 0xCB,
        .sdi = 0,
        .data = 250,
        .ssm = 0
    };

    uint32_t encoded_word = 0u;

    assert(arinc429_encode(&transmitted, &encoded_word));
    assert(arinc429_channel_send(&channel, encoded_word));

    uint32_t received_word = 0u;

    assert(arinc429_channel_receive(&channel, &received_word));

    arinc429_message_t received = {0};

    assert(arinc429_decode(received_word, &received));

    assert(received.label == transmitted.label);
    assert(received.sdi == transmitted.sdi);
    assert(received.data == transmitted.data);
    assert(received.ssm == transmitted.ssm);

    printf("[PASS] End-to-end message transfer\n");
}

static void test_multiple_messages(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    const uint32_t measurements[] = {120u, 240u, 360u, 480u};
    const size_t count = sizeof(measurements) / sizeof(measurements[0]);

    for (size_t i = 0u; i < count; i++)
    {
        arinc429_message_t message = {
            .label = 0xCB,
            .sdi = 0,
            .data = measurements[i],
            .ssm = 0
        };

        uint32_t word = 0u;

        assert(arinc429_encode(&message, &word));
        assert(arinc429_channel_send(&channel, word));
    }

    for (size_t i = 0u; i < count; i++)
    {
        uint32_t word = 0u;
        arinc429_message_t received = {0};

        assert(arinc429_channel_receive(&channel, &word));
        assert(arinc429_decode(word, &received));
        assert(received.data == measurements[i]);
    }

    assert(channel.count == 0u);

    printf("[PASS] Multiple message transfer\n");
}

static void test_corrupted_message(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    arinc429_message_t transmitted = {
        .label = 0xCB,
        .sdi = 0,
        .data = 300,
        .ssm = 0
    };

    uint32_t word = 0u;

    assert(arinc429_encode(&transmitted, &word));

    // Simulate a single-bit transmission error.
    word ^= (1u << 12);

    assert(arinc429_channel_send(&channel, word));

    uint32_t received_word = 0u;
    arinc429_message_t received = {0};

    assert(arinc429_channel_receive(&channel, &received_word));
    assert(!arinc429_decode(received_word, &received));

    printf("[PASS] Corrupted message rejection\n");
}

int main(void)
{
    test_end_to_end_message();
    test_multiple_messages();
    test_corrupted_message();

    printf("\nAll ARINC 429 integration tests passed.\n");

    return 0;
}
