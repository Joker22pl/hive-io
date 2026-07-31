// firmware/src/main.c — HIVE-IO firmware entry point (H0 stub).
//
// H0: only enough to compile with the host_compile_test target.
// H2: real implementation (init clocks, USB CDC, channels, safety, loop).

#include <stdio.h>

#include "hive_io/protocol.h"
#include "hive_io/state_machine.h"
#include "hive_io/channels.h"
#include "hive_io/safety.h"

int main(void) {
    // H0 stub: print a banner so the build can be smoke-tested on host.
    #ifdef PICO_SDK_VERSION_MAJOR
    stdio_init_all();  // Pico SDK: configure stdio
#else
    (void)0;  // host build: no-op
#endif
    printf("hive-io firmware skeleton (H0 stub) — protocol %s\n",
           HIVE_IO_PROTOCOL_VERSION);

    // Initialize subsystems (no-ops on host).
    hive_io_protocol_init();
    hive_io_state_machine_init();
    hive_io_channels_init();
    hive_io_safety_init(200, 1000);

    // Bring everything to safe state.
    hive_io_channels_safe_state();

    // H2: enter main loop (USB CDC + heartbeat + command dispatch).
    while (1) {
        // tight_loop();
    }

    return 0;
}
