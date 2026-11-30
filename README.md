# Smart Station — Embedded System on CAN Bus

Bare-metal firmware for an **Infineon XMC4200** (Arm Cortex-M4) that turns the board into a sensor station: a
**time-of-flight distance sensor** drives a parking-sensor-style proximity radar and a hand-controlled game, while
all telemetry is published on a **CAN bus** described by a **DBC** file.

> Team project (2 students) for the Embedded Systems course (SISEM) of the Telecommunications and Computer
> Engineering degree at ISEP, 2025/26. Code comments and command names are partly in Portuguese.

## Architecture

```mermaid
flowchart LR
    subgraph I2C["I²C bus, 400 kHz"]
        TOF[VL53L0X<br/>ToF distance]
        AHT[AHT10<br/>temp / humidity]
        OLED[SSD1306 OLED]
        LCD[16x2 LCD]
    end
    ADC[Potentiometer + LDR<br/>ADC] --> MCU
    ENC[Rotary encoder] --> MCU
    I2C <--> MCU[XMC4200<br/>1 ms tick, main loop]
    MCU --> SR[4 × 74HC595<br/>LED bar, 7-segment displays]
    MCU --> BUZ[Active + PWM buzzers]
    MCU <--> UART[USB serial + HC-05 Bluetooth<br/>~28 commands]
    MCU <--> CAN[CAN bus<br/>8 messages, DBC]
```

- **Non-blocking design:** a 1 ms hardware-timer interrupt only raises flags and counters; all the work (sensor
  state machines, displays, communications) runs in the main loop, so every peripheral keeps running concurrently.
- **Shared I²C bus** (Fast Mode, 400 kHz) for the ToF sensor, the AHT10 (datasheet state machine: request → 80 ms →
  read 6 bytes), the OLED and the LCD.
- **32 outputs from 3 pins** with four cascaded 74HC595 shift registers (bit-banged driver): a 10-LED radar bar and
  three 7-segment digits.

## Features

- **Radar / measurement mode** — configurable distance threshold; the LED bar fills in 20 mm steps as an object
  approaches, an active buzzer beeps faster until it becomes continuous on "contact", and the OLED draws a scrolling
  oscilloscope-style distance graph with the threshold line.
- **"Flappy ToF" game mode** — the height of your hand over the sensor (50–300 mm window) controls the bird; 3
  difficulty levels (speed, gap, spacing), personal best per level, melodies on a PWM-driven passive buzzer.
- **Two command interfaces** — USB serial and Bluetooth (HC-05) with the same ~28 commands (`GET_DIST`,
  `DIST_STREAM ON`, `SET_THRESHOLD`, `MODE GAME`, `DIFF HARD`, `SET_TIME`…); a push button (external interrupt)
  selects the active interface and the inactive one answers `[PAUSA]`.
- **Other inputs** — rotary encoder with digital debounce and direction LEDs, potentiometer and LDR read
  asynchronously by the ADC (LDR shown as a 0–9 light index), software RTC.

## CAN telemetry

Standard 11-bit IDs `0x4C1`–`0x4C8`, little-endian (Intel) signals; the firmware applies the DBC scaling
(*raw = (physical − offset) / factor*) before transmitting. The full definition is in
[`can/smart_station.dbc`](can/smart_station.dbc), so any CAN tool can decode the traffic.

| ID | Message | Signals | Trigger |
|---|---|---|---|
| `0x4C1` | AHT10 | Temperature, humidity (factor 0.1, offset −55 °C) | 500 ms |
| `0x4C2` | VL53L0X | Distance, threshold, presence | 200 ms |
| `0x4C3` | ADC | Potentiometer | 500 ms |
| `0x4C4` | RotaryEncoder | Counter (signed), step | 500 ms |
| `0x4C5` | Game | Score, personal best, difficulty | On game over / new PB |
| `0x4C6` | COMM | Active interface (USB/BT) | On change |
| `0x4C7` | LDR | Raw value, 0–9 index | 500 ms |
| `0x4C8` | LEDBAR | LEDs on, SAFE/DANGER | 200 ms |

The receive filter is set at runtime with `SET_CAN_ID`.

## Repository structure

```
firmware/            DAVE IDE project (open with Infineon DAVE 4)
  main.c             init + main loop
  vl53l0x.c  aht10_sensor.c  ssd1306.c  lcd_i2c.c     I²C drivers
  shift_register.c  radar.c  game.c  medicao.c         outputs, radar mode, game
  uart_handler.c  can_handler.c                        command interface, CAN telemetry
  Dave/              generated APP configuration (I2C, CAN, UART, PWM, ADC, timers)
  Libraries/         Infineon XMCLib + CMSIS
can/smart_station.dbc
```

## Tech

C · Infineon XMC4200 (Cortex-M4) · DAVE 4 · I²C · UART · CAN · PWM · ADC · interrupts
