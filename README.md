# HIVE-IO Firmware

> **Hermes Integration & Verification Environment — IO Controller**
> **Wersja:** v0.1.0 (H0 — szkielet specyfikacji)
> **Status:** 🟡 w budowie (Etap H0 — planowane na H2)
> **Owner:** gaja-robotics (profil Hermes)
> **HEOS:** oparty na `HEOS/CONSTITUTION.md` v1.5+
> **Licencja:** MIT

**HIVE-IO** to sprzętowy kontroler stanowiska testowego HIVE. Działa na
**osobnym Raspberry Pi Pico** (niezależnym od urządzeń testowych),
komunikuje się z HIVE Core przez **USB CDC + JSON Lines** i jest
odpowiedzialny za wymuszanie bezpiecznego stanu zasilania, RESET, BOOT,
`MOTOR_ENABLE` oraz odczyt E-stop.

HIVE-IO **nie jest urządzeniem testowym** — to kontroler stanowiska.
Realna implementacja firmware pojawi się w **H2**. H0 dostarcza
pełną specyfikację, schemat blokowy i BOM.

## H0 zakres

- ✅ Pełna specyfikacja protokołu (z [`hive-core/docs/io-protocol.md`](../hive-core/docs/io-protocol.md))
- ✅ Maszyna stanów (opis, bez implementacji)
- ✅ Pinout (opis)
- ✅ Schemat blokowy (opis)
- ✅ Wstępny BOM (komponenty + orientacyjne ceny)
- ✅ Architektura firmware (moduły + testowalne fragmenty)
- ✅ Szkielety kodu C/C++ dla Pico SDK (H0 = nagłówki + README, H2 = realne .c)
- ✅ Konwencje projektu + workflow

## H2 (planowane)

- Implementacja firmware (Pico SDK, USB CDC, JSON Lines, watchdog)
- Testy integracyjne z mockiem HIVE-IO w HIVE Core
- Hardware prototype (Pico + load switches + optoizolacja)
- Płytka carrier (po walidacji MVP)

## Stack

- **Język:** C (docelowo); C++ rozważane dla modułów logiki (H2 decyzja)
- **SDK:** Raspberry Pi Pico SDK
- **Transport:** USB CDC (USBtiny lub Pico SDK USB stack)
- **Protokół:** JSON Lines (HIVE Core ↔ HIVE-IO)
- **Watchdog:** hardware watchdog + heartbeat
- **Build system:** CMake (zgodnie z konwencją RP2040)
- **Testy:** host-side unit testy + integracja z HIVE Core mockiem

> MicroPython **nie jest** używany w wersji docelowej HIVE-IO.
> Dopuszczalny jest wyłącznie do krótkich eksperymentów, jeżeli
> uzasadniony.

## Struktura katalogów

```
hive-io/
├── README.md
├── LICENSE
├── .gitignore
├── .editorconfig
├── CMakeLists.txt                  ← budowanie (Pico SDK, H2)
├── docs/
│   ├── hardware-architecture.md
│   ├── pinout.md
│   ├── protocol.md                 ← kontrakt z HIVE Core
│   ├── safety-states.md            ← maszyna stanów
│   ├── watchdog.md
│   └── wiring-guide.md
├── firmware/
│   ├── src/                        ← implementacja (H2)
│   ├── include/                    ← publiczne nagłówki
│   │   └── hive_io/
│   │       ├── protocol.h          ← JSON Lines komendy/odpowiedzi
│   │       ├── state_machine.h     ← enumy stanów + tranzycje
│   │       ├── channels.h          ← abstrakcja kanałów
│   │       └── safety.h            ← E-stop, watchdog, heartbeat
│   └── tests/                      ← host-side testy
├── hardware/
│   ├── block-diagram.md            ← schemat blokowy
│   ├── bom.md                      ← wstępny BOM
│   └── schematics/                 ← finalne schematy (H2+)
└── tools/
    ├── mock_hive_io.py             ← mock do testów HIVE Core (H2)
    └── serial_terminal.py          ← prosty terminal JSON Lines (H2)
```

## Najważniejsze zasady bezpieczeństwa

> **HIVE-IO musi startować w `safe_state`.**
> **E-stop ma wyższy priorytet niż każde polecenie HIVE Core.**
> **Utrata heartbeat → natychmiastowy `safe_state`.**

Pełen opis: [`docs/safety-states.md`](docs/safety-states.md).

## Status

| Iteracja | Status | Opis |
|----------|--------|------|
| H0 | 🟡 | Dokumentacja + szkielety nagłówków C |
| H2 | ⚪ | Implementacja firmware + hardware prototype |
| H5 | ⚪ | HMAC autoryzacja |
| H7 | ⚪ | Tryb gateway (sieciowy) |

## Linki

- [`hive-core`](../hive-core/) — HIVE Core (klient HIVE-IO)
- [HEOS](../HEOS/CONSTITUTION.md) — zasady organizacji wiedzy
- [gaja-projekty](../README.md) — centralny hub projektów

---

_Last updated: 2026-07-30 (H0 bootstrap by Gaja)_
