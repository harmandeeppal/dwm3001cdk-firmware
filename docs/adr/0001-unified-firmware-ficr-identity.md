# ADR-0001: Unified Firmware Binary with Boot-Time FICR Identity Resolution

- **Status:** Accepted
- **Date:** 2026-10-07
- **Decision Drivers:** Eliminate per-board firmware drift, simplify fleet flashing, prevent wrong-role flashing mistakes.

## Context

Early builds produced separate CMake targets and `.hex` images per anatomical board (e.g., `Debug_HEAD_v5`, `Debug_PELVIS_v5`). Maintaining six separate builds created high risk of flashing the wrong role onto a board, building divergent flags across nodes, and multiplying CI/validation overhead.

## Decision

Compile **one single unified firmware binary** (`Debug_UNIFIED_star`) for all six DWM3001CDK wearable nodes. At boot, `comp971_identify_node()` reads the nRF52833 read-only hardware registers (`NRF_FICR->DEVICEID[0]` and `[1]`) and resolves:

- `node_index` (`0`–`5`)
- `uwb_role` (`COMP971_UWB_CONTROLLER` for Pelvis; `COMP971_UWB_RESPONDER` for the five limb nodes)
- `short_addr` (`0x0001`–`0x0006`)
- `ble_adv_name` (`COMP971-MOTION-HEAD`, etc.)
- `restart_jitter_ms` (staggered non-colliding timeout jitter for Controlees)

If an unrecognized device ID boots the image, the firmware **fails closed**: it sets `COMP971_UWB_DISABLED`, reports `COMP971_ERR_UNKNOWN_IDENTITY`, and refuses to transmit UWB frames.

A CRC32 `g_comp971_config_hash` is computed over the shared FiRa session parameters so mismatches can be detected in telemetry.

## Consequences

- **Positive:** One verified binary to build, hash, archive, and flash across the entire fleet; impossible to flash a Head binary onto a Pelvis board; fails safe on unknown hardware.
- **Negative / Risks:** Currently the FICR table in `comp971_config_shared.h` is duplicated against `config/device_registry.json` (tracked for code generation / CI parity check under `E-05`). Version skew can still occur if only some boards are reflashed (`D-05`, mitigated by `E-04`).

## Alternatives Rejected

- **Six separate CMake targets per board:** Too error-prone to build, test, archive, and flash consistently.
- **Writing node identity into UICR / flash sector:** Touches sensitive non-volatile regions unnecessarily and risks calibration accidents or lost configuration on erase.
