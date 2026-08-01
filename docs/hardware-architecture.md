# Hardware Architecture — HIVE-IO

> **Status:** H0 — opis architektury bez finalnego schematu.
> **Źródło prawdy:** specyfikacja protokołu w
> [`../../hive-core/docs/io-protocol.md`](../../hive-core/docs/io-protocol.md).

## 1. Cel sprzętu

HIVE-IO to **kontroler stanowiska testowego** (nie urządzenie testowe).
Fizycznie jest osobnym Raspberry Pi Pico podłączonym do NUC
(`gajaserv`) przez USB. Zapewnia:

- izolowane, sterowane programowo kanały zasilania,
- linie RESET i BOOT dla targetów,
- sygnał `MOTOR_ENABLE` (master enable silników),
- wejście fizycznego E-stopu,
- watchdog i heartbeat,
- wymuszanie bezpiecznego stanu niezależnie od HIVE Core.

## 2. Architektura wysokopoziomowa

```
┌─────────────────┐   USB CDC     ┌─────────────────────────┐
│   gajaserv      │◀─────────────▶│   HIVE-IO (Pico A)      │
│   (HIVE Core)   │  JSON Lines   │                         │
└─────────────────┘               │  ┌──────────────────┐   │
                                  │  │  Pico (RP2040)   │   │
                                  │  │  + USB stack     │   │
                                  │  └──────────────────┘   │
                                  │           │             │
                                  │           ▼ GPIO        │
                                  │  ┌──────────────────┐   │
                                  │  │  Output stage:   │   │
                                  │  │  • load switches │   │
                                  │  │  • MOSFETs       │   │
                                  │  │  • optoizolacja  │   │
                                  │  └──────────────────┘   │
                                  │           │             │
                                  │           ▼             │
                                  │  ┌──────────────────┐   │
                                  │  │  Targets         │   │
                                  │  │  • ESP32-S3      │   │
                                  │  │  • RP2040        │   │
                                  │  │  • sensors       │   │
                                  │  └──────────────────┘   │
                                  │                         │
                                  │  ┌──────────────────┐   │
                                  │  │  E-stop input    │   │
                                  │  │  (GPIO + IRQ +   │   │
                                  │  │   hardware deb.) │   │
                                  │  └──────────────────┘   │
                                  └─────────────────────────┘
```

## 3. Wymagania sprzętowe

W kolejności ważności:

1. **Separacja domeny logicznej i napędowej.**
   Pico GPIO (3.3 V) NIE zasila silników ani większych obciążeń.
   GPIO steruje wyłącznie:
   - load switchami (np. TPS22918, BTS50060),
   - MOSFETami N-channel logic-level,
   - przekaźnikami sygnałowymi (cewka sterowana tranzystorem),
   - wejściami enable modułów mocy,
   - optoizolatorami.

2. **Wspólna masa, izolacja sygnałów.**
   - Masa logiczna (Pico + logika) jest wspólna z masą targetów.
   - Wszelkie sygnały przechodzące przez granicę izolacji (np.
     RS-485, CAN, wysokie napięcia) mają dedykowaną izolację
     (optoizolatory / transformatory / izolowane DC-DC).
   - **Nie** stosować wspólnej masy po stronie wysokoprądowej i
     niskoprądowej, jeśli nie jest to konieczne.

3. **Zasilanie logiczne HIVE-IO jest niezależne.**
   - USB 5 V → LDO 3.3 V dla Pico.
   - Pojemność buforująca ≥ 100 µF.
   - Pico nie jest zasilany z kanałów, którymi steruje.

4. **E-stop z twardym priorytetem.**
   - Przycisk E-stop wpina się szeregowo w obwód `MOTOR_ENABLE`
     (sprzętowo) — NIE tylko przez GPIO.
   - GPIO informuje firmware o stanie E-stopu, ale fizyczne
     odcięcie napędu nie zależy od software.
   - Architektura "AND gate": MOTOR_ENABLE = GPIO_enable AND !ESTOP.
   - To jest hard rule — patrz [`safety-states.md`](safety-states.md).

5. **Watchdog sprzętowy.**
   - Pico ma hardware watchdog (czas < 1 s).
   - Heartbeat z HIVE Core → `watchdog_update()`.
   - Brak heartbeat → watchdog resetuje Pico → boot w safe_state.

6. **Polaryzacja i bezpieczne wartości domyślne.**
   - Każdy kanał zasilania ma dedykowany bezpiecznik (2× prąd ciągły).
   - TPS22918 `ON` jest aktywne w stanie HIGH; zewnętrzny pull-down wymusza
     OFF podczas resetu i gdy GPIO jest w stanie Hi-Z.
   - Sygnał RESET ma logikę aktywną LOW (jak w DRV8835 nSLEEP).

7. **Sygnalizacja stanu.**
   - Dioda LED statusowa (czerwona = fault, żółta = idle, zielona = ready).
   - Dodatkowa dioda "ESTOP" aktywna gdy ESTOP jest ACTIVE.

## 4. Kanały (kanały logiczne, opis fizyczny w `pinout.md`)

Patrz: [`pinout.md`](pinout.md).

## 5. Stan bezpieczny — fizyczny

Po wejściu w `safe_state`:

- `MOTOR_ENABLE` → OFF zgodnie z kontraktem finalnego stopnia wykonawczego;
  przed prototypem nie wolno utożsamiać logicznego OFF z poziomem GPIO.
- Wszystkie `POWER_*` kanały OFF (load switches wyłączone)
- Wszystkie `BOOT_*` linie INACTIVE
- Wszystkie `RESET_*` linie RELEASED (HIGH w logice inverted)
- Dioda LED: czerwona (fault / safe)

Przy boot (watchdog reset lub power-on): domyślnie `safe_state`.

## 6. Co NIE wchodzi w H0

- Finalny schemat PCB (H2+).
- Płytka carrier (H2+).
- Finalny BOM z dokładnymi part numbers (H0 ma wstępny).
- Izolowane moduły mocy > 5 A (H6+).

H0 dostarcza **architekturę**, **wymagania** i **wstępny BOM**.
Realizacja sprzętowa pojawia się w H2.
