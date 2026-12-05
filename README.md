# Smart Touchless Hallway Lighting System

> **Term Project** — 2110366 Embedded System Lab I (Academic Year 2026/1)  
> Department of Computer Engineering, Faculty of Engineering, Chulalongkorn University

---

## 📖 Project Overview

The **Smart Touchless Hallway Lighting System** is an energy-efficient and touchless building automation solution designed for safety and automated illuminance control. The illumination load turns ON automatically only when two conditions are simultaneously satisfied:

1. **Ambient Darkness**: The photoresistor detects that ambient illuminance has dropped below a calibrated threshold.
2. **Obstacle Presence**: The active infrared (IR) sensor detects a person or object in detection range.

Upon a **Qualified Trigger Event**, the system energizes the relay to turn on the low-voltage illumination load (LED or small DC light bulb), initiating a non-blocking countdown (**Hold Duration** of 15 seconds default). The timer is **retriggerable** through **Obstacle Presence refresh** while the load is energized. Additionally, the system incorporates an optical **Light Lockout** mechanism to prevent optical feedback oscillation (where the illuminated load fools the light sensor into abruptly turning off).

> **Prototype safety scope:** This course prototype operates strictly with a low-voltage LED or DC light bulb. Connecting or testing mains-powered (AC 220V) loads or full hallway/room fixtures is out of scope.

---

## 🛠️ Bill of Materials (BOM)

| Item | Module Identifier | Description | System Role |
| :--- | :--- | :--- | :--- |
| **Microcontroller** | NUCLEO-F411RE | STM32 ARM Cortex-M4 (up to 100 MHz; configured at 84 MHz CubeMX default) development board | Main processor & FSM controller |
| **Wi-Fi / IoT Bridge** | ESP32-S3-N16R8 | Dual-core Xtensa LX7 MCU with 16MB Flash & 8MB Octal PSRAM | Network telemetry & Remote Override bridge over UART |
| **No. 29** | KY-032 | Obstacle Avoidance Sensor Module (Active IR) | Proximity / tripwire obstacle detection |
| **No. 16** | KY-018 | Photoresistor Module (LDR) | Ambient illuminance measurement |
| **No. 17** | KY-019 | 5V Relay Module | Load switching; the course prototype uses a low-voltage load only |
| **Load / Power** | - | Low-voltage LED/lamp + external power supply | Primary illumination target for the prototype |

---

## 🔌 Hardware Interface Contract

This contract applies to the physical KY-018, KY-032, and KY-019 modules verified by the team. A replacement module with the same product name must be electrically revalidated before connection because module variants can use different input and output circuits.

### Pinout and control-side power

| Module | Module Pin | NUCLEO-F411RE Connection | CubeMX Configuration | Electrical Behavior | Issue #1 Verification |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **KY-018 (LDR)** | `S` (Signal) | `PA0` (`CN8 A0`) | `ADC1_IN0`, analog, no pull | Analog input; STM32-facing signal must remain within 0–3.3 V | `Verified` |
| | `+` (VCC) | `+3V3` (`CN6 pin 4`) | Power | 3.3 V from the NUCLEO | `Verified` |
| | `-` (GND) | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Verified` |
| **KY-032 (IR)** | `OUT` | `PA1` (`CN8 A1`) | GPIO input, pull-up | Active-LOW: `0` = Obstacle Presence, `1` = clear; signal must not exceed 3.3 V | `Verified` |
| | `EN` | No STM32 connection | Hardware enable | `EN` jumper installed; sensor remains continuously enabled | `Verified` |
| | `VCC` | `+3V3` (`CN6 pin 4`) | Power | 3.3 V from the NUCLEO | `Verified` |
| | `GND` | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Verified` |
| **KY-019 (Relay)** | `IN` | `PA4` (`CN8 A2`) | GPIO output, push-pull, no pull, low speed; initial output LOW | Active-HIGH: `1` = energized, `0` = de-energized; STM32 drives 0/3.3 V | `Verified` |
| | `VCC` | `+5V` (`CN6 pin 5`) | Power | 5 V relay-coil supply from the USB-powered NUCLEO | `Verified` |
| | `GND` | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Verified` |
| **ESP32-S3-N16R8** | `GPIO 16` (`Serial1 RX`) | `PA9` (`D8`) | `USART1_TX` (115200 8N1) | 3.3V UART TX → ESP32 RX | `Existing; outside issue #1` |
| | `GPIO 17` (`Serial1 TX`) | `PA10` (`D2`) | `USART1_RX` (115200 8N1) | 3.3V UART RX ← ESP32 TX | `Existing; outside issue #1` |
| | `GND` | `GND` | Ground | Common Ground (power each board via its own USB) | `Existing; outside issue #1` |

