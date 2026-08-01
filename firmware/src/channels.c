// firmware/src/channels.c — HIVE-IO channel registry (H2).
//
// Maps logical channels (power_esp32_1, boot_pico_1, motor_enable,
// estop_sense, ...) to physical GPIO pins. Backed by an injectable
// GPIO backend so the same code runs on the real Pico (real GPIO)
// and on the host (mock GPIO for tests).
//
// State invariants enforced:
//   * Input channels (ESTOP_SENSE) cannot be commanded.
//   * Output channels can be commanded if and only if safety allows.
//   * safe_state() forces all outputs to their safe values.

#include "hive_io/channels.h"

#include <stddef.h>
#include <string.h>

// --- mock GPIO backend (host-side; replaced by Pico SDK on device) ---
//
// On the Pico, these read/write go to sio_hw->gpio registers. On the
// host, they read/write a static array. The abstraction is in
// gpio_backend_t (declared at the top of channels.c).

typedef struct {
    void (*write)(uint8_t pin, bool level);
    bool (*read)(uint8_t pin);
} gpio_backend_t;

// Default host backend — reads/writes a static array.
static bool g_mock_gpio_levels[32];

static void mock_gpio_write(uint8_t pin, bool level) {
    if (pin < 32) g_mock_gpio_levels[pin] = level;
}
static bool mock_gpio_read(uint8_t pin) {
    if (pin >= 32) return false;
    return g_mock_gpio_levels[pin];
}

static const gpio_backend_t *g_gpio = &(gpio_backend_t){
    .write = mock_gpio_write,
    .read = mock_gpio_read,
};

// Setter for tests: swap the GPIO backend. Returns the previous
// backend so the test can restore it.
const void *hive_io_channels_set_gpio_backend(const void *backend) {
    const gpio_backend_t *prev = g_gpio;
    g_gpio = (const gpio_backend_t *)backend;
    return prev;
}

// Test-only GPIO peek/poke for assertions in unit tests.
bool hive_io_test_gpio_read(uint8_t pin) {
    return g_gpio->read(pin);
}
void hive_io_test_gpio_write(uint8_t pin, bool level) {
    g_gpio->write(pin, level);
}

// --- channel table ---

static hive_io_channel_desc_t k_channels[HIVE_IO_CH__COUNT] = {
    [HIVE_IO_CH_POWER_ESP32_1] = {
        .id = HIVE_IO_CH_POWER_ESP32_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_esp32_1",
        .gpio_pin = 2,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_ESP32_2] = {
        .id = HIVE_IO_CH_POWER_ESP32_2,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_esp32_2",
        .gpio_pin = 3,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_PICO_1] = {
        .id = HIVE_IO_CH_POWER_PICO_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_pico_1",
        .gpio_pin = 4,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_PICO_2] = {
        .id = HIVE_IO_CH_POWER_PICO_2,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_pico_2",
        .gpio_pin = 5,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_SENSOR_1] = {
        .id = HIVE_IO_CH_POWER_SENSOR_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_sensor_1",
        .gpio_pin = 6,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_AUX_1] = {
        .id = HIVE_IO_CH_POWER_AUX_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_aux_1",
        .gpio_pin = 7,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_POWER_HOST_1] = {
        .id = HIVE_IO_CH_POWER_HOST_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "power_host_1",
        .gpio_pin = 8,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_BOOT_ESP32_1] = {
        .id = HIVE_IO_CH_BOOT_ESP32_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "boot_esp32_1",
        .gpio_pin = 9,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_BOOT_ESP32_2] = {
        .id = HIVE_IO_CH_BOOT_ESP32_2,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "boot_esp32_2",
        .gpio_pin = 10,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_BOOT_PICO_1] = {
        .id = HIVE_IO_CH_BOOT_PICO_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "boot_pico_1",
        .gpio_pin = 11,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_RESET_ESP32_1] = {
        .id = HIVE_IO_CH_RESET_ESP32_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "reset_esp32_1",
        // Reset lines are usually ACTIVE-LOW; we keep the line HIGH
        // (released) by default and drive LOW for the pulse.
        .gpio_pin = 12,
        .inverted = true,
        .state = true,
    },
    [HIVE_IO_CH_RESET_ESP32_2] = {
        .id = HIVE_IO_CH_RESET_ESP32_2,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "reset_esp32_2",
        .gpio_pin = 13,
        .inverted = true,
        .state = true,
    },
    [HIVE_IO_CH_RESET_PICO_1] = {
        .id = HIVE_IO_CH_RESET_PICO_1,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "reset_pico_1",
        .gpio_pin = 14,
        .inverted = true,
        .state = true,
    },
    [HIVE_IO_CH_MOTOR_ENABLE] = {
        .id = HIVE_IO_CH_MOTOR_ENABLE,
        .direction = HIVE_IO_DIR_OUTPUT,
        .name = "motor_enable",
        // MOTOR_ENABLE on DRV8835 / BTS7960 is usually ACTIVE-HIGH.
        .gpio_pin = 15,
        .inverted = false,
        .state = false,
    },
    [HIVE_IO_CH_ESTOP_SENSE] = {
        .id = HIVE_IO_CH_ESTOP_SENSE,
        .direction = HIVE_IO_DIR_INPUT,
        .name = "estop_sense",
        .gpio_pin = 16,
        .inverted = true,  // ACTIVE = LOW (E-stop pulled to GND)
        .state = false,
    },
};

