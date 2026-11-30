#include "altair/telemetry.h"
#include <stdio.h>
#include <math.h>
#include <inttypes.h>


static const char *json_bool(bool value)
{
    if (value)
    {
        return "true";
    }

    return "false";
}


static bool valid_buffer(char *buffer, size_t capacity)
{
    if (buffer == NULL)
    {
        return false;
    }

    if (capacity == 0u)
    {
        return false;
    }

    buffer[0] = '\0';

    return true;
}


static bool format_complete(
    char *buffer,
    size_t capacity,
    int written)
{
    if (written < 0)
    {
        buffer[0] = '\0';

        return false;
    }

    if ((size_t)written >= capacity)
    {
        buffer[0] = '\0';

        return false;
    }

    return true;
}


static bool format_number(
    char *buffer,
    size_t capacity,
    double value)
{
    int written;

    if (isfinite(value))
    {
        written = snprintf(buffer, capacity, "%.8f", value);
    }
    else
    {
        written = snprintf(buffer, capacity, "null");
    }

    if (written < 0)
    {
        return false;
    }

    if ((size_t)written >= capacity)
    {
        return false;
    }

    return true;
}


bool telemetry_format_flight(char *buffer, size_t capacity,
                             uint64_t runtime_ms, const replay_t *replay)
{
    if (!valid_buffer(buffer, capacity) || replay == NULL)
        return false;
    const flight_sample_t *sample = replay_current_sample(replay);
    if (sample == NULL || sample->time_ms > replay->position_ms)
        return false;
    const double measurements[] = {
        sample->baro_altitude_ft,
        sample->msl_altitude_ft,
        sample->gps_altitude_ft,
        sample->ias_kt,
        sample->tas_kt,
        sample->ground_speed_kt,
        sample->vertical_speed_fpm,
        sample->pitch_deg,
        sample->roll_deg,
        sample->heading_deg,
        sample->track_deg,
        sample->latitude_deg,
        sample->longitude_deg,
        sample->normal_acceleration_g,
        sample->lateral_acceleration_g,
        sample->outside_temperature_c,
        sample->engine_rpm,
        sample->oil_temperature_f,
        sample->fuel_flow_gph,
        sample->bus_voltage_v
    };
    char values[20][64];
    for (size_t i = 0u; i < 20u; i++)
    {
        if (!format_number(values[i], sizeof(values[i]), measurements[i]))
            return false;
    }
    int written = snprintf(buffer, capacity,
        "{\"type\":\"flight\","
        "\"runtime_ms\":%" PRIu64 ","
        "\"position_ms\":%" PRIu64 ","
        "\"sample_ms\":%" PRIu64 ","
        "\"sample_age_ms\":%" PRIu64 ","
        "\"speed\":%" PRIu32 ","
        "\"state\":\"%s\","
        "\"baro_altitude_ft\":%s,"
        "\"msl_altitude_ft\":%s,"
        "\"gps_altitude_ft\":%s,"
        "\"ias_kt\":%s,"
        "\"tas_kt\":%s,"
        "\"ground_speed_kt\":%s,"
        "\"vertical_speed_fpm\":%s,"
        "\"pitch_deg\":%s,"
        "\"roll_deg\":%s,"
        "\"heading_deg\":%s,"
        "\"track_deg\":%s,"
        "\"latitude_deg\":%s,"
        "\"longitude_deg\":%s,"
        "\"normal_acceleration_g\":%s,"
        "\"lateral_acceleration_g\":%s,"
        "\"outside_temperature_c\":%s,"
        "\"engine_rpm\":%s,"
        "\"oil_temperature_f\":%s,"
        "\"fuel_flow_gph\":%s,"
        "\"bus_voltage_v\":%s}\n",
        runtime_ms, replay->position_ms, sample->time_ms,
        replay->position_ms - sample->time_ms, replay->speed,
        replay_state_name(replay->state),
        values[0], values[1], values[2], values[3], values[4], values[5], values[6], values[7], values[8], values[9], values[10], values[11], values[12], values[13], values[14], values[15], values[16], values[17], values[18], values[19]);
    return format_complete(buffer, capacity, written);
}

bool telemetry_format_voter(char *buffer, size_t capacity, uint64_t runtime_ms, const voter_input_t inputs[VOTER_CHANNEL_COUNT], const voter_result_t *result)
{
    if (!valid_buffer(buffer, capacity) || inputs == NULL || result == NULL)
        return false;
    int written = snprintf(buffer, capacity,
        "{\"type\":\"voter\",\"runtime_ms\":%" PRIu64 ","
        "\"state\":\"%s\",\"output_valid\":%s,\"output\":%" PRIu32 ","
        "\"accepted_mask\":%u,\"channels\":["
        "{\"value\":%" PRIu32 ",\"valid\":%s},"
        "{\"value\":%" PRIu32 ",\"valid\":%s},"
        "{\"value\":%" PRIu32 ",\"valid\":%s}]}\n",
        runtime_ms, voter_state_name(result->state), json_bool(result->output_valid),
        result->output, (unsigned int)result->accepted_mask,
        inputs[0].value, json_bool(inputs[0].valid),
        inputs[1].value, json_bool(inputs[1].valid),
        inputs[2].value, json_bool(inputs[2].valid));
    return format_complete(buffer, capacity, written);
}

