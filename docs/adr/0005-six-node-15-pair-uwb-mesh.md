# ADR-0005: Six-Node 15-Pair Pairwise UWB Mesh via 5-Session Staggered FiRa One-to-Many

- **Status:** Proposed (pending approval on `plan`)
- **Date:** 2026-12-28
- **Decision Drivers:** Measure all `6 × 5 / 2 = 15` direct body-to-body UWB distances on official Qorvo QM33 SDK 1.1.1 without custom RF MACs, destructive flash changes, or gateway reflashing; verify rigorously offline before hardware plug-in.
- **Supersedes (for target topology):** [ADR-0003](0003-six-node-fira-star-topology.md) (Phase 3 star baseline remains active on physical boards until 15-pair HIL acceptance).

## Context

The dissertation requires all **15 unique unordered body-to-body distances** between the six wearable DWM3001CDK nodes (see [UWB_15_PAIR_MESH_DESIGN.md](../../firmware/qorvo_qm33_motion_node/docs/UWB_15_PAIR_MESH_DESIGN.md)). Phase 1 tried sequential single-pair polling (~1.2 Hz full matrix with ~41 ms stalls), and Phase 3 adopted a 1-to-5 star (ADR-0003) that captures only pelvis-to-limb distances (5 of 15 pairs).

A direct read-only audit of the extracted **Qorvo QM33 SDK 1.1.1** headers (`Libs/uwbstack_libs/delivery/fira/Release/include/uwbstack_bundle/`) established the exact hardware/stack capabilities:

| Feature / API | QM33 SDK 1.1.1 Status | Source Reference |
|---|---|---|
| `FIRA_MULTI_NODE_MODE_MANY_TO_MANY` | **Not supported** (`\|NSQM33\|`) | `fira_region_params.h`, `fira_helper.h` |
| `FIRA_SCHEDULE_MODE_CONTENTION_BASED` | **Not supported** (`\|NSQM33\|`) | `fira_region_params.h`, `fira_helper.h` |
| `FIRA_SCHEDULE_MODE_HYBRID_BASED` | **Not supported** (`\|NSQM33\|`) | `fira_region_params.h`, `fira_helper.h` |
| `fira_session_time_base` / `set_session_time_base` | **Not supported** (`\|NSQM33\|`) | `fira_region_params.h`, `fira_helper.h` |
| `OWR` / `DL-TDoA` / `UL-TDoA` | **Not supported** (`\|NSQM33\|`) | `fira_region_params.h`, `fira_helper.h` |
| `FIRA_MULTI_NODE_MODE_ONE_TO_MANY` | **Supported** (`FIRA_RESPONDERS_MAX = 8`) | `fira_region_params.h:32`, `fira_helper.h:229` |
| `FIRA_RANGING_ROUND_USAGE_DSTWR_NON_DEFERRED` | **Supported** | `fira_region_params.h`, `fira_helper.h:204` |
| `FIRA_SCHEDULE_MODE_TIME_SCHEDULED` | **Supported** | `fira_region_params.h`, `fira_helper.h:287` |
| Concurrent FiRa sessions per device | **Up to 8** (`FIRA_MAX_RANGING_SESSION_NUMBER = 8`) | `fira_region_params.h:71`, `fbs_region_params.h:73` |
| Per-session `session_handle`, `time0_ns`, `priority` | **Supported** | `fira_helper.h` (`struct fira_ranging_info`, setters) |

## Decision

Partition the 15 unique unordered pairs into **5 staggered, non-overlapping One-to-Many DS-TWR FiRa sessions** (`5 + 4 + 3 + 2 + 1 = 15` pairs), all running inside a **250 ms super-frame (4.0 Hz complete 15-pair matrix)** with `slot_duration_rstu = 3600` (3.0 ms per slot, +1.0 ms margin over the Phase 3 2.0 ms slot):

| Session ID | Controller (Initiator) | Controlees (Responders) | Pairs | Functional Slots | Active Time (@ 3.0 ms) | Sub-frame Offset | Guard Band |
|---:|---|---|---:|---:|---:|---:|---:|
| `100` | Pelvis (`0x0001`, node 1) | Head, L-Wrist, R-Wrist, L-Ankle, R-Ankle | 5 | 12 (Poll + 5 Resp + Final + 5 Rep) | 36 ms | 0 ms | 14 ms |
| `101` | Head (`0x0002`, node 0) | L-Wrist, R-Wrist, L-Ankle, R-Ankle | 4 | 10 (Poll + 4 Resp + Final + 4 Rep) | 30 ms | 50 ms | 20 ms |
| `102` | L-Wrist (`0x0003`, node 2) | R-Wrist, L-Ankle, R-Ankle | 3 | 8 (Poll + 3 Resp + Final + 3 Rep) | 24 ms | 100 ms | 26 ms |
| `103` | R-Wrist (`0x0004`, node 3) | L-Ankle, R-Ankle | 2 | 6 (Poll + 2 Resp + Final + 2 Rep) | 18 ms | 150 ms | 32 ms |
| `104` | L-Ankle (`0x0005`, node 4) | R-Ankle | 1 | 4 (Poll + 1 Resp + Final + 1 Rep) | 12 ms | 200 ms | 38 ms |

All five sessions use `block_duration_ms = 250`, Channel 9, BPRF/SP1, `FIRA_RANGING_ROUND_USAGE_DSTWR_NON_DEFERRED`, `FIRA_SCHEDULE_MODE_TIME_SCHEDULED`, and `FIRA_MULTI_NODE_MODE_ONE_TO_MANY`.

