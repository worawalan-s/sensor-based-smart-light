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
| **Microcontroller** | NUCLEO-F411RE | STM32 ARM Cortex-M4 @ 100 MHz development board | Main processor & FSM controller |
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
| **KY-018 (LDR)** | `S` (Signal) | `PA0` (`CN8 A0`) | `ADC1_IN0`, analog, no pull | Analog input; STM32-facing signal must remain within 0–3.3 V | `Tested; PR record pending` |
| | `+` (VCC) | `+3V3` (`CN6 pin 4`) | Power | 3.3 V from the NUCLEO | `Tested; PR record pending` |
| | `-` (GND) | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Tested; PR record pending` |
| **KY-032 (IR)** | `OUT` | `PA1` (`CN8 A1`) | GPIO input, pull-up | Active-LOW: `0` = Obstacle Presence, `1` = clear; signal must not exceed 3.3 V | `Tested; PR record pending` |
| | `EN` | No STM32 connection | Hardware enable | `EN` jumper installed; sensor remains continuously enabled | `Tested; PR record pending` |
| | `VCC` | `+3V3` (`CN6 pin 4`) | Power | 3.3 V from the NUCLEO | `Tested; PR record pending` |
| | `GND` | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Tested; PR record pending` |
| **KY-019 (Relay)** | `IN` | `PA4` (`CN8 A2`) | GPIO output, push-pull, no pull, low speed; initial output LOW | Active-HIGH: `1` = energized, `0` = de-energized; STM32 drives 0/3.3 V | `Tested; PR record pending` |
| | `VCC` | `+5V` (`CN6 pin 5`) | Power | 5 V relay-coil supply from the USB-powered NUCLEO | `Tested; PR record pending` |
| | `GND` | `GND` (`CN6 pin 6 or 7`) | Ground | Shared control-side ground | `Tested; PR record pending` |
| **ESP32-S3-N16R8** | `GPIO 16` (`Serial1 RX`) | `PA9` (`D8`) | `USART1_TX` (115200 8N1) | 3.3V UART TX → ESP32 RX | `Existing; outside issue #1` |
| | `GPIO 17` (`Serial1 TX`) | `PA10` (`D2`) | `USART1_RX` (115200 8N1) | 3.3V UART RX ← ESP32 TX | `Existing; outside issue #1` |
| | `GND` | `GND` | Ground | Common Ground (power each board via its own USB) | `Existing; outside issue #1` |

`Tested; PR record pending` means the team has exercised the physical module, but issue #1 is not accepted until the pull request records the numeric voltage evidence and independent verifier. `Existing; outside issue #1` identifies unchanged ESP32-S3 wiring that is outside this issue's verification scope.

All three hardware modules share the NUCLEO control-side ground. The KY-019 relay contacts are a separate load-side circuit; the external lamp-supply return is not connected to the NUCLEO ground unless a future load explicitly requires and documents that connection.

### Low-voltage relay/load wiring

Use only the low-voltage LED/lamp and supply identified in the pull request's bench evidence. Do not connect a mains-powered load.

| KY-019 Contact | Connection |
| :--- | :--- |
| `COM` | External low-voltage lamp-supply positive (`+`) |
| `NO` | Lamp/LED positive input (`+`) |
| `NC` | Unconnected |
| Lamp/LED negative (`-`) | External low-voltage lamp-supply return (`-`) |

This normally-open path keeps the load disconnected whenever the relay is de-energized. The NUCLEO USB supply powers the sensors and relay control side only; the lamp uses its separate low-voltage supply even when both circuits are assembled on the same breadboard.

### Safe startup and CubeMX handoff

- Configure `PA0` as `ADC1_IN0` with no pull.
- Configure `PA1` as a GPIO input with pull-up.
- Set the `PA4` output latch LOW before configuring it as a push-pull GPIO output. It must remain LOW through normal startup so the relay cannot pulse ON during initialization.
- The relay must remain de-energized during reset and programming on the tested hardware. Revalidate this behavior if the KY-019 module is replaced.
- Before merging the hardware-contract pull request, record the actual bench load and supply, test date, tester, independent verifier, logic polarity, and numeric STM32-facing voltages in the pull request description. Repeat only measurements that were not retained from the completed bench test.

