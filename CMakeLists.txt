
cmake_minimum_required(VERSION 3.20)

project(ALTAIR VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(altair_core STATIC
    src/arinc429.c
    src/arinc429_channel.c
    src/arinc429_timing.c
    src/arinc429_tx.c
    src/health.c
    src/diagnostics.c
    src/afdx.c
    src/afdx_redundancy.c
    src/voter.c
    src/flight_data.c
    src/replay.c
    src/telemetry.c
)

target_include_directories(altair_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(altair_core PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wshadow
)

enable_testing()

add_executable(test_arinc429
    tests/test_arinc429.c
)

target_link_libraries(test_arinc429 PRIVATE altair_core)

add_test(
    NAME ARINC429
    COMMAND test_arinc429
)

add_executable(
    test_afdx_redundancy
    tests/test_afdx_redundancy.c
)

target_link_libraries(
    test_afdx_redundancy
    PRIVATE altair_core
)

add_test(
    NAME AFDX_Redundancy
    COMMAND test_afdx_redundancy
)

add_executable(test_arinc429_channel
    tests/test_arinc429_channel.c
)

target_link_libraries(test_arinc429_channel PRIVATE altair_core)

add_test(
    NAME ARINC429_Channel
    COMMAND test_arinc429_channel
)

add_executable(
    test_telemetry
    tests/test_telemetry.c
)

target_link_libraries(
    test_telemetry
    PRIVATE altair_core
)

add_test(
    NAME Telemetry
    COMMAND test_telemetry
)

add_executable(test_voter tests/test_voter.c)

target_link_libraries(test_voter PRIVATE altair_core)

add_test(NAME Sensor_Voter COMMAND test_voter)

add_executable(
    test_flight_data
    tests/test_flight_data.c
)

target_link_libraries(
    test_flight_data
    PRIVATE altair_core
)

add_test(
    NAME Flight_Data
    COMMAND test_flight_data
)

add_executable(test_arinc429_integration
    tests/test_arinc429_integration.c
)

target_link_libraries(test_arinc429_integration PRIVATE altair_core)

add_test(
    NAME ARINC429_Integration
    COMMAND test_arinc429_integration
)

add_executable(
    test_replay
    tests/test_replay.c
)

target_link_libraries(
    test_replay
    PRIVATE altair_core
)

add_test(
    NAME Flight_Replay
    COMMAND test_replay
)

add_executable(test_arinc429_timing
    tests/test_arinc429_timing.c
)

target_link_libraries(test_arinc429_timing PRIVATE altair_core)

add_test(
    NAME ARINC429_Timing
    COMMAND test_arinc429_timing
)


add_executable(test_arinc429_tx
    tests/test_arinc429_tx.c
)

target_link_libraries(test_arinc429_tx PRIVATE altair_core)

add_test(
    NAME ARINC429_Transmitter
    COMMAND test_arinc429_tx
)

add_executable(test_afdx tests/test_afdx.c)

target_link_libraries(test_afdx PRIVATE altair_core)

add_test(NAME AFDX_Virtual_Link COMMAND test_afdx)

add_executable(test_health tests/test_health.c)
target_link_libraries(test_health PRIVATE altair_core)
add_test(NAME Health_Monitor COMMAND test_health)

add_executable(test_diagnostics
    tests/test_diagnostics.c
)

target_link_libraries(test_diagnostics PRIVATE
    altair_core
)

add_test(NAME Diagnostics COMMAND test_diagnostics)

add_library(freertos_config INTERFACE)

target_include_directories(freertos_config SYSTEM INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/config
)

set(FREERTOS_PORT "GCC_POSIX" CACHE STRING "" FORCE)
set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)

add_subdirectory(third_party/FreeRTOS-Kernel)

# enable linux extensions for the posix port
target_compile_definitions(freertos_kernel_port PRIVATE
    _GNU_SOURCE
)


add_executable(altair
    src/main.c
    src/supervisor.c
)

target_link_libraries(altair PRIVATE
    altair_core
    freertos_kernel
)

target_compile_options(altair PRIVATE
    -Wall -Wextra -Wpedantic -Wconversion -Wshadow
)
