// hive_io/protocol.h — JSON Lines protocol commands and responses.
//
// Spec: see ../../hive-core/docs/io-protocol.md
// H0: header only. H2: implementation in src/protocol.c.
//
// All fields are little-endian / platform-native; this firmware is
// single-target (RP2040) so no porting layer is required.

#ifndef HIVE_IO_PROTOCOL_H
#define HIVE_IO_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HIVE_IO_PROTOCOL_VERSION_MAJOR 0
#define HIVE_IO_PROTOCOL_VERSION_MINOR 1
#define HIVE_IO_PROTOCOL_VERSION_PATCH 0

#define HIVE_IO_PROTOCOL_VERSION "0.1.0"

// Maximum sizes (bytes, excluding NUL terminator).
#define HIVE_IO_MAX_REQUEST  512
#define HIVE_IO_MAX_RESPONSE 512
#define HIVE_IO_MAX_LINE     600   // request/response + '\n'

// Command identifiers (strings, see docs/io-protocol.md).
#define HIVE_IO_CMD_GET_STATUS         "get_status"
#define HIVE_IO_CMD_GET_CAPABILITIES   "get_capabilities"
#define HIVE_IO_CMD_HEARTBEAT          "heartbeat"
#define HIVE_IO_CMD_SAFE_STATE         "safe_state"
#define HIVE_IO_CMD_POWER_SET          "power_set"
#define HIVE_IO_CMD_POWER_CYCLE        "power_cycle"
#define HIVE_IO_CMD_RESET_PULSE        "reset_pulse"
#define HIVE_IO_CMD_BOOT_SET           "boot_set"
#define HIVE_IO_CMD_MOTOR_ENABLE_SET   "motor_enable_set"
#define HIVE_IO_CMD_ESTOP_STATUS       "estop_status"
#define HIVE_IO_CMD_FIRMWARE_VERSION   "firmware_version"
#define HIVE_IO_CMD_RESET_IO_CONTROLLER "reset_io_controller"

// Result codes.
typedef enum {
    HIVE_IO_RESULT_OK = 0,
    HIVE_IO_RESULT_ERROR = 1,
} hive_io_result_t;

// Error classes (subset; H2 may add more).
typedef enum {
    HIVE_IO_ERR_NONE = 0,
    HIVE_IO_ERR_UNKNOWN_COMMAND,
    HIVE_IO_ERR_UNKNOWN_CHANNEL,
    HIVE_IO_ERR_SAFETY_INTERLOCK_OPEN,
    HIVE_IO_ERR_INVALID_PARAMS,
    HIVE_IO_ERR_INTERNAL,
} hive_io_error_class_t;

// Channel identifiers (subset; H2 lists all).
typedef enum {
    HIVE_IO_CH_POWER_ESP32_1 = 0,
    HIVE_IO_CH_POWER_ESP32_2,
    HIVE_IO_CH_POWER_PICO_1,
    HIVE_IO_CH_POWER_PICO_2,
    HIVE_IO_CH_POWER_SENSOR_1,
    HIVE_IO_CH_POWER_AUX_1,
    HIVE_IO_CH_POWER_HOST_1,
    HIVE_IO_CH_BOOT_ESP32_1,
    HIVE_IO_CH_BOOT_ESP32_2,
    HIVE_IO_CH_BOOT_PICO_1,
    HIVE_IO_CH_RESET_ESP32_1,
    HIVE_IO_CH_RESET_ESP32_2,
    HIVE_IO_CH_RESET_PICO_1,
    HIVE_IO_CH_MOTOR_ENABLE,
    HIVE_IO_CH_ESTOP_SENSE,
    HIVE_IO_CH__COUNT,
} hive_io_channel_t;

// E-stop status.
typedef enum {
    HIVE_IO_ESTOP_INACTIVE = 0,
    HIVE_IO_ESTOP_ACTIVE = 1,
} hive_io_estop_status_t;

// Opaque request/response buffers (filled by parser, used by handlers).
typedef struct {
    char request_id[40];
    char command[40];
    char params_json[256];  // raw JSON object (or empty)
} hive_io_request_t;

typedef struct {
    char request_id[40];
    hive_io_result_t result;
    hive_io_error_class_t error_class;
    char message[128];
    // observed_state is encoded as JSON in `state_json`.
    char state_json[256];
} hive_io_response_t;

// API (implemented in src/protocol.c, H2).
void hive_io_protocol_init(void);
// Parse a single JSON Lines request. Returns true on success.
bool hive_io_protocol_parse(const char *line, size_t len, hive_io_request_t *out);
// Serialize a response to JSON Lines (with '\n'). Returns bytes written (excl. '\0').
size_t hive_io_protocol_format_response(
    const hive_io_response_t *resp, char *out, size_t out_size);
// Helper: build a quick OK response.
void hive_io_protocol_ok(hive_io_response_t *resp, const char *request_id);
// Helper: build a quick error response.
void hive_io_protocol_error(
    hive_io_response_t *resp, const char *request_id,
    hive_io_error_class_t cls, const char *message);

// Stub broadcast for safety.c to push safe-state notifications onto
// the wire without depending on usb_cdc.c. The real impl (in main.c)
// serializes the response and writes it via USB CDC. On the host
// (tests), this is a no-op defined in firmware/tests/test_state_machine.c.
void hive_io_protocol_safe_state_from_firmware(const char *reason);

#endif  // HIVE_IO_PROTOCOL_H