---

## 🧠 System Architecture & Finite State Machine (FSM)

The system operates using a non-blocking Finite State Machine (utilizing `HAL_GetTick()` for deterministic timing), paired with an **ESP32-S3** Wi-Fi bridge connected to **NETPIE** and **NETPIE Freeboard** for cloud telemetry and **Remote Override**:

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
       +-------- +-----------------------+ ----------+
                 | STATE_REMOTE_OVERRIDE |  <--- CMD,OV,ON / CMD,OV,OFF (from any state)
                 +-----------------------+
```

### Optical Feedback Protection (Light Lockout)
When the primary lamp is activated, light reflection can strike the LDR sensor, causing measured illuminance to surge and falsely indicating daytime. To eliminate rapid ON/OFF oscillation:
- While in `STATE_LIGHT_ON`, the system applies **Light Lockout**, suspending LDR state evaluation.
- The lamp state is governed strictly by the countdown timer (Hold Duration) and Obstacle Presence refresh.
- While Obstacle Presence remains asserted, it refreshes the Hold Duration, so timeout cannot occur until presence clears.
- Once the hold duration elapses and the relay opens (lamp turns OFF), the system enters `STATE_OPTICAL_SETTLE`; LDR sampling resumes only after the optical settle period. A later Qualified Trigger Event may then activate the lamp again.

---

## 📁 Repository Structure

```text
sensor-based-smart-light/
├── .github/
│   ├── pull_request_template.md        # Pull request template with safety checklist
│   └── workflows/
│       └── pr-check.yml                # CI workflow verifying binaries, linting, & syntax
├── .gitignore                          # Excludes build artifacts (Debug/, *.elf, *.hex)
├── AGENTS.md                           # Agent workflow and documentation pointers
├── README.md                           # System documentation and wiring guide
├── GLOSSARY.md                         # Ubiquitous domain language definitions
├── docs/
│   ├── agents/                         # Issue-tracker, labels, and domain-doc conventions
│   ├── team-work-plan.md               # 3-person phases, ownership, and workflow
│   └── adr/
│       └── 0001-target-nucleo-f411re.md  # Architectural decision record for MCU selection
└── (STM32CubeIDE project files: .ioc, Core/, Drivers/ generated via STM32CubeMX)
```

---

## 💻 Getting Started with STM32CubeIDE

1. **Clone the repository**:
   ```bash
   git clone https://github.com/worawalan-s/sensor-based-smart-light.git
   cd sensor-based-smart-light
   ```
2. **Open / Initialize the Project**:
   - Launch **STM32CubeIDE**.
   - Select `File` -> `Open Projects from File System...` and choose this folder.
   - When generating code via STM32CubeMX: Select target MCU **NUCLEO-F411RE** (`STM32F411RETx`) and save the `.ioc` configuration in the project root.
3. **Development Guidelines**:
   - Implement custom logic exclusively inside `/* USER CODE BEGIN ... */` and `/* USER CODE END ... */` comment blocks in `Core/Src/main.c` so changes persist across CubeMX code regenerations.
   - Never commit build output directories (`Debug/`, `Release/`) or binary files.

---

## 📚 References & Decisions
- Domain Glossary: [GLOSSARY.md](GLOSSARY.md)
- Architectural Decision Records:
  - [docs/adr/0001-target-nucleo-f411re.md](docs/adr/0001-target-nucleo-f411re.md)
  - [docs/adr/0002-esp32-s3-wifi-bridge-uart.md](docs/adr/0002-esp32-s3-wifi-bridge-uart.md)
- Team Work Plan: [docs/team-work-plan.md](docs/team-work-plan.md)
