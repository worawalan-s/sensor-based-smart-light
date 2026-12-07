# Low-Voltage End-to-End Acceptance Demonstration (Issue #7)

This document defines the repeatable low-voltage black-box acceptance test procedure and records the team-witnessed pass/fail verification results for the completed **Smart Touchless Hallway Lighting System** (`NUCLEO-F411RE` + `KY-018` LDR + `KY-032` IR + `KY-019` Relay + approved external low-voltage LED load + `ESP32-S3` NETPIE 2020 Freeboard bridge).

---

## 1. Test-Run Record, Environment & Safety Boundary

- **Test date:** `2026-12-07`
- **Firmware commit:** `7fdf70e` (`main` after PR #27)
- **Witnessed and accepted by:** `@noeyyneo` (Jiruchya Niamluang), `@worawalan-s` (Worawalan Samai), `@sininant` (Sininant Wiriyakulnant)
- **Safety boundary:** Uses **only an approved low-voltage LED load** switched through the KY-019 relay contacts. No mains AC voltage was connected at any point.
- **Controller:** `STM32 NUCLEO-F411RE` running the calibrated firmware in `Core/Src/main.c`.
- **Sensors, relay & external low-voltage load:**
  - `KY-018` photoresistor module on `PA0` (`ADC1_IN0`, active-LOW darkness polarity: lower ADC counts = darker).
  - `KY-032` active infrared obstacle sensor on `PA1` (active-LOW = **Obstacle Presence**).
  - `KY-019` relay module controlled by `PA4`; onboard `LD2` on `PA5` mirrors the relay command.
  - **External low-voltage LED circuit:** Bare `5 mm` LED in series with a `220 Ω` current-limiting resistor powered by a `5 V` DC low-voltage supply, switched through the `KY-019` normally-open relay path (`5 V` supply `+` → `KY-019 COM`; `KY-019 NO` → `220 Ω` resistor → `5 mm` LED anode `+`; LED cathode `-` → `5 V` supply return `-`; `NC` unconnected).
- **Cloud bridge & dashboard:** `ESP32-S3-N16R8` connected via `USART1` (`PA9`/`PA10`, `115200 8N1`) to NETPIE 2020 (`smart-light-esp32`) and the Freeboard dashboard (`dashboard-config.json`).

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

## 4. Physical Bench Acceptance Test Matrix (External 5 mm LED Load)

This acceptance run was performed as a **black-box hardware test** with the bare `5 mm` LED + `220 Ω` resistor + `5 V` supply wired through `KY-019` `COM`/`NO`, witnessed and accepted by all three team members on `2026-12-07`.

| ID | Acceptance Criterion | Procedure | Expected Result | Observed Result (External 5 mm LED & Dashboard) | Status |
| :--- | :--- | :--- | :--- | :--- | :---: |
| **T0** | **Approved low-voltage load only** | Inspect bench wiring (`5 V` supply + `220 Ω` resistor + bare `5 mm` LED via `KY-019` `COM`/`NO`; no mains AC). Press NUCLEO reset and observe initial load state. | No mains AC connected; relay stays open and external LED starts **OFF** (`STATE_IDLE`, `LAMP=0`). | External `5 mm` LED + `220 Ω` resistor on `5 V` through `KY-019` `COM`/`NO` confirmed with no mains AC; after NUCLEO reset, relay remained open and external LED stayed **OFF** (`LD2` OFF). | **PASS** |
| **T1** | **Dark + clear obstacle leaves load off** | Establish **Ambient Darkness** (room lights off / KY-018 shielded) while keeping KY-032 clear. Observe for `>= 10 s`. | External LED remains **OFF** (`STATE_IDLE`) with no false triggers. | Under **Ambient Darkness** with KY-032 clear, the external `5 mm` LED stayed **OFF** continuously for `>= 10 s` with no false triggers. | **PASS** |
| **T2** | **Dark + Obstacle Presence energizes load** | While dark, place hand/object in front of KY-032 for `>= 0.5 s`, then remove it. | **Qualified Trigger Event** energizes relay (`STATE_LIGHT_ON`); external LED turns **ON** and `15 s` **Hold Duration** starts. | Placing a hand in front of KY-032 in the dark closed the `KY-019` relay and turned the external `5 mm` LED **ON** (`LD2` mirrored ON). | **PASS** |
| **T3** | **Bright + Obstacle Presence leaves load off** | Wait for **T2**'s `~15 s` **Hold Duration** and `~1 s` `STATE_OPTICAL_SETTLE` to finish (`STATE_IDLE`, external LED **OFF**). Turn room lights on and wait until bright (`DARK=0`), then place hand/object in front of KY-032 for `>= 2 s`. | External LED stays **OFF** (`STATE_IDLE`). | After T2 timed out and returned to idle (external LED **OFF**), room lights were turned on; presenting a hand to KY-032 for `>= 2 s` left the external `5 mm` LED **OFF**. | **PASS** |
| **T4** | **Continued Obstacle Presence refreshes Hold Duration** | Trigger external LED **ON** in dark (**T2**). Wait `~8–10 s`, then present hand to KY-032 again for `>= 0.5 s` and remove it. Observe elapsed time until external LED turns off. | **Hold Duration** refreshes; external LED stays **ON** and turns **OFF** `~15 s` after presence clears (total ON time `~23–25 s`). | Presenting a hand again `~8–10 s` into the hold refreshed **Hold Duration**; the external `5 mm` LED stayed **ON** and turned **OFF** `~15 s` after presence cleared. | **PASS** |
| **T5** | **Light Lockout prevents early shutoff from lamp reflection** | Trigger external LED **ON** in dark with IR clear while the energized external LED illuminates the bench/KY-018 LDR. Observe whether the load holds for the full `15 s` **Hold Duration** without premature shutoff. *(Optional diagnostic: enable `CALIBRATION_TELEMETRY_ENABLED = 1U` to record raw LDR ADC via `USART2` `CAL` telemetry.)* | **Light Lockout** holds the load **ON** for the full `15 s` **Hold Duration** without premature shutoff from lamp illumination. | With IR clear and the energized external `5 mm` LED illuminating the bench/LDR, the external LED stayed **ON** continuously for the full `~15 s` **Hold Duration** with no early shutoff. *(Raw ADC / `CAL` telemetry was not captured in this black-box run.)* | **PASS** |
| **T6** | **Post-timeout optical settle & re-trigger** | Let **T5**'s `~15 s` **Hold Duration** expire so the external LED turns **OFF**, wait through the `~1 s` `STATE_OPTICAL_SETTLE` period, then present a hand to KY-032 in dark again. | External LED turns **OFF**, stays **OFF** through `~1 s` optical settling, and re-energizes cleanly on the next **Qualified Trigger Event**. | After T5 timed out, the external `5 mm` LED turned **OFF**, stayed **OFF** through the `~1 s` optical settling period, and turned **ON** again on the next hand presentation in the dark. | **PASS** |
| **T7** | **NETPIE Freeboard & Remote Override (End-to-End)** | With ESP32-S3 connected to NETPIE Freeboard and external LED wired: click **`ON`**, then **`OFF`**, then **`AUTO`** on the Remote Override pane and observe both the physical external LED and Freeboard status widgets. | `ON` forces external LED **ON** (`REMOTE_OVERRIDE`/`ON`); `OFF` forces external LED **OFF** (`REMOTE_OVERRIDE`/`OFF`); `AUTO` returns to `IDLE`/`AUTO` automatic control. | **`ON`:** external `5 mm` LED turned **ON** and Freeboard showed `REMOTE_OVERRIDE` / `ON` / `Lamp ON`. **`OFF`:** external LED turned **OFF** and Freeboard showed `REMOTE_OVERRIDE` / `OFF` / `Lamp OFF`. **`AUTO`:** external LED returned to automatic control (**OFF** in idle) and Freeboard showed `IDLE` / `AUTO` / `Lamp OFF`. | **PASS** |

---

## 5. Supporting Baseline References

- **Prior sensor calibration measurements (`USART2` `CAL` logs):** [docs/calibration-guide.md](calibration-guide.md) (Issue #6)
- **Baseline Freeboard dashboard layout (`AUTO`/`IDLE` capture from Issue #15 — does not show the T7 `ON -> OFF -> AUTO` sequence):** [dashboard-config.json](../dashboard-config.json) & [Dashboard_screenshot.jpg](../Dashboard_screenshot.jpg)
- **Automated host verification:** Both `test_smart_light_controller` and `test_esp32_bridge_protocol` passed via `make -C tests test`.

---

## 6. Observed Limitations

- **Low-voltage prototype boundary:** Demonstrated strictly on a bare `5 mm` LED + `220 Ω` resistor on a `5 V` DC supply through `KY-019` `COM`/`NO`; mains AC switching is intentionally out of scope.
- **KY-032 IR detection geometry:** Detection range and angle depend on object reflectivity and the onboard potentiometer setting on the KY-032 module.
- **Ambient lighting calibration:** `LDR_DARK_THRESHOLD = 1800U` (`LDR_HYSTERESIS = 250U`) is tuned for the tested indoor environment and may require re-calibration via [docs/calibration-guide.md](calibration-guide.md) if installed in a significantly brighter or darker hallway.
- **Cloud telemetry latency:** NETPIE Freeboard telemetry updates every `~0.5–1 s` (or immediately on state change) depending on Wi-Fi/MQTT conditions; local STM32 automatic control remains independent of Wi-Fi connectivity.
