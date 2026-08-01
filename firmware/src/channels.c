// firmware/src/channels.c — H0 stub for channels.
// H2: real implementation backed by GPIO + load switches.

#include "hive_io/channels.h"

#include <string.h>

// H0: just an in-memory mirror of channel states.
static hive_io_channel_desc_t channels[HIVE_IO_CH__COUNT] = {
    [HIVE_IO_CH_POWER_ESP32_1] = { .id = HIVE_IO_CH_POWER_ESP32_1, .direction = HIVE_IO_DIR_OUTPUT, .name = "power_esp32_1" },
    [HIVE_IO_CH_POWER_ESP32_2] = { .id = HIVE_IO_CH_POWER_ESP32_2, .direction = HIVE_IO_DIR_OUTPUT, .name = "power_esp32_2" },
    [HIVE_IO_CH_POWER_PICO_1]  = { .id = HIVE_IO_CH_POWER_PICO_1,  .direction = HIVE_IO_DIR_OUTPUT, .name = "power_pico_1"  },
    [HIVE_IO_CH_POWER_PICO_2]  = { .id = HIVE_IO_CH_POWER_PICO_2,  .direction = HIVE_IO_DIR_OUTPUT, .name = "power_pico_2"  },
    [HIVE_IO_CH_POWER_SENSOR_1] = { .id = HIVE_IO_CH_POWER_SENSOR_1, .direction = HIVE_IO_DIR_OUTPUT, .name = "power_sensor_1" },
    [HIVE_IO_CH_POWER_AUX_1]   = { .id = HIVE_IO_CH_POWER_AUX_1,   .direction = HIVE_IO_DIR_OUTPUT, .name = "power_aux_1"   },
    [HIVE_IO_CH_POWER_HOST_1]  = { .id = HIVE_IO_CH_POWER_HOST_1,  .direction = HIVE_IO_DIR_OUTPUT, .name = "power_host_1"  },
    [HIVE_IO_CH_BOOT_ESP32_1]  = { .id = HIVE_IO_CH_BOOT_ESP32_1,  .direction = HIVE_IO_DIR_OUTPUT, .name = "boot_esp32_1"  },
    [HIVE_IO_CH_BOOT_ESP32_2]  = { .id = HIVE_IO_CH_BOOT_ESP32_2,  .direction = HIVE_IO_DIR_OUTPUT, .name = "boot_esp32_2"  },
    [HIVE_IO_CH_BOOT_PICO_1]   = { .id = HIVE_IO_CH_BOOT_PICO_1,   .direction = HIVE_IO_DIR_OUTPUT, .name = "boot_pico_1"   },
    [HIVE_IO_CH_RESET_ESP32_1] = { .id = HIVE_IO_CH_RESET_ESP32_1, .direction = HIVE_IO_DIR_OUTPUT, .name = "reset_esp32_1", .inverted = true },
    [HIVE_IO_CH_RESET_ESP32_2] = { .id = HIVE_IO_CH_RESET_ESP32_2, .direction = HIVE_IO_DIR_OUTPUT, .name = "reset_esp32_2", .inverted = true },
    [HIVE_IO_CH_RESET_PICO_1]  = { .id = HIVE_IO_CH_RESET_PICO_1,  .direction = HIVE_IO_DIR_OUTPUT, .name = "reset_pico_1",  .inverted = true },
    [HIVE_IO_CH_MOTOR_ENABLE]  = { .id = HIVE_IO_CH_MOTOR_ENABLE,  .direction = HIVE_IO_DIR_OUTPUT, .name = "motor_enable",  .inverted = true },
    [HIVE_IO_CH_ESTOP_SENSE]   = { .id = HIVE_IO_CH_ESTOP_SENSE,   .direction = HIVE_IO_DIR_INPUT,  .name = "estop_sense"   },
};

void hive_io_channels_init(void) {
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; ++i) {
        channels[i].state = false;
    }
}

bool hive_io_channels_set(hive_io_channel_t ch, bool state) {
    if (ch < 0 || ch >= HIVE_IO_CH__COUNT) return false;
    if (channels[ch].direction != HIVE_IO_DIR_OUTPUT) return false;
    channels[ch].state = state;
    return true;
}

bool hive_io_channels_cycle(hive_io_channel_t ch, uint32_t off_duration_ms) {
    if (!hive_io_channels_set(ch, false)) return false;
    (void)off_duration_ms;  // H2: sleep_ms(off_duration_ms)
    return hive_io_channels_set(ch, true);
}

bool hive_io_channels_reset_pulse(hive_io_channel_t ch, uint32_t duration_ms) {
    if (ch != HIVE_IO_CH_RESET_ESP32_1 && ch != HIVE_IO_CH_RESET_ESP32_2
        && ch != HIVE_IO_CH_RESET_PICO_1) {
        return false;
    }
    // Inverted logic: assert LOW for duration, then release (HIGH).
    (void)duration_ms;  // H2: sleep_ms(duration_ms)
    return hive_io_channels_set(ch, true);  // released = true (deasserted)
}

bool hive_io_channels_read(hive_io_channel_t ch) {
    if (ch < 0 || ch >= HIVE_IO_CH__COUNT) return false;
    return channels[ch].state;
}

void hive_io_channels_safe_state(void) {
    // All non-essential outputs off; resets released; boot inactive.
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; ++i) {
        if (channels[i].direction == HIVE_IO_DIR_OUTPUT) {
            if (channels[i].id == HIVE_IO_CH_RESET_ESP32_1
                || channels[i].id == HIVE_IO_CH_RESET_ESP32_2
                || channels[i].id == HIVE_IO_CH_RESET_PICO_1) {
                channels[i].state = true;  // released (deasserted)
            } else {
                channels[i].state = false;  // off
            }
        }
    }
}

const hive_io_channel_desc_t *hive_io_channels_by_name(const char *name) {
    if (name == NULL) return NULL;
    for (size_t i = 0; i < HIVE_IO_CH__COUNT; ++i) {
        if (strcmp(channels[i].name, name) == 0) {
            return &channels[i];
        }
    }
    return NULL;
}

const hive_io_channel_desc_t *hive_io_channels_all(size_t *count) {
    if (count) *count = HIVE_IO_CH__COUNT;
    return channels;
}
