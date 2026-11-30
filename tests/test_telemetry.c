#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "altair/telemetry.h"

static flight_sample_t samples[] = {
    {
        .time_ms = 0u,
        .baro_altitude_ft = 67.7,
        .msl_altitude_ft = NAN,
        .gps_altitude_ft = NAN,
        .ias_kt = 0.0,
        .pitch_deg = NAN,
        .roll_deg = NAN,
        .heading_deg = NAN,
        .latitude_deg = NAN,
        .longitude_deg = NAN,
        .vertical_speed_fpm = -3.63,
        .outside_temperature_c = 24.5,
        .bus_voltage_v = 25.2
    },
    {
        .time_ms = 1000u,
        .baro_altitude_ft = 1000.0,
        .ias_kt = 120.0,
        .pitch_deg = 5.0,
        .roll_deg = -2.0,
        .heading_deg = 270.0,
        .latitude_deg = 34.0,
        .longitude_deg = -119.0
    }
};

static const flight_data_t data = {
    .samples = samples,
    .count = 2u,
    .duration_ms = 1000u
};

static replay_t create_replay(void)
{
    replay_t replay = {0};

    assert(replay_init(&replay, &data));

    return replay;
}

static void test_basic_message(void)
{
    replay_t replay = create_replay();

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        100u,
        &replay));

    assert(strstr(
        buffer,
        "\"type\":\"flight\"") != NULL);

    assert(strstr(
        buffer,
        "\"runtime_ms\":100") != NULL);

    assert(strstr(
        buffer,
        "\"baro_altitude_ft\":67.70000000") != NULL);

    assert(strstr(
        buffer,
        "\"state\":\"PAUSED\"") != NULL);
}

static void test_missing_measurements(void)
{
    replay_t replay = create_replay();

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        &replay));

    assert(strstr(
        buffer,
        "\"pitch_deg\":null") != NULL);

    assert(strstr(
        buffer,
        "\"latitude_deg\":null") != NULL);

    assert(strstr(
        buffer,
        "\"gps_altitude_ft\":null") != NULL);

    assert(strstr(buffer, ":nan") == NULL);
}

static void test_replay_position(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 500u));

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        500u,
        &replay));

    assert(strstr(
        buffer,
        "\"position_ms\":500") != NULL);

    assert(strstr(
        buffer,
        "\"sample_ms\":0") != NULL);

    assert(strstr(
        buffer,
        "\"sample_age_ms\":500") != NULL);

    assert(strstr(
        buffer,
        "\"state\":\"PLAYING\"") != NULL);
}

static void test_finished_replay(void)
{
    replay_t replay = create_replay();

    assert(replay_seek(&replay, 1000u));

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        1000u,
        &replay));

    assert(strstr(
        buffer,
        "\"state\":\"FINISHED\"") != NULL);

    assert(strstr(
        buffer,
        "\"ias_kt\":120.00000000") != NULL);

    assert(strstr(
        buffer,
        "\"roll_deg\":-2.00000000") != NULL);
}

static void test_speed(void)
{
    replay_t replay = create_replay();

    assert(replay_set_speed(&replay, 60u));

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        &replay));

    assert(strstr(
        buffer,
        "\"speed\":60") != NULL);
}

static void test_small_buffer(void)
{
    replay_t replay = create_replay();

    char buffer[16];

    assert(!telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        &replay));

    assert(buffer[0] == '\0');
}

static void test_invalid_arguments(void)
{
    replay_t replay = create_replay();
    replay_t invalid = {0};

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(!telemetry_format_flight(
        NULL,
        sizeof(buffer),
        0u,
        &replay));

    assert(!telemetry_format_flight(
        buffer,
        0u,
        0u,
        &replay));

    assert(!telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        NULL));

    assert(!telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        &invalid));
}

static void test_message_framing(void)
{
    replay_t replay = create_replay();

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_flight(
        buffer,
        sizeof(buffer),
        0u,
        &replay));

    size_t length = strlen(buffer);

    assert(length > 3u);
    assert(buffer[0] == '{');
    assert(buffer[length - 2u] == '}');
    assert(buffer[length - 1u] == '\n');

    assert(strchr(buffer, '\n') ==
           &buffer[length - 1u]);
}