bool telemetry_format_arinc429(char *buffer, size_t capacity,
                               uint64_t runtime_ms, uint32_t word)
{
    if (!valid_buffer(buffer, capacity))
        return false;
    arinc429_message_t message = {0};
    int written;
    if (arinc429_decode(word, &message))
    {
        written = snprintf(buffer, capacity,
            "{\"type\":\"arinc429\",\"runtime_ms\":%" PRIu64 ","
            "\"word\":%" PRIu32 ",\"hex\":\"0x%08" PRIX32 "\","
            "\"parity_valid\":true,\"label\":\"%03o\",\"sdi\":%u,"
            "\"data\":%" PRIu32 ",\"ssm\":%u}\n",
            runtime_ms, word, word, (unsigned int)message.label,
            (unsigned int)message.sdi, message.data, (unsigned int)message.ssm);
    }
    else
    {
        written = snprintf(buffer, capacity,
            "{\"type\":\"arinc429\",\"runtime_ms\":%" PRIu64 ","
            "\"word\":%" PRIu32 ",\"hex\":\"0x%08" PRIX32 "\","
            "\"parity_valid\":false,\"label\":null,\"sdi\":null,"
            "\"data\":null,\"ssm\":null}\n", runtime_ms, word, word);
    }
    return format_complete(buffer, capacity, written);
}

bool telemetry_format_afdx(char *buffer, size_t capacity, uint64_t runtime_ms, const afdx_redundancy_t *system)
{
    if (!valid_buffer(buffer, capacity) || system == NULL)
        return false;
    const afdx_network_t *a = &system->networks[AFDX_NETWORK_A];
    const afdx_network_t *b = &system->networks[AFDX_NETWORK_B];
    int written = snprintf(buffer, capacity,
        "{\"type\":\"afdx\",\"runtime_ms\":%" PRIu64 ","
        "\"state\":\"%s\",\"vl_id\":%u,\"bag_ms\":%u,"
        "\"sent\":%" PRIu64 ",\"rejected\":%" PRIu64 ","
        "\"accepted\":%" PRIu64 ",\"duplicates\":%" PRIu64 ","
        "\"sequence_errors\":%" PRIu64 ",\"invalid_frames\":%" PRIu64 ","
        "\"has_received\":%s,\"last_sequence\":%u,\"last_payload\":%" PRIu32 ","
        "\"network_a\":{\"operational\":%s,\"delivered\":%" PRIu64 ",\"dropped\":%" PRIu64 "},"
        "\"network_b\":{\"operational\":%s,\"delivered\":%" PRIu64 ",\"dropped\":%" PRIu64 "}}\n",
        runtime_ms, afdx_redundancy_state_name(afdx_redundancy_get_state(system)),
        (unsigned int)system->vl.vl_id, (unsigned int)system->vl.bag_ms,
        system->vl.frames_sent, system->vl.frames_rejected,
        system->receiver.frames_accepted, system->receiver.duplicates_discarded,
        system->receiver.sequence_errors, system->receiver.invalid_frames,
        json_bool(system->receiver.has_received), (unsigned int)system->receiver.last_sequence,
        system->receiver.last_payload, json_bool(a->operational), a->frames_delivered, a->frames_dropped,
        json_bool(b->operational), b->frames_delivered, b->frames_dropped);
    return format_complete(buffer, capacity, written);
}

static const char *telemetry_health_state(health_state_t state)
{
    switch (state)
    {
        case HEALTH_WAITING: return "WAITING";
        case HEALTH_OK: return "OK";
        case HEALTH_TIMEOUT: return "TIMEOUT";
        default: return "UNKNOWN";
    }
}

bool telemetry_format_health(char *buffer, size_t capacity, uint64_t runtime_ms, unsigned int component_id, const health_monitor_t *monitor)
{
    if (!valid_buffer(buffer, capacity) || monitor == NULL)
        return false;
    int written = snprintf(buffer, capacity,
        "{\"type\":\"health\",\"runtime_ms\":%" PRIu64 ","
        "\"component_id\":%u,\"state\":\"%s\","
        "\"last_heartbeat_ms\":%" PRIu64 ",\"timeout_ms\":%" PRIu64 ","
        "\"heartbeats\":%" PRIu64 ",\"timeouts\":%" PRIu64 "}\n",
        runtime_ms, component_id, telemetry_health_state(monitor->state),
        monitor->last_heartbeat_ms, monitor->timeout_ms, monitor->heartbeat_count, monitor->timeout_count);
    return format_complete(buffer, capacity, written);
}

bool telemetry_format_diagnosis(char *buffer, size_t capacity, uint64_t runtime_ms, const diagnostic_result_t *diagnosis)
{
    if (!valid_buffer(buffer, capacity) || diagnosis == NULL)
        return false;
    int written = snprintf(buffer, capacity,
        "{\"type\":\"diagnosis\",\"runtime_ms\":%" PRIu64 ","
        "\"state\":\"%s\",\"downstream_data_loss\":%s}\n",
        runtime_ms, diagnostics_state_name(diagnosis->state), json_bool(diagnosis->downstream_data_loss));
    return format_complete(buffer, capacity, written);
}
