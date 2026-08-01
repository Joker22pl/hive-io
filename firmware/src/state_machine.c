// firmware/src/state_machine.c — H0 stub for state machine.
// H2: real implementation with event-driven transitions.

#include "hive_io/state_machine.h"

static hive_io_state_t current_state = HIVE_IO_STATE_BOOT;

void hive_io_state_machine_init(void) {
    current_state = HIVE_IO_STATE_BOOT;
}

hive_io_state_t hive_io_state_machine_current(void) {
    return current_state;
}

hive_io_transition_result_t hive_io_state_machine_dispatch(hive_io_event_t event) {
    // H2: implement legal-transition table per docs/safety-states.md.
    (void)event;
    return HIVE_IO_TRANSITION_REJECTED;
}

bool hive_io_state_machine_is_safe(void) {
    return current_state == HIVE_IO_STATE_SAFE;
}

bool hive_io_state_machine_can_execute_commands(void) {
    return current_state == HIVE_IO_STATE_IDLE
        || current_state == HIVE_IO_STATE_ACTIVE;
}
