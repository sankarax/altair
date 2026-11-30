#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "altair/replay.h"

static flight_sample_t samples[] = {
    {.time_ms = 0u, .baro_altitude_ft = 1000.0},
    {.time_ms = 1000u, .baro_altitude_ft = 1100.0},
    {.time_ms = 3000u, .baro_altitude_ft = 1300.0},
    {.time_ms = 4000u, .baro_altitude_ft = 1400.0},
    {.time_ms = 7000u, .baro_altitude_ft = 1700.0}
};

static const flight_data_t data = {
    .samples = samples,
    .count = sizeof(samples) / sizeof(samples[0]),
    .duration_ms = 7000u
};

static replay_t create_replay(void)
{
    replay_t replay = {0};

    assert(replay_init(&replay, &data));

    return replay;
}

static void test_initialization(void)
{
    replay_t replay = create_replay();

    assert(replay.state == REPLAY_PAUSED);
    assert(replay.position_ms == 0u);
    assert(replay.sample_index == 0u);
    assert(replay.speed == 1u);

    assert(
        replay_current_sample(&replay)
        ->baro_altitude_ft == 1000.0);
}

static void test_normal_playback(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 1000u));

    assert(replay.position_ms == 1000u);
    assert(replay.sample_index == 1u);

    assert(
        replay_current_sample(&replay)
        ->baro_altitude_ft == 1100.0);
}

static void test_zero_order_hold(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 2999u));

    assert(replay.sample_index == 1u);

    assert(replay_update(&replay, 1u));

    assert(replay.sample_index == 2u);
    assert(replay.position_ms == 3000u);
}

static void test_pause_resume(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 1000u));

    assert(replay_pause(&replay));
    assert(replay_update(&replay, 5000u));

    assert(replay.position_ms == 1000u);
    assert(replay.state == REPLAY_PAUSED);

    assert(replay_play(&replay));
    assert(replay_update(&replay, 2000u));

    assert(replay.position_ms == 3000u);
}

static void test_playback_speed(void)
{
    const uint32_t speeds[] = {
        1u, 2u, 5u, 10u, 60u
    };

    for (size_t i = 0u;
         i < sizeof(speeds) / sizeof(speeds[0]);
         i++)
    {
        replay_t replay = create_replay();

        assert(replay_set_speed(&replay, speeds[i]));
        assert(replay_play(&replay));
        assert(replay_update(&replay, 100u));

        assert(
            replay.position_ms ==
            100u * speeds[i]);
    }
}

static void test_speed_change(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 1000u));

    assert(replay_set_speed(&replay, 10u));
    assert(replay_update(&replay, 200u));

    assert(replay.position_ms == 3000u);
    assert(replay.sample_index == 2u);
}

static void test_seek(void)
{
    replay_t replay = create_replay();

    assert(replay_seek(&replay, 6500u));
    assert(replay.sample_index == 3u);

    assert(replay_seek(&replay, 1000u));
    assert(replay.sample_index == 1u);

    assert(replay_seek(&replay, 0u));
    assert(replay.sample_index == 0u);

    assert(replay.state == REPLAY_PAUSED);

    assert(!replay_seek(&replay, 7001u));
    assert(replay.position_ms == 0u);
}

static void test_end_of_flight(void)
{
    replay_t replay = create_replay();

    assert(replay_play(&replay));
    assert(replay_update(&replay, 10000u));

    assert(replay.state == REPLAY_FINISHED);
    assert(replay.position_ms == 7000u);
    assert(replay.sample_index == 4u);

    assert(replay_update(&replay, 1000u));
    assert(replay.position_ms == 7000u);

    assert(!replay_play(&replay));
    assert(!replay_pause(&replay));

    assert(replay_seek(&replay, 3000u));
    assert(replay.state == REPLAY_PAUSED);
    assert(replay_play(&replay));
}

static void test_restart(void)
{
    replay_t replay = create_replay();

    assert(replay_set_speed(&replay, 5u));
    assert(replay_play(&replay));
    assert(replay_update(&replay, 2000u));

    assert(replay_restart(&replay));

    assert(replay.position_ms == 0u);
    assert(replay.sample_index == 0u);
    assert(replay.state == REPLAY_PAUSED);
    assert(replay.speed == 5u);
}

static void test_overflow_protection(void)
{
    replay_t replay = create_replay();

    assert(replay_set_speed(&replay, 60u));
    assert(replay_play(&replay));
    assert(replay_update(&replay, UINT64_MAX));

    assert(replay.state == REPLAY_FINISHED);
    assert(replay.position_ms == 7000u);
}

static void test_invalid_arguments(void)
{
    replay_t replay = {0};
    flight_data_t empty = {0};

    assert(!replay_init(NULL, &data));
    assert(!replay_init(&replay, NULL));
    assert(!replay_init(&replay, &empty));

    assert(!replay_play(&replay));
    assert(!replay_pause(NULL));
    assert(!replay_restart(NULL));
    assert(!replay_update(NULL, 100u));
    assert(!replay_seek(NULL, 0u));

    assert(replay_current_sample(NULL) == NULL);

    replay = create_replay();

    assert(!replay_set_speed(&replay, 0u));
    assert(!replay_set_speed(&replay, 3u));
    assert(!replay_set_speed(&replay, 100u));

    assert(replay.speed == 1u);
}

static void test_state_names(void)
{
    assert(strcmp(
        replay_state_name(REPLAY_PAUSED),
        "PAUSED") == 0);

    assert(strcmp(
        replay_state_name(REPLAY_PLAYING),
        "PLAYING") == 0);

    assert(strcmp(
        replay_state_name(REPLAY_FINISHED),
        "FINISHED") == 0);

    assert(strcmp(
        replay_state_name((replay_state_t)99),
        "UNKNOWN") == 0);
}

int main(void)
{
    test_initialization();
    test_normal_playback();
    test_zero_order_hold();
    test_pause_resume();
    test_playback_speed();
    test_speed_change();
    test_seek();
    test_end_of_flight();
    test_restart();
    test_overflow_protection();
    test_invalid_arguments();
    test_state_names();

    printf("All 12 replay tests passed\n");

    return 0;
}