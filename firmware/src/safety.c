// firmware/src/safety.c — H0 stub for safety primitives.
// H2: real implementation with hardware watchdog, GPIO IRQ for E-stop.

#include "hive_io/safety.h"

void hive_io_safety_init(uint32_t heartbeat_ms, uint32_t watchdog_timeout_ms) {
    (void)heartbeat_ms;
    (void)watchdog_timeout_ms;
    // H2: watchdog_enable(), gpio_set_irq_enabled_for ESTOP_SENSE.
}

void hive_io_safety_note_heartbeat(void) {
    // H2: watchdog_update() — feed the hardware watchdog.
}

bool hive_io_safety_tick(void) {
    // H2: check elapsed time since last heartbeat; if > timeout,
    // force safe_state() and return true.
    return false;
}

void hive_io_safety_force_safe(const char *reason) {
    (void)reason;
    // H2: channels_safe_state() + log + state_machine transition to SAFE.
}

hive_io_estop_status_t hive_io_safety_estop_status(void) {
    // H2: read GPIO with debounce.
    return HIVE_IO_ESTOP_INACTIVE;
}

bool hive_io_safety_estop_active(void) {
    return hive_io_safety_estop_status() == HIVE_IO_ESTOP_ACTIVE;
}
