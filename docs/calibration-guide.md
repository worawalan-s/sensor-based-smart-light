# Sensor Calibration Guide for Testing (Issue #6)

Follow these steps in order to measure the real LDR (`KY-018`), IR sensor (`KY-032`), and lamp reflection on the **NUCLEO-F411RE**. You do **not** need to edit any code—just flash, open the serial monitor, run the 5 short tests, and send back the results.

---

## Step 1: Connect and Flash the Board

1. Make sure the **KY-018 (LDR)**, **KY-032 (IR)**, **KY-019 (Relay)**, and the **low-voltage lamp/LED** are wired according to [README.md](../README.md) and placed in their real testing positions (so the lamp's light can reflect onto the LDR the same way it will in the demo).
2. Plug the **NUCLEO-F411RE** into your computer with the USB cable.
3. Open **STM32CubeIDE**, open this project, and click **Run** (or **Debug**) to build and flash the firmware onto the board.
   *(The firmware already has `CALIBRATION_TELEMETRY_ENABLED` turned ON.)*

---

## Step 2: Open the Serial Monitor

1. Open any serial terminal (for example: **STM32CubeIDE Console**, **PuTTY**, **Tera Term**, or **Arduino Serial Monitor**).
2. Select the **STMicroelectronics STLink Virtual COM Port** (`COMx` on Windows).
3. Set the connection settings to:
   - **Baud rate:** `115200`
   - **Data bits:** `8`, **Parity:** `None`, **Stop bits:** `1` (`8N1`)
4. You should immediately see lines printing every fraction of a second, like this:

```text
CAL,t=1250,STATE=IDLE,RAW=2850,ADC_OK=1,FILT=2845,DARK=0,IR=0,LAMP=0
```

### What each number means
- **`RAW`**: Live light sensor reading (`0` to `4095`). **Lower = darker**, **Higher = brighter**.
- **`FILT`**: Smoothed light sensor reading used by the controller.
- **`DARK`**: `1` = controller thinks it is dark, `0` = bright.
- **`IR`**: `1` = obstacle/hand detected in front of IR sensor, `0` = clear.
- **`LAMP`**: `1` = lamp is ON, `0` = lamp is OFF.
- **`STATE`**: `IDLE`, `LIGHT_ON`, or `OPTICAL_SETTLE`.

---

## Step 3: Run the 5 Short Tests

For each test, wait **5–10 seconds** so the readings settle, then copy a few lines (or write down the lowest and highest `RAW` numbers you see).

### Test A — Bright Room (normal lights ON)
1. Turn ON the normal room/hallway lights.
2. Keep your hand **away** from the IR sensor (`IR=0`).
3. Make sure the lamp is OFF (`LAMP=0`).
4. Watch `RAW` and `FILT` for ~5 seconds and record them.

### Test B — Dark Room (lights OFF)
1. Turn OFF the room lights (or shade the setup to the darkness level where the lamp *should* turn on).
2. Keep your hand **away** from the IR sensor (`IR=0`).
3. If the lamp is ON, wait 15 seconds for it to turn OFF (`LAMP=0`, `STATE=IDLE`).
4. Watch `RAW` and `FILT` for ~5 seconds and record them.

### Test C — Dim / In-Between Light (Threshold Boundary)
1. Adjust the lighting (or partially shade the LDR) to the **borderline brightness** where you think the lamp should just barely start turning ON.
2. Keep `IR=0`, `LAMP=0`.
3. Watch `RAW`, `FILT`, and `DARK` for ~10 seconds:
   - Record the `RAW` value when it is **just bright enough** to stay off.
   - Record the `RAW` value when it is **just dark enough** to turn on.
   - Note whether `DARK` flickers back and forth (`0 <-> 1`).

### Test D — Lamp Reflection (Lamp ON in the Dark)
1. In the **dark** condition (Test B), wave or hold your hand in front of the IR sensor (`IR=1`) until the lamp turns **ON** (`STATE=LIGHT_ON`, `LAMP=1`).
2. Move your hand **away** (`IR=0`) while the lamp stays ON.
3. Watch `RAW` while `LAMP=1` and record its min/typical/max values.
   *(This shows how much the lamp's own light reflects onto the LDR.)*

### Test E — Lamp Turn-Off & Settle Time
1. Keep watching the serial monitor right as the 15-second timer finishes and `LAMP` switches from `1` to `0` (`STATE=OPTICAL_SETTLE` → `STATE=IDLE`).
2. **Copy and paste all serial lines** from ~1 second before `LAMP` turns `0` until ~2 seconds after `STATE=IDLE` resumes.
   *(Using the `t=` timestamps in those lines, we can see the exact millisecond the lamp turns off and how many milliseconds it takes for `RAW` to return to the dark value from Test B.)*

---

## Step 4: Fill This In and Send It Back

You can either paste the copied serial log lines for Tests A–E, or fill in this table:

| Test | `RAW` lowest | `RAW` typical | `RAW` highest | `FILT` typical | Any flickering or notes? |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **A. Bright** (`LAMP=0`) | | | | | |
| **B. Dark** (`LAMP=0`) | | | | | |
| **C. Dim / Borderline** (`LAMP=0`) | | | | | |
| **D. Lamp ON in Dark** (`LAMP=1`) | | | | | |

- **IR sensor (`KY-032`) check:** Roughly how far away does it detect a hand, and does it ever flicker `IR=1` when nothing is there? `___`
- **Test E pasted log lines (around `LAMP=1` → `LAMP=0`):**
  ```text
  (paste serial lines here)
  ```
