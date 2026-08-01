# Pinout — HIVE-IO (Pico)

> **Status:** H0 — propozycja pinoutu. H2 weryfikuje na dev board.

## Założenia

- Płytka: **Raspberry Pi Pico** (oryginalna, bez W).
- Logika: 3.3 V (Pico GPIO).
- Napięcie zasilania targetów: do 12 V (przez load switch).
- Sygnały: low-current, low-voltage.

## Proponowany podział pinów

| Pin | Kierunek | Funkcja | Uwagi |
|-----|----------|---------|-------|
| GP2  | OUT | `POWER_ESP32_1` enable | HIGH = on; external pull-down |
| GP3  | OUT | `POWER_ESP32_2` enable | HIGH = on; external pull-down |
| GP4  | OUT | `POWER_PICO_1` enable  | HIGH = on; external pull-down |
| GP5  | OUT | `POWER_PICO_2` enable  | HIGH = on; external pull-down |
| GP6  | OUT | `POWER_SENSOR_1` enable | HIGH = on; external pull-down |
| GP7  | OUT | `POWER_AUX_1` enable   | HIGH = on; external pull-down |
| GP8  | OUT | `POWER_HOST_1` enable  | HIGH = on; external pull-down |
| GP9  | OUT | `BOOT_ESP32_1`         | HIGH = bootloader |
| GP10 | OUT | `BOOT_ESP32_2`         | HIGH = bootloader |
| GP11 | OUT | `BOOT_PICO_1`          | HIGH = bootloader (BOOTSEL) |
| GP12 | OUT | `RESET_ESP32_1`        | LOW = reset (open-drain) |
| GP13 | OUT | `RESET_ESP32_2`        | LOW = reset |
| GP14 | OUT | `RESET_PICO_1`         | LOW = reset |
| GP15 | OUT | `MOTOR_ENABLE`         | HIGH = enabled; AND z E-stop |
| GP16 | IN  | `ESTOP_SENSE`          | debounce RC 100 ms + IRQ |
| GP17 | OUT | LED_STATUS_RED         | fault / safe |
| GP18 | OUT | LED_STATUS_YELLOW      | idle |
| GP19 | OUT | LED_STATUS_GREEN       | ready |
| GP20 | OUT | LED_ESTOP              | active when ESTOP active |
| GP21 | —   | (reserved)             | — |

## Zasilanie

- **VBUS (5 V)** → LDO 3.3 V (na Pico) → logika.
- **VBUS** → bulk cap 100 µF → kanały `power_aux_1`/`power_sensor_1`.
- **VSYS** (jeśli zasilany przez VSYS zamiast USB) — H2 rozważa.

## Wyjścia do targetów

Docelowo piny HIVE-IO dochodzą do płytki carrier, która ma:

- złącza śrubowe / goldpin dla każdego kanału zasilania,
- złącza RESET/BOOT (goldpin 2-pin),
- złącze MOTOR_ENABLE (goldpin 2-pin, skrętka z E-stop circuit),
- złącze E-stop (terminal block + przycisk na obudowie).

### Kontrakt polaryzacji POWER_*

Kanały `POWER_*` używają wejścia `ON` TPS22918 jako **active HIGH**.
Każde wejście `ON` musi mieć zewnętrzny rezystor pull-down, aby kanał pozostał
wyłączony podczas resetu, bootowania i gdy GPIO Pico jest w stanie Hi-Z.
Stan logiczny `false` w firmware zawsze oznacza fizyczne OFF.

## E-stop — schemat logiczny

```
E-stop button (NO) ──┐
                     ├──[ RC 100ms deb ]── GP16 (sense, IRQ)
                     │
E-stop button (NC) ──┴──[ AND with MOTOR_ENABLE ]── MOSFET gate ── motor power rail
                                                  (lub: szeregowo z przekaźnikiem)
```

Architektura: **E-stop fizycznie przerywa obwód MOTOR_ENABLE niezależnie od GPIO**.
GPIO informuje firmware, ale nie jest jedynym mechanizmem bezpieczeństwa.

## Kwestie do weryfikacji w H2

- Czy RP2040 GPIO toleruje 5 V na wejściu? **Nie** — używamy tylko 3.3 V.
- Jak długo trwa power cycle kanału? H0 zakłada 200 ms OFF, H2 zweryfikuje.
- Czy potrzebujemy watchdog dla samego HIVE-IO? **Tak** — RP2040 ma
  watchdog, konfigurujemy 1 s.
- Czy E-stop powinien być NO czy NC? H0 preferuje **NC** (fail-safe:
  przerwany przewód → ESTOP active).
