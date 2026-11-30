#ifndef ALTAIR_FLIGHT_DATA_H
#define ALTAIR_FLIGHT_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    uint64_t time_ms;

    double baro_altitude_ft;
    double msl_altitude_ft;
    double gps_altitude_ft;

    double ias_kt;
    double tas_kt;
    double ground_speed_kt;
    double vertical_speed_fpm;

    double pitch_deg;
    double roll_deg;
    double heading_deg;
    double track_deg;

    double latitude_deg;
    double longitude_deg;

    double normal_acceleration_g;
    double lateral_acceleration_g;

    double outside_temperature_c;

    double engine_rpm;
    double oil_temperature_f;
    double fuel_flow_gph;
    double bus_voltage_v;
} flight_sample_t;

typedef struct
{
    flight_sample_t *samples;
    size_t count;
    uint64_t duration_ms;
} flight_data_t;

bool flight_data_load(
    flight_data_t *data,
    const char *path);

void flight_data_free(
    flight_data_t *data);

const flight_sample_t *flight_data_get(
    const flight_data_t *data,
    size_t index);

#endif