// firmware/tests/test_state_machine.c — unit tests for the state machine.
//
// Host-compilable. Run with `cmake --build build && ctest`.
//
// Provides a no-op implementation of hive_io_protocol_safe_state_from_firmware
// so safety.c doesn't drag in the full USB CDC path on the host.

#include <assert.h>
#include <stdio.h>

#include "hive_io/protocol.h"
#include "hive_io/state_machine.h"

// Provide the symbol safety.c references.
void hive_io_protocol_safe_state_from_firmware(const char *reason) {
    (void)reason;
    // host test: no-op (no USB CDC to push to).
}

static void test_init_starts_in_boot(void) {
    hive_io_state_machine_init();
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_BOOT);
    printf("  ok: init_starts_in_boot\n");
}

static void test_boot_to_idle(void) {
    hive_io_state_machine_init();
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_IDLE);
    printf("  ok: boot_to_idle\n");
}

static void test_idle_to_active_on_command(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_ACTIVE);
    assert(hive_io_state_machine_can_execute_commands());
    printf("  ok: idle_to_active_on_command\n");
}

static void test_active_to_idle_on_complete(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_OPERATION_COMPLETE) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_IDLE);
    printf("  ok: active_to_idle_on_complete\n");
}

static void test_active_to_fault_on_failure(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_OPERATION_FAILED) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_FAULT);
    assert(!hive_io_state_machine_can_execute_commands());
    printf("  ok: active_to_fault_on_failure\n");
}

static void test_estop_pressed_during_active(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_ESTOP_PRESSED) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_FAULT);
    printf("  ok: estop_pressed_during_active\n");
}

static void test_fault_to_safe_on_estop_release(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_ESTOP_PRESSED);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_FAULT);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_ESTOP_RELEASED) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_SAFE);
    assert(hive_io_state_machine_is_safe());
    printf("  ok: fault_to_safe_on_estop_release\n");
}

static void test_safe_state_request(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_SAFE_STATE_REQUESTED) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_is_safe());
    printf("  ok: safe_state_request\n");
}

static void test_illegal_transitions_rejected(void) {
    hive_io_state_machine_init();
    // BOOT → ACTIVE without BOOT_COMPLETE first — rejected.
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED) ==
           HIVE_IO_TRANSITION_REJECTED);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_BOOT);

    // SAFE → ACTIVE — must go through BOOT first.
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_SAFE_STATE_REQUESTED);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_SAFE);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED) ==
           HIVE_IO_TRANSITION_REJECTED);
    printf("  ok: illegal_transitions_rejected\n");
}

static void test_link_down_from_active(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_COMMAND_RECEIVED);
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_LINK_DOWN) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_DISCONNECTED);
    // LINK_UP from DISCONNECTED → IDLE
    assert(hive_io_state_machine_dispatch(HIVE_IO_EVENT_LINK_UP) ==
           HIVE_IO_TRANSITION_OK);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_IDLE);
    printf("  ok: link_down_from_active\n");
}

static void test_previous_state(void) {
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_SAFE_STATE_REQUESTED);
    assert(hive_io_state_machine_previous() == HIVE_IO_STATE_IDLE);
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_SAFE);
    printf("  ok: previous_state\n");
}

int main(void) {
    printf("test_state_machine:\n");
    test_init_starts_in_boot();
    test_boot_to_idle();
    test_idle_to_active_on_command();
    test_active_to_idle_on_complete();
    test_active_to_fault_on_failure();
    test_estop_pressed_during_active();
    test_fault_to_safe_on_estop_release();
    test_safe_state_request();
    test_illegal_transitions_rejected();
    test_link_down_from_active();
    test_previous_state();
    printf("  all 11 tests passed\n");
    return 0;
}