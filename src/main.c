#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "altair/arinc429.h"
#include "altair/arinc429_channel.h"
#include "altair/arinc429_tx.h"
#include "altair/supervisor.h"
#include "altair/diagnostics.h"
#include "altair/afdx_redundancy.h"
#include "altair/voter.h"
#include "altair/flight_data.h"
#include "altair/replay.h"
#include "altair/telemetry.h"

static flight_data_t flight_data = {0};
static replay_t replay;
static bool flight_mode = false;
static bool scripted_faults = true;

static bool configure_source(int argc, char *argv[])
{
    if (argc == 1)
    {
        return true;
    }
    if (argc == 2)
    {
        return strcmp(argv[1], "--synthetic") == 0;
    }

    if (argc != 3 && argc != 5)
    {
        return false;
    }
    if (strcmp(argv[1], "--flight") != 0)
    {
        return false;
    }

    uint32_t speed = 1u;
    if (argc == 5)
    {
        if (strcmp(argv[3], "--speed") != 0) return false;
        if (strcmp(argv[4], "1") == 0) speed = 1u;
        else if (strcmp(argv[4], "2") == 0) speed = 2u;
        else if (strcmp(argv[4], "5") == 0) speed = 5u;
        else if (strcmp(argv[4], "10") == 0) speed = 10u;
        else if (strcmp(argv[4], "60") == 0) speed = 60u;
        else return false;
    }

    if (!flight_data_load(&flight_data, argv[2]))
    {
        fprintf(stderr, "Flight data load failed: %s\n", argv[2]);
        return false;
    }
    bool initialized = replay_init(&replay, &flight_data);
    if (!initialized)
    {
        flight_data_free(&flight_data);
        return false;
    }
    if (!replay_set_speed(&replay, speed))
    {
        flight_data_free(&flight_data);
        return false;
    }
    flight_mode = true;
    fprintf(stderr, "Flight source: %s records=%zu duration=%" PRIu64
           " ms speed=%" PRIu32 "x\n", argv[2], flight_data.count,
           flight_data.duration_ms, speed);
    return true;
}
#define SENSOR_PERIOD_MS 100u
#define BUS_PERIOD_MS 1u
#define QUEUE_CAPACITY 8u
#define SUPERVISOR_PERIOD_MS 10u
#define HEALTH_REPORT_PERIOD_MS 1000u
#define SENSOR_FAULT_ENABLED 1
#define SENSOR_FAULT_START_MS 3000u
#define AUTO_RECOVERY_ENABLED 1
#define RECOVERY_GRACE_MS 300u
#define MAX_RECOVERY_ATTEMPTS 3u
#define AFDX_PERIOD_MS 100u
#define AFDX_REPORT_PERIOD_MS 1000u
#define AFDX_VL_ID 100u
#define AFDX_BAG_MS 8u
#define AFDX_FRAME_SIZE 128u
#define AFDX_VL_MAX_FRAME_SIZE 512u
#define AFDX_FAULT_ENABLED 1
#define AFDX_NETWORK_A_FAIL_MS 6000u
#define AFDX_NETWORK_B_FAIL_MS 8000u
#define AFDX_NETWORK_A_RECOVER_MS 10000u
#define AFDX_NETWORK_B_RECOVER_MS 12000u
#define VOTER_TOLERANCE_FT 50u
#define DATA_MAX_AGE_MS 150u
#define VOTER_FAULT_ENABLED 1

typedef struct
{
    voter_result_t vote;
    TickType_t sample_tick;
    bool published;
} altitude_snapshot_t;

static altitude_snapshot_t shared_altitude;

static void publish_altitude(voter_result_t vote)
{
    taskENTER_CRITICAL();
    shared_altitude.vote = vote;
    shared_altitude.sample_tick = xTaskGetTickCount();
    shared_altitude.published = true;
    taskEXIT_CRITICAL();
}

static bool read_altitude(uint32_t *value)
{
    altitude_snapshot_t snapshot;
    TickType_t now;
    taskENTER_CRITICAL();
    snapshot = shared_altitude;
    now = xTaskGetTickCount();
    taskEXIT_CRITICAL();

    if (!snapshot.published)
    {
        return false;
    }
    if (!snapshot.vote.output_valid)
    {
        return false;
    }
    TickType_t age_ticks = (TickType_t)(now - snapshot.sample_tick);
    if (age_ticks >= pdMS_TO_TICKS(DATA_MAX_AGE_MS))
    {
        return false;
    }
    *value = snapshot.vote.output;
    return true;
}

