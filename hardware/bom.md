# BOM — HIVE-IO prototype (H0 preliminary)

> **Status:** wstępny, orientacyjny. H2 zweryfikuje part numbers i ceny.

## Moduł sterowania

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| Raspberry Pi Pico (oryginalny) | 1 | 6 | RP2040, USB |
| Bulk cap 100 µF / 10 V elektrolit | 1 | 0.20 | na 3V3 |
| Bulk cap 10 µF / 16 V × 7 | 7 | 0.20 × 7 = 1.40 | per kanał POWER_* |
| LED czerwona 3 mm | 1 | 0.10 | fault / safe |
| LED żółta 3 mm | 1 | 0.10 | idle |
| LED zielona 3 mm | 1 | 0.10 | ready |
| LED biała 3 mm (lub czerwona) | 1 | 0.10 | ESTOP indicator |
| Rezystor 220 Ω × 4 | 4 | 0.04 × 4 = 0.16 | LED current limit |

## Output stage — kanały zasilania

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| TPS22918 load switch | 7 | 1.30 × 7 = 9.10 | po 1 na każdy POWER_* |
| Bezpiecznik 2 A slow-blow | 7 | 0.20 × 7 = 1.40 | per kanał |
| Złącze śrubowe 2-pin (KF301) | 7 | 0.30 × 7 = 2.10 | wyjście kanału |

H2 może rozważyć inną konfigurację (BTS50060 dla wyższych prądów).

## Output stage — RESET / BOOT

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| Rezystor 1 kΩ (4-pin pakiet) | 10 | 0.50 | pull-up + series |
| Rezystor 10 kΩ (pull-up) | 5 | 0.30 | do target VCC |
| Złącze goldpin 2-pin | 8 | 0.40 | RESET × 3, BOOT × 3, +2 rezerwa |

## E-stop

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| Przycisk E-stop NO/NC (np. IDEC HW1B) | 1 | 8 | mushroom button |
| Rezystor pull-up 10 kΩ | 1 | 0.05 | |
| Kondensator 1 µF (debounce) | 1 | 0.05 | RC filter |
| Rezystor 100 Ω (debounce) | 1 | 0.05 | |

## MOTOR_ENABLE — izolacja sprzętowa

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| Przekaźnik SRD-05VDC-SL-C | 1 | 1.50 | cewka 5V, styki 10A |
| Tranzystor NPN (BC547 lub podobny) | 1 | 0.10 | sterowanie cewką |
| Rezystor 1 kΩ (baza tranzystora) | 1 | 0.04 | |
| Dioda flyback 1N4148 | 1 | 0.05 | |
| Rezystor 10 kΩ pull-down (baza) | 1 | 0.04 | zapobiega fałszywemu wzbudzeniu |

## Mechanika

| Komponent | Ilość | Cena orientacyjna (EUR) | Uwagi |
|-----------|-------|-------------------------|-------|
| Obudowa plastikowa (np. Kradex Z24) | 1 | 8 | na HIVE-IO + terminal block |
| Płytka stykowa 830 | 1 | 4 | prototyp |
| Przewody połączeniowe (dupont) | 30 | 3 | różne długości |
| Złącze śrubowe do E-stop (2-pin) | 1 | 0.50 | wejście |
| Złącze USB-C feedthrough (do obudowy) | 1 | 2 | opcjonalnie |

## Suma orientacyjna

| Sekcja | EUR |
|--------|-----|
| Sterowanie | 8.30 |
| Output stage — zasilanie | 12.60 |
| Output stage — RESET/BOOT | 1.20 |
| E-stop | 8.15 |
| MOTOR_ENABLE | 1.73 |
| Mechanika | 17.50 |
| **Razem (orientacyjnie)** | **~50 EUR** |

## Czego NIE ma w tym BOM

- Finalna płytka PCB (H2+).
- Izolowane moduły mocy > 5 A (H6+).
- Multiple HIVE-IO controllers (H5+).
- Sieciowy gateway (H7).

## Weryfikacja BOM (H2)

W H2:

1. Zweryfikować dostępność i ceny (Botland, Kamami, TME, Mouser).
2. Sprawdzić footprinty dla każdego komponentu.
3. Dodać alternatywne part numbers dla komponentów trudno dostępnych.
4. Rozważyć dedykowaną płytkę carrier zamiast perfboard.
