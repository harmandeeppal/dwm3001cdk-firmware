# Changelog

All notable changes to `dwm3001cdk-firmware` are recorded in this file.  
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), with Conventional Commit alignment.

## [Unreleased]

### Fixed
- **Clean-SDK DW3000 instrumentation (`D-10`):** Added in-repo `comp971_dw3000_diag_shim.c` defining all 14 `g_dw3000_*`/`g_interface_*` globals and capturing TX/RX counts via `-Wl,--wrap=interface_tx_frame` and `-Wl,--wrap=interface_rx_enable`, leaving stock Qorvo QM33 SDK 1.1.1 unmodified.
- **Task priority hierarchy & 400 kHz I2C (`D-02`):** Set explicit priorities in `main.c` (`supervisor=4`, `uwb=3`, `imu=2`, `status=1` with `_Static_assert` checks), tightened `uwb_task` loop delay from 100 ms to 25 ms, and upgraded ICM-20948 TWIM1 from `NRF_TWIM_FREQ_100K` to `NRF_TWIM_FREQ_400K`.
- **FiRa slot margin & macro wiring (`D-03`):** Widened `COMP971_CONFIG_SLOT_DURATION_RSTU` from `2400U` (2.0 ms) to `3600U` (3.0 ms), updated `configure_official_defaults()` to read `COMP971_CONFIG_*` macros instead of `FIRA_DEFAULT_*`, and added a regression test in `tests/c_unit/test_protocol_and_guard.c`.
- **Pelvis soft-recovery policy (`D-04`):** Extracted pure C11 `comp971_supervisor_policy.{h,c}` (7/7 host ASan/UBSan suites in `tests/c_unit/test_supervisor_policy.c`) and wired lock-free soft MAC restart delegation to `uwb_task` with a 2000 ms grace window before escalating to `NVIC_SystemReset()`.
- **UWB timestamp RTC1 prescaler drift:** Fixed `local_timestamp_us()` in `comp971_uwb_official_fira.c` to use `((uint64_t)xTaskGetTickCount() * 33000000ULL) / 32768ULL`, matching `imu_task` and eliminating `-7,030.3 ppm` drift.
- **Controlee recovery counter lockout (`D-01`):** Extracted pure C11 state machine into `comp971_uwb_recovery.{h,c}` and updated `comp971_uwb_official_fira.c` so both Controller and Controlee roles advance callback progress counters on every ranging report (HIL 6-node soak verification pending under `D-05`).

