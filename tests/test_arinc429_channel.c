
#include "altair/arinc429_channel.h"

#include <assert.h>
#include <stdio.h>

static void test_fifo_order(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    assert(arinc429_channel_send(&channel, 0x11u));
    assert(arinc429_channel_send(&channel, 0x22u));
    assert(arinc429_channel_send(&channel, 0x33u));

    uint32_t word = 0u;

    assert(arinc429_channel_receive(&channel, &word));
    assert(word == 0x11u);

    assert(arinc429_channel_receive(&channel, &word));
    assert(word == 0x22u);

    assert(arinc429_channel_receive(&channel, &word));
    assert(word == 0x33u);

    assert(channel.count == 0u);

    printf("[PASS] FIFO ordering\n");
}

static void test_empty_channel(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    uint32_t word = 0xDEADBEEFu;

    assert(!arinc429_channel_receive(&channel, &word));
    assert(word == 0xDEADBEEFu);

    printf("[PASS] Empty channel handling\n");
}

static void test_full_channel(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    for (size_t i = 0u; i < ARINC429_CHANNEL_CAPACITY; i++)
    {
        assert(arinc429_channel_send(&channel, (uint32_t)i));
    }

    assert(channel.count == ARINC429_CHANNEL_CAPACITY);
    assert(!arinc429_channel_send(&channel, 0xFFFFFFFFu));

    uint32_t word = 0u;

    for (size_t i = 0u; i < ARINC429_CHANNEL_CAPACITY; i++)
    {
        assert(arinc429_channel_receive(&channel, &word));
        assert(word == (uint32_t)i);
    }

    printf("[PASS] Full channel handling\n");
}

static void test_wraparound(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    for (uint32_t i = 0u; i < 12u; i++)
    {
        assert(arinc429_channel_send(&channel, i));
    }

    uint32_t word = 0u;

    for (uint32_t i = 0u; i < 10u; i++)
    {
        assert(arinc429_channel_receive(&channel, &word));
        assert(word == i);
    }

    for (uint32_t i = 12u; i < 22u; i++)
    {
        assert(arinc429_channel_send(&channel, i));
    }

    for (uint32_t i = 10u; i < 22u; i++)
    {
        assert(arinc429_channel_receive(&channel, &word));
        assert(word == i);
    }

    assert(channel.count == 0u);

    printf("[PASS] Circular buffer wraparound\n");
}

static void test_null_pointers(void)
{
    arinc429_channel_t channel;
    arinc429_channel_init(&channel);

    uint32_t word = 0u;

    arinc429_channel_init(NULL);

    assert(!arinc429_channel_send(NULL, 0x1234u));
    assert(!arinc429_channel_receive(NULL, &word));
    assert(!arinc429_channel_receive(&channel, NULL));

    printf("[PASS] Null pointer handling\n");
}

int main(void)
{
    test_fifo_order();
    test_empty_channel();
    test_full_channel();
    test_wraparound();
    test_null_pointers();

    printf("\nAll ARINC 429 channel tests passed.\n");

    return 0;
}
