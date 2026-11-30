
#include "altair/arinc429.h"

#include <assert.h>
#include <stdio.h>

static void test_encode_decode(void)
{
    arinc429_message_t original = {
        .label = 0xCB,
        .sdi = 1,
        .data = 12000,
        .ssm = 0
    };

    uint32_t word = 0u;

    assert(arinc429_encode(&original, &word));
    assert(arinc429_check_parity(word));

    arinc429_message_t decoded = {0};

    assert(arinc429_decode(word, &decoded));

    assert(decoded.label == original.label);
    assert(decoded.sdi == original.sdi);
    assert(decoded.data == original.data);
    assert(decoded.ssm == original.ssm);

    printf("[PASS] Encode and decode\n");
}

static void test_parity_error(void)
{
    arinc429_message_t message = {
        .label = 0xCB,
        .sdi = 0,
        .data = 5000,
        .ssm = 0
    };

    uint32_t word = 0u;

    assert(arinc429_encode(&message, &word));

    word ^= (1u << 15);

    assert(!arinc429_check_parity(word));

    arinc429_message_t decoded = {0};

    assert(!arinc429_decode(word, &decoded));

    printf("[PASS] Parity error detection\n");
}

static void test_null_pointer(void)
{
    arinc429_message_t message = {0};
    uint32_t word = 0u;

    assert(!arinc429_encode(NULL, &word));
    assert(!arinc429_encode(&message, NULL));
    assert(!arinc429_decode(0u, NULL));

    printf("[PASS] Null pointer handling\n");
}

static void test_invalid_fields(void)
{
    arinc429_message_t message = {
        .label = 0xCB,
        .sdi = 4,
        .data = 12000,
        .ssm = 0
    };

    uint32_t word = 0xDEADBEEFu;

    assert(!arinc429_encode(&message, &word));
    assert(word == 0xDEADBEEFu);

    message.sdi = 0;
    message.data = 0x80000u;

    assert(!arinc429_encode(&message, &word));
    assert(word == 0xDEADBEEFu);

    message.data = 12000;
    message.ssm = 4;

    assert(!arinc429_encode(&message, &word));
    assert(word == 0xDEADBEEFu);

    printf("[PASS] Invalid field rejection\n");
}


static void test_reference_vectors(void)
{
    arinc429_message_t message = {
        .label = 0x01,
        .sdi = 0,
        .data = 0,
        .ssm = 0
    };

    uint32_t word = 0u;

    assert(arinc429_encode(&message, &word));
    assert(word == 0x00000001u);

    message.label = 0x00;
    message.sdi = 0;
    message.data = 0;
    message.ssm = 0;

    assert(arinc429_encode(&message, &word));
    assert(word == 0x80000000u);

    message.label = 0xFF;
    message.sdi = 3;
    message.data = 0x7FFFFu;
    message.ssm = 3;

    assert(arinc429_encode(&message, &word));
    assert(word == 0x7FFFFFFFu);

    printf("[PASS] Reference vectors\n");
}

static void test_boundary_values(void)
{
    arinc429_message_t message = {
        .label = 0xFF,
        .sdi = 3,
        .data = 0x7FFFFu,
        .ssm = 3
    };

    uint32_t word = 0u;
    arinc429_message_t decoded = {0};

    assert(arinc429_encode(&message, &word));
    assert(arinc429_decode(word, &decoded));

    assert(decoded.label == 0xFF);
    assert(decoded.sdi == 3);
    assert(decoded.data == 0x7FFFFu);
    assert(decoded.ssm == 3);

    printf("[PASS] Boundary values\n");
}


int main(void)
{
    test_encode_decode();
    test_parity_error();
    test_null_pointer();
    test_invalid_fields();
    test_reference_vectors();
    test_boundary_values();

    printf("\nAll ARINC 429 tests passed.\n");

    return 0;
}
