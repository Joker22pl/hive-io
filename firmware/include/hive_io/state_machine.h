// hive_io/state_machine.h — explicit state machine for HIVE-IO.
//
// Spec: ../../hive-core/docs/safety-states.md (HIVE Core view)
// H0: header only. H2: implementation in src/state_machine.c.

#ifndef HIVE_IO_STATE_MACHINE_H
#define HIVE_IO_STATE_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

// States (mirrors docs/safety-states.md).
typedef enum {
    HIVE_IO_STATE_BOOT = 0,
    HIVE_IO_STATE_SAFE,         // safe_state() reached; motors off, BOOT inactive
    HIVE_IO_STATE_IDLE,         // client connected, no operation in progress
    HIVE_IO_STATE_ACTIVE,       // operation in progress (e.g. flash)
    HIVE_IO_STATE_FAULT,        // hardware fault (e.g. ESTOP during active)
    HIVE_IO_STATE_DISCONNECTED, // USB link down
} hive_io_state_t;

typedef enum {
    HIVE_IO_EVENT_NONE = 0,
    HIVE_IO_EVENT_BOOT_COMPLETE,
    HIVE_IO_EVENT_HEARTBEAT_OK,
    HIVE_IO_EVENT_HEARTBEAT_TIMEOUT,
    HIVE_IO_EVENT_COMMAND_RECEIVED,
    HIVE_IO_EVENT_OPERATION_COMPLETE,
    HIVE_IO_EVENT_OPERATION_FAILED,
    HIVE_IO_EVENT_ESTOP_PRESSED,
    HIVE_IO_EVENT_ESTOP_RELEASED,
    HIVE_IO_EVENT_SAFE_STATE_REQUESTED,
    HIVE_IO_EVENT_LINK_DOWN,
    HIVE_IO_EVENT_LINK_UP,
} hive_io_event_t;

// Transition result.
typedef enum {
    HIVE_IO_TRANSITION_OK = 0,
    HIVE_IO_TRANSITION_REJECTED,  // illegal transition for current state
} hive_io_transition_result_t;

// API.
void hive_io_state_machine_init(void);
hive_io_state_t hive_io_state_machine_current(void);

// Attempt a state transition. Returns TRANSITION_REJECTED if the
// transition is not legal from the current state (caller must not
// rely on side effects in that case).
hive_io_transition_result_t hive_io_state_machine_dispatch(hive_io_event_t event);

// Convenience accessors.
bool hive_io_state_machine_is_safe(void);
bool hive_io_state_machine_can_execute_commands(void);

// Test-only accessor for the previous state. Not part of the
// firmware public API; used by firmware/tests/test_state_machine.c.
hive_io_state_t hive_io_state_machine_previous(void);

#endif  // HIVE_IO_STATE_MACHINE_H
