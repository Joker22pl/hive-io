// firmware/tests/test_channels.c — unit tests for channels + mock GPIO.
//
// Host-compilable. Run with `cmake --build build && ctest`.

// No-op stub for safety.c
void hive_io_protocol_safe_state_from_firmware(const char *reason) { (void)reason; }


#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "hive_io/channels.h"
#include "hive_io/protocol.h"

static void test_init_resets_outputs_to_safe(void) {
    // Reset the mock GPIO levels first (in case prior test set them).
    for (uint8_t pin = 0; pin < 32; pin++) {
        hive_io_test_gpio_write(pin, false);
    }
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    // Power channels default LOW (off).
    const hive_io_channel_desc_t *ch = hive_io_channels_by_name("power_esp32_1");
    assert(ch != NULL);
    assert(ch->gpio_pin == 2);
    assert(ch->direction == HIVE_IO_DIR_OUTPUT);
    assert(ch->state == false);
    // Reset channels default HIGH (released, active-low).
    const hive_io_channel_desc_t *rst = hive_io_channels_by_name("reset_esp32_1");
    assert(rst != NULL);
    assert(rst->state == true);
    printf("  ok: init_resets_outputs_to_safe\n");
}

static void test_set_output_writes_gpio(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    assert(hive_io_channels_set(HIVE_IO_CH_POWER_ESP32_1, true));
    const hive_io_channel_desc_t *ch = hive_io_channels_by_name("power_esp32_1");
    assert(ch->state == true);
    // GPIO pin 2 should be HIGH (not inverted).
    assert(hive_io_test_gpio_read(2) == true);
    printf("  ok: set_output_writes_gpio\n");
}

static void test_set_inverted_channel(void) {
    hive_io_channels_init();
    hive_io_channels_set_estop_active(false);
    // Reset line is active-low (inverted=true). Commanding true
    // (released) → physical GPIO LOW (because the line is released =
    // not asserted; for inverted channels, "not asserted" = LOW).
    assert(hive_io_channels_set(HIVE_IO_CH_RESET_ESP32_1, true));
    assert(hive_io_test_gpio_read(12) == false);
    // Commanding false (asserted) → physical GPIO HIGH.
    assert(hive_io_channels_set(HIVE_IO_CH_RESET_ESP32_1, false));
    assert(hive_io_test_gpio_read(12) == true);
    printf("  ok: set_inverted_channel\n");
}

static void test_input_channel_cannot_be_commanded(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    // ESTOP_SENSE is input-only.
    assert(!hive_io_channels_set(HIVE_IO_CH_ESTOP_SENSE, true));
    printf("  ok: input_channel_cannot_be_commanded\n");
}

static void test_motor_enable_blocked_by_estop(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    hive_io_channels_set_estop_active(false);
    assert(hive_io_channels_set(HIVE_IO_CH_MOTOR_ENABLE, true));
    hive_io_channels_set_estop_active(true);
    // Now motor_enable should refuse.
    assert(!hive_io_channels_set(HIVE_IO_CH_MOTOR_ENABLE, true));
    printf("  ok: motor_enable_blocked_by_estop\n");
}

static void test_safe_state_clears_outputs(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    hive_io_channels_set_estop_active(false);  // reset from prior tests
    hive_io_channels_set(HIVE_IO_CH_POWER_ESP32_1, true);
    hive_io_channels_set(HIVE_IO_CH_BOOT_ESP32_1, true);
    assert(hive_io_channels_set(HIVE_IO_CH_MOTOR_ENABLE, true));
    hive_io_channels_safe_state();
    assert(hive_io_test_gpio_read(2) == false);  // power off
    assert(hive_io_test_gpio_read(9) == false);  // boot off
    assert(hive_io_test_gpio_read(15) == false); // motor_enable off
    // Reset lines should be HIGH (released) after safe_state.
    assert(hive_io_test_gpio_read(12) == true);
    printf("  ok: safe_state_clears_outputs\n");
}

static void test_read_input_returns_gpio_level(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    // Inject GPIO value (mimicking ESTOP pressed).
    hive_io_test_gpio_write(16, false);  // active-low → ACTIVE when 0
    assert(hive_io_channels_read(HIVE_IO_CH_ESTOP_SENSE) == true);
    // Release
    hive_io_test_gpio_write(16, true);
    assert(hive_io_channels_read(HIVE_IO_CH_ESTOP_SENSE) == false);
    printf("  ok: read_input_returns_gpio_level\n");
}

static void test_reset_pulse_only_on_reset_channels(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    hive_io_channels_set_estop_active(false);
    // Power channel — not a reset, should fail.
    assert(!hive_io_channels_reset_pulse(HIVE_IO_CH_POWER_ESP32_1, 10));
    // Reset channel — should succeed.
    assert(hive_io_channels_reset_pulse(HIVE_IO_CH_RESET_ESP32_1, 10));
    printf("  ok: reset_pulse_only_on_reset_channels\n");
}

static void test_by_name_returns_null_for_unknown(void) {
    hive_io_channels_init();
    hive_io_test_gpio_write(16, true);
    assert(hive_io_channels_by_name("nonexistent_channel") == NULL);
    assert(hive_io_channels_by_name(NULL) == NULL);
    printf("  ok: by_name_returns_null_for_unknown\n");
}

static void test_all_lists_every_channel(void) {
    size_t count = 0;
    const hive_io_channel_desc_t *all = hive_io_channels_all(&count);
    assert(all != NULL);
    assert(count == HIVE_IO_CH__COUNT);
    // All IDs are present.
    for (hive_io_channel_t ch = 0; ch < HIVE_IO_CH__COUNT; ch++) {
        bool found = false;
        for (size_t i = 0; i < count; i++) {
            if (all[i].id == ch) { found = true; break; }
        }
        assert(found);
    }
    printf("  ok: all_lists_every_channel\n");
}

int main(void) {
    printf("test_channels:\n");
    test_init_resets_outputs_to_safe();
    test_set_output_writes_gpio();
    test_set_inverted_channel();
    test_input_channel_cannot_be_commanded();
    test_motor_enable_blocked_by_estop();
    test_safe_state_clears_outputs();
    test_read_input_returns_gpio_level();
    test_reset_pulse_only_on_reset_channels();
    test_by_name_returns_null_for_unknown();
    test_all_lists_every_channel();
    printf("  all 10 tests passed\n");
    return 0;
}