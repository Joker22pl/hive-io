// firmware/src/usb_cdc.c — H0 stub for USB CDC transport.
// H2: real implementation using TinyUSB stack.

#include <stddef.h>

#include "hive_io/protocol.h"

void hive_io_usb_cdc_init(void) {
    // H2: tud_init(BOARD_TUD_RHPORT), tinyusb driver install.
}

size_t hive_io_usb_cdc_read(char *buf, size_t max_len) {
    (void)buf;
    (void)max_len;
    // H2: tud_cdc_available() + tud_cdc_read(buf, n).
    return 0;
}

size_t hive_io_usb_cdc_write(const char *buf, size_t len) {
    (void)buf;
    (void)len;
    // H2: tud_cdc_write(buf, len) + tud_cdc_write_flush().
    return 0;
}
