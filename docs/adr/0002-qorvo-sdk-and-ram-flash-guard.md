# ADR-0002: Official Qorvo QM33 SDK 1.1.1 with Shadow RAM Flash Guard

- **Status:** Accepted
- **Date:** 2026-10-01
- **Decision Drivers:** Factory calibration safety, FiRa standard compliance, reliable DS-TWR radio timing.

## Context

Phase 1 used a custom Zephyr DW3000 driver (`firmware/archive/dwm3001cdk_legacy_proto/`) that lacked Qorvo's validated FiRa MAC, crystal/antenna delay integration, and reliable delayed-TX handling. Moving to the official Qorvo QM33 SDK 1.1.1 (`DW3_QM33_SDK`) + FreeRTOS + Nordic SoftDevice S113 provides compliant FiRa ranging, but the stock SDK includes `qflash` routines capable of writing L1 configuration to internal flash. On DWM3001CDK boards, Flash Sectors 126–127 (`0x0007E000`–`0x0007FFFF`) and UICR contain irrecoverable factory crystal trim and antenna delay calibration constants.

## Decision

1. Build production wearable node firmware on the **official Qorvo QM33 SDK 1.1.1 + FreeRTOS + Nordic SoftDevice S113**, keeping vendor SDK sources outside this Git repository.
2. Replace the SDK's NVMC `qflash_write()` implementation at link time with [`comp971_qflash_ram_guard.c`](../../firmware/qorvo_qm33_motion_node/official_sdk_project/Common/src/comp971_qflash_ram_guard.c), which keeps L1 configuration volatile in RAM, counts blocked writes, and never invokes NVMC, SoftDevice flash, UICR, OTP, or erase APIs.
3. Mandate `--sectorerase --verify --reset` (via `tools/flash_motion_node.ps1`) with pre/post Sector 126 and UICR verification; permanently forbid `nrfjprog --chiperase`.

## Consequences

- **Positive:** Validated FiRa DS-TWR radio stack (100% steady-state 2-node baseline, ~1.17 cm residual linearity SD); strong runtime and tooling defense-in-depth protecting factory calibration.
- **Negative / Risks:** Full `.hex` firmware builds require a local installation of Qorvo QM33 SDK 1.1.1 (cannot run inside public GitHub Actions runners). Any future change to `comp971_qflash_ram_guard.c` requires rigorous regression verification and explicit human approval.

## Alternatives Rejected

- **Continuing custom Zephyr DW3000 driver:** High maintenance burden, unstable timing, and uncalibrated ranging performance.
- **Allowing stock NVMC flash persistence:** Unacceptable risk of corrupting or wearing flash near factory calibration sectors during development and repeated resets.
