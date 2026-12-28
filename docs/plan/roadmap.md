# Roadmap & Defect Register

This document is the living backlog for `dwm3001cdk-firmware`. Defects found outside an active PR scope must be recorded here rather than fixed silently in passing. All items must align with the [Product North Star](../PRODUCT_NORTH_STAR.md).

**Status labels:** `Open` · `In Progress` · `Blocked` · `Done`

---

## 1. Active Defects & Hygiene Backlog (Phase 4 — Immediate Priority)

| ID | Priority | Status | Area | Summary & Reference |
|---|---|---|---|---|
| `D-01` | P0 | Done | `uwb` | **Controlee recovery counter bug:** Extracted pure C11 state machine into `comp971_uwb_recovery.{h,c}` and moved callback progress updates outside the controller-only branch in `comp971_uwb_official_fira.c`. Verified by 7/7 host ASan/UBSan test suites in `tests/c_unit/test_uwb_recovery.c` (HIL 6-node soak pending under `D-05`). |
| `D-02` | P0 | Done (pending HIL) | `firmware` / `imu` | **Task priority tie & 100 kHz I2C:** Established explicit priority hierarchy in `main.c` (`supervisor=4`, `uwb=3`, `imu=2`, `status=1`, with `_Static_assert` checks) below Qorvo UWB-MAC `qthread`s (5–6), reduced `uwb_task` loop delay to 25 ms, and upgraded ICM-20948 TWIM1 in `comp971_icm20948.c` to `NRF_TWIM_FREQ_400K`. HIL soak pending under `M-04`. |
| `D-03` | P1 | Done (pending HIL) | `uwb` | **Slot duration margin:** Widened `COMP971_CONFIG_SLOT_DURATION_RSTU` from `2400U` (2.0 ms) to `3600U` (3.0 ms) in `comp971_config_shared.h` and wired `configure_official_defaults()` in `comp971_uwb_official_fira.c` to read `COMP971_CONFIG_*` macros instead of `FIRA_DEFAULT_*`. Verified by regression test in `tests/c_unit/test_protocol_and_guard.c`. HIL soak pending under `M-04`. |
| `D-04` | P1 | Done (pending HIL) | `firmware` / `uwb` | **Pelvis hard-reset cascade:** Extracted pure C11 `comp971_supervisor_policy.{h,c}` (7/7 host ASan/UBSan suites in `tests/c_unit/test_supervisor_policy.c`) and wired a lock-free soft MAC restart request (`comp971_uwb_request_soft_restart()`, serviced solely by `uwb_task`) with a 2000 ms grace window before escalating to `NVIC_SystemReset()`. HIL soak pending under `M-04`. |
| `D-05` | P1 | Open | `hardware` | **Firmware version skew across boards:** Physical nodes run mixed builds (Nodes 0, 3, 4, 5 on 9 Oct build; Node 2 on 10 Oct v6.7; Node 1 on 11 Oct Step 17). After fixing `D-01`–`D-04`, flash a single unified binary across all 6 boards using `--sectorerase` and run a fresh 30-min soak. |
| `D-06` | P1 | Done | `tools` | **Hardcoded stale `hardware\` paths:** Replaced with `$PSScriptRoot`-relative paths, `COMP971_QORVO_SDK_DIR` env var, and dynamic `Get-Command` lookup across `build_unified_motion_node.ps1`, `build_motion_node.ps1`, `flash_motion_node.ps1`, `live_six_node_viewer.ps1`, `prepare_step28b_dataset.py`, and `tools/README.md`. Verified by `tests/test_portable_scripts.py`. |
| `D-07` | P2 | Done | `chore` | **Untracked local workspace clutter:** `.gitignore` ignores `_build*/`, `tools/firmware_dumps/`, and `*.obj`/`*.o`/`*.d`; all 23 approved obsolete/zero-byte untracked local files were deleted (`git status` clean). |
| `D-10` | P1 | Done (pending HIL) | `firmware` | **Missing custom SDK instrumentation globals in clean Qorvo SDK 1.1.1:** Added in-repo `comp971_dw3000_diag_shim.c` defining all 14 `g_dw3000_*`/`g_interface_*` globals and populating TX/RX diagnostics via `-Wl,--wrap=interface_tx_frame` and `-Wl,--wrap=interface_rx_enable` with zero vendor SDK modifications. |
| `D-08` | P2 | Open | `docs` / `config` | **Spec drift against v1 implementation:** `docs/00_HARDWARE_SYSTEM_GUIDE.md`, `docs/02_WIRE_PROTOCOL_AND_TELEMETRY_SPEC.md`, and `config/ble_uwb_telemetry_v1.json` still reference legacy 3-sample / 74-byte IMU batches and sequential 15-pair mesh scheduling instead of the active 6-sample (max 9 / 206-byte) star v1 firmware. Also verify whether `comp971_node_status` / gateway MTU enforcement (`BLE_REQUIRED_ATT_MTU`) matches `COMP971_REQUIRED_ATT_MTU = 209U`. |
| `D-09` | P2 | Open | `gateway` | **Stale include directory in gateway CMakeLists:** `firmware/nrf52840_dongle_motion_gateway/CMakeLists.txt:11` references `../dwm3001cdk_motion_node/src` (old pre-migration path); `ble_telemetry_protocol.h` currently resides only under `firmware/archive/dwm3001cdk_legacy_proto/src/`. Consolidate shared protocol header location before next gateway rebuild. |

---

## 2. Scheduled Scalability & Industry-Practice Enhancements (Phases 4–5)

These seven enhancements were approved for the roadmap to harden reliability, prevent silent regressions, and keep the project scalable as node counts, kits, or downstream consumers grow.

### `E-01` — Host-Compilable Pure C Core + ASan/UBSan CI (`c-host-tests`)
- **Status:** In Progress (`comp971_qflash_ram_guard.c`, `comp971_uwb_recovery.{h,c}`, and `comp971_supervisor_policy.{h,c}` tested via `tests/c_unit/` under ASan/UBSan; snapshot commit and star packer extraction remaining)
- **What problem it solves:** Right now, pure logic (CRC32, Controlee recovery state machine, two-phase retained/frozen snapshot commit, star-range packet packing, FICR table lookup) is interleaved with Nordic/Qorvo HAL calls, so it can only be verified after compiling with the proprietary SDK and flashing physical boards.
- **What we will build:** Extract hardware-independent C modules with clean interfaces, compile them on standard `gcc` in GitHub Actions with `-Wall -Wextra -Werror -fsanitize=address,undefined`, and run deterministic unit tests covering edge cases and failure transitions.
- **Why it matters for scaling:** A fast host-side state-machine test catches bugs like `D-01` (Controlee recovery counter bug) in seconds on every PR before touching real hardware.

### `E-02` — Cross-Language C↔Python Wire-Protocol ABI Contract Tests
- **Status:** In Progress (`tests/test_protocol_contract.py` added; extend as shared gateway header `D-09` is consolidated)
- **What problem it solves:** Binary packet definitions are currently maintained separately in the wearable header (`comp971_telemetry_protocol.h`), gateway header, JSON config (`ble_uwb_telemetry_v1.json`), and Python decoders (`decode_gateway_capture.py`, `ble_telemetry_protocol.py`). A single misaligned byte or renamed field silently corrupts downstream data.
- **What we will build:** A CI contract test suite that verifies exact struct sizes, field offsets, message type IDs, and golden-frame encode/decode round-trips across C, gateway, and Python parsers.
- **Why it matters for scaling:** Lets us evolve safely to protocol v2 (e.g., clock-sync epochs, version fields, extra sensors) without breaking historical v1 captures or introducing silent decoding bugs.

### `E-03` — Automated CI Flash-Safety Static Guard (`safety-guards`)
- **Status:** Done (`tools/ci/check_flash_safety.py`, `tests/test_flash_safety_guard.py`, `.pre-commit-config.yaml`, and `Flash Safety Guard` CI job)
- **What problem it solves:** One accidental `--chiperase` flag or unguarded flash-write call in a script or firmware PR can permanently destroy a board's factory antenna delay and crystal trim calibration.
- **What we will build:** A fast CI check that scans executable scripts (`.ps1`, `.py`, `.jlink`) and firmware sources (`.c`, `.h`) and fails any PR that introduces `--chiperase` or unapproved NVMC/flash erase calls outside protected docs/comments.
- **Why it matters for scaling:** Enforces the project's #1 safety rule automatically for every future contributor or AI agent, without relying on human memory.

### `E-04` — Firmware Version / Git-SHA Telemetry & SHA-256 Release Manifests
- **Status:** Planned (Phase 5)
- **What problem it solves:** During the Oct-16 audit, three different firmware builds were running simultaneously across the six boards (`D-05`), making debugging noisy and error-prone because boards did not self-report their exact build version.
- **What we will build:** Embed build semver / short Git SHA in node diagnostic or status telemetry, generate a `release_manifest.json` per verified build (`git_sha`, `hex_sha256`, `config_hash`, SDK version, HIL soak link), and warn in the live viewer when any connected node runs a mismatched version or config hash.
- **Why it matters for scaling:** Guarantees fleet uniformity and full data provenance — every recorded capture archive traces back unambiguously to the exact firmware running on every node.

### `E-05` — Data-Driven Multi-Kit Node Registry
- **Status:** Planned (Phase 5)
- **What problem it solves:** Board FICR device IDs, short addresses, BLE names, and restart jitters are currently duplicated between `config/device_registry.json` and the C array in `comp971_config_shared.h`. Swapping a spare board or provisioning a second wearable kit requires risky manual edits in multiple places.
- **What we will build:** Make `config/device_registry.json` the single source of truth with a Python generator/validator script (checked in CI) that guarantees the C identity table matches the registry exactly.
- **Why it matters for scaling:** Makes replacing damaged hardware, tracking multiple kits, or scaling beyond six nodes predictable and drift-free.

### `E-06` — Portable Build/Flash Scripts & Environment Preflight Check
- **Status:** Done (`tools/check_environment.ps1`, `tests/test_portable_scripts.py`, and portable paths across build/flash/viewer/pipeline scripts)
- **What problem it solves:** Current PowerShell build/flash scripts hardcode machine-specific paths (`C:\Users\harma\OneDrive...\hardware\...`) and fixed SDK paths, which breaks on any new workstation or after repo reorganization (`D-06`).
- **What we will build:** Replace hardcoded paths with `$PSScriptRoot`-relative paths and environment variables (e.g., `COMP971_QORVO_SDK_DIR`), plus add `tools/check_environment.ps1` to verify required tools (`cmake`, `arm-none-eabi-gcc`, `nrfjprog`, `python`, `pytest`, `cppcheck`) before building or flashing.
- **Why it matters for scaling:** Any developer, supervisor, examiner, or fresh machine can clone the repo, run the preflight check, build, and safely flash without manual script patching.

### `E-07` — Compact Committed Replay Fixture (`< 500 KB`) & Pre-Commit Large-File Guard
- **Status:** Planned (Phase 4/5)
- **What problem it solves:** Full raw captures are tens or hundreds of megabytes, so CI cannot run real end-to-end decoder → Step 28B alignment tests today. Conversely, large local dumps (like the 1.18 GB `tools/firmware_dumps/` folder) risk being committed accidentally and breaking GitHub pushes.
- **What we will build:** Commit a trimmed, deterministic `< 500 KB` binary capture fixture under `tests/fixtures/` exercising IMU batches, UWB star ranges, sequence gaps, and a Pelvis reboot boundary for offline CI replay tests. Pair it with a pre-commit hook rejecting files larger than 5 MB.
- **Why it matters for scaling:** Catches real pipeline regressions on every PR without external downloads, while keeping Git history lean and fast to clone.

### `E-08` — Offline 6-Node C11 Discrete-Event Mesh & Fault-Injection Simulator
- **Status:** Planned (Phase 5 — `M-02`)
- **What problem it solves:** Physical boards are not always attached during development, and bugs like crystal drift collisions, missed Poll frames, reboot cascades, and phase-lock runaway are hard to reproduce deterministically on a bench.
- **What we will build:** A deterministic C11 discrete-event simulator under `tests/sim/` that runs the real pure-C firmware modules (`comp971_uwb_recovery.c`, `comp971_uwb_mesh_sched.c`) for all 6 virtual nodes simultaneously across a simulated 30-minute soak under ±20 ppm oscillator drift, configurable RF packet loss, SoftDevice BLE jitter, and injected Pelvis/Controlee reboots. It emits real `0xC9 0x71` binary capture streams verified end-to-end by `decode_gateway_capture.py` and `prepare_step28b_dataset.py`.
- **Why it matters for scaling:** Catches multi-node scheduling and recovery flaws in seconds in CI (with ASan/UBSan) before hardware plug-in, saving days of bench debugging.

---

## 3. 15-Pair Pairwise UWB Mesh Milestones ([ADR-0005](../adr/0005-six-node-15-pair-uwb-mesh.md))

| ID | Status | Scope & Exit Gate |
|---|---|---|
| `M-01` | Done (pending HIL) | **Clean-SDK Build + Firmware Hardening (`D-10`, `D-02`–`D-04`):** Added in-repo DW3000 instrumentation shim (`comp971_dw3000_diag_shim.c`, zero vendor SDK patches), explicit task priority hierarchy + 400 kHz I2C (`D-02`), widened `slot_duration_rstu` to `3600` and wired `COMP971_CONFIG_*` macros in `configure_official_defaults()` (`D-03`), extracted pure C11 Pelvis soft-recovery policy (`comp971_supervisor_policy.{h,c}`, `D-04`), and fixed `local_timestamp_us()` RTC1 prescaler drift. **Exit gate:** clean `arm-none-eabi-gcc` `.elf`/`.hex` build + documented flash/RAM budget. |
| `M-02` | Open | **Pure C11 5-Session Scheduler + 6-Node Simulator (`E-01`, `E-08`):** Implement `comp971_uwb_mesh_sched.{h,c}` (Sessions `100`–`104`, 250 ms super-frame, Pelvis-anchored ±8 ms phase lock) and validate a simulated 30-minute 6-node soak under ±20 ppm drift, RF loss, BLE jitter, and reboot cascades in `tests/sim/` with ASan/UBSan. **Exit gate:** zero collisions, zero permanent lockouts, bounded recovery across all fault scenarios. |
| `M-03` | Open | **Firmware Integration + Host 15-Pair Pipeline:** Wire multi-session FiRa manager into `comp971_uwb_official_fira.c` (with Plan B compile-time/runtime fallback hook ready if needed), update `decode_gateway_capture.py` and `prepare_step28b_dataset.py` to map `(source_node, sub_idx)` → canonical pairs `0..14` while preserving Phase 3 star backwards compatibility. **Exit gate:** clean ARM build + simulated `.bin` → decode → Step 28B 15-pair alignment passes in CI. |
| `M-04` | Blocked (no hardware attached) | **Incremental HIL Bring-Up & Fleet Rollout (`D-05`):** Flash via `--sectorerase` only (verify Sector 126/UICR unchanged on all 6 boards). Step incrementally: 2 concurrent sessions → 3 → all 5 sessions / 15 pairs (fall back to Plan B role rotation only if SRAM or `uwbmac` contention appears). Pass a 30-min real-hardware soak + Step 28B 15-pair check, then promote `dev` → `main`. |

---

## 4. Future Platform Milestones (Phase 6 — Backlog)

- **Target architecture shift — 6-node pairwise 15-pair UWB network (user direction, 28 Dec 2026):** Formalize transition from the 5-link star topology to a full 15-pair pairwise UWB network (see `firmware/qorvo_qm33_motion_node/docs/UWB_15_PAIR_MESH_DESIGN.md`) via a dedicated ADR (`docs/adr/0005-six-node-15-pair-uwb-mesh.md`) and Product North Star update on `plan`, after verifying Qorvo QM33 SDK 1.1.1 FiRa multi-session / scheduled time-slot capabilities and slot budget math.
- **Cross-device clock synchronization (Phase B protocol target):** Populate `sync_epoch`, `offset_us`, `drift_ppb`, and `uncertainty_us` rather than fixed `sync_epoch = 0`.
- **Protocol v2 evolution (ADR required):** Versioned extensions for richer link diagnostics, higher UWB cadence, or optional hybrid/mesh ranging modes without breaking v1 replay tools.
- **Offline CI benchmark tracking:** Track decoder and Step 28B alignment throughput/memory against the committed replay fixture once CI is active.
- **Tag-driven firmware release archives:** Automated GitHub Release creation with attached SHA-256 `release_manifest.json` metadata when `dev` is promoted to `main`.
