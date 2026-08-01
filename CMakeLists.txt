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
        "PICO_SDK_PATH is not set. Building host-only targets "
        "(unit tests + host_compile_test). Real firmware build requires "
        "the Pico SDK (see docs/hardware-architecture.md)."
    )
    project(hive_io C)
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_C_STANDARD_REQUIRED ON)
    add_compile_options(-Wall -Wextra -Werror -Wno-unused-parameter -Wno-unused-variable)

    # Library of host-compilable firmware modules (no Pico SDK deps).
    # Channels uses a mock GPIO layer; safety/state_machine/protocol
    # are pure logic; usb_cdc is a stub; main wires it together.
    add_library(hive_io_host STATIC
        firmware/src/state_machine.c
        firmware/src/channels.c
        firmware/src/protocol.c
        firmware/src/safety.c
        firmware/src/usb_cdc.c
    )
    target_include_directories(hive_io_host PUBLIC
        firmware/include
    )

    # H0 dummy target: just confirms headers + library compile in
    # isolation on host. Kept for backward compatibility with H0 CI.
    add_executable(hive_io_host_compile_test
        firmware/tests/host_compile_test.c
    )
    target_include_directories(hive_io_host_compile_test PRIVATE
        firmware/include
    )
    target_link_libraries(hive_io_host_compile_test PRIVATE hive_io_host)

    # H2 unit tests (link against the host library + a no-op
    # hive_io_protocol_safe_state_from_firmware is provided by each
    # test file — see firmware/tests/test_state_machine.c etc.).
    enable_testing()

    add_executable(test_state_machine firmware/tests/test_state_machine.c)
    target_link_libraries(test_state_machine PRIVATE hive_io_host)
    add_test(NAME test_state_machine COMMAND test_state_machine)

    add_executable(test_channels firmware/tests/test_channels.c)
    target_link_libraries(test_channels PRIVATE hive_io_host)
    add_test(NAME test_channels COMMAND test_channels)

    add_executable(test_protocol firmware/tests/test_protocol.c)
    target_link_libraries(test_protocol PRIVATE hive_io_host)
    add_test(NAME test_protocol COMMAND test_protocol)

    add_executable(test_safety firmware/tests/test_safety.c)
    target_link_libraries(test_safety PRIVATE hive_io_host)
    add_test(NAME test_safety COMMAND test_safety)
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