static QueueHandle_t tx_queue;
static QueueHandle_t rx_queue;
static TaskHandle_t sensor_task_handle = NULL;
#define TELEMETRY_QUEUE_CAPACITY 32u

typedef struct {
    char text[TELEMETRY_BUFFER_SIZE];
} telemetry_packet_t;

static QueueHandle_t telemetry_queue;
static uint64_t telemetry_dropped;

static uint64_t runtime_ms(TickType_t tick)
{
    return (uint64_t)tick * 1000u / configTICK_RATE_HZ;
}

static void submit_telemetry(const telemetry_packet_t *packet, bool valid)
{
    bool submitted = false;
    if (valid)
    {
        submitted = xQueueSend(telemetry_queue, packet, 0) == pdPASS;
    }
    if (!submitted)
    {
        taskENTER_CRITICAL();
        telemetry_dropped++;
        taskEXIT_CRITICAL();
    }
}

static void telemetry_task(void *params)
{
    (void)params;
    telemetry_packet_t packet;
    uint64_t previous_dropped = 0u;
    for (;;)
    {
        if (xQueueReceive(telemetry_queue, &packet, portMAX_DELAY) == pdPASS)
        {
            if (fputs(packet.text, stdout) == EOF || fflush(stdout) == EOF)
            {
                fprintf(stderr, "Telemetry output failed\n");
                abort();
            }
            taskENTER_CRITICAL();
            uint64_t dropped = telemetry_dropped;
            taskEXIT_CRITICAL();
            if (dropped != previous_dropped)
            {
                fprintf(stderr, "Telemetry dropped=%" PRIu64 "\n", dropped);
                previous_dropped = dropped;
            }
        }
    }
}

typedef enum {
    CMD_PLAY, CMD_PAUSE, CMD_RESTART, CMD_SPEED, CMD_SEEK,
    CMD_SENSOR_FAULT, CMD_VOTER_B, CMD_VOTER_C, CMD_VOTER_CLEAR,
    CMD_NETWORK_A, CMD_NETWORK_B
} command_kind_t;

typedef struct {
    command_kind_t kind;
    uint64_t value;
} command_t;

static QueueHandle_t sensor_commands, afdx_commands;

static bool parse_unsigned(const char *text, uint64_t *value)
{
    if (!isdigit((unsigned char)*text)) return false;
    char *end;
    errno = 0;
    uintmax_t n = strtoumax(text, &end, 10);
    if (errno || *end || n > UINT64_MAX) return false;
    *value = (uint64_t)n;
    return true;
}

static void dispatch_command(const char *line)
{
    command_t cmd = {0};
    QueueHandle_t target = sensor_commands;
    if (strcmp(line, "play") == 0) cmd.kind = CMD_PLAY;
    else if (strcmp(line, "pause") == 0) cmd.kind = CMD_PAUSE;
    else if (strcmp(line, "restart") == 0) cmd.kind = CMD_RESTART;
    else if (strcmp(line, "sensor fault") == 0) cmd.kind = CMD_SENSOR_FAULT;
    else if (strcmp(line, "voter b fault") == 0) cmd.kind = CMD_VOTER_B;
    else if (strcmp(line, "voter c fault") == 0) cmd.kind = CMD_VOTER_C;
    else if (strcmp(line, "voter clear") == 0) cmd.kind = CMD_VOTER_CLEAR;
    else if (strncmp(line, "speed ", 6) == 0 && parse_unsigned(line + 6, &cmd.value) &&
             (cmd.value == 1 || cmd.value == 2 || cmd.value == 5 || cmd.value == 10 || cmd.value == 60))
        cmd.kind = CMD_SPEED;
    else if (strncmp(line, "seek ", 5) == 0 && parse_unsigned(line + 5, &cmd.value))
        cmd.kind = CMD_SEEK;
    else if (strcmp(line, "network a up") == 0 || strcmp(line, "network a down") == 0 ||
             strcmp(line, "network b up") == 0 || strcmp(line, "network b down") == 0)
    {
        if (line[8] == 'a')
        {
            cmd.kind = CMD_NETWORK_A;
        }
        else
        {
            cmd.kind = CMD_NETWORK_B;
        }
        cmd.value = strcmp(line + 10, "up") == 0;
        target = afdx_commands;
    }
    else { fprintf(stderr, "COMMAND rejected: invalid syntax\n"); return; }
    if (cmd.kind <= CMD_SEEK && !flight_mode)
    { fprintf(stderr, "COMMAND rejected: flight mode required\n"); return; }
    if (xQueueSend(target, &cmd, 0) != pdPASS)
        fprintf(stderr, "COMMAND rejected: queue full\n");
    else fprintf(stderr, "COMMAND queued: %s\n", line);
}

