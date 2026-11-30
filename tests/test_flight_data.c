#include <assert.h>
#include <stdio.h>
#include <math.h>

#include "altair/flight_data.h"

#define TEST_PATH "test_flight_fixture.csv"

static const char header[] =
    "time_ms,baro_altitude_ft,msl_altitude_ft,"
    "gps_altitude_ft,ias_kt,tas_kt,ground_speed_kt,"
    "vertical_speed_fpm,pitch_deg,roll_deg,"
    "heading_deg,track_deg,latitude_deg,"
    "longitude_deg,normal_acceleration_g,"
    "lateral_acceleration_g,outside_temperature_c,"
    "engine_rpm,oil_temperature_f,fuel_flow_gph,"
    "bus_voltage_v\n";

static const char values[] =
    ",1000.5,1100,1090,100,110,105,"
    "-200,2,-3,359,1,34,-119,"
    "0.1,-0.1,20,2400,180,12,28\n";

static void write_fixture(
    const char *contents)
{
    FILE *file = fopen(TEST_PATH, "w");

    assert(file != NULL);
    assert(fputs(contents, file) >= 0);
    assert(fclose(file) == 0);
}

static void test_valid_data(void)
{
    FILE *file = fopen(TEST_PATH, "w");

    assert(file != NULL);

    fputs(header, file);

    fprintf(file, "0%s", values);
    fprintf(file, "1000%s", values);
    fprintf(file, "3000%s", values);

    assert(fclose(file) == 0);

    flight_data_t data = {0};

    assert(flight_data_load(&data, TEST_PATH));
    assert(data.count == 3u);
    assert(data.duration_ms == 3000u);

    const flight_sample_t *sample =
        flight_data_get(&data, 0u);

    assert(sample != NULL);
    assert(sample->time_ms == 0u);
    assert(sample->baro_altitude_ft == 1000.5);
    assert(sample->vertical_speed_fpm == -200.0);
    assert(sample->roll_deg == -3.0);
    assert(sample->heading_deg == 359.0);
    assert(sample->longitude_deg == -119.0);
    assert(sample->bus_voltage_v == 28.0);

    assert(flight_data_get(&data, 3u) == NULL);

    assert(!flight_data_load(&data, TEST_PATH));

    flight_data_free(&data);

    assert(data.samples == NULL);
    assert(data.count == 0u);
    assert(data.duration_ms == 0u);
}

static void test_missing_values(void)
{
    FILE *file = fopen(TEST_PATH, "w");

    assert(file != NULL);

    fputs(header, file);

    fputs(
        "0,67.7,nan,nan,0,0,nan,-3.63,"
        "nan,nan,nan,nan,nan,nan,"
        "nan,nan,24.5,0,125.67,0,25.2\n",
        file);

    assert(fclose(file) == 0);

    flight_data_t data = {0};

    assert(flight_data_load(&data, TEST_PATH));

    const flight_sample_t *sample =
        flight_data_get(&data, 0u);

    assert(sample != NULL);
    assert(isnan(sample->pitch_deg));
    assert(isnan(sample->latitude_deg));
    assert(isnan(sample->gps_altitude_ft));
    assert(sample->baro_altitude_ft == 67.7);

    flight_data_free(&data);
}

static void test_invalid_header(void)
{
    write_fixture("invalid,header\n");

    flight_data_t data = {0};

    assert(!flight_data_load(&data, TEST_PATH));
    assert(data.samples == NULL);
}

static void test_empty_dataset(void)
{
    write_fixture(header);

    flight_data_t data = {0};

    assert(!flight_data_load(&data, TEST_PATH));
}

static void test_invalid_record(void)
{
    FILE *file = fopen(TEST_PATH, "w");

    assert(file != NULL);

    fputs(header, file);
    fputs("0,invalid,1000\n", file);

    assert(fclose(file) == 0);

    flight_data_t data = {0};

    assert(!flight_data_load(&data, TEST_PATH));
    assert(data.samples == NULL);
}

static void test_timestamp_order(void)
{
    const uint64_t timestamps[][3] = {
        {0u, 1000u, 1000u},
        {0u, 2000u, 1000u},
        {1000u, 2000u, 3000u}
    };

    for (size_t i = 0u; i < 3u; i++)
    {
        FILE *file = fopen(TEST_PATH, "w");

        assert(file != NULL);

        fputs(header, file);

        for (size_t j = 0u; j < 3u; j++)
        {
            fprintf(
                file,
                "%llu%s",
                (unsigned long long)timestamps[i][j],
                values);
        }

        assert(fclose(file) == 0);

        flight_data_t data = {0};

        assert(!flight_data_load(&data, TEST_PATH));
        assert(data.samples == NULL);
    }
}

static void test_array_expansion(void)
{
    FILE *file = fopen(TEST_PATH, "w");

    assert(file != NULL);

    fputs(header, file);

    for (unsigned int i = 0u; i < 1000u; i++)
    {
        fprintf(file, "%u%s", i * 1000u, values);
    }

    assert(fclose(file) == 0);

    flight_data_t data = {0};

    assert(flight_data_load(&data, TEST_PATH));
    assert(data.count == 1000u);
    assert(data.duration_ms == 999000u);

    const flight_sample_t *last =
        flight_data_get(&data, 999u);

    assert(last != NULL);
    assert(last->time_ms == 999000u);

    flight_data_free(&data);
}

static void test_invalid_arguments(void)
{
    flight_data_t data = {0};

    assert(!flight_data_load(NULL, TEST_PATH));
    assert(!flight_data_load(&data, NULL));

    assert(flight_data_get(NULL, 0u) == NULL);
    assert(flight_data_get(&data, 0u) == NULL);

    flight_data_free(NULL);
    flight_data_free(&data);
}

static void test_missing_file(void)
{
    remove(TEST_PATH);

    flight_data_t data = {0};

    assert(!flight_data_load(&data, TEST_PATH));
}

int main(void)
{
    test_valid_data();
    test_missing_values();
    test_invalid_header();
    test_empty_dataset();
    test_invalid_record();
    test_timestamp_order();
    test_array_expansion();
    test_invalid_arguments();
    test_missing_file();

    remove(TEST_PATH);

    printf("All 9 flight data tests passed\n");

    return 0;
}