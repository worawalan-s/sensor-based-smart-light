# 3-Person Team Work Plan & Workflow — Smart Touchless Lighting System (Low-Voltage Prototype)

- **GitHub Repository**: [worawalan-s/sensor-based-smart-light](https://github.com/worawalan-s/sensor-based-smart-light)
- **GitHub Issues**: [Issues #1–#7 and #11–#15](https://github.com/worawalan-s/sensor-based-smart-light/issues) contain the current implementation backlog.
- **Reference Documentation**:
  - [README.md](../README.md) — System overview, wiring plan, FSM, and STM32CubeIDE workflow
  - [GLOSSARY.md](../GLOSSARY.md) — Canonical lighting-system vocabulary
  - [ADR 0001](adr/0001-target-nucleo-f411re.md) — NUCLEO-F411RE platform decision
  - [Agent workflow](../AGENTS.md) — Issue-tracker, label, and domain-doc conventions

> **Before starting:** the issue tracker—not this document—is the final record of ownership, status, and native blocking links. The ownership and reviewer assignments below mirror the live backlog.

---

## Team Members and Primary Tracks

| Role | Team member | GitHub | Phase progression |
| :---: | :--- | :--- | :--- |
| **`A`** | Sininant Wiriyakulnant | [`@sininant`](https://github.com/sininant) | **P1** Hardware contract (#1) → **P2** CI quality gate (#11) → **P3** Hold Duration (#4) → **P5** STM32 UART & Remote Override (#13) |
| **`B`** | Worawalan Samai | [`@worawalan-s`](https://github.com/worawalan-s) | **P2** Safe-off baseline (#2) → **P3** Light Lockout (#5) → **P4** Documentation (#12) → **P5** ESP32-S3 & NETPIE bridge (#14) |
| **`C`** | Jiruchya Niamluang | [`@noeyyneo`](https://github.com/noeyyneo) | **P3** Automatic activation (#3) → **P4** Calibration (#6) → **P5** Freeboard dashboard (#15) → **P6** Acceptance demo (#7) |

---

## 1. Shared Team Checkpoints (`A + B + C`)

### 1.1 Kick-off sync (before Phase 1 — about 30 minutes)

- Read `README.md`, `GLOSSARY.md`, and the NUCLEO-F411RE ADR together.
- Confirm the low-voltage-only test boundary: no mains-connected relay/load testing is part of this project.
- Agree on the evidence required for ticket #1: wiring map, supply voltage, safe 3.3 V STM32-facing signals, logic polarity, and common ground.
- Each member creates one feature branch per assigned issue; no one writes custom firmware outside CubeMX `USER CODE` sections.

### 1.2 Control-behavior sync (after tickets #3 and #4 — about 20 minutes)

- **`C`** demonstrates automatic activation: Ambient Darkness **and** Obstacle Presence turn on the low-voltage load.
- **`A`** demonstrates that continuing Obstacle Presence refreshes the 15-second Hold Duration and that timeout occurs only after presence clears.
- **`B`** reviews the shared behavior before implementing Light Lockout, ensuring the final FSM has a clear handoff from `STATE_LIGHT_ON` to `STATE_OPTICAL_SETTLE`.

### 1.3 Final integration, bench test, and presentation preparation (ticket #7)

- Run the full low-voltage acceptance matrix together: dark/clear, dark/present, bright/present, timer refresh, post-presence timeout, Light Lockout, and post-settle sensing.
- Record calibrated values, pass/fail evidence, and limitations for the final project demonstration.
- Assemble the final presentation evidence: wiring diagram, FSM, calibrated operating values, demonstration photos/video, and each member’s contribution.

---

## 2. Workload Balance Summary (`A`, `B`, `C`)

Each member owns four tickets and reviews four other tickets. The review assignment provides a second pair of eyes at every hardware, firmware, cloud, and documentation handoff.

| Member | Implementation owner | Assigned reviewer | Workload rationale |
| :--- | :--- | :--- | :--- |
| **`A`** | **#1** hardware contract, **#4** Hold Duration, **#11** CI gate, **#13** STM32 UART & Remote Override | **#3**, **#5**, **#7**, **#14** | Owns electrical safety, deterministic timing, automated quality checks, and the STM32 bridge; reviews activation, lockout, final evidence, and the ESP32 bridge. |
| **`B`** | **#2** safe-off baseline, **#5** Light Lockout, **#12** documentation, **#14** ESP32-S3 & NETPIE bridge | **#1**, **#6**, **#11**, **#15** | Owns the reproducible foundation, lockout behavior, final documentation, and cloud bridge; reviews wiring safety, calibration, CI, and dashboard integration. |
| **`C`** | **#3** automatic activation, **#6** calibration, **#7** acceptance demo, **#15** Freeboard dashboard | **#2**, **#4**, **#12**, **#13** | Owns sensor-to-load behavior, measured values, dashboard UX, and final validation; reviews the baseline, timer logic, documentation, and STM32 bridge. |

---

## 3. Phase-by-Phase Owner → Reviewer Pairing

### Phase 1: Hardware safety contract

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#1** | Validate wiring, supply voltages, common ground, pin assignments, logic polarity, and 3.3 V STM32 signal safety. Restrict the prototype to a low-voltage load. | **`A`** | **`B`** | `B` checks that the documented contract is complete enough to configure CubeMX and that no unsafe 5 V GPIO assumption remains. |

> **Early preparation:** `B` may prepare the CubeMX project checklist; `C` may prepare a manual test matrix. Neither begins implementation until the wiring contract is accepted.

### Phase 2: Reproducible baseline and quality gate

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#2** | Generate a buildable NUCLEO-F411RE project whose low-voltage load starts safe-off after reset. | **`B`** | **`C`** | `C` verifies the configured pins match #1 and the baseline is ready for automatic activation. |
| **#11** | Make GitHub Actions fail on genuine firmware syntax/static-analysis errors while retaining binary-artifact checks. | **`A`** | **`B`** | `B` verifies that a deliberately invalid firmware change fails CI, then is reverted. |

> **Parallel work:** #11 starts only after #2 provides generated firmware files, but it can proceed independently of tickets #3–#6.

### Phase 3: Core touchless lighting behavior

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#3** | Activate the load only when Ambient Darkness and Obstacle Presence are both observed, using clearly marked provisional threshold/noise values. | **`C`** | **`A`** | `A` verifies the two-condition gate, sensor polarity, and use of the approved low-voltage load. |
| **#4** | Add a non-blocking, retriggerable 15-second Hold Duration. | **`A`** | **`C`** | `C` verifies refresh timing and that the load turns off only 15 seconds after the final presence refresh. |
| **#5** | Add Light Lockout and `STATE_OPTICAL_SETTLE`; Ambient Darkness is evaluated again only after the lamp is off and settling completes. | **`B`** | **`A`** | `A` verifies the lamp cannot cause early shutoff and that the state transition agrees with #4. |

### Phase 4: Calibration and final documentation

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#6** | Measure the installed modules and finalize the Ambient Darkness threshold, hysteresis/debounce policy, and optical settle period. | **`C`** | **`B`** | `B` verifies values replace #3’s provisional values and boundary behavior is stable. |
| **#12** | Update system documentation with final wiring, FSM, low-voltage boundary, calibration procedure, and operating values. | **`B`** | **`C`** | `C` verifies the documentation reproduces the system that was calibrated in #6. |

### Phase 5: IoT Bridge, NETPIE Cloud & Freeboard UI

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#13** | Implement non-blocking `USART1` ASCII telemetry/command protocol and `STATE_REMOTE_OVERRIDE` + heartbeat fail-safe on STM32. | **`A`** | **`C`** | `C` verifies UART does not block FSM and STM32 clears override back to `AUTO` on disconnect/heartbeat timeout. |
| **#14** | Implement ESP32-S3 `Serial1` ↔ **NETPIE** Wi-Fi/Cloud bridge (publish telemetry, subscribe to Remote Override commands, send `CMD,PING` heartbeat). | **`B`** | **`A`** | `A` verifies reliable bidirectional sync between STM32 UART and NETPIE Cloud, plus `CMD,OV,AUTO` on Wi-Fi/NETPIE loss. |
| **#15** | Design and configure **NETPIE Freeboard** dashboard (FSM state, LDR/IR telemetry, Hold countdown, Remote Override controls). | **`C`** | **`B`** | `B` verifies clear UI/UX layout, live data binding, and responsive Remote Override testing. |

### Phase 6: End-to-end validation and presentation evidence

| Ticket | Scope | Owner | Reviewer | Review focus |
| :--- | :--- | :---: | :---: | :--- |
| **#7** | Run the low-voltage acceptance demonstration (local FSM + NETPIE Freeboard Remote Override) and record evidence for all specified states and timing behavior. | **`C`** | **`A`** | `A` verifies the result covers the calibrated threshold boundary, Hold Duration, Light Lockout, optical settling, Cloud/Freeboard integration, and CI status. |

> **Course Submission Deliverables Reminder:** Submit weekly 1-paragraph progress reports on MCV, prepare the 4-minute live demonstration, and submit the final report (at least 4 pages, with each member documenting their role and responsibility in at least 1 page) alongside the repository archive/link.

---

## 4. Workflow & Dependency Graph

```mermaid
flowchart LR
    subgraph P1["Phase 1: Hardware Safety"]
        T1["#1 Hardware Interface<br/>(A → B)"]
    end

    subgraph P2["Phase 2: Baseline & CI"]
        T2["#2 Safe-off Baseline<br/>(B → C)"]
        T11["#11 CI Quality Gate<br/>(A → B)"]
    end

    subgraph P3["Phase 3: Core Lighting Behavior"]
        T3["#3 Automatic Activation<br/>(C → A)"]
        T4["#4 Hold Duration<br/>(A → C)"]
        T5["#5 Light Lockout & Settle<br/>(B → A)"]
    end

    subgraph P4["Phase 4: Calibration & Documentation"]
        T6["#6 Calibration<br/>(C → B)"]
        T12["#12 Final Documentation<br/>(B → C)"]
    end

    subgraph P5["Phase 5: IoT Bridge, NETPIE & UI"]
        T13["#13 STM32 UART & Override<br/>(A → C)"]
        T14["#14 ESP32-S3 ↔ NETPIE<br/>(B → A)"]
        T15["#15 NETPIE Freeboard UI<br/>(C → B)"]
    end

    subgraph P6["Phase 6: Final Validation"]
        T7["#7 Acceptance Demo<br/>(C → A)"]
    end

    T1 --> T2
    T2 --> T3
    T2 --> T11
    T3 --> T4
    T4 --> T5
    T5 --> T6
    T5 --> T13
    T13 --> T14
    T14 --> T15
    T6 --> T12
    T6 --> T7
    T11 --> T7
    T12 --> T7
    T15 --> T7
```

---

## 5. Git & Collaboration Rules (Conflict Prevention)

1. **One branch per issue.** Create a branch from updated `main`, for example `codex/issue-4-hold-duration`. Open a pull request that closes its issue and requests review from the assigned reviewer.
2. **Use the handoff rule.** Do not start a blocked ticket until its upstream ticket is merged and its reviewer has accepted the stated deliverable.
3. **Keep CubeMX regeneration safe.** Write custom firmware only within `/* USER CODE BEGIN ... */` and `/* USER CODE END ... */` blocks. Never edit generated regions unless the team explicitly agrees to regenerate and re-check them.
4. **Keep the repository clean.** Do not commit `Debug/`, `Release/`, `.elf`, `.hex`, `.bin`, object files, or other build outputs.
5. **Record evidence in every pull request.** Include `Closes #<issue-number>`, the hardware/test evidence relevant to the ticket, and any calibration values or known limitation.
6. **Check before review.** Run the relevant local build/test before opening a pull request; GitHub Actions must pass before merging.
