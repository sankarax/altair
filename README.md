# ALTAIR

**Embedded avionics computer and fault-tolerance platform**

ALTAIR is a host-based avionics engineering project written in C11 using FreeRTOS. I built it to explore how avionics computers exchange data, monitor subsystem health and continue operating when sensors or communication links fail. The application can replay recorded aircraft measurements or generate synthetic sensor data.

The avionics engine runs independently of the web dashboard. A Python backend streams telemetry to the browser and forwards commands for replay control and fault injection.

![ALTAIR dashboard demonstration](docs/media/altair_demo.gif)

[View the higher-resolution MP4 recording](docs/media/altair_demo.mp4)

## Features

- **ARINC 429:** 32-bit word encoding and decoding, odd parity, label, SDI, data and SSM fields, FIFO buffering and simulated transmitter timing at 12.5 and 100 kbit/s.
- **AFDX:** simulated virtual links, bandwidth allocation gap (BAG) enforcement, redundant networks, sequence tracking and duplicate detection.
- **Sensor redundancy:** three-channel voting with nominal, degraded and failed operating states.
- **Fault management:** heartbeat monitoring, timeout detection, subsystem diagnosis and cooperative sensor task recovery.
- **Flight replay:** recorded flight measurements, timestamp-based sample selection, pause, seek, restart and adjustable playback speed.
- **Engineering dashboard:** live flight instruments, telemetry plots, protocol inspection, fault controls and event logs.

## Architecture

```mermaid
flowchart TD
    CSV[Recorded flight data] --> Replay[Flight replay]
    Synthetic[Synthetic measurements] --> Sensor
    Replay --> Sensor[Sensor task and voter]
    Sensor --> ARINC[ARINC 429 transmitter]
    Sensor --> AFDX[AFDX redundant links]
    ARINC --> RX[Receiver task]
    Sensor --> Health[Health supervisor]
    ARINC --> Health
    RX --> Health
    Health -->|Recovery notification| Sensor
    Sensor --> T[Telemetry queue]
    RX --> T
    AFDX --> T
    Health --> T
    T --> Output[Telemetry task]
    Output -->|JSON lines| API[FastAPI backend]
    API -->|WebSocket| UI[React dashboard]
    UI -->|HTTP commands| API
    API -->|stdin| Commands[Command task]
    Commands --> Sensor
    Commands --> AFDX
```

The C application uses the FreeRTOS GCC POSIX port on Linux. Queues transfer messages between tasks, critical sections protect shared state, and task notifications support sensor recovery. The telemetry task separates console output from the main avionics processing tasks.

| Task | Priority | Activation |
| --- | ---: | --- |
| Communication | 4 | 1 ms |
| Sensor | 3 | 100 ms |
| Health supervisor | 3 | 10 ms |
| Receiver | 2 | Queue driven |
| AFDX | 2 | 100 ms |
| Telemetry | 1 | Queue driven |
| Command | 1 | 20 ms, interactive mode only |

## Fault handling

The sensor voter compares three measurements within a configured tolerance. When all three agree, it produces a nominal result. When only an agreeing pair remains, the system operates in degraded mode. If no pair agrees, the measurement is marked invalid.

Communication tasks check the validity and freshness of the voted altitude before transmitting new measurements. The health supervisor monitors sensor, communication and receiver heartbeats and distinguishes upstream failures from downstream data loss.

The AFDX model sends frames over two simulated networks. The receiver accepts the first copy and rejects a duplicate with the same sequence number. Either network can be disabled independently through the dashboard.

## Build and run

Developed and tested on Ubuntu 24.04 under WSL2. A Linux environment, GCC, CMake 3.20 or newer, Git, Python 3 and a Node.js version compatible with the included Vite version are required. Use a current supported Node.js LTS release.

From the repository root after cloning with `git clone --recurse-submodules` (or running `git submodule update --init --recursive` in an existing clone):

