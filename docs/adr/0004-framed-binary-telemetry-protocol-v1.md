# ADR-0004: Framed Binary Telemetry Protocol v1 and Exact Integer 60 Hz Causal Alignment

- **Status:** Accepted
- **Date:** 2026-10-12
- **Decision Drivers:** Zero silent data loss, ABI stability across C/Python boundaries, drift-free causal alignment for motion forecasting.

## Context

Text-based serial output wastes bandwidth, risks parsing ambiguity, and hides dropped samples or malformed frames. Likewise, aligning 60 Hz IMU streams with 5 Hz UWB ranging using floating-point step increments introduces cumulative microsecond rounding drift over 30-minute captures, while holding stale UWB ranges across coordinator reboots leaks invalid state into ML datasets.

## Decision

1. **Framed Binary Wire Protocol v1 (`0xC9 0x71`):**
   - Defined in [`comp971_telemetry_protocol.h`](../../firmware/qorvo_qm33_motion_node/include/comp971_telemetry_protocol.h).
   - Little-endian packed structs with compile-time `_Static_assert` checks locking wire sizes and offsets (22-byte IMU sample, 8-byte header + up to 9 samples = 206-byte max batch, 32-byte star ranges, 52-byte node status, 56-byte stall snapshot).
   - Distinct message types: `0x01` IMU batch, `0x02` clock status, `0x03` UWB range, `0x04` node status, `0x05` UWB diagnostic, `0x06` stall snapshot, `0x07` star ranges.
   - Explicit loss and health counters at every hop (wearable queue drops, BLE notify failures, UWB status codes, gateway bad packets, sequence gaps, USB queue drops).
2. **Exact Integer 60 Hz Causal Alignment (Step 28B):**
   - Wearable IMU pacing derives exact sample ticks from integer RTC math (`32768 / (33 × 60)` ticks/sample).
   - Offline Step 28B alignment (`tools/prepare_step28b_dataset.py`) snaps IMU and UWB onto an exact integer 60 Hz grid (**0.0 ppm cumulative drift** over 1,800 s).
   - Alignment is strictly causal (zero future-leakage), preserves validity flags and measurement age for held UWB values, and **explicitly invalidates all five UWB cache entries across Pelvis coordinator reboot boundaries**.

## Consequences

- **Positive:** Lossless, auditable, compact binary archives; silent struct drift caught at compile time in C; 107,999-frame Step 28B dataset verified drift-free.
- **Negative / Risks:** Wire definitions are currently mirrored across wearable C, gateway C, JSON config, and Python decoders (tracked for cross-language CI contract tests under `E-02`). Legacy prose in `docs/00`, `docs/02`, and `config/ble_uwb_telemetry_v1.json` still describes earlier 3-sample / 74-byte batches (`D-08`).

## Alternatives Rejected

- **Human-readable CSV/JSON over USB serial:** High overhead, fragile resync, and harder to maintain exact raw fidelity at 6 nodes × 60 Hz.
- **Interpolating or smoothing UWB inside firmware:** Masks radio failures and introduces non-causal delay incompatible with the ~150 ms forecasting target.