### Per-Node Concurrent Session Load

| Node | Short Addr | Sessions Participating | Total Concurrent Sessions (Max 8) |
|---|---|---|---:|
| Pelvis (node 1) | `0x0001` | `100` (C) | 1 |
| Head (node 0) | `0x0002` | `100` (R), `101` (C) | 2 |
| L-Wrist (node 2) | `0x0003` | `100` (R), `101` (R), `102` (C) | 3 |
| R-Wrist (node 3) | `0x0004` | `100` (R), `101` (R), `102` (R), `103` (C) | 4 |
| L-Ankle (node 4) | `0x0005` | `100` (R), `101` (R), `102` (R), `103` (R), `104` (C) | 5 |
| R-Ankle (node 5) | `0x0006` | `100` (R), `101` (R), `102` (R), `103` (R), `104` (R) | 5 |

*(C = Controller/Initiator, R = Controlee/Responder. Every node uses at most 5 of the SDK's 8 session slots.)*

### Phase-Locking Without `fira_session_time_base`

Because `fira_session_time_base` is not supported on QM33, **Pelvis Session `100` acts as the universal over-the-air timing anchor** — every limb node participates in Session `100`.

- Each limb Controller (Head, L-Wrist, R-Wrist, L-Ankle) waits for its first valid Session `100` notification, then starts its own Controller session offset by `+50 / +100 / +150 / +200 ms` from the Session `100` round boundary.
- On each super-frame, each limb Controller compares its local session callback phase against Session `100`. Under ±20 ppm crystal drift, relative drift between any two nodes is under ~0.01 ms per super-frame (~2.4 ms per minute).
- If phase error exceeds a **±8 ms guard band** (still inside the minimum 14 ms inter-session guard), only that Controller performs a bounded one-shot phase realignment.

### Zero-Reflash Backwards-Compatible Telemetry (`0x07`)

The existing nRF52840 gateway (`firmware/nrf52840_dongle_motion_gateway/src/main.c`) already forwards `BLE_TELEMETRY_STAR_RANGES` (`0x07`) from **any** connected wearable node.

- Pelvis (`node_index = 1`) keeps the exact existing 5-pair payload layout.
- Controllers `0` (Head), `2` (L-Wrist), `3` (R-Wrist), and `4` (L-Ankle) emit `0x07` containing their `4, 3, 2, 1` measured pairs (unused slots marked `status = 0xFF`, `flags = 0`).
- Host decoder and Step 28B alignment map `(source_node, pair_sub_index)` to canonical `pair_index 0..14` while preserving full backwards compatibility with historical Phase 3 star captures (where only `source_node == 1` emits `0x07`).

### Plan B Contingency (Time-Sliced Single-Session Role Rotation)

If incremental HIL bring-up (2 → 3 → 5 concurrent sessions) encounters nRF52833 SRAM limits or `uwbmac` multi-session contention, fall back cleanly to time-sliced single-session role rotation using the **exact same 5-sub-frame schedule and `0x07` wire contract**, without changing the gateway or host decoders.

### Rigorous Offline Verification Before Hardware Plug-In

Because boards are not always attached during development, the architecture must be validated offline first:

1. Extract the pure C11 5-session scheduler and Pelvis-anchored phase-lock controller (`comp971_uwb_mesh_sched.{h,c}`) with zero HAL dependencies.
2. Build a deterministic **6-node C11 discrete-event simulator (`E-08`, `tests/sim/`)** running a full simulated 30-minute soak under ±20 ppm clock drift, random RF packet loss, SoftDevice BLE jitter, and Pelvis/Controlee reboot cascades, compiled with ASan/UBSan.
3. Verify the simulated binary capture decodes and aligns cleanly through `decode_gateway_capture.py` → `prepare_step28b_dataset.py` across all 15 canonical links.
4. Resolve `D-10` and cross-compile real ARM `.elf`/`.hex` firmware via `arm-none-eabi-gcc` to prove flash/RAM fit on nRF52833 before touching physical hardware.

## Consequences

- **Positive:** Measures all 15 real direct UWB distances at 4.0 Hz (~3.3× faster than Phase 1's 1.2 Hz); uses only QM33-supported FiRa APIs; preserves generous 14–38 ms guard bands; requires **zero gateway reflashing**; stays fully backwards compatible with Phase 3 star archives; supports full offline simulation and ARM build verification.
- **Negative / Risks:** Up to 5 concurrent FiRa sessions on L-Ankle/R-Ankle increase RAM usage and internal `uwbmac` scheduling complexity (mitigated by offline simulator, ARM map-file RAM audit, incremental 2 → 3 → 5 HIL bring-up, and Plan B fallback). Requires `±8 ms` phase-lock monitoring rather than hardware `fira_session_time_base`.

## Alternatives Rejected

- **FiRa `MANY_TO_MANY` or contention-based scheduling:** Explicitly marked `|NSQM33|` (not supported on QM33) in SDK 1.1.1 headers.
- **15 separate Unicast sessions:** Exceeds `FIRA_MAX_RANGING_SESSION_NUMBER = 8` on every node (each node participates in 5 links, and 15 sequential sessions wastes extra Poll/Final overhead).
- **Phase 1 sequential custom-MAC polling:** ~1.2 Hz matrix refresh, fragile timeout stalling, and bypasses official FiRa DS-TWR timing.