static void command_task(void *params)
{
    (void)params;
    char line[128];
    size_t length = 0;
    bool overflow = false;
    for (;;)
    {
        char chunk[128];
        ssize_t n = read(STDIN_FILENO, chunk, sizeof(chunk));
        if (n == 0) { vTaskDelete(NULL); return; }
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
        { fprintf(stderr, "COMMAND input failed\n"); vTaskDelete(NULL); return; }
        for (ssize_t i = 0; i < n; ++i)
        {
            char c = chunk[i];
            if (c == '\n')
            {
                if (length && line[length - 1] == '\r') --length;
                line[length] = '\0';
                if (overflow) fprintf(stderr, "COMMAND rejected: invalid or long line\n");
                else if (length) dispatch_command(line);
                length = 0; overflow = false;
            }
            else if (c == '\0' || length >= sizeof(line) - 1) overflow = true;
            else if (!overflow) line[length++] = c;
        }
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

static void sensor_task(void *params)
{
    (void)params;
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t start_tick = last_wake;
    uint32_t altitude = 10000u;
    TickType_t replay_tick = start_tick;
    TickType_t last_flight_report = start_tick;
    bool first_flight_report = true;
    if (flight_mode && !replay_play(&replay) &&
        replay.state != REPLAY_FINISHED)
    {
        abort();
    }
    bool fault_injected = false;
    bool voter_b = false;
    bool voter_c = false;
    voter_state_t previous_vote = VOTER_FAILED;
    for (;;)
    {
        TickType_t now = xTaskGetTickCount();
        bool manual_fault = false;
        command_t cmd;
        if (!scripted_faults && flight_mode) {
            if (!replay_update(&replay, runtime_ms((TickType_t)(now - replay_tick)))) abort();
            replay_tick = now;
        }
        while (sensor_commands != NULL && xQueueReceive(sensor_commands, &cmd, 0) == pdPASS)
        {
            bool ok = true;
            switch (cmd.kind) {
                case CMD_PLAY:
                    ok = replay_play(&replay);
                    break;
                case CMD_PAUSE:
                    ok = replay_pause(&replay);
                    break;
                case CMD_RESTART:
                    ok = replay_restart(&replay);
                    break;
                case CMD_SPEED:
                    ok = replay_set_speed(&replay, (uint32_t)cmd.value);
                    break;
                case CMD_SEEK:
                    ok = replay_seek(&replay, cmd.value);
                    break;
                case CMD_SENSOR_FAULT:
                    manual_fault = true;
                    break;
                case CMD_VOTER_B:
                    voter_b = true;
                    break;
                case CMD_VOTER_C:
                    voter_c = true;
                    break;
                case CMD_VOTER_CLEAR:
                    voter_b = false;
                    voter_c = false;
                    break;
                default: ok = false; break;
            }
            fprintf(stderr, "COMMAND sensor %d: %s\n", (int)cmd.kind, ok ? "applied" : "rejected");
        }
        if (manual_fault || (scripted_faults && SENSOR_FAULT_ENABLED &&
            !fault_injected &&
            (now - start_tick) >=
                pdMS_TO_TICKS(SENSOR_FAULT_START_MS)))
        {
            fault_injected = true;
            fprintf(stderr, "[%lu ms] INJECTION: Sensor interrupted\n",
                   (unsigned long)now);
            while (ulTaskNotifyTake(pdTRUE,
                                    portMAX_DELAY) == 0u)
            {
            }
            last_wake = xTaskGetTickCount();
            fprintf(stderr, "[%lu ms] RECOVERY: Sensor reinitialized\n",
                   (unsigned long)last_wake);
        }
        now = xTaskGetTickCount();
        TickType_t elapsed = now - start_tick;
        bool source_valid = true;
        if (flight_mode)
        {
            uint64_t delta_ms = (uint64_t)(TickType_t)(now - replay_tick)
                                * 1000u / configTICK_RATE_HZ;
            replay_tick = now;
            if (!replay_update(&replay, delta_ms)) abort();
            const flight_sample_t *sample = replay_current_sample(&replay);
            // reserve headroom for simulated offsets and injected faults
            source_valid = false;
            if (sample != NULL && replay.state != REPLAY_FINISHED)
            {
                double baro_altitude = sample->baro_altitude_ft;
                source_valid = isfinite(baro_altitude) &&
                               baro_altitude >= 0.0 &&
                               baro_altitude <= 514267.0;
            }
            altitude = 0u;
            if (source_valid)
            {
                altitude = (uint32_t)(sample->baro_altitude_ft + 0.5);
            }
            if (sample != NULL && (first_flight_report ||
                (now - last_flight_report) >= pdMS_TO_TICKS(1000u)))
            {
                fprintf(stderr, "[%lu ms] FLIGHT: position=%" PRIu64
                       " sample=%" PRIu64 " age=%" PRIu64
                       " state=%s baro=%.1f ft IAS=%.2f kt pitch=%.2f roll=%.2f\n",
                       (unsigned long)now, replay.position_ms, sample->time_ms,
                       replay.position_ms - sample->time_ms,
                       replay_state_name(replay.state), sample->baro_altitude_ft,
                       sample->ias_kt, sample->pitch_deg, sample->roll_deg);
                first_flight_report = false;
                last_flight_report = now;
            }
        }
        voter_input_t inputs[VOTER_CHANNEL_COUNT] = {
            {altitude, source_valid},
            {altitude + 10u, source_valid},
            {altitude + 20u, source_valid}
        };

        if (scripted_faults && VOTER_FAULT_ENABLED)
        {
            if (elapsed >= pdMS_TO_TICKS(14000u) &&
                elapsed < pdMS_TO_TICKS(20000u))
            {
                inputs[2].value += 5000u;
            }
            if (elapsed >= pdMS_TO_TICKS(16000u) &&
                elapsed < pdMS_TO_TICKS(18000u))
            {
                inputs[1].value += 10000u;
            }
        }

        if (voter_b)
        {
            inputs[1].value += 10000u;
        }
        if (voter_c)
        {
            inputs[2].value += 5000u;
        }
        voter_result_t vote = voter_evaluate(inputs, VOTER_TOLERANCE_FT);
        publish_altitude(vote);
        telemetry_packet_t packet = {0};
        if (flight_mode)
        {
            bool flight_formatted = telemetry_format_flight(
                packet.text, sizeof(packet.text), runtime_ms(now), &replay);
            submit_telemetry(&packet, flight_formatted);
        }
        bool voter_formatted = telemetry_format_voter(
            packet.text, sizeof(packet.text), runtime_ms(now), inputs, &vote);
        submit_telemetry(&packet, voter_formatted);

        if (vote.state != previous_vote)
        {
            fprintf(stderr, "[%lu ms] VOTER: %s -> %s mask=0x%02X\n",
                   (unsigned long)now,
                   voter_state_name(previous_vote),
                   voter_state_name(vote.state),
                   (unsigned int)vote.accepted_mask);
            previous_vote = vote.state;
        }

        if (vote.output_valid)
        {
            arinc429_message_t message = {
                .label = 0203,
                .sdi = 0u,
                .data = vote.output,
                .ssm = 0u
            };
            uint32_t word;
            if (arinc429_encode(&message, &word))
            {
                if (xQueueSend(tx_queue, &word, 0) != pdPASS)
                {
                    fprintf(stderr, "Sensor: Transmit queue full\n");
                }
            }
            else
            {
                fprintf(stderr, "Sensor: Encoding failed\n");
            }
        }

        if (!flight_mode)
        {
            altitude += 25u;
            if (altitude > 35000u)
            {
                altitude = 10000u;
            }
        }
        if (!supervisor_heartbeat(COMPONENT_SENSOR))
        {
            abort();
        }
        xTaskDelayUntil(&last_wake,
                        pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
static void communication_task(void *params)
{
    (void)params;
    arinc429_channel_t channel;
    arinc429_tx_t tx;
    arinc429_channel_init(&channel);
    if (!arinc429_tx_init(&tx,
                          ARINC429_HIGH_SPEED,
                          &channel))
    {
        fprintf(stderr, "Bus initialization failed\n");
        abort();
    }
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t previous_tick = last_wake;
    uint64_t now_us = 0u;
    for (;;)
    {
        TickType_t current_tick = xTaskGetTickCount();
        TickType_t elapsed = current_tick - previous_tick;
        now_us += (uint64_t)elapsed * 1000000u /
                  configTICK_RATE_HZ;
        previous_tick = current_tick;
        if (!arinc429_tx_update(&tx, now_us))
        {
            fprintf(stderr, "Bus timing error\n");
            abort();
        }
        uint32_t word;
        while (arinc429_channel_receive(&channel, &word))
        {
            if (xQueueSend(rx_queue, &word, 0) != pdPASS)
            {
                fprintf(stderr, "Bus: Receive queue full\n");
            }
        }
        if (tx.state == ARINC429_TX_IDLE)
        {
            if (xQueueReceive(tx_queue, &word, 0) == pdPASS)
            {
                if (!arinc429_tx_start(&tx, word, now_us))
                {
                    fprintf(stderr, "Bus: Transmission failed\n");
                }
            }
        }
        if (!supervisor_heartbeat(COMPONENT_COMMUNICATION))
        {
            abort();
        }
        xTaskDelayUntil(&last_wake,
                        pdMS_TO_TICKS(BUS_PERIOD_MS));
    }
}
static void receiver_task(void *params)
{
    (void)params;
    uint32_t word;
    for (;;)
    {
        if (xQueueReceive(rx_queue,
                          &word,
                          portMAX_DELAY) == pdPASS)
        {
            telemetry_packet_t packet = {0};
            bool arinc429_formatted = telemetry_format_arinc429(
                packet.text, sizeof(packet.text), runtime_ms(xTaskGetTickCount()), word);
            submit_telemetry(&packet, arinc429_formatted);
            arinc429_message_t message;
            if (arinc429_decode(word, &message))
            {   
                if (!supervisor_heartbeat(COMPONENT_RECEIVER))
                {
                    abort();
                }
                fprintf(stderr, "[%lu ms] RX: Word=0x%08" PRIX32
                       " label=%03o altitude=%" PRIu32 " ft\n",
                       (unsigned long)xTaskGetTickCount(),
                       word,
                       (unsigned int)message.label,
                       message.data);
            }
            else
            {
                fprintf(stderr, "Receiver: Parity error\n");
            }
        }
    }
}
static const char *health_state_name(health_state_t state)
{
    switch (state)
    {
        case HEALTH_WAITING:
            return "WAITING";
        case HEALTH_OK:
            return "OK";
        case HEALTH_TIMEOUT:
            return "TIMEOUT";
        default:
            return "UNKNOWN";
    }
}
static void handle_sensor_recovery(
    health_state_t sensor_state,
    TickType_t now)
{
    static bool fault_active = false;
    static bool recovery_requested = false;
    static TickType_t fault_start_tick;
    static uint32_t recovery_attempts = 0u;
    if (sensor_state == HEALTH_OK)
    {
        if (recovery_requested)
        {
            fprintf(stderr, "[%lu ms] RECOVERY: Sensor heartbeat restored\n",
                   (unsigned long)now);
        }
        fault_active = false;
        recovery_requested = false;
        return;
    }
    if (sensor_state != HEALTH_TIMEOUT)
    {
        return;
    }
    if (!fault_active)
    {
        fault_active = true;
        fault_start_tick = now;
    }
    if (!AUTO_RECOVERY_ENABLED ||
        recovery_requested ||
        recovery_attempts >= MAX_RECOVERY_ATTEMPTS)
    {
        return;
    }
    if ((now - fault_start_tick) >=
        pdMS_TO_TICKS(RECOVERY_GRACE_MS))
    {
        recovery_attempts++;
        recovery_requested = true;
        fprintf(stderr, "[%lu ms] RECOVERY: Requesting sensor recovery"
               " attempt=%" PRIu32 "\n",
               (unsigned long)now,
               recovery_attempts);
        xTaskNotifyGive(sensor_task_handle);
    }
}
static void health_supervisor_task(void *params)
{
    (void)params;
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t last_report = last_wake;
    health_state_t previous_states[COMPONENT_COUNT] = {
        [COMPONENT_SENSOR] = HEALTH_WAITING,
        [COMPONENT_COMMUNICATION] = HEALTH_WAITING,
        [COMPONENT_RECEIVER] = HEALTH_WAITING
    };
    uint64_t previous_timeouts[COMPONENT_COUNT] = {0};
    diagnostic_result_t previous_diagnosis = {
        .state = DIAG_INITIALIZING,
        .downstream_data_loss = false
    };
    health_monitor_t snapshots[COMPONENT_COUNT];
    for (;;)
    {
        if (!supervisor_check())
        {
            abort();
        }
        if (!supervisor_get_all_health(snapshots))
        {
            abort();
        }
        TickType_t now = xTaskGetTickCount();
        bool report_due =
            (now - last_report) >=
            pdMS_TO_TICKS(HEALTH_REPORT_PERIOD_MS);
        for (unsigned int i = 0u; i < COMPONENT_COUNT; i++)
        {
            component_id_t component = (component_id_t)i;
            health_monitor_t snapshot = snapshots[i];
            const char *name =
                supervisor_component_name(component);
            if (report_due || snapshot.state != previous_states[i])
            {
                telemetry_packet_t packet = {0};
                bool health_formatted = telemetry_format_health(
                    packet.text, sizeof(packet.text), runtime_ms(now), i, &snapshot);
                submit_telemetry(&packet, health_formatted);
            }
            if (snapshot.state != previous_states[i])
            {
                fprintf(stderr, "[%lu ms] HEALTH: %s %s -> %s\n",
                       (unsigned long)now,
                       name,
                       health_state_name(previous_states[i]),
                       health_state_name(snapshot.state));
                previous_states[i] = snapshot.state;
            }
            if (snapshot.timeout_count != previous_timeouts[i])
            {
                fprintf(stderr, "[%lu ms] FAULT: %s timeout count=%"
                       PRIu64 "\n",
                       (unsigned long)now,
                       name,
                       snapshot.timeout_count);
                previous_timeouts[i] =
                    snapshot.timeout_count;
            }
            if (report_due)
            {
                fprintf(stderr, "[%lu ms] STATUS: %s state=%s"
                       " heartbeats=%" PRIu64
                       " timeouts=%" PRIu64 "\n",
                       (unsigned long)now,
                       name,
                       health_state_name(snapshot.state),
                       snapshot.heartbeat_count,
                       snapshot.timeout_count);
            }
        }
        diagnostic_result_t diagnosis =
            diagnostics_evaluate(
                snapshots[COMPONENT_SENSOR].state,
                snapshots[COMPONENT_COMMUNICATION].state,
                snapshots[COMPONENT_RECEIVER].state);
        if (report_due || diagnosis.state != previous_diagnosis.state ||
            diagnosis.downstream_data_loss != previous_diagnosis.downstream_data_loss)
        {
            telemetry_packet_t packet = {0};
            bool diagnosis_formatted = telemetry_format_diagnosis(
                packet.text, sizeof(packet.text), runtime_ms(now), &diagnosis);
            submit_telemetry(&packet, diagnosis_formatted);
        }
        if (diagnosis.state != previous_diagnosis.state ||
            diagnosis.downstream_data_loss !=
                previous_diagnosis.downstream_data_loss)
        {
            fprintf(stderr, "[%lu ms] DIAGNOSIS: %s -> %s"
                   " downstream_data_loss=%s\n",
                   (unsigned long)now,
                   diagnostics_state_name(
                       previous_diagnosis.state),
                   diagnostics_state_name(
                       diagnosis.state),
                   diagnosis.downstream_data_loss ?
                       "YES" : "NO");
            previous_diagnosis = diagnosis;
        }
        handle_sensor_recovery(
            snapshots[COMPONENT_SENSOR].state,
            now);
        if (report_due)
        {
            last_report = now;
        }
        xTaskDelayUntil(&last_wake,
                        pdMS_TO_TICKS(SUPERVISOR_PERIOD_MS));
    }
}
static void afdx_task(void *params)
{
    (void)params;
    afdx_redundancy_t system;
    if (!afdx_redundancy_init(
            &system,
            AFDX_VL_ID,
            AFDX_BAG_MS,
            AFDX_VL_MAX_FRAME_SIZE))
    {
        fprintf(stderr, "AFDX initialization failed\n");
        abort();
    }
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t start_tick = last_wake;
    TickType_t last_report = last_wake;
    bool previous_data_valid = false;
    unsigned int fault_stage = 0u;
    afdx_redundancy_state_t previous_state =
        AFDX_REDUNDANCY_NOMINAL;
    for (;;)
    {
        TickType_t now = xTaskGetTickCount();
        uint64_t elapsed_ms =
            (uint64_t)(now - start_tick) *
            1000u / configTICK_RATE_HZ;
        command_t cmd;
        while (afdx_commands != NULL && xQueueReceive(afdx_commands, &cmd, 0) == pdPASS)
        {
            afdx_network_id_t network = AFDX_NETWORK_B;
            if (cmd.kind == CMD_NETWORK_A)
            {
                network = AFDX_NETWORK_A;
            }
            bool operational = cmd.value != 0u;
            afdx_network_set_state(&system, network, operational);
            fprintf(stderr, "COMMAND network %d: applied\n", (int)cmd.kind);
        }
        if (scripted_faults && AFDX_FAULT_ENABLED)
        {
            if (fault_stage == 0u &&
                elapsed_ms >= AFDX_NETWORK_A_FAIL_MS)
            {
                afdx_network_set_state(
                    &system, AFDX_NETWORK_A, false);
                fprintf(stderr, "[%lu ms] AFDX INJECTION: Network A failed\n",
                       (unsigned long)now);
                fault_stage++;
            }
            if (fault_stage == 1u &&
                elapsed_ms >= AFDX_NETWORK_B_FAIL_MS)
            {
                afdx_network_set_state(
                    &system, AFDX_NETWORK_B, false);
                fprintf(stderr, "[%lu ms] AFDX INJECTION: Network B failed\n",
                       (unsigned long)now);
                fault_stage++;
            }
            if (fault_stage == 2u &&
                elapsed_ms >= AFDX_NETWORK_A_RECOVER_MS)
            {
                afdx_network_set_state(
                    &system, AFDX_NETWORK_A, true);
                fprintf(stderr, "[%lu ms] AFDX INJECTION: Network A restored\n",
                       (unsigned long)now);
                fault_stage++;
            }
            if (fault_stage == 3u &&
                elapsed_ms >= AFDX_NETWORK_B_RECOVER_MS)
            {
                afdx_network_set_state(
                    &system, AFDX_NETWORK_B, true);
                fprintf(stderr, "[%lu ms] AFDX INJECTION: Network B restored\n",
                       (unsigned long)now);
                fault_stage++;
            }
        }
        afdx_redundancy_state_t state =
            afdx_redundancy_get_state(&system);
        if (state != previous_state)
        {
            fprintf(stderr, "[%lu ms] AFDX STATE: %s -> %s\n",
                   (unsigned long)now,
                   afdx_redundancy_state_name(previous_state),
                   afdx_redundancy_state_name(state));
            previous_state = state;
        }
        uint32_t altitude;
        bool data_valid = read_altitude(&altitude);
        if (data_valid != previous_data_valid)
        {
            fprintf(stderr, "[%lu ms] AFDX DATA: %s\n", (unsigned long)now,
                   data_valid ? "VALID" : "INVALID OR STALE");
            previous_data_valid = data_valid;
        }

        if (data_valid)
        {
            uint64_t previous_accepted =
                system.receiver.frames_accepted;
            uint64_t previous_errors =
                system.receiver.sequence_errors;
            afdx_tx_result_t result =
                afdx_redundancy_send(
                    &system,
                    AFDX_FRAME_SIZE,
                    altitude,
                    elapsed_ms);
            if (result != AFDX_TX_OK)
            {
                fprintf(stderr, "[%lu ms] AFDX: Transmission rejected (%d)\n",
                       (unsigned long)now,
                       (int)result);
            }
            else if (system.receiver.frames_accepted ==
                     previous_accepted)
            {
                fprintf(stderr, "[%lu ms] AFDX: Frame lost on both networks\n",
                       (unsigned long)now);
            }
            if (system.receiver.sequence_errors != previous_errors)
            {
                fprintf(stderr, "[%lu ms] AFDX: Sequence discontinuity detected\n",
                       (unsigned long)now);
            }
        }

        telemetry_packet_t packet = {0};
        bool afdx_formatted = telemetry_format_afdx(
            packet.text, sizeof(packet.text), runtime_ms(now), &system);
        submit_telemetry(&packet, afdx_formatted);
        if ((now - last_report) >=
            pdMS_TO_TICKS(AFDX_REPORT_PERIOD_MS))
        {
            fprintf(stderr, 
                "[%lu ms] AFDX STATUS: "
                "state=%s sent=%" PRIu64
                " accepted=%" PRIu64
                " duplicates=%" PRIu64
                " sequence_errors=%" PRIu64 "\n",
                (unsigned long)now,
                afdx_redundancy_state_name(state),
                system.vl.frames_sent,
                system.receiver.frames_accepted,
                system.receiver.duplicates_discarded,
                system.receiver.sequence_errors);
            fprintf(stderr, 
                "[%lu ms] AFDX NETWORKS: "
                "A=%s delivered=%" PRIu64
                " dropped=%" PRIu64
                " | B=%s delivered=%" PRIu64
                " dropped=%" PRIu64 "\n",
                (unsigned long)now,
                system.networks[AFDX_NETWORK_A].operational
                    ? "UP" : "DOWN",
                system.networks[AFDX_NETWORK_A].frames_delivered,
                system.networks[AFDX_NETWORK_A].frames_dropped,
                system.networks[AFDX_NETWORK_B].operational
                    ? "UP" : "DOWN",
                system.networks[AFDX_NETWORK_B].frames_delivered,
                system.networks[AFDX_NETWORK_B].frames_dropped);
            last_report = now;
        }
        xTaskDelayUntil(
            &last_wake,
            pdMS_TO_TICKS(AFDX_PERIOD_MS));
    }
}
int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[argc - 1], "--interactive") == 0)
    {
        scripted_faults = false;
        --argc;
    }
    if (!configure_source(argc, argv))
    {
        fprintf(stderr, "Usage: %s [--synthetic | --flight PATH [--speed 1|2|5|10|60]]\n", argv[0]);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Source mode: %s\n", flight_mode ? "FLIGHT REPLAY" : "SYNTHETIC");
    fprintf(stderr, "ALTAIR starting\n");
    fprintf(stderr, "FreeRTOS kernel: %s\n", tskKERNEL_VERSION_NUMBER);
    fprintf(stderr, "ARINC 429 bus: 100 kbit/s\n\n");
    fprintf(stderr, "AFDX: Redundant networks A and B\n");
    tx_queue = xQueueCreate(QUEUE_CAPACITY, sizeof(uint32_t));
    rx_queue = xQueueCreate(QUEUE_CAPACITY, sizeof(uint32_t));
    telemetry_queue = xQueueCreate(TELEMETRY_QUEUE_CAPACITY, sizeof(telemetry_packet_t));
    if (tx_queue == NULL || rx_queue == NULL || telemetry_queue == NULL)
    {
        fprintf(stderr, "Queue creation failed\n");
        return EXIT_FAILURE;
    }
    if (!supervisor_init())
    {
        fprintf(stderr, "Supervisor initialization failed\n");
        return EXIT_FAILURE;
    }
    if (xTaskCreate(sensor_task,
                "sensor",
                configMINIMAL_STACK_SIZE * 2u,
                NULL,
                3,
                &sensor_task_handle) != pdPASS)
        {
            return EXIT_FAILURE;
        }
    if (xTaskCreate(communication_task,
                    "communication",
                    configMINIMAL_STACK_SIZE * 2u,
                    NULL,
                    4,
                    NULL) != pdPASS)
    {
        return EXIT_FAILURE;
    }
    if (xTaskCreate(receiver_task,
                    "receiver",
                    configMINIMAL_STACK_SIZE * 2u,
                    NULL,
                    2,
                    NULL) != pdPASS)
    {
        return EXIT_FAILURE;
    }
    if (xTaskCreate(health_supervisor_task,
                "supervisor",
                configMINIMAL_STACK_SIZE * 2u,
                NULL,
                3,
                NULL) != pdPASS)
    {
        fprintf(stderr, "Supervisor task creation failed\n");
        return EXIT_FAILURE;
    }
    if (xTaskCreate(
        afdx_task,
        "afdx",
        configMINIMAL_STACK_SIZE * 2u,
        NULL,
        2,
        NULL) != pdPASS)
    {
        fprintf(stderr, "AFDX task creation failed\n");
        return EXIT_FAILURE;
    }
    if (xTaskCreate(telemetry_task, "telemetry", configMINIMAL_STACK_SIZE * 2u,
                    NULL, 1, NULL) != pdPASS)
    {
        fprintf(stderr, "Telemetry task creation failed\n");
        return EXIT_FAILURE;
    }
    if (!scripted_faults)
    {
        sensor_commands = xQueueCreate(16u, sizeof(command_t));
        afdx_commands = xQueueCreate(16u, sizeof(command_t));
        int flags = fcntl(STDIN_FILENO, F_GETFL);
        if (!sensor_commands || !afdx_commands || flags < 0 ||
            fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) < 0 ||
            xTaskCreate(command_task, "command", configMINIMAL_STACK_SIZE * 2u,
                        NULL, 1, NULL) != pdPASS)
            return EXIT_FAILURE;
    }
    vTaskStartScheduler();
    flight_data_free(&flight_data);
    fprintf(stderr, "Scheduler failed to start\n");
    return EXIT_FAILURE;
}
