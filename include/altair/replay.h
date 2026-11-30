#ifndef ALTAIR_REPLAY_H
#define ALTAIR_REPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "altair/flight_data.h"

typedef enum
{
    REPLAY_PAUSED,
    REPLAY_PLAYING,
    REPLAY_FINISHED
} replay_state_t;

typedef struct
{
    const flight_data_t *data;

    uint64_t position_ms;
    size_t sample_index;

    uint32_t speed;
    replay_state_t state;
} replay_t;

bool replay_init(
    replay_t *replay,
    const flight_data_t *data);

bool replay_play(replay_t *replay);

bool replay_pause(replay_t *replay);

bool replay_restart(replay_t *replay);

bool replay_set_speed(
    replay_t *replay,
    uint32_t speed);

bool replay_seek(
    replay_t *replay,
    uint64_t position_ms);

bool replay_update(
    replay_t *replay,
    uint64_t elapsed_ms);

const flight_sample_t *replay_current_sample(
    const replay_t *replay);

const char *replay_state_name(
    replay_state_t state);

#endif