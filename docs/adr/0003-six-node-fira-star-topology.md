# ADR-0003: Six-Node FiRa One-to-Many DS-TWR Star Topology

- **Status:** Accepted (Phase 3 Baseline) — Target topology superseded by [ADR-0005](0005-six-node-15-pair-uwb-mesh.md) pending 15-pair HIL acceptance
- **Date:** 2026-10-07
- **Decision Drivers:** Deterministic ranging cadence, airtime efficiency, reliable collision control on six wearable nodes.

## Context

In Phase 1, the prototype attempted a centralized sequential 15-pair full mesh where Pelvis commanded one pair at a time, waited for result collection, and moved to the next pair. Missing replies stalled the coordinator for up to ~41 ms per pair, reducing full-matrix refresh rate to roughly ~1.2 Hz while generating frequent blocking timeouts.

## Decision

Adopt a **FiRa Consortium One-to-Many DS-TWR Star Topology** (Session ID `42`, Channel `9`, BPRF/SP1, `block_duration_ms = 200` for **5 Hz** block cadence, `round_duration_slots = 25`, `slot_duration_rstu = 2400` initially):

- **Pelvis (`0x0001`)** acts as the single Controller / Initiator (coordinator).
- **Five limb nodes** act as Controlees / Responders in assigned time slots:
  - Slot 1: Head (`0x0002`)
  - Slot 2: Left Wrist (`0x0003`)
  - Slot 3: Right Wrist (`0x0004`)
  - Slot 4: Left Ankle (`0x0005`)
  - Slot 5: Right Ankle (`0x0006`)
- Pelvis packages all five pair distances, statuses, and presence/validity flags into a single `COMP971_TELEMETRY_STAR_RANGES` (`0x07`) notification per block and forwards it over BLE to the gateway.
- Each wearable sends its own 60 Hz IMU stream directly to the gateway over BLE rather than relaying IMU data over UWB.

## Consequences

- **Positive:** All five body-to-pelvis distances complete inside a single deterministic 50 ms active round (5 Hz steady rate), dramatically reducing timeouts and coordinator blocking. Preserves headroom within each 200 ms block to widen `slot_duration_rstu` (e.g., to `3600` = 3.0 ms under `D-03`).
- **Negative / Risks:** Captures 5 star edges (pelvis-to-limb) rather than all 15 limb-to-limb distances; Pelvis is a single coordinator point of failure (mitigated by `D-04` soft recovery before reset). Limb-to-limb distance inference depends on downstream kinematic fusion models.

## Alternatives Rejected

- **Sequential 15-pair mesh (Phase 1):** ~1.2 Hz refresh with high timeout sensitivity and poor scalability.
- **Relaying IMU data over UWB:** Wastes scarce UWB airtime and competes directly with DS-TWR ranging slots.
