#ifndef ALTAIR_TELEMETRY_H
#define ALTAIR_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "altair/replay.h"
#include "altair/voter.h"
#include "altair/arinc429.h"
#include "altair/afdx_redundancy.h"
#include "altair/health.h"
#include "altair/diagnostics.h"

#define TELEMETRY_BUFFER_SIZE 2048u

bool telemetry_format_flight(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    const replay_t *replay);

    bool telemetry_format_voter(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    const voter_input_t inputs[VOTER_CHANNEL_COUNT],
    const voter_result_t *result);

bool telemetry_format_arinc429(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    uint32_t word);

bool telemetry_format_afdx(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    const afdx_redundancy_t *system);

bool telemetry_format_health(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    unsigned int component_id,
    const health_monitor_t *monitor);

bool telemetry_format_diagnosis(
    char *buffer,
    size_t capacity,
    uint64_t runtime_ms,
    const diagnostic_result_t *diagnosis);
    
#endif