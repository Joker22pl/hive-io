// firmware/src/safety.c — HIVE-IO safety subsystem (H2).
//
// Three independent concerns:
//   1. Heartbeat — track last heartbeat time, expose overdue state.
//   2. Watchdog — tick at regular intervals; if heartbeat overdue for
//      `watchdog_timeout_ms`, force safe_state().
//   3. E-stop debounce — read ESTOP_SENSE input; require N consecutive
//      active samples before triggering / clearing.
//
// Host-compilable: the real watchdog hardware is on the Pico, but
// the logic is testable here with mocked GPIO.

#include "hive_io/safety.h"

#include <stdint.h>

#include "hive_io/channels.h"
#include "hive_io/protocol.h"
#include "hive_io/state_machine.h"

// Forward — declared in protocol.h; implemented in main.c.
void hive_io_protocol_safe_state_from_firmware(const char *reason);

// ----- timing abstraction -----

// On the Pico, these come from `time_us_64()` / `to_ms_since_boot()`.
// On the host, tests stub these via hive_io_safety_set_clock().

typedef uint64_t (*clock_fn)(void);
static clock_fn g_clock = NULL;
static uint64_t g_mock_now_ms = 0;

static uint64_t default_clock(void) {
    if (g_clock != NULL) return g_clock();
    return g_mock_now_ms;
}

void hive_io_safety_set_clock(uint64_t (*clock_fn)(void)) {
    g_clock = clock_fn;
}

void hive_io_safety_advance_ms(uint64_t ms) {
    g_mock_now_ms += ms;
}

uint64_t hive_io_safety_now_ms(void) {
    return default_clock();
}

// ----- watchdog configuration -----

static uint32_t g_heartbeat_interval_ms = HIVE_IO_DEFAULT_HEARTBEAT_MS;
static uint32_t g_watchdog_timeout_ms = HIVE_IO_DEFAULT_WATCHDOG_TIMEOUT_MS;
static uint64_t g_last_heartbeat_ms = 0;
static bool g_estop_active = false;
static bool g_estop_latched = false;  // latched after debounce
static uint8_t g_estop_debounce_count = 0;
#define ESTOP_DEBOUNCE_THRESHOLD 3

static void force_safe_state(const char *reason) {
    hive_io_channels_safe_state();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_SAFE_STATE_REQUESTED);
    hive_io_protocol_safe_state_from_firmware(reason);
}

void hive_io_safety_init(uint32_t heartbeat_ms, uint32_t watchdog_timeout_ms) {
    g_heartbeat_interval_ms = heartbeat_ms;
    g_watchdog_timeout_ms = watchdog_timeout_ms;
    g_last_heartbeat_ms = default_clock();
    g_estop_active = false;
    g_estop_latched = false;
    g_estop_debounce_count = 0;
    hive_io_channels_set_estop_active(false);
}

void hive_io_safety_note_heartbeat(void) {
    g_last_heartbeat_ms = default_clock();
    // If we were in FAULT (heartbeat restored), clear the fault on next tick.
}

bool hive_io_safety_tick(void) {
    uint64_t now = default_clock();
    uint64_t since_hb = now - g_last_heartbeat_ms;

    // Watchdog: heartbeat overdue → force safe state.
    if (since_hb > g_watchdog_timeout_ms &&
        !hive_io_state_machine_is_safe()) {
        force_safe_state("watchdog_timeout");
        return true;
    }

    // E-stop debounce: read GPIO several times before latching.
    bool raw_estop = hive_io_channels_read(HIVE_IO_CH_ESTOP_SENSE);
    if (raw_estop != g_estop_active) {
        g_estop_debounce_count++;
        if (g_estop_debounce_count >= ESTOP_DEBOUNCE_THRESHOLD) {
            g_estop_active = raw_estop;
            g_estop_debounce_count = 0;
            hive_io_channels_set_estop_active(g_estop_active);
            if (g_estop_active && !g_estop_latched) {
                g_estop_latched = true;
                hive_io_state_machine_dispatch(HIVE_IO_EVENT_ESTOP_PRESSED);
                force_safe_state("estop_pressed");
            } else if (!g_estop_active && g_estop_latched) {
                g_estop_latched = false;
                hive_io_state_machine_dispatch(HIVE_IO_EVENT_ESTOP_RELEASED);
                // Stay in SAFE; operator must clear with reset_io_controller.
            }
        }
    } else {
        g_estop_debounce_count = 0;
    }

    return false;
}

void hive_io_safety_force_safe(const char *reason) {
    force_safe_state(reason);
}

hive_io_estop_status_t hive_io_safety_estop_status(void) {
    return g_estop_active ? HIVE_IO_ESTOP_ACTIVE : HIVE_IO_ESTOP_INACTIVE;
}

bool hive_io_safety_estop_active(void) {
    return g_estop_active;
}