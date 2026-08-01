// firmware/src/protocol.c — H0 stub for JSON Lines protocol.
// H2: real implementation using a tiny JSON parser (e.g. cJSON or hand-written).

#include <string.h>

#include "hive_io/protocol.h"

#include <stdio.h>

void hive_io_protocol_init(void) {
    // H2: configure UART/USB CDC, install line buffering, etc.
}

bool hive_io_protocol_parse(const char *line, size_t len, hive_io_request_t *out) {
    (void)line;
    (void)len;
    (void)out;
    // H2: parse JSON object, extract request_id, command, params.
    return false;
}

size_t hive_io_protocol_format_response(
    const hive_io_response_t *resp, char *out, size_t out_size
) {
    if (!resp || !out || out_size == 0) return 0;
    // H2: serialize as proper JSON; H0 emits a minimal hand-formatted line.
    int n = snprintf(out, out_size,
                     "{\"protocol_version\":\"%s\",\"request_id\":\"%s\","
                     "\"result\":\"%s\"}\n",
                     HIVE_IO_PROTOCOL_VERSION,
                     resp->request_id,
                     resp->result == HIVE_IO_RESULT_OK ? "ok" : "error");
    if (n < 0 || (size_t)n >= out_size) return 0;
    return (size_t)n;
}

void hive_io_protocol_ok(hive_io_response_t *resp, const char *request_id) {
    if (!resp) return;
    memset(resp, 0, sizeof(*resp));
    if (request_id) {
        strncpy(resp->request_id, request_id, sizeof(resp->request_id) - 1);
    }
    resp->result = HIVE_IO_RESULT_OK;
    resp->error_class = HIVE_IO_ERR_NONE;
}

void hive_io_protocol_error(
    hive_io_response_t *resp, const char *request_id,
    hive_io_error_class_t cls, const char *message
) {
    if (!resp) return;
    memset(resp, 0, sizeof(*resp));
    if (request_id) {
        strncpy(resp->request_id, request_id, sizeof(resp->request_id) - 1);
    }
    if (message) {
        strncpy(resp->message, message, sizeof(resp->message) - 1);
    }
    resp->result = HIVE_IO_RESULT_ERROR;
    resp->error_class = cls;
}