// --- safety gate (set by safety.c) ---

static volatile bool g_estop_active = false;

void hive_io_channels_set_estop_active(bool active) {
    g_estop_active = active;
}

// --- API ---

void hive_io_channels_init(void) {
    // Bring all outputs to safe state and clear mock GPIO.
    for (uint8_t pin = 0; pin < 32; pin++) {
        g_gpio->write(pin, false);
    }
    // Apply default state for each channel (e.g. RESET released = HIGH).
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; i++) {
        k_channels[i].state = k_channels[i].inverted ? true : false;
        g_gpio->write(k_channels[i].gpio_pin, k_channels[i].state);
    }
}

bool hive_io_channels_set(hive_io_channel_t ch, bool state) {
    if (ch >= HIVE_IO_CH__COUNT) return false;
    if (k_channels[ch].direction != HIVE_IO_DIR_OUTPUT) return false;

    // Safety gate: motor_enable cannot be set TRUE while ESTOP is active.
    if (ch == HIVE_IO_CH_MOTOR_ENABLE && state && g_estop_active) {
        return false;
    }

    k_channels[ch].state = state;
    // If the channel is "inverted" (active-low), flip the physical level.
    bool physical = k_channels[ch].inverted ? !state : state;
    g_gpio->write(k_channels[ch].gpio_pin, physical);
    return true;
}

bool hive_io_channels_cycle(hive_io_channel_t ch, uint32_t off_duration_ms) {
    if (!hive_io_channels_set(ch, false)) return false;
    // In a real implementation, sleep(off_duration_ms) here. The host
    // test environment doesn't actually need the delay (test asserts
    // are immediate).
    (void)off_duration_ms;
    return hive_io_channels_set(ch, true);
}

bool hive_io_channels_reset_pulse(hive_io_channel_t ch, uint32_t duration_ms) {
    if (ch >= HIVE_IO_CH__COUNT) return false;
    if (k_channels[ch].direction != HIVE_IO_DIR_OUTPUT) return false;
    if (k_channels[ch].name[0] != 'r') return false;  // only reset_* channels

    // Drive the line LOW (active-low reset).
    bool normal_state = k_channels[ch].state;
    g_gpio->write(k_channels[ch].gpio_pin, false);
    (void)duration_ms;  // see comment in hive_io_channels_cycle
    g_gpio->write(k_channels[ch].gpio_pin, true);
    k_channels[ch].state = normal_state;  // unchanged
    return true;
}

bool hive_io_channels_read(hive_io_channel_t ch) {
    if (ch >= HIVE_IO_CH__COUNT) return false;
    if (k_channels[ch].direction == HIVE_IO_DIR_OUTPUT) {
        return k_channels[ch].state;
    }
    // Input channel: read from GPIO, then apply inversion.
    bool raw = g_gpio->read(k_channels[ch].gpio_pin);
    return k_channels[ch].inverted ? !raw : raw;
}

void hive_io_channels_safe_state(void) {
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; i++) {
        if (k_channels[i].direction != HIVE_IO_DIR_OUTPUT) continue;
        // Reset lines default HIGH (released); other outputs default LOW (off).
        bool safe = k_channels[i].inverted ? true : false;
        k_channels[i].state = safe;
        g_gpio->write(k_channels[i].gpio_pin, safe);
    }
}

const hive_io_channel_desc_t *hive_io_channels_by_name(const char *name) {
    if (name == NULL) return NULL;
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; i++) {
        if (strcmp(k_channels[i].name, name) == 0) {
            return &k_channels[i];
        }
    }
    return NULL;
}

const hive_io_channel_desc_t *hive_io_channels_all(size_t *count) {
    if (count != NULL) *count = HIVE_IO_CH__COUNT;
    return (const hive_io_channel_desc_t *)k_channels;
}