`Verified` means the team has wired and functionally bench-tested the physical module on the target NUCLEO-F411RE hardware with teammate verification under Issue #1. `Existing; outside issue #1` identifies unchanged ESP32-S3 wiring that is outside this issue's verification scope.

All three hardware modules share the NUCLEO control-side ground. The KY-019 relay contacts are a separate load-side circuit; the external lamp-supply return is not connected to the NUCLEO ground unless a future load explicitly requires and documents that connection.

### Low-voltage relay/load wiring

Use only a low-voltage LED/lamp with a separate external low-voltage supply. Do not connect a mains-powered load.

| Terminal / Contact | Connection |
| :--- | :--- |
| `COM` | External low-voltage lamp-supply positive (`+`) |
| `NO` | Lamp/LED positive input (`+`) |
| `NC` | Unconnected |
| Lamp/LED negative (`-`) | External low-voltage lamp-supply return (`-`) |

This normally-open path keeps the load disconnected whenever the relay is de-energized. The NUCLEO USB supply powers the sensors and relay control side only; the lamp uses its separate low-voltage supply even when both circuits are assembled on the same breadboard.

### Safe startup and CubeMX handoff

- Configure `PA0` and `PA1` per the CubeMX Configuration table above.
- Set the `PA4` output latch LOW before configuring it as a push-pull GPIO output. It must remain LOW through normal startup so the relay cannot pulse ON during initialization.
- The relay must remain de-energized during reset and programming on the tested hardware. Revalidate this behavior if the KY-019 module is replaced.
- **Onboard diagnostic & telemetry pins:** `PA5` (`LD2`, active-HIGH) mirrors the `PA4` load state during bench testing, and `PA2`/`PA3` (`USART2` ST-LINK Virtual COM Port, `115200 8N1`) carries optional calibration telemetry (`CALIBRATION_TELEMETRY_ENABLED`).

---

## 🧠 System Architecture & Finite State Machine (FSM)

The firmware runs a non-blocking Finite State Machine using `HAL_GetTick()` for deterministic timing, with **Remote Override** and cloud telemetry over an **ESP32-S3** Wi-Fi bridge (NETPIE / Freeboard) specified in `ADR-0002` for integration:

```
                    Qualified Trigger Event
+--------------+ -------------------------> +----------------+ <---+
|  STATE_IDLE  |                            | STATE_LIGHT_ON |     | Obstacle Presence
+--------------+                            +----------------+ ----+ refresh
       ^                                             |
       | Optical settle complete                     | Hold Duration expires
       |                                             v
       +----------------------------------- +----------------------+
       |                                    | STATE_OPTICAL_SETTLE |
       |                                    +----------------------+
       |                                             ^
       | CMD,OV,AUTO (if OFF)                        | CMD,OV,AUTO (if ON)
       |                                             |
       +-------- +-----------------------------------+----+
                 | STATE_REMOTE_OVERRIDE [Planned - #13]  | <--- CMD,OV,ON / CMD,OV,OFF
                 +----------------------------------------+
```

### Implemented Local FSM (`Core/Src/main.c`) & Light Lockout
Currently implemented in firmware (`SMART_LIGHT_STATE_IDLE`, `SMART_LIGHT_STATE_LIGHT_ON`, `SMART_LIGHT_STATE_OPTICAL_SETTLE`):
- **Normal Boot (`STATE_IDLE`):** The system initializes in `STATE_IDLE` with `PA4` (`RELAY_CTRL`) and `PA5` (`LD2`) forced LOW. Every `50 ms` (`SENSOR_POLL_INTERVAL_MS`), it polls `PA1` (**Obstacle Presence**) and `PA0` (**Ambient Darkness** via 4-sample averaged ADC1 + 3:1 EMA filter with hysteresis). When both conditions hold for `2` consecutive polls (`100 ms`, `TRIGGER_ON_DEBOUNCE_COUNT`), a **Qualified Trigger Event** energizes the load and enters `STATE_LIGHT_ON`.
- **Light Lockout (`STATE_LIGHT_ON`):** When the primary lamp is activated, light reflection can strike the LDR sensor, causing measured illuminance to surge and falsely indicate bright ambient light. While in `STATE_LIGHT_ON`, the system suspends automatic **Ambient Darkness** evaluation (`AmbientDarkness_IsObserved()` is skipped). The load remains governed strictly by the **Hold Duration** (`15000 ms`, `HOLD_DURATION_MS`) and **Obstacle Presence** refresh (requiring `4` consecutive asserted polls, `200 ms`, `OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT`, to reject single-poll IR glitches before refreshing).
- **Post-Off Optical Settling (`STATE_OPTICAL_SETTLE`):** When Hold Duration expires without confirmed Obstacle Presence, the controller de-energizes the illumination load first (`PA4` LOW), resets the LDR EMA filter and Ambient Darkness latch (`AmbientDarkness_ResetFilter()`), and enters `STATE_OPTICAL_SETTLE` for `1000 ms` (`OPTICAL_SETTLE_DURATION_MS`). During the initial `200 ms` `RELAY_SWITCH_BLANKING_MS` after turn-off (and at boot), all automatic sensor polling (`PA0` and `PA1`) is paused; for the full `1000 ms` settle window, automatic Ambient Darkness evaluation and trigger accumulation remain suspended (unless optional `CALIBRATION_TELEMETRY_ENABLED` bench logging is explicitly enabled). Once `1000 ms` elapses, the FSM returns to `STATE_IDLE` so a still-dark, still-present obstacle can trigger a fresh activation.

