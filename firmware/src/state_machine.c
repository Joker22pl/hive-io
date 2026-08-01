// firmware/src/state_machine.c — HIVE-IO state machine (H2).
//
// Explicit state machine with event-driven transitions. Per
// docs/safety-states.md (HIVE Core view) and the state diagram in
// docs/safety-states.md.
//
// State diagram (H2):
//
//   BOOT ──boot_complete──▶ IDLE
//   IDLE ──command_received──▶ ACTIVE
//   IDLE ──safe_state_requested──▶ SAFE
//   ACTIVE ──op_complete──▶ IDLE
//   ACTIVE ──op_failed──▶ FAULT
//   ACTIVE ──estop_pressed──▶ FAULT  (then auto→SAFE)
//   ACTIVE ──safe_state_requested──▶ SAFE
//   FAULT ──estop_released + manual ack──▶ SAFE
//   SAFE  ──reset_io_controller command──▶ BOOT  (full re-init)
//
// All transitions go through dispatch(event). Illegal transitions are
// rejected with HIVE_IO_TRANSITION_REJECTED — the caller must NOT rely
// on side effects in that case (state remains unchanged).
//
// This file is host-compilable (no Pico SDK); tests live in
// firmware/tests/test_state_machine.c and run under plain gcc.

#include "hive_io/state_machine.h"

#include <stddef.h>

static volatile hive_io_state_t g_current_state = HIVE_IO_STATE_BOOT;
static volatile hive_io_state_t g_previous_state = HIVE_IO_STATE_BOOT;

void hive_io_state_machine_init(void) {
    g_current_state = HIVE_IO_STATE_BOOT;
    g_previous_state = HIVE_IO_STATE_BOOT;
}

hive_io_state_t hive_io_state_machine_current(void) {
    return g_current_state;
}

bool hive_io_state_machine_is_safe(void) {
    return g_current_state == HIVE_IO_STATE_SAFE;
}

bool hive_io_state_machine_can_execute_commands(void) {
    // Only IDLE and ACTIVE accept commands. SAFE refuses (must reset
    // first). BOOT refuses (not yet ready). FAULT refuses (operator
    // must acknowledge). DISCONNECTED refuses.
    return g_current_state == HIVE_IO_STATE_IDLE ||
           g_current_state == HIVE_IO_STATE_ACTIVE;
}

// Transition table: (from_state, event) -> to_state (or -1 = illegal).
//
// A transition is "valid" if it appears in this table. Any
// (from_state, event) NOT in this table is REJECTED.
typedef struct {
    hive_io_state_t from;
    hive_io_event_t event;
    hive_io_state_t to;
} transition_t;

static const transition_t k_transitions[] = {
    // BOOT → IDLE on first heartbeat or boot_complete
    {HIVE_IO_STATE_BOOT, HIVE_IO_EVENT_BOOT_COMPLETE, HIVE_IO_STATE_IDLE},

    // IDLE → ACTIVE when a command arrives
    {HIVE_IO_STATE_IDLE, HIVE_IO_EVENT_COMMAND_RECEIVED, HIVE_IO_STATE_ACTIVE},
    {HIVE_IO_STATE_IDLE, HIVE_IO_EVENT_SAFE_STATE_REQUESTED, HIVE_IO_STATE_SAFE},
    {HIVE_IO_STATE_IDLE, HIVE_IO_EVENT_HEARTBEAT_TIMEOUT, HIVE_IO_STATE_SAFE},
    {HIVE_IO_STATE_IDLE, HIVE_IO_EVENT_ESTOP_PRESSED, HIVE_IO_STATE_FAULT},

    // ACTIVE → IDLE / FAULT / SAFE
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_OPERATION_COMPLETE, HIVE_IO_STATE_IDLE},
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_OPERATION_FAILED, HIVE_IO_STATE_FAULT},
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_SAFE_STATE_REQUESTED, HIVE_IO_STATE_SAFE},
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_ESTOP_PRESSED, HIVE_IO_STATE_FAULT},
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_HEARTBEAT_TIMEOUT, HIVE_IO_STATE_SAFE},

    // FAULT → SAFE on E-stop release (manual ack follows)
    {HIVE_IO_STATE_FAULT, HIVE_IO_EVENT_ESTOP_RELEASED, HIVE_IO_STATE_SAFE},

    // SAFE → BOOT on reset_io_controller (full re-init)
    {HIVE_IO_STATE_SAFE, HIVE_IO_EVENT_LINK_UP, HIVE_IO_STATE_BOOT},

    // Link state transitions (DISCONNECTED is reachable from any
    // active state via LINK_DOWN; LINK_UP returns to IDLE/BOOT).
    {HIVE_IO_STATE_IDLE, HIVE_IO_EVENT_LINK_DOWN, HIVE_IO_STATE_DISCONNECTED},
    {HIVE_IO_STATE_ACTIVE, HIVE_IO_EVENT_LINK_DOWN, HIVE_IO_STATE_DISCONNECTED},
    {HIVE_IO_STATE_SAFE, HIVE_IO_EVENT_LINK_DOWN, HIVE_IO_STATE_DISCONNECTED},
    {HIVE_IO_STATE_FAULT, HIVE_IO_EVENT_LINK_DOWN, HIVE_IO_STATE_DISCONNECTED},
    {HIVE_IO_STATE_DISCONNECTED, HIVE_IO_EVENT_LINK_UP, HIVE_IO_STATE_IDLE},
};

#define K_TRANSITIONS_COUNT (sizeof(k_transitions) / sizeof(transition_t))

hive_io_transition_result_t hive_io_state_machine_dispatch(hive_io_event_t event) {
    hive_io_state_t from = g_current_state;
    hive_io_state_t to = (hive_io_state_t)-1;

    for (size_t i = 0; i < K_TRANSITIONS_COUNT; i++) {
        if (k_transitions[i].from == from && k_transitions[i].event == event) {
            to = k_transitions[i].to;
            break;
        }
    }

    if ((int)to < 0) {
        return HIVE_IO_TRANSITION_REJECTED;
    }

    g_previous_state = g_current_state;
    g_current_state = to;
    return HIVE_IO_TRANSITION_OK;
}

// Test-only accessor for the previous state. Not part of the
// firmware public API; used by tests/test_state_machine.c.
hive_io_state_t hive_io_state_machine_previous(void) {
    return g_previous_state;
}