### Added
- Proposed **[ADR-0005](../adr/0005-six-node-15-pair-uwb-mesh.md)** defining the Qorvo QM33 SDK 1.1.1-verified 5-session staggered One-to-Many FiRa architecture for the **6-node, 15-pair pairwise UWB mesh** (4.0 Hz full matrix, zero gateway reflash, Plan B fallback). Updated `PRODUCT_NORTH_STAR.md`, `adr/0003`, `adr/README.md`, and `roadmap.md` (`E-08` offline 6-node C11 simulator + milestones `M-01`–`M-04`).
- Host-compiled C11 regression tests (`tests/c_unit/test_uwb_recovery.c`, 7/7 suites) wired into `baseline-ci.yml` with `cppcheck`, `-Wundef`, ASan, and UBSan (`E-01`).
- Repository governance foundation on `plan` (PR #1, synced to `dev` via PR #2): `AGENTS.md`, `CONTRIBUTING.md`, `docs/PRODUCT_NORTH_STAR.md`, `docs/BRANCH_PROTECTION_SETUP.md`, `docs/plan/{roadmap,changelog}.md`, `docs/standards/*.md`, and initial ADRs (`0001`–`0004`).
- Embedded CI/CD workflows (`.github/workflows/`): `branch-protection-validator.yml`, `pr-title-validator.yml`, `baseline-ci.yml`, `security-gate.yml`, `codeql.yml`, and `weekly-audit.yml`.
- GitHub Ruleset definitions (`.github/rulesets/{plan,dev,main}.json`) prepared for activation after CI checks are verified green.
- Tooling & quality configs: `pyproject.toml`, `.clang-format`, `.pre-commit-config.yaml` (5 MB large-file guard + flash-safety hook).
- Automated checks & tests: static flash-safety guard (`tools/ci/check_flash_safety.py`, `tests/test_flash_safety_guard.py`, `E-03`), C↔Python wire-protocol ABI contract tests (`tests/test_protocol_contract.py`, `E-02`), and host-compiled C11 unit test harness with ASan/UBSan (`tests/c_unit/`, `E-01` foundation).
- Portable operational tooling (`D-06`, `E-06`): `$PSScriptRoot`-relative paths, `COMP971_QORVO_SDK_DIR` env var, and dynamic `Get-Command` lookup across `build_unified_motion_node.ps1`, `build_motion_node.ps1`, `flash_motion_node.ps1`, `live_six_node_viewer.ps1`, `prepare_step28b_dataset.py`, and `tools/README.md`, plus `tools/check_environment.ps1` and `tests/test_portable_scripts.py`.
- Repository hygiene (`D-07` partial): expanded `.gitignore` to exclude `_build*/`, `tools/firmware_dumps/`, and `*.obj`/`*.o`/`*.d` without deleting any local files.

### Planned (see [roadmap.md](roadmap.md))
- CI/CD workflows, GitHub Rulesets (`plan`, `dev`, `main`), Python/C linting & static analysis configs, and flash-safety static guard.
- Fixes for Oct-16 firmware audit defects (`D-01`–`D-05`) and portable build/flash scripts (`D-06` / `E-06`).
- Enhancements `E-01` through `E-07` across host C unit tests, protocol contract tests, version manifests, registry parity, and replay fixture.

---

## [Phase 3 Baseline] — 2026-10-19

### Verified Hardware & Dataset Milestones
- **Repository extracted & standardized** as standalone `dwm3001cdk-firmware` (`b39eb52`–`179c737`); removed proprietary `official_docs/` from git tracking and documented official SDK/toolchain links in `README.md`.
- **Portable pipeline test runner paths** (`b48cbef`) across standalone and parent workspace roots.
- **3-node stationary live demo (19 Oct 2026):** Head, Pelvis, and Left Wrist streamed 726 samples per node over 12.07 s at **60.16 Hz** with 0 sequence gaps and 0.0% packet loss (`outputs/records/live_demo/three_node_stationary_raw_20261019_104721.bin`).
- **Step 28B offline causal 60 Hz alignment validated:** `step28b_causal_60hz_aligned_mode_b.jsonl` (107,999 frames, 0.0 ppm cumulative drift, explicit Pelvis reboot cache invalidation).
- **30-minute 6-node star soak captured (`2026-10-12_101320`):** 640,924 IMU samples (~60.1 Hz), 8,871 UWB blocks; Head 99.53% valid, Right Ankle 96.00% valid; isolated multi-second recovery bugs on degraded limb links (16 Oct 2026 audit, `docs/05`–`06`).
- **Verified firmware artifacts recorded:**
  - Wearable node (`Debug_UNIFIED_star`, 11 Oct 2026, 849,561 bytes, SHA-256 `FB584C95BF4A3A8A629B6B5305C594D86BC91B2047DF444AECFA83284B29AAA4`).
  - Wearable node stable backup (`_A40`, 10 Oct 2026, 843,666 bytes, SHA-256 `A138E19CC49D8E4D22139496C084264382EECCC691C7702463A7CA51DD8AA0E0`).
  - Gateway dongle (`gateway_dfu_v8`, 8 Oct 2026, 146,069 bytes, streaming framed binary v1 `0xC9 0x71`).

---

## [Phase 2 Baseline] — 2026-10-07

### Added & Verified
- Migrated production wearable firmware to **Qorvo QM33 SDK 1.1.1 + FreeRTOS + Nordic SoftDevice S113** with `comp971_qflash_ram_guard.c` protecting factory Sectors 126–127.
- Unified FICR auto-discovery (`comp971_node_identity.c`) supporting all 6 registered DWM3001CDK boards from a single compiled binary.
- Verified 2-node FiRa DS-TWR baseline (100% steady-state at 5 Hz), fixtured repeatability (SD 2.28–2.77 cm at 100 cm), linear distance calibration (30–150 cm, residual SD 1.17 cm), yaw tolerance (0°–90°), on-body walking (>99.3% delivery, 2.63 cm inlier SD), and >15 s gateway unplug/reconnect resilience.

---

## [Phase 1 Prototype] — 2026-09-29

### Added (Archived in `firmware/archive/`)
- Initial custom Zephyr DW3000 sequential 15-pair mesh prototype and framed binary transport protocol v1 (`0xC9 0x71`) with explicit loss counters (`docs/00`, `docs/02`).
