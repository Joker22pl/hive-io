# Watchdog — HIVE-IO

> **Cel:** watchdog jest ostatnią linią obrony. Jeśli HIVE Core
> straci kontrolę nad HIVE-IO, HIVE-IO musi samodzielnie wrócić
> do bezpiecznego stanu.

## Architektura

```
┌─────────────────┐      heartbeat (200ms)     ┌────────────────┐
│  HIVE Core      │ ─────────────────────────▶ │  HIVE-IO       │
│                 │                            │                │
│                 │ ◀──── response / events ── │  watchdog:     │
│                 │                            │  feeds on HB   │
└─────────────────┘                            └────────────────┘
```

## Konfiguracja (H2)

- **Hardware watchdog RP2040:** `watchdog_enable(timeout_ms=1000, pause_on_debug=true)`
- **Heartbeat interval (HIVE Core):** `200 ms` (konfigurowalne)
- **Heartbeat timeout (HIVE-IO):** `1000 ms` (konfigurowalne)
- **Margin:** `5x` (200 ms × 5 = 1000 ms) — daje bufor na jitter i busy-loop.

## Sekwencja

1. **Init** (`hive_io_safety_init`):
   - `watchdog_enable(1000)`
   - Ustaw GPIO IRQ dla ESTOP_SENSE (priority > USB)
   - Stan: BOOT

2. **Boot → SAFE**:
   - Po init → `safe_state()` → LED CZERWONA
   - Watchdog karmiony w trakcie init (każdy krok < 100 ms)

3. **SAFE → IDLE**:
   - Pierwszy `heartbeat` od HIVE Core
   - Walidacja komendy, aktualizacja stanu
   - LED ŻÓŁTA

4. **IDLE → ACTIVE**:
   - Komenda inicjująca operację
   - Watchdog nadal karmiony (każda komenda = heartbeat + response)

5. **Operacja zakończona**:
   - ACTIVE → IDLE (success) lub ACTIVE → SAFE (failure)

## Brak heartbeat

Jeśli `> 1000 ms` bez heartbeat:

1. Watchdog resetuje RP2040.
2. Boot → SAFE (jak przy power-on).
3. LED CZERWONA.
4. Wszystkie wyjścia bezpieczne.
5. Po 5 s w DISCONNECTED → HIVE Core wie (timeout po swojej stronie).

## Testowanie watchdoga

W H2 planowane testy:

1. Wstrzyknąć `while(1)` w main loop (z wyłączonym karmieniem) →
   sprawdzić, czy Pico restartuje się w < 1.1 s.
2. Wysłać `safe_state` z HIVE Core → sprawdzić, czy Pico przechodzi
   do SAFE w < 50 ms.
3. Wcisnąć E-stop → sprawdzić, czy MOTOR_ENABLE gaśnie w < 100 ms
   (w tym hardware AND).

## Czego NIE robić

- **Nie** wyłączać watchdoga w runtime (`watchdog_disable`).
- **Nie** używać software watchdogów bez hardware backup.
- **Nie** karmić watchdoga z przerwania (przerwanie musi być krótkie).