### Remote Override & Fail-Safe (`ADR-0002`, Planned — Issue #13)
As specified in [docs/adr/0002-esp32-s3-wifi-bridge-uart.md](docs/adr/0002-esp32-s3-wifi-bridge-uart.md) (`USART1` `PA9`/`PA10` is configured in CubeMX, while the command parser and override state are scheduled for Issue #13):
- `CMD,OV,ON` or `CMD,OV,OFF` over `USART1` (`115200 8N1`) transitions from any state into `STATE_REMOTE_OVERRIDE`, forcing the illumination load ON or OFF independently of local sensors and Hold Duration; STM32 replies with `ACK,<CMD>` and publishes `STAT,...` telemetry every `500 ms` and on state/override changes.
- `CMD,OV,AUTO` (or a `10 s` bridge heartbeat timeout without `CMD,PING` / valid traffic, or Wi-Fi/NETPIE disconnect) exits `STATE_REMOTE_OVERRIDE`: returning via `STATE_OPTICAL_SETTLE` when the load was forced ON (preserving **Light Lockout**), or directly to `STATE_IDLE` when forced OFF.

---

## 📊 Calibrated Operating Values & Calibration Procedure

Real-module bench measurements were captured over `USART2` (`115200 8N1`) on the **NUCLEO-F411RE** with the installed **KY-018**, **KY-032**, **KY-019**, and low-voltage lamp (see full logs and rationale in [docs/calibration-guide.md](docs/calibration-guide.md)).

### Measured Module Behavior
- **KY-018 (LDR, `PA0`):** Divider polarity produces lower ADC counts in **Ambient Darkness** (`RAW 330–364`, typical `~343`) and higher counts in bright room light (`RAW 3116–3494`, typical `~3175`).
- **Lamp Reflection & Optical Settle:** Under `STATE_LIGHT_ON` (`LAMP=1` in dark), initial reflection (`421 -> 405 -> 354`) settles to `345–355` while **Light Lockout** suspends LDR evaluation. After `LAMP` turns OFF, `RAW` recovers to the dark baseline (`344–347`) in `< 100 ms`.
- **KY-032 (IR, `PA1`):** Occasional single-poll `IR=1` glitches observed in idle are rejected by the consecutive-poll debounce filters.

### Finalized Firmware Parameters (`Core/Src/main.c`)

| Parameter | Firmware Symbol | Final Value | Role |
| :--- | :--- | :--- | :--- |
| **LDR polarity** | `LDR_DARK_WHEN_ADC_ABOVE` | `0U` | Lower ADC = darker (`~343` dark vs `~3175` bright) |
| **Ambient Darkness threshold** | `LDR_DARK_THRESHOLD` | `1500U` | Mid-gap threshold between dark (`≤ 364`) and bright (`≥ 3116`) |
| **Hysteresis band** | `LDR_HYSTERESIS` | `250U` | Clears Ambient Darkness only when filtered ADC exceeds `1750` |
| **ADC oversampling** | `LDR_SAMPLE_COUNT` | `4U` | Averages 4 ADC conversions per poll to suppress single-sample noise |
| **EMA smoothing** | `AmbientDarkness_IsObserved` | `3:1` (`(3*prev + raw)/4`) | Smooths transient dips/spikes before threshold comparison; reset on turn-off |
| **Sensor poll interval** | `SENSOR_POLL_INTERVAL_MS` | `50U` (`50 ms`) | Non-blocking `HAL_GetTick()` polling cadence |
| **Qualified Trigger Event debounce** | `TRIGGER_ON_DEBOUNCE_COUNT` | `2U` (`100 ms`) | Consecutive `DARK && IR` polls required to energize load |
| **Obstacle Presence refresh debounce** | `OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT` | `4U` (`200 ms`) | Consecutive `IR` polls required to refresh Hold Duration in `STATE_LIGHT_ON` |
| **Hold Duration** | `HOLD_DURATION_MS` | `15000U` (`15 s`) | Retriggerable on-time after latest confirmed Obstacle Presence |
| **Optical settle duration** | `OPTICAL_SETTLE_DURATION_MS` | `1000U` (`1 s`) | Post-off settle window (`> 10×` over `< 100 ms` LDR decay; `5×` over `200 ms` blanking) |
| **Relay switch blanking** | `RELAY_SWITCH_BLANKING_MS` | `200U` (`200 ms`) | Post-switch polling pause while de-energized to avoid relay transient noise |

### Calibration Procedure (Summary)
1. Set `#define CALIBRATION_TELEMETRY_ENABLED 1U` in [Core/Src/main.c](Core/Src/main.c), build, and flash the NUCLEO-F411RE.
2. Connect a serial terminal to the **STLink Virtual COM Port** (`USART2`, `115200 8N1`).
3. Capture `CAL,t=...,STATE=...,RAW=...,ADC_OK=...,FILT=...,DARK=...,IR=...,LAMP=...` logs across **Bright**, **Dark**, **Lamp reflection** (`STATE_LIGHT_ON`), and **Post-off settle** (`STATE_OPTICAL_SETTLE` → `STATE_IDLE`).
4. Adjust thresholds if hardware modules change, then set `CALIBRATION_TELEMETRY_ENABLED` back to `0U` before committing/deploying. Full details are in [docs/calibration-guide.md](docs/calibration-guide.md).

---

## 📁 Repository Structure

```text
sensor-based-smart-light/
├── .github/
│   ├── pull_request_template.md        # Pull request template with safety checklist
│   └── workflows/
│       └── pr-check.yml                # CI workflow (artifacts, host tests, syntax, cppcheck)
├── .gitignore                          # Excludes build artifacts (Debug/, *.elf, *.hex)
├── AGENTS.md                           # Agent workflow and documentation pointers
├── GLOSSARY.md                         # Ubiquitous domain language definitions
├── README.md                           # System documentation, wiring, FSM, and calibrated values
├── sensor-based-smart-light.ioc        # STM32CubeMX project configuration (NUCLEO-F411RE)
├── Core/                               # Application headers, startup assembly, & main.c FSM
├── Drivers/                            # ST CMSIS & STM32F4xx HAL drivers
├── docs/
│   ├── agents/                         # Issue-tracker, labels, and domain-doc conventions
│   ├── adr/
│   │   ├── 0001-target-nucleo-f411re.md
│   │   └── 0002-esp32-s3-wifi-bridge-uart.md
│   ├── calibration-guide.md            # Issue #6 real-module measurements & calibration procedure
│   └── team-work-plan.md               # 3-person phases, ownership, and workflow
├── scripts/ci/                         # CI artifact and firmware syntax/cppcheck scripts
└── tests/                              # Host C11 unit tests for SmartLightController FSM
```

---

## 💻 Getting Started with STM32CubeIDE

1. **Clone the repository**:
   ```bash
   git clone https://github.com/worawalan-s/sensor-based-smart-light.git
   cd sensor-based-smart-light
   ```
2. **Open & Build the Project**:
   - Launch **STM32CubeIDE**.
   - Select `File` -> `Open Projects from File System...` and choose this repository root folder.
   - Build (`Project` -> `Build Project`) and flash/debug on **NUCLEO-F411RE** via ST-LINK.
3. **Run Local Verification**:
   ```bash
   make -C tests test
   ./scripts/ci/check-artifacts.sh
   ```
4. **Development Guidelines**:
   - Implement custom logic exclusively inside `/* USER CODE BEGIN ... */` and `/* USER CODE END ... */` comment blocks in `Core/Src/main.c` so changes persist across CubeMX code regenerations.
   - Never commit build output directories (`Debug/`, `Release/`) or binary files.

---

## 📚 References & Decisions
- Domain Glossary: [GLOSSARY.md](GLOSSARY.md)
- Sensor Calibration Report & Procedure: [docs/calibration-guide.md](docs/calibration-guide.md)
- Architectural Decision Records:
  - [docs/adr/0001-target-nucleo-f411re.md](docs/adr/0001-target-nucleo-f411re.md)
  - [docs/adr/0002-esp32-s3-wifi-bridge-uart.md](docs/adr/0002-esp32-s3-wifi-bridge-uart.md)
- Team Work Plan: [docs/team-work-plan.md](docs/team-work-plan.md)
