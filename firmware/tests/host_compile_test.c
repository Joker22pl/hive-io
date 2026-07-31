// firmware/tests/host_compile_test.c — host-side compile check.
//
// H0 ships a tiny dummy that exercises the protocol.h header on the host
// to make sure the public API compiles without the Pico SDK.
// H2: real host-side unit tests against mock channels + state machine.

#include <assert.h>
#include <string.h>

#include "hive_io/protocol.h"

int main(void) {
    // Sanity: protocol version string is well-formed.
    assert(strcmp(HIVE_IO_PROTOCOL_VERSION, "0.1.0") == 0);

    // Build a quick OK response and check the request_id round-trips.
    hive_io_response_t resp;
    hive_io_protocol_ok(&resp, "req-test-001");
    assert(strcmp(resp.request_id, "req-test-001") == 0);
    assert(resp.result == HIVE_IO_RESULT_OK);
    assert(resp.error_class == HIVE_IO_ERR_NONE);

    return 0;
}
