# Product North Star — `dwm3001cdk-firmware`

**Document Priority:** Top-level product and architecture anchor. Read before any design, firmware, protocol, or tooling decision.  
**Project:** AUT COMP971 Dissertation — Multimodal Inertial-UWB Fusion for Real-Time Human Motion Forecasting  
**Repository:** `harmandeeppal/dwm3001cdk-firmware`  
**Status:** Active (updated 28 December 2026)

---

## 1. Product Objective

`dwm3001cdk-firmware` is the self-contained embedded hardware, real-time telemetry, and causal dataset-preparation subsystem for the AUT COMP971 Dissertation on multimodal inertial-UWB human motion forecasting. Its mission is to deliver **trustworthy, synchronized, raw, and loss-accounted wearable sensor data** from six body-worn nodes to a host PC so downstream machine learning models can forecast human motion accurately within a ~150 ms prediction horizon.

### The Core Problem

Tracking human body motion with wearable inertial measurement units (IMUs) alone suffers from integration drift, sensor bias accumulation, and lack of inter-segment spatial constraints. Adding ultra-wideband (UWB) ranging solves spatial drift by providing direct body-to-body distance measurements, but naive wearable prototypes routinely fail in practice due to:

1. **Silent data loss and uneven timing** across concurrent BLE links and radio time slots.
2. **Protocol drift and unaligned clocks**, causing cumulative timestamp error or accidental future-data leakage when mixing 60 Hz IMU streams with lower-rate UWB ranging.
3. **Unreliable firmware recovery and version skew**, where a single stall or radio timeout locks a node out for seconds or cascades into a coordinator reboot.
4. **Hardware calibration risk**, where improper flashing or runtime flash writes erase irrecoverable factory crystal trim and antenna delay constants stored in board memory.

This repository exists to eliminate those four failure modes with disciplined embedded engineering, transparent diagnostics, and reproducible pipelines.

### What We Are Building

The system consists of three tightly integrated components:

1. **Unified Wearable Node Firmware** (`firmware/qorvo_qm33_motion_node/`) — A single compiled binary built on the official Qorvo QM33 SDK 1.1.1, FreeRTOS, and Nordic SoftDevice S113 running on six Qorvo DWM3001CDK boards (nRF52833 BLE MCU + DW3110 UWB transceiver + external ICM-20948 6-axis IMU). At boot, each board reads its factory read-only `NRF_FICR->DEVICEID` to assign its anatomical identity (Head, Pelvis, Left Wrist, Right Wrist, Left Ankle, Right Ankle), UWB short address (`0x0001`–`0x0006`), BLE advertising name, restart jitter, and FiRa schedule roles (moving from the verified Phase 3 5-link Pelvis star baseline to the target **6-node, 15-pair pairwise UWB mesh** defined in [ADR-0005](adr/0005-six-node-15-pair-uwb-mesh.md)).
2. **Central BLE-to-USB Gateway Firmware** (`firmware/nrf52840_dongle_motion_gateway/`) — Zephyr RTOS firmware on a Nordic nRF52840 USB Dongle that maintains concurrent BLE central connections to all six wearables, enforces required ATT MTU and framing boundaries, tracks packet/sequence loss, and pipes binary framed records (`0xC9 0x71`) over USB CDC ACM to the host PC.
3. **Host Operational, Calibration & Causal Alignment Tooling** (`tools/`, `config/`, `outputs/`) — Safe sector-erase flashing scripts, live multi-node telemetry monitoring, high-throughput raw binary capture, lossless decoding, hardware configuration validation, and the canonical Step 28B causal 60 Hz alignment pipeline that outputs exact integer-grid records carrying explicit measurement validity and age flags.

### Target Users

- **Primary:** The dissertation researcher collecting bench calibration datasets, on-body walking trials, and multi-node soak benchmarks.
- **Secondary:** Embedded engineers or AI coding agents extending firmware reliability, protocol versions, or host diagnostics.
- **Downstream Consumer:** Offline and real-time multimodal human motion forecasting pipelines consuming the validated 60 Hz aligned streams (outside this repository).

### Key Value Proposition

- **Single Source of Truth:** One unified firmware image for all six nodes, paired with explicit configuration hashes and permanent J-Link serial identity binding.
- **Safety First:** Runtime flash writes are blocked in software (`comp971_qflash_ram_guard.c`), and flashing workflows enforce `--sectorerase` only to protect factory calibration sectors 126–127 (`0x0007E000`–`0x0007FFFF`) and UICR.
- **Honest Telemetry:** Raw sensor streams are preserved without hidden smoothing; every dropped sample, BLE failure, radio timeout, and recovery attempt is explicitly counted and transmitted.
- **Causal & Drift-Free Alignment:** Integer-grid indexing eliminates cumulative rounding drift (0.0 ppm over 1,800 s in Step 28B validation), and coordinator reboot boundaries invalidate cached UWB values so stale ranges never masquerade as fresh observations.

### Explicit Non-Goals (Out of Scope)

To prevent scope creep and keep this repository focused, reliable, and auditable, the following are explicitly **out of scope**:

- **No ML model training, inference engines, or visualization apps** inside this repository (downstream consumers ingest the exported datasets or binary stream).
- **No consumer mobile apps, cloud backends, accounts, or web dashboards.**
- **No magnetometer usage or absolute room compass heading.** Only 6-axis accelerometer and gyroscope data are acquired; UWB provides relative geometry, not room orientation.
- **No silent filtering or smoothing inside firmware or raw capture tools.** Raw values, validity flags, and measurement ages must remain intact during acquisition.
- **No custom non-FiRa UWB RF MAC protocol** replacing the official Qorvo QM33 stack for production ranging.
- **No destructive `--chiperase` flashing or unguarded NVMC/OTP writes.**
- **No premature distributed microservices or heavy runtime plugin frameworks** on resource-constrained microcontrollers.

---

## 2. Strategic Direction

### Completed Foundation (Phases 1–3)

- **Phase 1 — Prototype & Feasibility (Sep 2026):** Legacy Zephyr DW3000 driver and sequential 15-pair mesh (`firmware/archive/`). Proved end-to-end connectivity while exposing blocking timeouts, missing calibration, and transport loss.
- **Phase 2 — Official SDK & Calibrated 2-Node Baseline (1–7 Oct 2026):** Adopted Qorvo QM33 SDK 1.1.1 with the RAM flash guard. Verified 100% steady-state 2-node FiRa ranging, linear calibration (`Measured = 1.0486 × True − 2.16 cm`, residual SD 1.17 cm across 30–150 cm), yaw robustness (0°–90°), on-body walking (>99.3% delivery, 2.63 cm inlier SD), and gateway unplug/reconnect recovery.
- **Phase 3 — 6-Node Star Deployment & Step 28B Dataset (8–19 Oct 2026):** Deployed the 1-to-5 FiRa star topology (Pelvis coordinator + 5 limb Controlees, 200 ms blocks at 5 Hz), completed a 30-minute soak (640,924 IMU samples, 8,871 UWB blocks), validated the causal Step 28B 60 Hz dataset (107,999 frames, 0.0 ppm drift), and completed the 16 Oct firmware/scheduling root-cause audit.

### Forward Roadmap (Phases 4–6)

- **Phase 4 — Governance, Firmware Hardening & Clean ARM Build (Current Priority):**
  - Establish durable repository governance (`plan` / `dev` / `main` branching, standards, ADRs, automated CI/CD, and safety guards). *(Completed via PRs #1–#6.)*
  - Resolve verified Oct-16 firmware defects: Controlee recovery counter bug (`D-01`, merged in PR #7), clean-SDK instrumentation globals (`D-10`), `uwb_task` priority and 400 kHz I2C upgrade (`D-02`), slot duration margin (`D-03`, `3600 RSTU` = 3.0 ms), and Pelvis soft recovery prior to hard reset (`D-04`).
  - Prove clean `arm-none-eabi-gcc` `.elf`/`.hex` compilation and nRF52833 flash/RAM headroom offline before flashing hardware.
- **Phase 5 — 15-Pair Pairwise UWB Mesh & Rigorous Offline Simulation:**
  - Transition from the Phase 3 5-link star baseline to the **6-node, 15-pair pairwise UWB network** (`5 + 4 + 3 + 2 + 1 = 15` direct links across 5 staggered One-to-Many FiRa sessions at 4.0 Hz, [ADR-0005](adr/0005-six-node-15-pair-uwb-mesh.md)), preserving zero-reflash gateway compatibility.
  - Validate the pure C11 scheduler and Pelvis-anchored phase-lock controller in a deterministic **6-node discrete-event simulator (`E-08`)** under ±20 ppm clock drift, RF packet loss, BLE jitter, and reboot cascades, feeding simulated `.bin` captures into `decode_gateway_capture.py` → `prepare_step28b_dataset.py`.
  - Complete remaining reliability tooling: cross-language protocol contracts (`E-02`), firmware version/Git-SHA telemetry + SHA-256 release manifests (`E-04`), registry-driven node identity table (`E-05`), and compact CI replay fixture (`E-07`).
- **Phase 6 — Incremental HIL Bring-Up, Fleet Rollout & Scaling:**
  - When physical boards are attached, validate incrementally (2 concurrent sessions → 3 → all 5 sessions / 15 pairs; Plan B single-session role-rotation fallback ready on identical wire contract if needed).
  - Flash one unified, version-stamped release binary across all six boards using `--sectorerase`, pass a 30-minute 6-node soak + Step 28B 15-pair alignment check, and promote `dev` → `main`.
  - Enable repeatable multi-kit provisioning and future protocol v2 improvements (clock-sync epoch mapping, higher ranging cadence) behind versioned contracts and ADRs without breaking v1 capture archives.

### Architectural Direction & Guiding Trade-Offs

When requirements compete, decisions follow this strict priority order:

1. **Hardware & Calibration Safety** — protecting factory Sectors 126–127 and UICR always overrides convenience or speed.
2. **Measurement Correctness, Honesty & Causality** — explicit loss counters, raw preservation, and zero future-leakage always override cosmetic smoothness.
3. **Simplicity & Determinism** — fixed static allocation, bounded loops, single-owner state machines, and official vendor stacks over clever custom abstractions.
4. **Clarity & Single Source of Truth** — one unified binary, one wire contract, and documented ADRs over duplicated tables and implicit folklore.
5. **Measured Performance** — optimize slot durations, I2C speed, or throughput only when backed by captured empirical timing data.
