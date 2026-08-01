// hive_io/safety.h — safety primitives: E-stop, watchdog, heartbeat.
//
// H0: header only. H2: implementation in src/safety.c.

#ifndef HIVE_IO_SAFETY_H
#define HIVE_IO_SAFETY_H

#include <stdbool.h>
#include <stdint.h>

#include "hive_io/protocol.h"

// Default heartbeat interval (client must send heartbeat at least this often).
#define HIVE_IO_DEFAULT_HEARTBEAT_MS 200

// Default watchdog timeout — if no heartbeat within this window,
// HIVE-IO forces safe_state() automatically.
#define HIVE_IO_DEFAULT_WATCHDOG_TIMEOUT_MS 1000

// API.

// Initialize safety subsystem (configure watchdog, GPIO for ESTOP, IRQ, ...).
void hive_io_safety_init(uint32_t heartbeat_ms, uint32_t watchdog_timeout_ms);

// Called from main loop / heartbeat ISR when a heartbeat arrives.
void hive_io_safety_note_heartbeat(void);

// Periodic tick (call from main loop or timer ISR).
// Returns true if the watchdog tripped and safe_state was forced.
bool hive_io_safety_tick(void);

// Force safe state (called on ESTOP, watchdog timeout, safe_state command).
void hive_io_safety_force_safe(const char *reason);

// E-stop debounced status.
hive_io_estop_status_t hive_io_safety_estop_status(void);

// True if ESTOP currently blocks motor enable / power-on.
bool hive_io_safety_estop_active(void);

// Test-only helpers — inject a fake clock and advance time.
void hive_io_safety_set_clock(uint64_t (*clock_fn)(void));
void hive_io_safety_advance_ms(uint64_t ms);
uint64_t hive_io_safety_now_ms(void);

#endif  // HIVE_IO_SAFETY_H
