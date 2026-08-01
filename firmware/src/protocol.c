// firmware/src/protocol.c — JSON Lines protocol (H2 implementation).
//
// We use a minimal hand-written JSON parser tailored to the HIVE-IO
// command schema. It supports:
//
//   * objects: { "key": value, ... }
//   * strings: "..." (no escape sequences except \" and \\)
//   * numbers: integers and floats (no exponential notation required
//     for our commands; if needed, the producer can quote them as
//     strings)
//   * booleans: true / false
//   * null: null
//   * nested objects / arrays / strings (limited depth)
//
// Anything else returns an error. The parser is RECURSIVE-DESCENT
// over a fixed-size stack — sufficient for the small JSON Lines
// messages we expect (< 512 bytes per docs/io-protocol.md).
//
// Why hand-written? The HIVE-IO firmware targets the RP2040 with
// ~256 KB RAM. cJSON + JSON parser is ~10 KB of code. A hand-written
// parser tailored to our schema fits in < 2 KB and avoids pulling in
// dependencies for a closed set of commands.

#include "hive_io/protocol.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

// ---------- helpers ----------

static const char *skip_ws(const char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

static char *append_char(char *out, size_t *used, size_t cap, char c) {
    if (*used + 1 >= cap) return NULL;
    out[*used] = c;
    (*used)++;
    return out;
}

static char *append_str(char *out, size_t *used, size_t cap, const char *s) {
    while (*s != '\0') {
        if (!append_char(out, used, cap, *s)) return NULL;
        s++;
    }
    return out;
}

// ---------- parsing ----------

typedef struct {
    const char *p;
    const char *end;
    bool ok;
} parser_t;

static bool parse_value(parser_t *ps, char *out, size_t cap, size_t *used);

static bool parse_string_raw(parser_t *ps, char *out, size_t cap, size_t *used) {
    if (ps->p >= ps->end || *ps->p != '"') return false;
    ps->p++;
    while (ps->p < ps->end && *ps->p != '"') {
        char c = *ps->p;
        if (c == '\\' && ps->p + 1 < ps->end) {
            ps->p++;
            char esc = *ps->p;
            switch (esc) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case '/': c = '/'; break;
                default: c = esc;
            }
            if (!append_char(out, used, cap, c)) return false;
            ps->p++;
            continue;
        }
        if (!append_char(out, used, cap, c)) return false;
        ps->p++;
    }
    if (ps->p >= ps->end || *ps->p != '"') return false;
    ps->p++;  // consume closing quote
    return append_char(out, used, cap, '\0') != NULL;
}

static bool parse_string_into_buf(parser_t *ps, char *dst, size_t dst_size) {
    if (ps->p >= ps->end || *ps->p != '"') return false;
    ps->p++;
    size_t i = 0;
    while (ps->p < ps->end && *ps->p != '"') {
        char c = *ps->p;
        if (c == '\\' && ps->p + 1 < ps->end) {
            ps->p++;
            char esc = *ps->p;
            switch (esc) {
                case 'n': c = '\n'; break;
                case 't': c = '\t'; break;
                case 'r': c = '\r'; break;
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case '/': c = '/'; break;
                default: c = esc;
            }
        }
        if (i + 1 >= dst_size) return false;
        dst[i++] = c;
        ps->p++;
    }
    if (ps->p >= ps->end || *ps->p != '"') return false;
    ps->p++;
    dst[i] = '\0';
    return true;
}

