# Wiring Guide — HIVE-IO prototype

> **Status:** H0 — wskazówki dla prototypu na dev board.
> H2: realna płytka carrier.

## Cel

Zaprojektować **bezpieczny prototyp modułowy** HIVE-IO z użyciem
Raspberry Pi Pico na płytce stykowej / perfboard. Docelowo przenieść
na płytkę carrier.

## Komponenty (patrz [`../hardware/bom.md`](../hardware/bom.md))

- Raspberry Pi Pico × 1
- Load switch TPS22918 × 7 (po 1 na kanał POWER_*)
- MOSFET N-channel logic-level × 1 (MOTOR_ENABLE)
- Przekaźnik sygnałowy SRD-05VDC × 1 (opcjonalnie, do izolacji MOTOR_ENABLE)
- Przycisk E-stop NO/NC × 1
- Diody LED (R/Y/G + ESTOP) × 4 + rezystory 220 Ω × 4
- Złącza śrubowe / goldpin
- Przewody, płytka stykowa

## Krok po kroku

### 1. Zasilanie

1. USB → Pico (VBUS → 3V3 via LDO na Pico).
2. Bulk cap 100 µF między 3V3 a GND (w pobliżu Pico).
3. **Nie** zasilaj targetów z VBUS bezpośrednio — przez load switch.

### 2. Load switches (kanały POWER_*)

Dla każdego kanału `POWER_<name>`:

```
            VBUS / VSYS
                │
                ├──[ bulk cap 10 µF ]── GND
                │
                ▼
          ┌───────────┐
   GPx ──▶│ ON  TPS22918 │──▶ OUT ── target power input
          │           │         │
          └───────────┘         │
                              [ fuse 2× I_cont ]
                                │
                                ▼
                              target
```

- ON pin sterowany z GPx przez rezystor szeregowy 1 kΩ; zewnętrzny
  pull-down 10 kΩ ON→GND wymusza OFF podczas resetu Pico.
- Bulk cap 10 µF na wejściu i wyjściu.
- Bezpiecznik 2× prąd ciągły na wyjściu.

### 3. Linie RESET i BOOT

```
Pico GPx ──[ 1kΩ ]── target RESET pin
                     │
                  [ 10kΩ pull-up do target VCC ]
```

- Aktywny LOW.
- Pull-up rezystor na target VCC (zapobiega dryfowaniu).
- Rezystor 1 kΩ chroni GPIO Pico.

### 4. MOTOR_ENABLE (z E-stop)

```
Pico GP15 ──┐
            ├──[ AND logic / MOSFET ]── motor driver nSLEEP / enable
E-stop NC ──┘
```

- Dwie opcje:
  a) **Przekaźnik bezpieczeństwa**: cewka sterowana z (Pico GPIO AND NOT E-stop);
     styki przerywają MOTOR_ENABLE.
  b) **Dual N-MOSFET AND gate** (szybsze, ale wymaga uwagi w projektowaniu).

H0 preferuje (a) — przekaźnik SRD-05VDC.

### 5. E-stop

- Przycisk NC (normalnie zamknięty) + szeregowo rezystor pull-up.
- Podłączony do GP16 z przerwaniem IRQ na obu zboczach (press i release).
- Hardware debounce: RC 100 ms (100 Ω + 1 µF).
- Jednocześnie podłączony do fizycznego AND z MOTOR_ENABLE (jak wyżej).

### 6. Diody LED

| LED | Pin | Rezystor | Znaczenie |
|-----|-----|----------|-----------|
| R | GP17 | 220 Ω | fault / safe |
| Y | GP18 | 220 Ω | idle |
| G | GP19 | 220 Ω | ready (active in IDLE) |
| ESTOP | GP20 | 220 Ω | active when ESTOP active |

## Pierwsze uruchomienie (bez targetów)

1. Pico podłączony do NUC przez USB.
2. `dmesg | tail` na NUC → sprawdzić czy CDC ACM device się pojawił.
3. `minicom -b 115200 -D /dev/ttyACM0` → obserwować banner HIVE-IO.
4. Wysłać JSON: `{"command":"get_capabilities"}` → dostać odpowiedź.

H2: integracja z `mock_hive_io.py` z HIVE Core do automatycznych testów.

## Pierwsze uruchomienie (z targetem)

Dopiero po:

1. Weryfikacji wszystkich połączeń (ciągłość, polaryzacja).
2. Sprawdzeniu ESTOP (przycisk → MOTOR_ENABLE gaśnie).
3. Sprawdzeniu kanału zasilania (TPS22918 → napięcie po ON).
4. Zapisaniu wartości fuse i schematu.
