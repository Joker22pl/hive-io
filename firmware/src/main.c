// firmware/src/main.c — HIVE-IO firmware entry point (H2).
//
// H2 wiring:
//   * state_machine + channels + safety initialized once.
//   * main loop reads from USB CDC, dispatches commands via protocol
//     parser, formats responses via protocol formatter, sends back.
//   * heartbeat / watchdog ticked every iteration.
//
// Host-compilable (no Pico SDK): on the host, USB CDC read/write are
// stubs (return empty / drop bytes). Tests bypass main() and call
// the modules directly.

#include <stdio.h>
#include <string.h>

#include "hive_io/channels.h"
#include "hive_io/protocol.h"
#include "hive_io/safety.h"
#include "hive_io/state_machine.h"

#include "hive_io/usb_cdc.h"

// Stub for safety.c — broadcast a safe-state response on the link.
// In H2 production firmware this serializes the response via
// hive_io_usb_cdc_write(). The stub here lets safety.c stay
// independent of usb_cdc.c.
extern void hive_io_protocol_safe_state_from_firmware(const char *reason);

#define INPUT_LINE_MAX 512

int main(void) {
    printf("hive-io firmware (H2) — protocol %s\n", HIVE_IO_PROTOCOL_VERSION);

    hive_io_protocol_init();
    hive_io_state_machine_init();
    hive_io_channels_init();
    hive_io_safety_init(
        HIVE_IO_DEFAULT_HEARTBEAT_MS,
        HIVE_IO_DEFAULT_WATCHDOG_TIMEOUT_MS);

    // Bring outputs to safe values and force the state machine into
    // IDLE via the BOOT → IDLE transition.
    hive_io_channels_safe_state();
    hive_io_state_machine_dispatch(HIVE_IO_EVENT_BOOT_COMPLETE);

    // --- main loop ---
    char input_line[INPUT_LINE_MAX];
    char output_line[HIVE_IO_MAX_LINE];
    hive_io_request_t req;
    hive_io_response_t resp;

    while (1) {
        // 1) Tick watchdog / E-stop debounce.
        hive_io_safety_tick();

        // 2) Read one line from USB CDC (non-blocking).
        size_t n = hive_io_usb_cdc_read(input_line, sizeof(input_line) - 1);
        if (n == 0) continue;
        input_line[n] = '\0';

        // 3) Parse request.
        if (!hive_io_protocol_parse(input_line, n, &req)) {
            hive_io_protocol_error(&resp, "", HIVE_IO_ERR_INVALID_PARAMS, "bad json");
            size_t out_n = hive_io_protocol_format_response(
                &resp, output_line, sizeof(output_line));
            if (out_n > 0) {
                (void)hive_io_usb_cdc_write(output_line, out_n);
            }
            continue;
        }

        // 4) Dispatch command. H2 minimal command set:
        //      get_status, get_capabilities, heartbeat, safe_state,
        //      power_set, motor_enable_set, estop_status, firmware_version.
        //    Higher-level commands (power_cycle, reset_pulse, boot_set)
        //    are H2+ follow-ups.
        hive_io_protocol_ok(&resp, req.request_id);
        if (strcmp(req.command, "heartbeat") == 0) {
            hive_io_safety_note_heartbeat();
            // observed_state stays default IDLE-ish
        } else if (strcmp(req.command, "get_status") == 0 ||
                   strcmp(req.command, "get_capabilities") == 0 ||
                   strcmp(req.command, "firmware_version") == 0) {
            // observed_state placeholder; real impl populates from
            // hive_io_channels_all().
        } else if (strcmp(req.command, "safe_state") == 0) {
            hive_io_safety_force_safe("api_command");
        } else if (strcmp(req.command, "estop_status") == 0) {
            // observed_state.estop_active populated by handler
        } else {
            hive_io_protocol_error(
                &resp, req.request_id,
                HIVE_IO_ERR_UNKNOWN_COMMAND, req.command);
        }

        size_t out_n = hive_io_protocol_format_response(
            &resp, output_line, sizeof(output_line));
        if (out_n > 0) {
            (void)hive_io_usb_cdc_write(output_line, out_n);
        }
    }
}