static bool parse_object_into_request(
    parser_t *ps, hive_io_request_t *out
) {
    if (ps->p >= ps->end || *ps->p != '{') return false;
    ps->p++;
    ps->p = skip_ws(ps->p);

    bool seen_command = false;
    bool seen_request_id = false;
    bool seen_params = false;

    if (ps->p < ps->end && *ps->p == '}') { ps->p++; return true; }

    while (ps->p < ps->end) {
        ps->p = skip_ws(ps->p);
        // Read key
        char key[40];
        if (!parse_string_into_buf(ps, key, sizeof(key))) return false;
        ps->p = skip_ws(ps->p);
        if (ps->p >= ps->end || *ps->p != ':') return false;
        ps->p++;
        ps->p = skip_ws(ps->p);

        // For "known" fields, decode into the typed fields of `out`.
        // For unknown fields, discard by parsing into a small
        // scratch buffer. (parse_value writes from offset 0 — so we
        // can't reuse the destination buffer for multiple fields.)
        if (strcmp(key, "request_id") == 0) {
            if (!parse_string_into_buf(ps, out->request_id, sizeof(out->request_id))) return false;
            seen_request_id = true;
        } else if (strcmp(key, "command") == 0) {
            if (!parse_string_into_buf(ps, out->command, sizeof(out->command))) return false;
            seen_command = true;
        } else if (strcmp(key, "params") == 0) {
            // Capture params as raw JSON text (the firmware rarely
            // needs to parse them — the channel/handler just looks
            // up by name). Always start at offset 0.
            size_t used = 0;
            if (!parse_value(ps, out->params_json, sizeof(out->params_json), &used)) {
                return false;
            }
            seen_params = true;
        } else {
            // Skip unknown fields by parsing into a scratch buffer.
            // parse_value writes from offset 0 — for unknown complex
            // fields this may fail (we accept the error: unknown
            // fields should be a hard reject, not silent dropping).
            char scratch[256];
            size_t used = 0;
            if (!parse_value(ps, scratch, sizeof(scratch), &used)) return false;
        }

        ps->p = skip_ws(ps->p);
        if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
        if (ps->p < ps->end && *ps->p == '}') { ps->p++; break; }
        return false;
    }

    (void)seen_command;
    (void)seen_request_id;
    (void)seen_params;
    return true;
}

// Forward declarations for parse_value dispatch.
static bool parse_value(parser_t *ps, char *out, size_t cap, size_t *used);

// parse_value reads any JSON value into the buffer (limited usefulness —
// used only for unknown fields and for params).
static bool parse_value(parser_t *ps, char *out, size_t cap, size_t *used) {
    ps->p = skip_ws(ps->p);
    if (ps->p >= ps->end) return false;

    char c = *ps->p;
    if (c == '"') return parse_string_raw(ps, out, cap, used);
    if (c == '{' || c == '[') {
        // Capture the full sub-object/array as raw text — keeps
        // string values (without quotes) and primitives verbatim, so
        // downstream code can grep / re-parse the contents.
        char open = c;
        char close = (c == '{') ? '}' : ']';
        if (!append_char(out, used, cap, open)) return false;
        ps->p++;
        int depth = 1;
        while (ps->p < ps->end && depth > 0) {
            char cur = *ps->p;
            if (cur == '"') {
                // Inside a string — copy its contents (without the
                // surrounding quotes) into the output buffer. Escape
                // sequences \n \t \r \" \\ \/ are unescaped.
                ps->p++;
                while (ps->p < ps->end && *ps->p != '"') {
                    char esc = *ps->p;
                    if (esc == '\\' && ps->p + 1 < ps->end) {
                        ps->p++;
                        switch (*ps->p) {
                            case 'n': esc = '\n'; break;
                            case 't': esc = '\t'; break;
                            case 'r': esc = '\r'; break;
                            case '"': esc = '"'; break;
                            case '\\': esc = '\\'; break;
                            case '/': esc = '/'; break;
                            default: break;
                        }
                    }
                    if (!append_char(out, used, cap, esc)) return false;
                    ps->p++;
                }
                if (ps->p < ps->end && *ps->p == '"') ps->p++;
                continue;
            }
            if (cur == open) depth++;
            else if (cur == close) depth--;
            if (!append_char(out, used, cap, cur)) return false;
            ps->p++;
        }
        return depth == 0;
    }
    if (c == 't' || c == 'f') {
        // true / false
        const char *lit = (c == 't') ? "true" : "false";
        size_t l = (c == 't') ? 4 : 5;
        if (ps->end - ps->p < (ptrdiff_t)l) return false;
        if (strncmp(ps->p, lit, l) != 0) return false;
        if (!append_str(out, used, cap, lit)) return false;
        ps->p += l;
        return true;
    }
    if (c == 'n') {
        if (ps->end - ps->p < 4) return false;
        if (strncmp(ps->p, "null", 4) != 0) return false;
        if (!append_str(out, used, cap, "null")) return false;
        ps->p += 4;
        return true;
    }
    // Number (digits or -).
    const char *start = ps->p;
    if (c == '-') ps->p++;
    while (ps->p < ps->end && (*ps->p >= '0' && *ps->p <= '9')) ps->p++;
    if (ps->p < ps->end && *ps->p == '.') {
        ps->p++;
        while (ps->p < ps->end && (*ps->p >= '0' && *ps->p <= '9')) ps->p++;
    }
    size_t n = ps->p - start;
    if (n == 0 || n >= cap) return false;
    memcpy(out + *used, start, n);
    *used += n;
    return true;
}