```bash
sudo apt install build-essential cmake git python3 python3-venv curl

git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

### Run without flight data

```bash
./build/altair --synthetic
```

The standalone application runs scripted fault scenarios by default. Telemetry is written as JSON lines to standard output, while diagnostic messages are written to standard error. Stop the application with Ctrl+C.

### Prepare the recorded flight data

The dashboard uses a Cirrus SR22 Turbo flight recording from Santa Monica to Santa Maria, dated 11 March 2026. The source is the [captain-dataset repository](https://github.com/captainkw/captain-dataset). Raw and processed datasets are excluded from this repository.

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install numpy pandas -r dashboard/backend/requirements.txt

mkdir -p data/raw
curl -fL 'https://raw.githubusercontent.com/captainkw/captain-dataset/main/flight_dataset/SMO-SMX-full-flight-garmin-perspective-raw-3-11-2026.csv' -o data/raw/sr22_flight.csv
python tools/prepare_flight.py
```

The preprocessing script extracts 20 measurement fields, normalizes timestamps, removes duplicate timestamps and generates a CSV file and metadata JSON. The recording used during verification contains 4,064 processed samples spanning 70 minutes and 20 seconds. Replay uses the latest available sample without interpolation.

```bash
./build/altair --flight data/processed/sr22_flight.csv --speed 10
```

### Start the dashboard

Terminal 1, from the repository root:

```bash
source .venv/bin/activate
python -m uvicorn server:app --app-dir dashboard/backend --host 127.0.0.1 --port 8000
```

Terminal 2:

```bash
cd dashboard/frontend
npm ci
npm run dev -- --port 5174 --strictPort
```

Open [http://localhost:5174](http://localhost:5174). The backend starts the avionics engine in interactive flight replay mode automatically. Do not start a separate engine for the dashboard.

## Verification

The project includes 13 CTest suites covering protocol encoding, parity, FIFO behavior, transmitter timing, AFDX regulation and redundancy, sensor voting, health monitoring, diagnostics, flight data parsing, replay and telemetry formatting.

The final clean build and runtime verification produced the following results:

| Check | Result |
| --- | --- |
| Automated test suites | 13/13 passed |
| Valid telemetry messages | 1,095 |
| Invalid JSON messages | 0 |
| Required telemetry message types | 6/6 present |
| Sensor fault detection to nominal recovery | 310 ms (observed runtime) |

During the scripted run, sensor recovery completed on the first attempt. Both AFDX networks were disabled and restored in sequence, and the voter transitioned through degraded and failed states before returning to nominal operation.

Runtime evidence is available in [final_runtime.log](docs/verification/final_runtime.log) and [final_telemetry.jsonl](docs/verification/final_telemetry.jsonl).

## Repository layout

```text
config/              FreeRTOS configuration
include/altair/      Public C interfaces
src/                 Avionics engine and protocol implementations
tests/               Automated C tests
tools/               Flight data inspection and preprocessing
dashboard/backend/   FastAPI telemetry and command bridge
dashboard/frontend/  React and TypeScript engineering console
docs/media/          Dashboard demonstration
docs/verification/   Verification evidence
third_party/         FreeRTOS kernel submodule
```

## Scope and limitations

ALTAIR is a software engineering prototype, not an aircraft flight control system. ARINC 429 and AFDX are modeled in software; there are no physical bus transceivers, Ethernet avionics interfaces or independent redundant flight computers. The altitude payload is a simplified integer representation, not a complete aircraft-specific ARINC 429 data definition. The AFDX model does not implement a full Ethernet protocol stack or all redundant frame ordering cases.

FreeRTOS runs through its POSIX host port, so the configured task periods and observed recovery times do not establish hard real-time guarantees. The dashboard is intended for local use. The project has not been certified against aviation safety or communication standards.

## Technologies

C11, FreeRTOS V11.1.0, GCC, CMake, CTest, Python, NumPy, pandas, FastAPI, WebSocket, React, TypeScript, SVG and Vite.
