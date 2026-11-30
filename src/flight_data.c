
#include "altair/flight_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <ctype.h>
#include <inttypes.h>

#define FLIGHT_LINE_CAPACITY 2048u
#define FLIGHT_INITIAL_CAPACITY 256u
#define FLIGHT_FIELD_COUNT 20u


static const char expected_header[] =
    "time_ms,baro_altitude_ft,msl_altitude_ft,"
    "gps_altitude_ft,ias_kt,tas_kt,ground_speed_kt,"
    "vertical_speed_fpm,pitch_deg,roll_deg,"
    "heading_deg,track_deg,latitude_deg,"
    "longitude_deg,normal_acceleration_g,"
    "lateral_acceleration_g,outside_temperature_c,"
    "engine_rpm,oil_temperature_f,fuel_flow_gph,"
    "bus_voltage_v";


static bool parse_sample(
    const char *line,
    flight_sample_t *sample)
{
    char *end;

    // read and validate the timestamp

    if (!isdigit((unsigned char)line[0]))
    {
        return false;
    }

    errno = 0;

    uintmax_t timestamp = strtoumax(line, &end, 10);

    if (errno != 0 ||
        end == line ||
        *end != ',' ||
        timestamp > UINT64_MAX)
    {
        return false;
    }

    // store measurements in an ordinary array

    double values[FLIGHT_FIELD_COUNT];

    const char *cursor = end + 1;

    for (size_t i = 0u; i < FLIGHT_FIELD_COUNT; i++)
    {
        errno = 0;

        double value = strtod(cursor, &end);

        if (end == cursor ||
            errno != 0 ||
            isinf(value))
        {
            return false;
        }

        values[i] = value;

        // every field except the last requires a comma

        if (i < FLIGHT_FIELD_COUNT - 1u)
        {
            if (*end != ',')
            {
                return false;
            }

            cursor = end + 1;
        }
        else
        {
            // allow trailing whitespace

            while (isspace((unsigned char)*end))
            {
                end++;
            }

            if (*end != '\0')
            {
                return false;
            }
        }
    }

    // assign the validated measurements

    sample->time_ms = (uint64_t)timestamp;

    sample->baro_altitude_ft = values[0];
    sample->msl_altitude_ft = values[1];
    sample->gps_altitude_ft = values[2];

    sample->ias_kt = values[3];
    sample->tas_kt = values[4];
    sample->ground_speed_kt = values[5];
    sample->vertical_speed_fpm = values[6];

    sample->pitch_deg = values[7];
    sample->roll_deg = values[8];
    sample->heading_deg = values[9];
    sample->track_deg = values[10];

    sample->latitude_deg = values[11];
    sample->longitude_deg = values[12];

    sample->normal_acceleration_g = values[13];
    sample->lateral_acceleration_g = values[14];

    sample->outside_temperature_c = values[15];

    sample->engine_rpm = values[16];
    sample->oil_temperature_f = values[17];
    sample->fuel_flow_gph = values[18];
    sample->bus_voltage_v = values[19];

    return true;
}


bool flight_data_load(
    flight_data_t *data,
    const char *path)
{
    if (data == NULL || path == NULL)
    {
        return false;
    }

    // require an empty dataset before loading

    if (data->samples != NULL ||
        data->count != 0u ||
        data->duration_ms != 0u)
    {
        return false;
    }

    // open the CSV file

    FILE *file = fopen(path, "r");

    if (file == NULL)
    {
        return false;
    }

    char line[FLIGHT_LINE_CAPACITY];

    // read the CSV header

    if (fgets(line, sizeof(line), file) == NULL)
    {
        fclose(file);
        return false;
    }

    size_t header_end = strcspn(line, "\r\n");

    line[header_end] = '\0';

    if (strcmp(line, expected_header) != 0)
    {
        fclose(file);
        return false;
    }

    // allocate the initial sample array

    size_t capacity = FLIGHT_INITIAL_CAPACITY;
    size_t count = 0u;

    size_t sample_size = sizeof(flight_sample_t);
    size_t allocation_size = capacity * sample_size;

    flight_sample_t *samples = malloc(allocation_size);

    if (samples == NULL)
    {
        fclose(file);
        return false;
    }

    bool success = true;

    // read the flight samples

    while (fgets(line, sizeof(line), file) != NULL)
    {
        // reject incomplete lines

        if (strchr(line, '\n') == NULL &&
            !feof(file))
        {
            success = false;
            break;
        }

        flight_sample_t sample;

        bool parsed = parse_sample(line, &sample);

        if (!parsed)
        {
            success = false;
            break;
        }

        // the first sample must start at zero

        if (count == 0u)
        {
            if (sample.time_ms != 0u)
            {
                success = false;
                break;
            }
        }
        else
        {
            // timestamps must be strictly increasing

            uint64_t previous_time =
                samples[count - 1u].time_ms;

            if (sample.time_ms <= previous_time)
            {
                success = false;
                break;
            }
        }

        // expand the array when it becomes full

        if (count == capacity)
        {
            size_t maximum_capacity =
                SIZE_MAX / sample_size;

            // prevent overflow when doubling capacity

            if (capacity > maximum_capacity / 2u)
            {
                success = false;
                break;
            }

            size_t new_capacity = capacity * 2u;

            size_t new_size =
                new_capacity * sample_size;

            flight_sample_t *expanded =
                realloc(samples, new_size);

            if (expanded == NULL)
            {
                success = false;
                break;
            }

            samples = expanded;
            capacity = new_capacity;
        }

        // store the validated sample

        samples[count] = sample;

        count++;
    }

    // check whether reading failed

    if (ferror(file))
    {
        success = false;
    }

    fclose(file);

    // discard the array if loading failed

    if (!success || count == 0u)
    {
        free(samples);
        return false;
    }

    // transfer the loaded dataset to the caller

    data->samples = samples;
    data->count = count;
    data->duration_ms = samples[count - 1u].time_ms;

    return true;
}


void flight_data_free(flight_data_t *data)
{
    if (data == NULL)
    {
        return;
    }

    free(data->samples);

    data->samples = NULL;
    data->count = 0u;
    data->duration_ms = 0u;
}


const flight_sample_t *flight_data_get(
    const flight_data_t *data,
    size_t index)
{
    if (data == NULL)
    {
        return NULL;
    }

    if (data->samples == NULL)
    {
        return NULL;
    }

    if (index >= data->count)
    {
        return NULL;
    }

    return &data->samples[index];
}
