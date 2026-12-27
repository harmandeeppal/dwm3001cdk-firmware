# Testing Standards

Embedded firmware and host telemetry pipelines fail silently when tested only on happy-path mocks or only by blinking an LED. This repository follows a **4-layer Embedded Testing Pyramid**.

## 1. The 4-Layer Testing Pyramid

| Layer | Location | What It Tests | Runs in CI? |
|---|---|---|---|
| **Layer 1: Host C Unit + Sanitizers** | `tests/c_unit/` (planned, `E-01`) | Hardware-independent C modules (CRC32, recovery state machine, two-phase snapshot commit, star packer, FICR lookup) compiled on `gcc` with `-Wall -Wextra -Werror -fsanitize=address,undefined` | Yes (every PR) |
| **Layer 2: Cross-Language Protocol Contract** | `tests/contract/` (planned, `E-02`) | Exact byte sizes, offsets, enums, and golden-frame round-trip decoding across wearable C headers, gateway headers, JSON config, and Python decoders | Yes (every PR) |
| **Layer 3: Python Unit & Offline Replay** | `tools/test_*.py`, `tools/pipelines/test_*.py`, `tests/` | Config validation, binary decoder framing/resync, Step 28B exact integer 60 Hz alignment, reboot invalidation, and regression tests over a compact `< 500 KB` fixture (`E-07`) | Yes (every PR) |
| **Layer 4: Hardware-in-the-Loop (HIL)** | Physical 6-node rig + `COM16` gateway | Real DWM3001CDK flashing verification (`--sectorerase`), Sector 126/UICR readback match, 60 Hz live IMU streaming, 5 Hz FiRa star ranging, gateway unplug/reconnect, and 30-min soak | No (manual/bench) |

## 2. Core Testing Rules

- **Test through the real seam.** Exercise the real state-machine transition function, real binary frame decoder, or real alignment CLI — do not test copied mock logic that skips the actual code path.
- **Bug fixes start with a failing regression test.** Reproduce the defect first (e.g., Controlee recovery counter staying 0 in `D-01`), verify the test fails, apply the fix, and verify it passes.
- **Cover success, failure, and boundary cases.** Test truncated frames, corrupt CRCs, zero-length/oversized batches, reboot boundaries, maximum retry exhaustion, and counter rollover.
- **Deterministic and offline.** CI tests must not require physical boards, COM ports, internet access, or proprietary SDK installs.
- **Do not write into tracked repo paths.** Use temporary directories (`tmp_path` in `pytest`).
- **Never weaken or delete tests to make CI pass.** Any skipped, changed, or removed test must be justified explicitly in the PR description.

## 3. Coverage Targets

- **Python core library & pipeline modules:** **80%+** line coverage baseline (branch coverage encouraged).
- **Extracted pure-C host modules (`E-01`):** **80%+** line coverage baseline with **zero ASan/UBSan findings**.
- Coverage highlights untested paths; it does not prove correctness without meaningful assertions.

## 4. Layer 4 HIL Qualification Checklist (Pre-Release to `main`)

Before promoting firmware changes from `dev` to `main`:

1. Flash all 6 boards with the **single unified release binary** using `tools/flash_motion_node.ps1` (`--sectorerase` only). Confirm Sector 126 and UICR SHA-256 unchanged on all 6 boards.
2. Verify all 6 boards report the same firmware version / `config_hash` (`E-04`).
3. Run a stationary live check: confirm ~60 Hz IMU rate on all 6 nodes with zero unexplained sequence gaps.
4. Run a **30-minute 6-node star soak capture** and decode it:
   - Verify per-node IMU rate (~60.0 Hz) and low gap rate.
   - Verify all 5 UWB links achieve high valid delivery without multi-second lock-loss stalls.
   - Verify zero Pelvis hard-reset cascades during normal operation.
5. Run the **gateway unplug/reconnect check** (>15 s disconnect) and confirm autonomous recovery with zero node crashes.
6. Run Step 28B offline alignment on the new soak capture and record the `summary.json` metrics and firmware SHA-256 in the release PR / `docs/plan/changelog.md`.

## 5. Mandatory `NOT RUN` Reporting

A skipped test or unattached hardware check **did not pass**. Every PR and agent handover report must explicitly list:

- Which layers ran (with exact commands and pass/fail counts).
- Which layers were `NOT RUN`, and why (for example: *"Layer 4 HIL: NOT RUN — no DWM3001CDK boards or nRF52840 gateway attached in this environment."*).
