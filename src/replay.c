
#include "altair/replay.h"


static bool valid_replay(const replay_t *replay)
{
    if (replay == NULL)
    {
        return false;
    }

    if (replay->data == NULL)
    {
        return false;
    }

    if (replay->data->samples == NULL)
    {
        return false;
    }

    if (replay->data->count == 0u)
    {
        return false;
    }

    return true;
}


static size_t find_sample(
    const flight_data_t *data,
    uint64_t position_ms)
{
    size_t low = 0u;
    size_t high = data->count;

    // find the latest sample at or before the position

    while (low < high)
    {
        size_t search_width = high - low;
        size_t middle = low + search_width / 2u;

        uint64_t sample_time =
            data->samples[middle].time_ms;

        if (sample_time <= position_ms)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }

    if (low == 0u)
    {
        return 0u;
    }

    return low - 1u;
}


bool replay_init(
    replay_t *replay,
    const flight_data_t *data)
{
    if (replay == NULL || data == NULL)
    {
        return false;
    }

    if (data->samples == NULL || data->count == 0u)
    {
        return false;
    }

    replay->data = data;
    replay->position_ms = 0u;
    replay->sample_index = 0u;
    replay->speed = 1u;
    replay->state = REPLAY_PAUSED;

    return true;
}


bool replay_play(replay_t *replay)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    uint64_t duration_ms = replay->data->duration_ms;

    if (replay->position_ms >= duration_ms)
    {
        replay->state = REPLAY_FINISHED;

        return false;
    }

    replay->state = REPLAY_PLAYING;

    return true;
}


bool replay_pause(replay_t *replay)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    if (replay->state == REPLAY_FINISHED)
    {
        return false;
    }

    replay->state = REPLAY_PAUSED;

    return true;
}


bool replay_restart(replay_t *replay)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    replay->position_ms = 0u;
    replay->sample_index = 0u;
    replay->state = REPLAY_PAUSED;

    return true;
}


bool replay_set_speed(
    replay_t *replay,
    uint32_t speed)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    switch (speed)
    {
        case 1u:
        case 2u:
        case 5u:
        case 10u:
        case 60u:
            replay->speed = speed;

            return true;

        default:
            return false;
    }
}


bool replay_seek(
    replay_t *replay,
    uint64_t position_ms)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    uint64_t duration_ms = replay->data->duration_ms;

    // reject positions beyond the recording

    if (position_ms > duration_ms)
    {
        return false;
    }

    // find the sample corresponding to the position

    size_t sample_index = find_sample(
        replay->data,
        position_ms
    );

    replay->position_ms = position_ms;
    replay->sample_index = sample_index;

    // update the playback state

    if (position_ms == duration_ms)
    {
        replay->state = REPLAY_FINISHED;
    }
    else if (replay->state == REPLAY_FINISHED)
    {
        replay->state = REPLAY_PAUSED;
    }

    return true;
}


bool replay_update(
    replay_t *replay,
    uint64_t elapsed_ms)
{
    if (!valid_replay(replay))
    {
        return false;
    }

    if (replay->speed == 0u)
    {
        return false;
    }

    // do not advance a paused or finished recording

    if (replay->state != REPLAY_PLAYING)
    {
        return true;
    }

    uint64_t duration_ms = replay->data->duration_ms;
    uint64_t current_position = replay->position_ms;

    uint64_t remaining_ms =
        duration_ms - current_position;

    // prevent overflow during speed multiplication

    uint64_t maximum_elapsed =
        UINT64_MAX / replay->speed;

    if (elapsed_ms > maximum_elapsed)
    {
        return replay_seek(replay, duration_ms);
    }

    // calculate how far the recording should advance

    uint64_t advance_ms =
        elapsed_ms * replay->speed;

    // stop at the end of the recording

    if (advance_ms >= remaining_ms)
    {
        return replay_seek(replay, duration_ms);
    }

    uint64_t new_position =
        current_position + advance_ms;

    return replay_seek(replay, new_position);
}


const flight_sample_t *replay_current_sample(
    const replay_t *replay)
{
    if (!valid_replay(replay))
    {
        return NULL;
    }

    return flight_data_get(
        replay->data,
        replay->sample_index
    );
}


const char *replay_state_name(
    replay_state_t state)
{
    switch (state)
    {
        case REPLAY_PAUSED:
            return "PAUSED";

        case REPLAY_PLAYING:
            return "PLAYING";

        case REPLAY_FINISHED:
            return "FINISHED";

        default:
            return "UNKNOWN";
    }
}
