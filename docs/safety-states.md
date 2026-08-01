# Safety States — HIVE-IO

> **Najważniejsza zasada:** HIVE-IO startuje w `safe_state`. E-stop ma wyższy
> priorytet niż każde polecenie HIVE Core. Utrata heartbeat → natychmiastowy
> `safe_state`. To są hard rules, nie rekomendacje.

## 1. Stany

| Stan | Opis | Dozwolone tranzycje |
|------|------|---------------------|
| `BOOT` | Po power-on / watchdog reset | → SAFE (po init) |
| `SAFE` | Wszystkie wyjścia bezpieczne; MOTOR_ENABLE=OFF; BOOT=INACTIVE; RESET=RELEASED | → IDLE (po pierwszym heartbeat) |
| `IDLE` | Link UP, HIVE Core połączony, gotowy na komendy | → ACTIVE (po komendzie); → FAULT (błąd); → DISCONNECTED (utrata linku); → SAFE (komenda safe_state / E-stop) |
| `ACTIVE` | Operacja w toku (np. flash sequence) | → IDLE (po zakończeniu); → FAULT (błąd); → SAFE (komenda safe_state / E-stop) |
| `FAULT` | Nieodwracalny błąd sprzętowy (np. zwarcie, przegrzanie) | → SAFE (po ack operatora); → DISCONNECTED |
| `DISCONNECTED` | Link USB CDC zerwany | → BOOT (po reconnect, opcjonalnie); → SAFE (po upływie timeoutu) |

## 2. Zdarzenia (events)

| Event | Źródło | Efekt |
|-------|--------|-------|
| `BOOT_COMPLETE` | init firmware | BOOT → SAFE |
| `HEARTBEAT_OK` | HIVE Core | SAFE → IDLE (pierwszy); odświeża watchdog |
| `HEARTBEAT_TIMEOUT` | timer | dowolny → SAFE |
| `COMMAND_RECEIVED` | HIVE Core | IDLE → ACTIVE |
| `OPERATION_COMPLETE` | lokalny | ACTIVE → IDLE |
| `OPERATION_FAILED` | lokalny | ACTIVE → FAULT lub SAFE |
| `ESTOP_PRESSED` | GPIO IRQ | dowolny → SAFE (natychmiast) |
| `ESTOP_RELEASED` | GPIO IRQ | SAFE → IDLE (tylko po explicit ack) |
| `SAFE_STATE_REQUESTED` | HIVE Core | dowolny → SAFE |
| `LINK_DOWN` | USB stack | → DISCONNECTED |
| `LINK_UP` | USB stack | DISCONNECTED → BOOT (z reset) |

## 3. Safe state — wartości

Przy wejściu w SAFE:

- `MOTOR_ENABLE` = **OFF** według kontraktu finalnego stopnia wykonawczego;
  logiczne OFF nie może zależeć od niezweryfikowanej polaryzacji GPIO
- Wszystkie `POWER_*` kanały = **OFF**
- Wszystkie `BOOT_*` = **INACTIVE** (LOW dla ESP32, HIGH dla BOOTSEL RP2040)
- Wszystkie `RESET_*` = **RELEASED** (HIGH dla aktywnego LOW)
- LED status: **CZERWONA**

## 4. ESTOP — fizyczny

E-stop jest sprzętowo AND-owany z `MOTOR_ENABLE`:

```
MOTOR_ENABLE_REAL = MOTOR_ENABLE_FIRMWARE AND NOT ESTOP_SENSE
```

Implementacja (jedna z dwóch):

1. **Szeregowy przerywacz w obwodzie MOTOR_ENABLE** (np. przekaźnik
   bezpieczeństwa). H0 preferuje tę opcję dla wyjść > 1 A.
2. **AND gate logiczny** (np. dual MOSFET + dioda) dla sygnałów logicznych.

E-stop NIE może być **tylko** wejściem GPIO — musi mieć efekt sprzętowy.

## 5. Heartbeat

- HIVE Core wysyła `heartbeat` co `200 ms` (konfigurowalne).
- HIVE-IO ma watchdog (`watchdog_enable(timeout=1000)`).
- Każdy `heartbeat` → `watchdog_update()` (karmienie).
- Brak heartbeat przez `> 1000 ms` → watchdog resetuje Pico → BOOT → SAFE.

## 6. Link downtime

- USB CDC rozłączony → stan `DISCONNECTED`.
- Po `> 5000 ms` w DISCONNECTED → automatyczne przejście do SAFE (dla
  pewności, nawet jeśli brak explicit timeout).
- Po reconnect → BOOT (z pełną reinicjalizacją).

## 7. Niedozwolone tranzycje

Następujące tranzycje są **odrzucane** przez maszynę stanów:

- BOOT → IDLE (musi przejść przez SAFE)
- SAFE → ACTIVE (musi przejść przez IDLE)
- ACTIVE → ACTIVE (re-entry, idempotent)
- DISCONNECTED → ACTIVE (musi przejść przez BOOT)

## 8. Bezpieczeństwo kodu

- Każde wywołanie `motor_enable_set true` jest sprawdzane pod kątem
  ESTOP. Jeśli ESTOP active → odrzucane z `SAFETY_INTERLOCK_OPEN`.
- `safe_state` jest idempotentny (wielokrotne wywołanie nie zmienia stanu).
- Wszystkie tranzycje są atomowe (single state variable update).
- Watchdog NIGDY nie jest wyłączany w runtime (poza init).
