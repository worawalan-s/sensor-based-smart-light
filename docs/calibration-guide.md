# Sensor Calibration Report & Procedure (Issue #6)

This document records the real-module measurements captured on the **NUCLEO-F411RE** with the installed **KY-018 (LDR)**, **KY-032 (IR)**, **KY-019 (Relay)**, and low-voltage lamp, along with the resulting operating values applied in `Core/Src/main.c` and the reproducible calibration procedure.

---

## 1. Recorded Hardware Observations

Measurements were captured over `USART2` (ST-LINK VCP at `115200` baud, `8N1`) using `CALIBRATION_TELEMETRY_ENABLED` (`1U`). On this KY-018 voltage-divider polarity (`LDR_DARK_WHEN_ADC_ABOVE = 0U`), **lower ADC counts indicate darker conditions** and **higher ADC counts indicate brighter conditions**.

| Condition | `RAW` min | `RAW` typical | `RAW` max | `FILT` range | Observed behavior |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **Bright (ambient room lights ON, `LAMP=0`)** | `3116` | `~3175` | `3494` | `3126–3459` | `DARK=0`; direct strong illumination saturates at `4092–4095`. |
| **Dark (ambient lights OFF, `LAMP=0`)** | `330` | `~343` | `364` | `329–350` | `DARK=1` stably with zero false clears. |
| **Light-off transition (bright → dark)** | `440` | — | `2703` | `462–3317` | Smooth monotonic decay through the `1500–2500` band without oscillation. |
| **Lamp-reflection (`STATE=LIGHT_ON`, `LAMP=1` in dark)** | `345` | `~348` | `421` | `362` (frozen) | Initial `421 -> 405 -> 354` reflection spike settles to `345–355` within `500 ms`; **Light Lockout** suspends Ambient Darkness evaluation while `LAMP=1`. |
| **Post-off optical settle (`STATE=OPTICAL_SETTLE`, `LAMP=0`)** | `344` | `~346` | `351` | `362 -> 344` | `RAW` returns to the dark baseline (`344–347`) in `< 100 ms` after `LAMP` turns off (`t=1147426` → `t=1147526`). |
| **IR obstacle sensor (`KY-032`, `PA1`)** | — | — | — | — | Occasional single-poll `IR=1` glitches observed in idle (`t=850414`, `855414`, `863164`, `1063914`); rejected by debounce. |

---

## 2. Calibrated Operating Values (`Core/Src/main.c`)

| Parameter | Symbol | Value | Justification |
| :--- | :--- | :--- | :--- |
| **LDR polarity** | `LDR_DARK_WHEN_ADC_ABOVE` | `0U` | Lower ADC = darker (`~343` dark vs `~3175` bright). |
| **Ambient Darkness threshold** | `LDR_DARK_THRESHOLD` | `1800U` | Positioned in the wide gap between dark (`330–364`) and bright (`3116–3494`), giving `> 1400` counts margin above dark and `> 1300` counts margin below bright room lighting. |
| **Hysteresis band** | `LDR_HYSTERESIS` | `250U` | Once `DARK=1` (`FILT <= 1800`), illuminance must rise above `2050` (`1800 + 250`) to clear `DARK=0`, preventing chatter near the threshold. |
| **ADC oversampling** | `LDR_SAMPLE_COUNT` | `4U` | Averages 4 conversions per 50 ms poll to suppress single-conversion ADC noise. |
| **Sensor / FSM poll interval** | `SENSOR_POLL_INTERVAL_MS` | `50U` (`50 ms`) | Non-blocking `HAL_GetTick()` polling cadence for LDR evaluation and FSM step updates. |
| **IR poll interval** | `IR_POLL_INTERVAL_MS` | `10U` (`10 ms`) | Fast non-blocking `ObstaclePresence_Update()` sampling cadence on `PA1` (active-LOW) to track KY-032 presence reliably. |
| **IR confidence filter** | `IR_CONFIDENCE_MAX` / `IR_CONFIDENCE_ON_THRESHOLD` | `20U` / `6U` | Saturating confidence counter (`+3` on active-LOW up to `20`, `-1` on HIGH; asserts Obstacle Presence at `>= 6`, clears at `0`) so brief KY-032 carrier/comparator dropouts do not break Obstacle Presence. |
| **Qualified Trigger Event debounce** | `TRIGGER_ON_DEBOUNCE_COUNT` | `2U` (`100 ms`) | Requires 2 consecutive 50 ms polls of simultaneous `DARK=1` and `IR=1` before energizing the load, rejecting single-poll `IR=1` glitches. |
| **Obstacle Presence refresh debounce** | `OBSTACLE_PRESENCE_ASSERT_DEBOUNCE_COUNT` | `4U` (`200 ms`) | Requires 4 consecutive 50 ms `IR=1` polls to refresh Hold Duration during `STATE_LIGHT_ON`, ignoring brief noise flickers. |
| **Hold Duration** | `HOLD_DURATION_MS` | `15000U` (`15 s`) | Confirmed in log (`t=1132220` to `t=1147426` with last refresh around `t=1132426`). |
| **Optical settle duration** | `OPTICAL_SETTLE_DURATION_MS` | `1000U` (`1 s`) | Measured LDR recovery after `LAMP=0` is `< 100 ms` (and relay blanking is `200 ms`); `1000 ms` provides a `> 10×` margin over LDR decay and `5×` over relay blanking before resuming `STATE_IDLE`. |
| **Relay switch blanking** | `RELAY_SWITCH_BLANKING_MS` | `200U` (`200 ms`) | Post-switch polling pause while de-energized to avoid relay switching transients. |

> **EMA smoothing (`AmbientDarkness_IsObserved()`):** In addition to the `#define` constants above, `AmbientDarkness_IsObserved()` applies a `3:1` exponential moving average (`(3 * prev + raw) / 4`) to `g_ldr_filtered_adc` before threshold comparison, and `AmbientDarkness_ResetFilter()` clears the filter state when the illumination load turns off.

---

## 3. Reproducible Calibration Procedure

Any teammate can verify or re-calibrate these values on the **NUCLEO-F411RE**:

1. In `Core/Src/main.c`, set `CALIBRATION_TELEMETRY_ENABLED` to `1U`.
2. Build and flash the firmware in **STM32CubeIDE**.
3. Open the **STMicroelectronics STLink Virtual COM Port** (`USART2`) at **115200 baud, 8N1**.
4. Record `CAL,t=...,STATE=...,RAW=...,ADC_OK=...,FILT=...,DARK=...,IR=...,LAMP=...` lines across:
   - **Bright** (`LAMP=0`, room lights ON)
   - **Dark** (`LAMP=0`, target darkness)
   - **Lamp reflection** (`STATE=LIGHT_ON`, `LAMP=1` in dark)
   - **Post-off settle** (`STATE=OPTICAL_SETTLE` → `STATE=IDLE`)
5. Verify `LDR_DARK_THRESHOLD` sits cleanly between dark and bright `RAW`/`FILT` ranges with `LDR_HYSTERESIS` preventing threshold chatter, and `OPTICAL_SETTLE_DURATION_MS` exceeds the observed `LAMP=1 -> 0` decay time.
6. Set `CALIBRATION_TELEMETRY_ENABLED` back to `0U` before final deployment.
