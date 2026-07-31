# Block Diagram — HIVE-IO (H0 conceptual)

> **H0:** diagram koncepcyjny (Mermaid). H2: renderowany PDF z narzędzia EDA.

## Top level

```mermaid
flowchart TB
    subgraph Power["Zasilanie"]
        VBUS["VBUS 5V (USB)"]
        LDO["LDO 3V3"]
        CAP["Bulk cap 100 µF"]
    end

    subgraph Pico["Raspberry Pi Pico (HIVE-IO)"]
        MCU["RP2040 + USB CDC"]
        WD["Hardware watchdog"]
        GPIO["GPIO bank"]
    end

    subgraph Output["Output stage"]
        LS1["Load switch\nPOWER_ESP32_1"]
        LS2["Load switch\nPOWER_ESP32_2"]
        LS3["Load switch\nPOWER_PICO_1"]
        LSP["... (5+ kanałów)"]
        RE["RESET drivers\n(aktywny LOW)"]
        BO["BOOT drivers\n(aktywny HIGH)"]
        ME["MOTOR_ENABLE\n(+ E-stop AND)"]
    end

    subgraph Input["Input"]
        ESTOP["E-stop button\n(NC + debounce)"]
    end

    subgraph Indicators["Indicators"]
        LEDR["LED red"]
        LEDY["LED yellow"]
        LEDG["LED green"]
        LEDE["LED ESTOP"]
    end

    subgraph Targets["Targets (separate board)"]
        T1["ESP32-S3 (motor)"]
        T2["ESP32-S3 (sensor)"]
        T3["RP2040 (test)"]
        TS["Sensors"]
    end

    VBUS --> LDO --> CAP --> MCU
    LDO -.-> GPIO
    MCU --> WD
    MCU <--> GPIO
    GPIO --> LS1 & LS2 & LS3 & LSP
    GPIO --> RE & BO
    GPIO --> ME
    ESTOP --> ME
    ESTOP --> MCU
    GPIO --> LEDR & LEDY & LEDG & LEDE
    LS1 --> T1
    LS2 --> T2
    LS3 --> T3
    LSP --> TS
    RE --> T1 & T2 & T3
    BO --> T1 & T2 & T3
    ME --> T1 & T2
```

## Bezpieczeństwo (highlight)

```mermaid
flowchart LR
    MCU["Pico GPIO MOTOR_ENABLE"] --> AND["AND gate"]
    ESTOP["E-stop (NC, sprzętowy)"] --> AND
    AND --> MOTOR["Motor driver enable"]
```

**Reguła:** nawet jeśli firmware się zawiesi i GPIO zostanie w losowym
stanie, E-stop fizycznie odcina MOTOR_ENABLE.
