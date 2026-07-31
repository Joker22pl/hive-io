# CMakeLists.txt — HIVE-IO firmware (Pico SDK)
#
# H0: project skeleton + headers + dummy target.
# H2: real implementation against Pico SDK + USB CDC.

cmake_minimum_required(VERSION 3.13)

# Pull in Pico SDK from env or submodule
if(DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
endif()

if(NOT PICO_SDK_PATH)
    message(WARNING
        "PICO_SDK_PATH is not set. H0 ships only headers + dummy target; "
        "real firmware build requires the Pico SDK (see docs/hardware-architecture.md)."
    )
    project(hive_io C)
    add_library(hive_io_headers INTERFACE)
    target_include_directories(hive_io_headers INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/firmware/include
    )
    # H0 dummy target: just confirms headers compile in isolation on host.
    add_executable(hive_io_host_compile_test
        firmware/tests/host_compile_test.c
    )
    target_include_directories(hive_io_host_compile_test PRIVATE
        firmware/include
    )
    return()
endif()

include(pico_sdk_import.cmake)

project(hive_io C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

pico_sdk_init()

# Real firmware (H2)
add_executable(hive_io
    firmware/src/main.c
    firmware/src/state_machine.c
    firmware/src/channels.c
    firmware/src/protocol.c
    firmware/src/safety.c
    firmware/src/usb_cdc.c
)

target_include_directories(hive_io PRIVATE
    firmware/include
)

target_link_libraries(hive_io
    pico_stdlib
    hardware_watchdog
    hardware_gpio
    hardware_timer
    tinyusb_device
    tinyusb_board
)

pico_enable_stdio_usb(hive_io 1)
pico_enable_stdio_uart(hive_io 0)

pico_add_extra_outputs(hive_io)
