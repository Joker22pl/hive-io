// firmware/tests/test_safety.c — unit tests for safety subsystem.
//
// Host-compilable. Run with `cmake --build build && ctest`.
//
// Provides a no-op implementation of hive_io_protocol_safe_state_from_firmware
// so safety.c doesn't drag in the full USB CDC path on the host.

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "hive_io/channels.h"
#include "hive_io/safety.h"
#include "hive_io/state_machine.h"

// Provide the symbol safety.c references.
static int g_safe_state_calls = 0;
static char g_last_reason[64];
void hive_io_protocol_safe_state_from_firmware(const char *reason) {
    g_safe_state_calls++;
    if (reason) {
        strncpy(g_last_reason, reason, sizeof(g_last_reason) - 1);
        g_last_reason[sizeof(g_last_reason) - 1] = '\0';
    } else {
        g_last_reason[0] = '\0';
    }
}

static uint64_t fake_clock_value = 0;
static uint64_t fake_clock(void) { return fake_clock_value; }

// Helper: advance the fake clock and tick the watchdog.
static void tick_ms(uint64_t ms) {
    fake_clock_value += ms;
    hive_io_safety_tick();
}

// Helper: reset the mock GPIO levels (channels.c holds state across
// tests because the mock GPIO array is static).
static void reset_mock_gpio(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    // After init, RESET lines are HIGH (released), power/BOOT LOW (off),
    // motor_enable LOW. ESTOP_SENSE is read from the mock GPIO array
    // — set it to HIGH so ESTOP reads INACTIVE.
    hive_io_test_gpio_write(16, true);  // ESTOP_SENSE pin → INACTIVE
}

static void test_init_resets_counters(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();
    assert(!hive_io_safety_estop_active());
    printf("  ok: init_resets_counters\n");
}

static void test_watchdog_triggers_safe_state_on_timeout(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();

    // Manually drive the state machine to IDLE (we're not on a real
    // Pico, so BOOT_COMPLETE has to be dispatched manually).
    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);

    // Heartbeat arrives.
    hive_io_safety_note_heartbeat();

    // Advance 500ms — within timeout (1000ms).
    tick_ms(500);
    assert(!hive_io_state_machine_is_safe());

    // Advance another 600ms — total 1100ms, watchdog fires.
    tick_ms(600);
    assert(hive_io_state_machine_is_safe());
    assert(g_safe_state_calls >= 1);
    printf("  ok: watchdog_triggers_safe_state_on_timeout\n");
}

static void test_watchdog_no_fire_under_timeout(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();

    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);

    for (int i = 0; i < 5; i++) {
        hive_io_safety_note_heartbeat();
        tick_ms(200);  // 200ms < 1000ms timeout
    }
    assert(!hive_io_state_machine_is_safe());
    assert(g_safe_state_calls == 0);
    printf("  ok: watchdog_no_fire_under_timeout\n");
}

static void test_estop_debounce_requires_consecutive_samples(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();

    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);

    // One transient blip should NOT latch.
    hive_io_test_gpio_write(16, false);
    tick_ms(50);
    assert(!hive_io_safety_estop_active());

    // Two more — total 3 consecutive ACTIVE samples → latches.
    tick_ms(50);
    tick_ms(50);
    assert(hive_io_safety_estop_active());
    // ESTOP latched → state machine transitioned to FAULT (not SAFE;
    // SAFE is reached only via estop_release or force_safe).
    assert(hive_io_state_machine_current() == HIVE_IO_STATE_FAULT);
    printf("  ok: estop_debounce_requires_consecutive_samples\n");
}

static void test_estop_release_requires_debounce_too(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();

    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);

    // Press ESTOP (3 consecutive ACTIVE samples).
    hive_io_test_gpio_write(16, false);
    tick_ms(50);
    tick_ms(50);
    tick_ms(50);
    assert(hive_io_safety_estop_active());

    // Release (3 consecutive INACTIVE samples).
    hive_io_test_gpio_write(16, true);
    tick_ms(50);
    tick_ms(50);
    tick_ms(50);
    assert(!hive_io_safety_estop_active());
    printf("  ok: estop_release_requires_debounce_too\n");
}

static void test_force_safe_external(void) {
    fake_clock_value = 0;
    g_safe_state_calls = 0;
    hive_io_safety_set_clock(fake_clock);
    hive_io_safety_init(200, 1000);
    reset_mock_gpio();

    hive_io_state_machine_init();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);

    hive_io_safety_force_safe("manual_test");
    assert(hive_io_state_machine_is_safe());
    assert(g_safe_state_calls == 1);
    assert(strcmp(g_last_reason, "manual_test") == 0);
    printf("  ok: force_safe_external\n");
}

int main(void) {
    printf("test_safety:\n");
    test_init_resets_counters();
    test_watchdog_triggers_safe_state_on_timeout();
    test_watchdog_no_fire_under_timeout();
    test_estop_debounce_requires_consecutive_samples();
    test_estop_release_requires_debounce_too();
    test_force_safe_external();
    printf("  all 6 tests passed\n");
    return 0;
}