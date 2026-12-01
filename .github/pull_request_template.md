## 📌 Summary of Changes
<!-- Provide a clear and concise summary of the changes proposed in this Pull Request -->
- 

## 🔗 Linked Issue
<!-- Use "Closes #<issue>" when this PR fully implements an issue -->
Closes #

## 🔌 Hardware & Pinout Updates
<!-- Check the appropriate box. If pins or wiring were modified, describe below -->
- [ ] No pinout or wiring changes
- [ ] Pinout or wiring updated (Details: _____________________)

## 🧪 Hardware Bench Evidence
<!-- Required when hardware, pinout, power, or wiring is changed or confirmed. Remove when not applicable. -->

- **Test date:**
- **Tester:**
- **Independent verifier:**
- **Low-voltage load and supply:**
- **Known limitations:**

| STM32-facing signal | Test state / condition | Module supply | Measured voltage | Expected polarity / range | Pass? |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `PA0` / KY-018 `S` | | | | 0–3.3 V analog | [ ] |
| `PA1` / KY-032 `OUT` | Clear | | | HIGH, no more than 3.3 V | [ ] |
| `PA1` / KY-032 `OUT` | Obstacle Presence | | | LOW | [ ] |
| `PA4` / KY-019 `IN` | Relay de-energized | | | LOW | [ ] |
| `PA4` / KY-019 `IN` | Relay energized | | | 3.3 V HIGH | [ ] |

- [ ] KY-032 `EN` jumper was installed and the `EN` pin was left unconnected.
- [ ] Relay remained de-energized during reset, programming, and initialization.
- [ ] Relay/load testing used only the documented low-voltage supply; no mains load was connected.

## 🔍 Pre-Merge Checklist
- [ ] All code modifications reside strictly inside `/* USER CODE BEGIN ... */` and `/* USER CODE END ... */` blocks in `main.c` (preserving CubeMX code regeneration safety).
- [ ] No binary or build artifacts are committed (`Debug/`, `Release/`, `*.elf`, `*.hex`, `*.o`, `*.bin`).
- [ ] Tested and verified on target hardware (NUCLEO-F411RE) or logic simulation.
- [ ] GitHub Actions CI workflow (`PR Check / verify`) passes successfully.
- [ ] Received review and approval from at least one teammate.