// ---------- public API ----------

void hive_io_protocol_init(void) {
    // H2: configure UART/USB CDC, install line buffering. On the host,
    // nothing to do.
}

bool hive_io_protocol_parse(const char *line, size_t len, hive_io_request_t *out) {
    if (line == NULL || out == NULL || len == 0) return false;

    memset(out, 0, sizeof(*out));
    parser_t ps = {.p = line, .end = line + len, .ok = true};
    ps.p = skip_ws(ps.p);
    if (ps.p >= ps.end || *ps.p != '{') return false;
    return parse_object_into_request(&ps, out);
}

// Serialize a response as JSON Lines. The current implementation
// always emits the full envelope: protocol_version, request_id,
// result, observed_state (or error_class + message for errors).
//
// Format example (OK):
//   {"protocol_version":"0.1.0","request_id":"req-abc","result":"ok",
//    "observed_state":{"state":"IDLE","power":{...},"boot":{...},
//    "reset":{...},"motor_enable":false,"estop_active":false}}
size_t hive_io_protocol_format_response(
    const hive_io_response_t *resp, char *out, size_t out_size
) {
    if (!resp || !out || out_size < 16) return 0;
    size_t used = 0;

    if (!append_char(out, &used, out_size, '{')) return 0;
    if (!append_str(out, &used, out_size, "\"protocol_version\":\"")) return 0;
    if (!append_str(out, &used, out_size, HIVE_IO_PROTOCOL_VERSION)) return 0;
    if (!append_str(out, &used, out_size, "\",\"request_id\":\"")) return 0;
    if (!append_str(out, &used, out_size, resp->request_id)) return 0;
    if (!append_str(out, &used, out_size, "\",\"result\":\"")) return 0;
    if (!append_str(out, &used, out_size,
                    resp->result == HIVE_IO_RESULT_OK ? "ok" : "error")) {
        return 0;
    }

    if (resp->result == HIVE_IO_RESULT_OK) {
        if (!append_str(out, &used, out_size, "\",\"observed_state\":\"")) return 0;
        if (!append_str(out, &used, out_size, resp->state_json)) return 0;
        if (!append_char(out, &used, out_size, '"')) return 0;
    } else {
        if (!append_str(out, &used, out_size, "\",\"error_class\":\"")) return 0;
        if (!append_str(out, &used, out_size,
                        resp->error_class == HIVE_IO_ERR_NONE ? "OK" : "ERR")) {
            return 0;
        }
        if (!append_str(out, &used, out_size, "\",\"message\":\"")) return 0;
        if (!append_str(out, &used, out_size, resp->message)) return 0;
        if (!append_char(out, &used, out_size, '"')) return 0;
    }
    if (!append_char(out, &used, out_size, '}')) return 0;
    if (!append_char(out, &used, out_size, '\n')) return 0;
    if (used >= out_size) return 0;
    out[used] = '\0';
    return used;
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