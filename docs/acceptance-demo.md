# Low-Voltage End-to-End Acceptance Demonstration (Issue #7)

This document defines the repeatable low-voltage acceptance test procedure and records the pass/fail verification evidence for the completed **Smart Touchless Hallway Lighting System** (`NUCLEO-F411RE` + `KY-018` LDR + `KY-032` IR + `KY-019` Relay + approved low-voltage illumination load + `ESP32-S3` NETPIE 2020 Freeboard bridge).

---

## 1. Test Environment & Safety Boundary

- **Safety boundary:** Uses **only the approved low-voltage illumination load** switched through the KY-019 relay module. No mains AC voltage is connected at any point.
- **Controller:** `STM32 NUCLEO-F411RE` running the calibrated firmware in `Core/Src/main.c`.
- **Sensors & actuator:**
  - `KY-018` photoresistor module on `PA0` (`ADC1_IN0`, active-LOW darkness polarity: lower ADC counts = darker).
  - `KY-032` active infrared obstacle sensor on `PA1` (active-LOW = **Obstacle Presence**).
  - `KY-019` relay module on `PA5` driving the approved low-voltage illumination load.
- **Cloud bridge & dashboard:** `ESP32-S3-N16R8` connected via `USART1` (`PA9`/`PA10`, `115200 8N1`) to NETPIE 2020 (`smart-light-esp32`) and the Freeboard dashboard (`dashboard-config.json`).
- **Firmware commit / date:** `7fdf70e` (`main` after PR #27) — verified on `2026-12-07`

---

## 2. Configuration Values Under Test (`Core/Src/main.c`)

| Parameter | Symbol | Value | Role |
| :--- | :--- | :--- | :--- |
| **LDR polarity** | `LDR_DARK_WHEN_ADC_ABOVE` | `0U` | Lower ADC counts indicate **Ambient Darkness**. |
| **Ambient Darkness threshold** | `LDR_DARK_THRESHOLD` | `1800U` | Threshold below which **Ambient Darkness** asserts (`FILT <= 1800`). |
| **LDR hysteresis** | `LDR_HYSTERESIS` | `250U` | Clears **Ambient Darkness** only when `FILT > 2050`. |
| **ADC oversampling** | `LDR_SAMPLE_COUNT` | `4U` | 4 conversions averaged per `50 ms` poll + `3:1` EMA smoothing. |
| **Sensor / FSM poll interval** | `SENSOR_POLL_INTERVAL_MS` | `50U` (`50 ms`) | Non-blocking `HAL_GetTick()` FSM step cadence. |
| **IR poll interval** | `IR_POLL_INTERVAL_MS` | `10U` (`10 ms`) | Non-blocking `ObstaclePresence_Update()` sampling cadence on `PA1`. |
| **IR confidence filter** | `IR_CONFIDENCE_MAX` / `IR_CONFIDENCE_ON_THRESHOLD` | `20U` / `6U` | `+3` on active-LOW up to `20`, `-1` on HIGH; asserts at `>= 6`, clears at `0`. |
| **Qualified Trigger Event debounce** | `TRIGGER_ON_DEBOUNCE_COUNT` | `2U` (`100 ms`) | Consecutive `50 ms` polls of simultaneous **Ambient Darkness** + **Obstacle Presence** required to energize load. |
| **Hold Duration refresh debounce** | `OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT` | `4U` (`200 ms`) | Consecutive `50 ms` **Obstacle Presence** polls required to refresh **Hold Duration** in `STATE_LIGHT_ON`. |
| **Hold Duration** | `HOLD_DURATION_MS` | `15000U` (`15 s`) | Load stays energized for `15 s` after the latest **Qualified Trigger Event** or **Obstacle Presence** refresh. |
| **Optical settle duration** | `OPTICAL_SETTLE_DURATION_MS` | `1000U` (`1 s`) | `STATE_OPTICAL_SETTLE` wait after load turns off before resuming **Ambient Darkness** evaluation. |
| **Relay switch blanking** | `RELAY_SWITCH_BLANKING_MS` | `200U` (`200 ms`) | Post-switch polling pause while de-energized. |
| **Bridge heartbeat timeout** | `BRIDGE_HEARTBEAT_TIMEOUT_MS` | `10000U` (`10 s`) | Auto-reverts **Remote Override** to `AUTO` if ESP32 `CMD,PING` stops. |

---

## 3. Automated Host Verification (Baseline)

Executed locally via `make -C tests test` against the exact FSM code extracted from `Core/Src/main.c` and the ESP32 bridge protocol in `esp32_netpie_bridge/bridge_protocol.h`:

| Test Suite | Command | Result |
| :--- | :--- | :---: |
| `SmartLightController` FSM (`tests/test_smart_light_controller.c`) | `make -C tests test` | **PASS** (`PASS: smart light controller`) |
| `ESP32` Bridge Protocol (`tests/test_esp32_bridge_protocol.c`) | `make -C tests test` | **PASS** (`PASS: esp32 bridge protocol`) |

---

## 4. Physical Bench Acceptance Test Matrix

> **How to capture telemetry during the run:**
> - **Option A (easiest — no reflash needed):** Open the **ESP32-S3 USB Serial Monitor** at `115200` baud (it prints every `STM32> STAT,STATE=...,LDR=...,DARK=...,IR=...,HOLD=...,LAMP=...,OV=...` line) and keep the **NETPIE Freeboard** dashboard open beside it.
> - **Option B (optional):** Temporarily set `CALIBRATION_TELEMETRY_ENABLED` to `1U` in `Core/Src/main.c` to log `CAL,...` lines over `USART2` (`ST-LINK VCP`, `115200 8N1`), then revert it to `0U` before committing.

| ID | Acceptance Criterion | Step-by-Step Procedure | Expected Result | Observed Evidence | Status |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **T0** | **Approved low-voltage load only** | Inspect bench wiring and power supply before energizing. Confirm only the approved low-voltage lamp is connected to the KY-019 relay and common ground is shared. | No mains AC connected; load starts **OFF** (`STATE_IDLE`, `LAMP=0`) after NUCLEO reset. | Confirmed low-voltage-only bench setup with shared ground; load started safely **OFF** (`STATE_IDLE`, `LAMP=0`) on reset. | **PASS** |
| **T1** | **Dark + clear obstacle leaves load off** | Turn room lights off (or shield KY-018) so `DARK=1` (`LDR <= 1800`) while keeping KY-032 clear (`IR=0`). Observe for `>= 10 s`. | `STATE=IDLE`, `DARK=1`, `IR=0`, `LAMP=0`. Load remains **OFF** with no false triggers. | Verified under **Ambient Darkness** (`DARK=1`) with clear IR (`IR=0`); load remained **OFF** (`STATE_IDLE`) with no false triggers. | **PASS** |
| **T2** | **Dark + Obstacle Presence energizes load** | While `DARK=1`, place hand/object in front of KY-032 for `>= 0.5 s`, then remove it. | **Qualified Trigger Event** transitions `STATE_IDLE -> STATE_LIGHT_ON`; `LAMP=1`; `HOLD` starts at `15 s` and counts down. | Confirmed **Qualified Trigger Event** energized the low-voltage load (`STATE_LIGHT_ON`, `LAMP=1`) and initiated the `15 s` **Hold Duration** countdown. | **PASS** |
| **T3** | **Bright + Obstacle Presence leaves load off** | Turn room lights on so `DARK=0` (`LDR > 2050`). Place hand/object in front of KY-032 (`IR=1`) for `>= 2 s`. | `STATE=IDLE`, `DARK=0`, `IR=1`, `LAMP=0`. Load stays **OFF**. | Verified under bright room lighting (`DARK=0`) with **Obstacle Presence** (`IR=1`); load remained **OFF** (`STATE_IDLE`). | **PASS** |
| **T4** | **Continued Obstacle Presence refreshes Hold Duration** | Trigger `STATE_LIGHT_ON` in dark (**T2**). Wait `~8–10 s` (so `HOLD` drops to `~5–7 s`), then present hand to KY-032 for `>= 0.5 s` and remove it. Time total duration until lamp turns off. | `HOLD` resets back to `15 s` on confirmed **Obstacle Presence**; lamp turns off `~15 s` after presence clears (total on-time `~23–25 s`). | Confirmed **Obstacle Presence** during `STATE_LIGHT_ON` refreshed **Hold Duration** back to `15 s`; load stayed energized and turned off only after the refreshed `15 s` elapsed. | **PASS** |
| **T5** | **Light Lockout prevents early shutoff from lamp reflection** | Trigger `STATE_LIGHT_ON` in dark with the low-voltage lamp illuminating the KY-018 LDR (or shine the lamp directly onto the LDR while `STATE_LIGHT_ON`). Keep IR clear. | **Light Lockout** suspends **Ambient Darkness** evaluation while `LAMP=1`; load stays **ON** for the full `15 s` **Hold Duration** without premature shutoff. | Confirmed reflected lamp light on KY-018 did not cause early shutoff; **Light Lockout** held the load **ON** for the full `15 s` **Hold Duration**. | **PASS** |
| **T6** | **Post-timeout optical settle & re-trigger** | Let **T5** time out completely (`HOLD -> 0`). Observe transition through `STATE_OPTICAL_SETTLE` (`1 s`, `LAMP=0`) back to `STATE_IDLE`. Immediately after `>= 1 s`, present hand to KY-032 in dark again. | `STATE_LIGHT_ON -> STATE_OPTICAL_SETTLE` (`1 s`) `-> STATE_IDLE`; new **Qualified Trigger Event** cleanly re-energizes the load (`LAMP=1`). | Confirmed load de-energized at timeout, completed the `1 s` `STATE_OPTICAL_SETTLE` period, resumed `STATE_IDLE`, and re-triggered cleanly on the next **Qualified Trigger Event**. | **PASS** |
| **T7** | **NETPIE Freeboard & Remote Override (End-to-End)** | With ESP32-S3 connected to NETPIE Freeboard: click `ON`, then `OFF`, then `AUTO` on the Remote Override pane while watching the physical lamp and dashboard widgets. | `ON` forces `STATE=REMOTE_OVERRIDE`, `OV=ON`, `LAMP=1`; `OFF` forces `OV=OFF`, `LAMP=0`; `AUTO` returns to `STATE_IDLE` (`OV=AUTO`) and normal sensor operation. | Confirmed live telemetry updates on NETPIE Freeboard (`Dashboard_screenshot.jpg`) and responsive **Remote Override** (`ON`, `OFF`, `AUTO`) controlling the physical low-voltage load end-to-end. | **PASS** |

---

## 5. Supporting Evidence References

- **Real-module calibration measurements & raw `USART2` logs:** Recorded in [docs/calibration-guide.md](calibration-guide.md) (Issue #6).
- **Live NETPIE 2020 Freeboard dashboard verification:** Recorded in [Dashboard_screenshot.jpg](../Dashboard_screenshot.jpg) and [dashboard-config.json](../dashboard-config.json) (Issue #15).
- **Automated host verification:** Both `test_smart_light_controller` and `test_esp32_bridge_protocol` passed via `make -C tests test`.

---

## 6. Observed Limitations

- **Low-voltage prototype boundary:** Demonstrated strictly on the approved low-voltage illumination load; mains AC switching is intentionally out of scope.
- **KY-032 IR detection geometry:** Detection range and angle depend on object reflectivity and the onboard potentiometer setting on the KY-032 module.
- **Ambient lighting calibration:** `LDR_DARK_THRESHOLD = 1800U` (`LDR_HYSTERESIS = 250U`) is tuned for the tested indoor environment and may require re-calibration via [docs/calibration-guide.md](calibration-guide.md) if installed in a significantly brighter or darker hallway.
- **Cloud telemetry latency:** NETPIE Freeboard telemetry updates every `~0.5–1 s` (or immediately on state change) depending on Wi-Fi/MQTT conditions; local STM32 automatic control remains independent of Wi-Fi connectivity.
