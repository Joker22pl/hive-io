# Protocol — HIVE-IO view

> **Pełna specyfikacja:** [`../../hive-core/docs/io-protocol.md`](../../hive-core/docs/io-protocol.md).
> Ten dokument opisuje wyłącznie perspektywę HIVE-IO.

## Role

HIVE-IO jest **responderem**. Odbiera komendy JSON Lines przez USB CDC,
wykonuje je (z uwzględnieniem stanu bezpieczeństwa) i zwraca
odpowiedź z `observed_state`.

## Init flow

```
1. USB enumeration (TinyUSB)
   → CDC ACM interface available
   → tud_cdc_connected() == true

2. Wait for first command from HIVE Core
   → until then: keep state BOOT, force safe_state() periodically

3. First command is expected to be get_capabilities or heartbeat
   → respond with protocol_version, firmware_version, capabilities

4. After valid heartbeat: state SAFE → IDLE
```

## Dispatcher

```
receive JSON line → hive_io_protocol_parse → request
state_machine_dispatch(event=COMMAND_RECEIVED)
if state allows → execute command → build response
else → response = error(SAFETY_INTERLOCK_OPEN or INVALID_STATE)
send response (one JSON object + '\n')
```

## Bezpieczeństwo

- Każda komenda przechodzi przez state machine (patrz [`safety-states.md`](safety-states.md)).
- Komendy zmieniające stan (np. `motor_enable_set true`) są odrzucane
  jeśli ESTOP jest ACTIVE.
- `safe_state` jest zawsze dozwolony i natychmiastowy.
- `boot_set true` wymaga wcześniejszego `power_off` na odpowiednim
  kanale (zapobiega przypadkowemu wejściu w bootloader podczas pracy).
- Timeout na każdą komendę (HIVE Core wymusza 5 s; HIVE-IO ma wewnętrzny
  limit czasu wykonania komendy).

## Wersjonowanie

- Bieżąca wersja: `0.1.0`.
- HIVE-IO zwraca wersję w `get_capabilities`.
- HIVE Core odrzuca wiadomości z MAJOR innym niż `0`.

## H0 vs H2

- H0: nagłówki + kontrakt + dispatcher skeleton. Mock HIVE-IO
  po stronie HIVE Core (Python) pozwala testować pełny flow.
- H2: realna implementacja z prawdziwym parserem JSON
  (np. cJSON) i prawdziwym USB CDC.