static void test_voter_message(void)
{
    voter_input_t inputs[VOTER_CHANNEL_COUNT] = {
        {10000u, true},
        {10010u, true},
        {15020u, true}
    };

    voter_result_t result =
        voter_evaluate(inputs, 50u);

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_voter(
        buffer, sizeof(buffer),
        100u, inputs, &result));

    assert(strstr(buffer,
        "\"state\":\"DEGRADED\"") != NULL);

    assert(strstr(buffer,
        "\"output\":10005") != NULL);

    assert(strstr(buffer,
        "\"accepted_mask\":3") != NULL);

    assert(strstr(buffer,
        "\"value\":15020") != NULL);
}

static void test_arinc429_valid_message(void)
{
    arinc429_message_t message = {
        .label = 0203,
        .sdi = 0u,
        .data = 10000u,
        .ssm = 0u
    };

    uint32_t word;

    assert(arinc429_encode(&message, &word));

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_arinc429(
        buffer, sizeof(buffer), 100u, word));

    assert(strstr(buffer,
        "\"parity_valid\":true") != NULL);

    assert(strstr(buffer,
        "\"label\":\"203\"") != NULL);

    assert(strstr(buffer,
        "\"data\":10000") != NULL);
}

static void test_arinc429_invalid_message(void)
{
    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_arinc429(
        buffer, sizeof(buffer), 100u, 0u));

    assert(strstr(buffer,
        "\"parity_valid\":false") != NULL);

    assert(strstr(buffer,
        "\"data\":null") != NULL);
}

static void test_afdx_message(void)
{
    afdx_redundancy_t system;

    assert(afdx_redundancy_init(
        &system, 100u, 8u, 512u));

    assert(afdx_network_set_state(
        &system, AFDX_NETWORK_A, false));

    assert(afdx_redundancy_send(
        &system, 128u, 10000u, 100u)
        == AFDX_TX_OK);

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_afdx(
        buffer, sizeof(buffer),
        100u, &system));

    assert(strstr(buffer,
        "\"state\":\"DEGRADED\"") != NULL);

    assert(strstr(buffer,
        "\"sent\":1") != NULL);

    assert(strstr(buffer,
        "\"accepted\":1") != NULL);

    assert(strstr(buffer,
        "\"network_a\":{\"operational\":false")
        != NULL);

    assert(strstr(buffer,
        "\"network_b\":{\"operational\":true")
        != NULL);
}

static void test_health_message(void)
{
    health_monitor_t monitor;

    assert(health_init(
        &monitor, 150u, 0u));

    assert(health_heartbeat(
        &monitor, 0u));

    assert(health_check(
        &monitor, 150u));

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_health(
        buffer, sizeof(buffer),
        150u, 0u, &monitor));

    assert(strstr(buffer,
        "\"state\":\"TIMEOUT\"") != NULL);

    assert(strstr(buffer,
        "\"timeouts\":1") != NULL);
}

static void test_diagnosis_message(void)
{
    diagnostic_result_t result =
        diagnostics_evaluate(
            HEALTH_TIMEOUT,
            HEALTH_OK,
            HEALTH_TIMEOUT);

    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(telemetry_format_diagnosis(
        buffer, sizeof(buffer),
        100u, &result));

    assert(strstr(buffer,
        "\"state\":\"SENSOR_FAULT\"") != NULL);

    assert(strstr(buffer,
        "\"downstream_data_loss\":true")
        != NULL);
}

static void test_subsystem_invalid_arguments(void)
{
    char buffer[TELEMETRY_BUFFER_SIZE];

    assert(!telemetry_format_voter(
        buffer, sizeof(buffer),
        0u, NULL, NULL));

    assert(!telemetry_format_arinc429(
        NULL, 0u, 0u, 0u));

    assert(!telemetry_format_afdx(
        buffer, sizeof(buffer),
        0u, NULL));

    assert(!telemetry_format_health(
        buffer, sizeof(buffer),
        0u, 0u, NULL));

    assert(!telemetry_format_diagnosis(
        buffer, sizeof(buffer),
        0u, NULL));

    char small[8];

    assert(!telemetry_format_arinc429(
        small, sizeof(small), 0u, 0u));

    assert(small[0] == '\0');
}

int main(void)
{
    test_basic_message();
    test_missing_measurements();
    test_replay_position();
    test_finished_replay();
    test_speed();
    test_small_buffer();
    test_invalid_arguments();
    test_message_framing();

    test_voter_message();
    test_arinc429_valid_message();
    test_arinc429_invalid_message();
    test_afdx_message();
    test_health_message();
    test_diagnosis_message();
    test_subsystem_invalid_arguments();

    printf("All 15 telemetry tests passed\n");

    return 0;
}