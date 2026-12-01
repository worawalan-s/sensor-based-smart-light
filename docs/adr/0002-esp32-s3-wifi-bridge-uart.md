# Add ESP32-S3-N16R8 as Wi-Fi/IoT Bridge over UART

To add network connectivity (telemetry and remote override) without replacing the course-mandated `NUCLEO-F411RE` FSM controller, we pair an `ESP32-S3-N16R8` with the `STM32F411RE` as a dedicated Wi-Fi/IoT bridge rather than migrating the whole system onto the ESP32. The two 3.3V boards communicate via a non-blocking 115200 bps line-based ASCII protocol over `USART1` (`PA9`/`PA10` on STM32) ↔ `Serial1` (`GPIO 16`/`GPIO 17` on ESP32-S3, avoiding Octal PSRAM pins `GPIO 35–37`), leaving `USART2` free for ST-LINK debugging and avoiding SPI/I2C complexity.

## Cloud & UI Platform: NETPIE + Freeboard

- **Cloud Backend:** ESP32-S3 connects over Wi-Fi to **NETPIE** (MQTT / Device Shadow API), fulfilling the course requirement for Internet and Cloud connectivity.
- **Dashboard (UI/UX):** **NETPIE Freeboard** displays live telemetry (FSM state, LDR illuminance, IR obstacle status, remaining Hold Duration, lamp status) and provides **Remote Override** controls.

## UART ASCII Protocol (115200 8N1, `\n`-terminated)

- **STM32 → ESP32-S3 (Telemetry, every 500 ms and on state/override change):**
  ```text
  STAT,STATE=<STATE>,LDR=<0-4095>,DARK=<0|1>,IR=<0|1>,HOLD=<sec>,LAMP=<0|1>,OV=<AUTO|ON|OFF>
  ACK,<CMD>
  ```
  - `STATE`: `IDLE` | `LIGHT_ON` | `OPTICAL_SETTLE` | `REMOTE_OVERRIDE`
  - `DARK`: `1` = Ambient Darkness detected, `0` = bright
  - `IR`: `1` = Obstacle Presence detected (active-LOW sensor normalized to logical `1`), `0` = clear
  - `HOLD`: remaining Hold Duration in seconds (`0` when not in `STATE_LIGHT_ON`)
  - `LAMP`: `1` = relay energized (ON), `0` = de-energized (OFF)
  - `OV`: current override mode (`AUTO`, `ON`, `OFF`)

- **ESP32-S3 → STM32 (Commands):**
  ```text
  CMD,OV,AUTO
  CMD,OV,ON
  CMD,OV,OFF
  CMD,PING
  ```
  - `CMD,OV,ON` / `CMD,OV,OFF`: enter `STATE_REMOTE_OVERRIDE` and force the lamp ON or OFF.
  - `CMD,OV,AUTO`: return control to the local sensor-driven FSM.
  - `CMD,PING`: periodic keepalive heartbeat sent by ESP32-S3 (e.g., every 2 s) and optional status request; STM32 resets its bridge heartbeat timer on any valid command and replies with the latest `STAT,...` line on `CMD,PING`.

## Remote Override & Fail-Safe Design

- **Remote Override in FSM:**
  - Receiving `CMD,OV,ON` or `CMD,OV,OFF` from any state transitions immediately to `STATE_REMOTE_OVERRIDE`, suspending local LDR/IR triggers and the Hold Duration timer.
  - Receiving `CMD,OV,AUTO` exits `STATE_REMOTE_OVERRIDE`: if the lamp was forced ON, the FSM transitions through `STATE_OPTICAL_SETTLE` before resuming LDR evaluation (preserving Light Lockout); if forced OFF, it transitions directly to `STATE_IDLE`.
- **Fail-Safe Rules:**
  - **Safe-off on Reset:** STM32 always boots into `STATE_IDLE` with `OV=AUTO` and the relay de-energized.
  - **Non-blocking UART:** UART RX/TX on STM32 uses non-blocking interrupt/ring-buffer handling so a disconnected or hung ESP32-S3 never stalls the local FSM.
  - **Autonomous Local Fallback:** If Wi-Fi or NETPIE disconnects, the ESP32-S3 sends `CMD,OV,AUTO`. If the UART bridge becomes unresponsive, the STM32 detects it with a bounded heartbeat timeout (e.g., 10 s without `CMD,PING` or valid bridge traffic), clears the override, and returns to local `AUTO` operation (passing through `STATE_OPTICAL_SETTLE` when the lamp was forced ON).

## Pending Team Alignment

- Finalize team member role assignments (including adjustments to existing `#1–#9` ownership if needed) for the ESP32-S3, NETPIE, and Freeboard tasks (`IoT-1`–`IoT-3`) in `docs/team-work-plan.md`.
