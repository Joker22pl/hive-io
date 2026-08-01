// hive_io/channels.h — abstraction over output/input channels.
//
// Each channel is either:
//   - an output (power, BOOT, RESET, MOTOR_ENABLE), or
//   - an input (ESTOP_SENSE).
//
// In H0 this is a header-only abstraction. H2 will map channels to
// physical GPIOs (see ../docs/pinout.md).

#ifndef HIVE_IO_CHANNELS_H
#define HIVE_IO_CHANNELS_H

#include <stdbool.h>
#include <stdint.h>

#include "hive_io/protocol.h"

typedef enum {
    HIVE_IO_DIR_INPUT = 0,
    HIVE_IO_DIR_OUTPUT,
} hive_io_direction_t;

typedef struct {
    hive_io_channel_t id;
    hive_io_direction_t direction;
    const char *name;       // e.g. "power_esp32_1"
    uint8_t gpio_pin;       // logical GPIO number (RP2040)
    bool inverted;          // true if logic is inverted (e.g. nSLEEP = LOW = enabled)
    bool state;             // current state (output: last commanded; input: last read)
} hive_io_channel_desc_t;

// API.
void hive_io_channels_init(void);

// Set an output channel. Returns false if the channel is input-only
// or the requested state is forbidden by safety (e.g. ESTOP active).
bool hive_io_channels_set(hive_io_channel_t ch, bool state);

// Cycle an output channel (off → wait → on).
bool hive_io_channels_cycle(hive_io_channel_t ch, uint32_t off_duration_ms);

// Emit a reset pulse (low for `duration_ms`, then release).
bool hive_io_channels_reset_pulse(hive_io_channel_t ch, uint32_t duration_ms);

// Read an input channel. For output channels returns the last commanded state.
bool hive_io_channels_read(hive_io_channel_t ch);

// Convenience: bring all outputs to their safe values.
void hive_io_channels_safe_state(void);

// Lookup helpers (for get_status, get_capabilities).
const hive_io_channel_desc_t *hive_io_channels_by_name(const char *name);
const hive_io_channel_desc_t *hive_io_channels_all(size_t *count);

// Safety gate (called from safety.c when E-stop state changes).
void hive_io_channels_set_estop_active(bool active);

// Test-only helpers — do NOT use in production firmware.
const void *hive_io_channels_set_gpio_backend(const void *backend);
bool hive_io_test_gpio_read(uint8_t pin);
void hive_io_test_gpio_write(uint8_t pin, bool level);

#endif  // HIVE_IO_CHANNELS_H
