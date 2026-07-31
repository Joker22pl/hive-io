# Schematics (H0)

> **H0:** brak finalnych schematów. H2+: pliki KiCad / EasyEDA.

## Planowane pliki

- `hive-io-carrier.kicad_pcb` — płytka carrier dla Pico (H2)
- `hive-io-carrier.sch` — schemat carrier (H2)
- `hive-io-dev-board-breadboard.png` — zdjęcie prototypu (H2)
- `hive-io-io-stage.pdf` — schemat output stage (H2)

## Konwencja

- Sygnały: **3V3 logic** (z wyjątkiem VBUS, VSYS, target VCC)
- Masę oznaczamy **GND** (jedna masa logiczna)
- Komponenty: KiCad libraries + własne footprints jeśli potrzebne
- Wersjonowanie: git, ale pliki binarne (`.kicad_pcb`, gerbery) trzymamy
  poza repo (lub w LFS) — H2 decyzja
