// firmware/tests/test_protocol.c — unit tests for JSON Lines parser + formatter.
//
// Host-compilable. Run with `cmake --build build && ctest`.

// No-op stub for safety.c
void hive_io_protocol_safe_state_from_firmware(const char *reason) { (void)reason; }


#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "hive_io/protocol.h"

static void test_protocol_version_string(void) {
    assert(strcmp(HIVE_IO_PROTOCOL_VERSION, "0.1.0") == 0);
    printf("  ok: protocol_version_string\n");
}

static void test_parse_minimal_request(void) {
    const char *line =
        "{\"protocol_version\":\"0.1.0\","
        "\"request_id\":\"req-001\","
        "\"command\":\"get_status\","
        "\"params\":{}}";
    hive_io_request_t req;
    assert(hive_io_protocol_parse(line, strlen(line), &req));
    assert(strcmp(req.request_id, "req-001") == 0);
    assert(strcmp(req.command, "get_status") == 0);
    printf("  ok: parse_minimal_request\n");
}

static void test_parse_with_params(void) {
    const char *line =
        "{\"protocol_version\":\"0.1.0\","
        "\"request_id\":\"req-002\","
        "\"command\":\"power_set\","
        "\"params\":{\"channel\":\"power_esp32_1\",\"state\":true}}";
    hive_io_request_t req;
    assert(hive_io_protocol_parse(line, strlen(line), &req));
    assert(strcmp(req.command, "power_set") == 0);
    // params_json captured the inner object as raw text.
    assert(strstr(req.params_json, "channel") != NULL);
    assert(strstr(req.params_json, "power_esp32_1") != NULL);
    printf("  ok: parse_with_params\n");
}

static void test_parse_with_string_escapes(void) {
    const char *line =
        "{\"protocol_version\":\"0.1.0\","
        "\"request_id\":\"req-with-\\\"quote\\\"\","
        "\"command\":\"heartbeat\","
        "\"params\":{}}";
    hive_io_request_t req;
    assert(hive_io_protocol_parse(line, strlen(line), &req));
    assert(strstr(req.request_id, "quote") != NULL);
    printf("  ok: parse_with_string_escapes\n");
}

static void test_parse_unknown_fields_ignored(void) {
    const char *line =
        "{\"protocol_version\":\"0.1.0\","
        "\"request_id\":\"req-003\","
        "\"command\":\"get_status\","
        "\"params\":{},"
        "\"unknown_field\":42,"
        "\"another\":{\"nested\":\"yes\"}}";
    hive_io_request_t req;
    assert(hive_io_protocol_parse(line, strlen(line), &req));
    printf("  ok: parse_unknown_fields_ignored\n");
}

static void test_parse_rejects_non_object(void) {
    const char *line = "[]";
    hive_io_request_t req;
    assert(!hive_io_protocol_parse(line, strlen(line), &req));
    printf("  ok: parse_rejects_non_object\n");
}

static void test_parse_rejects_empty(void) {
    hive_io_request_t req;
    assert(!hive_io_protocol_parse("", 0, &req));
    printf("  ok: parse_rejects_empty\n");
}

static void test_format_ok_response(void) {
    hive_io_response_t resp;
    hive_io_protocol_ok(&resp, "req-fmt-001");
    strncpy(resp.state_json,
            "{\"state\":\"IDLE\",\"power\":{},\"boot\":{},"
            "\"reset\":{},\"motor_enable\":false,\"estop_active\":false}",
            sizeof(resp.state_json) - 1);
    char buf[HIVE_IO_MAX_LINE];
    size_t n = hive_io_protocol_format_response(&resp, buf, sizeof(buf));
    assert(n > 0);
    assert(strstr(buf, "\"result\":\"ok\"") != NULL);
    assert(strstr(buf, "\"request_id\":\"req-fmt-001\"") != NULL);
    assert(strstr(buf, "\"observed_state\":") != NULL);
    assert(buf[n - 1] == '\n');
    printf("  ok: format_ok_response\n");
}

static void test_format_error_response(void) {
    hive_io_response_t resp;
    hive_io_protocol_error(&resp, "req-fmt-002",
                            HIVE_IO_ERR_UNKNOWN_COMMAND, "no_such_cmd");
    char buf[HIVE_IO_MAX_LINE];
    size_t n = hive_io_protocol_format_response(&resp, buf, sizeof(buf));
    assert(n > 0);
    assert(strstr(buf, "\"result\":\"error\"") != NULL);
    assert(strstr(buf, "\"error_class\":") != NULL);
    assert(strstr(buf, "\"message\":\"no_such_cmd\"") != NULL);
    printf("  ok: format_error_response\n");
}

static void test_format_truncates_when_buffer_too_small(void) {
    hive_io_response_t resp;
    hive_io_protocol_ok(&resp, "req-trunc");
    char small[16];
    size_t n = hive_io_protocol_format_response(&resp, small, sizeof(small));
    // Either 0 (couldn't even write header) or partial — must not crash.
    assert(n == 0 || (n > 0 && n <= sizeof(small) - 1));
    printf("  ok: format_truncates_when_buffer_too_small\n");
}

static void test_roundtrip_request_response(void) {
    // Parse a request, build a response referencing its id.
    const char *line =
        "{\"protocol_version\":\"0.1.0\","
        "\"request_id\":\"req-rt\","
        "\"command\":\"heartbeat\","
        "\"params\":{}}";
    hive_io_request_t req;
    assert(hive_io_protocol_parse(line, strlen(line), &req));
    assert(strcmp(req.request_id, "req-rt") == 0);

    hive_io_response_t resp;
    hive_io_protocol_ok(&resp, req.request_id);
    char buf[HIVE_IO_MAX_LINE];
    size_t n = hive_io_protocol_format_response(&resp, buf, sizeof(buf));
    assert(n > 0);
    assert(strstr(buf, "req-rt") != NULL);
    printf("  ok: roundtrip_request_response\n");
}

int main(void) {
    printf("test_protocol:\n");
    test_protocol_version_string();
    test_parse_minimal_request();
    test_parse_with_params();
    test_parse_with_string_escapes();
    test_parse_unknown_fields_ignored();
    test_parse_rejects_non_object();
    test_parse_rejects_empty();
    test_format_ok_response();
    test_format_error_response();
    test_format_truncates_when_buffer_too_small();
    test_roundtrip_request_response();
    printf("  all 11 tests passed\n");
    return 0;
}