# Design Principles

Which software and embedded-systems design principles apply to `dwm3001cdk-firmware`, what each means here, and how to review changes against them.

## 1. Principles That Apply

| Principle | Rule Here | Repository Example |
|---|---|---|
| Single responsibility | One clear purpose per module, task, or script (describe it without "and") | `comp971_node_identity.c` only resolves identity; `comp971_icm20948.c` only drives TWIM1/IMU |
| Separation of concerns | Keep pure decision/state-machine logic apart from HAL, BLE, I2C, and file I/O | Target design (`E-01`): extract recovery state machine & CRC32 from Qorvo/Nordic SDK calls |
| Open/closed | Extend via data tables or versioned message types, not sprawling special-case branches | `g_comp971_node_table` in `comp971_config_shared.h`; `message_type` enum in protocol v1 |
| Liskov substitution | Any host fake or mock honors the real hardware driver's error codes and edge cases | Host test stubs return real `qerr` / `nrfx_err_t` failure paths, not always `0` |
| Interface segregation | Modules depend on the smallest header/struct surface they need | `comp971_flash_guard.h` exposes only the blocked-write query |
| Dependency inversion | Core logic takes abstract callbacks/structs; platform wiring picks concrete SDK calls | `uwb_task` and `comp971_ble_pilot` integrate through explicit publish APIs |
| KISS & YAGNI | Simplest design that satisfies today's verified need; no speculative abstraction layers | Single unified firmware binary with boot-time FICR lookup instead of 6 CMake targets |
| DRY (rule of three) | Extract shared logic when duplicated meaningfully — especially wire contracts | Single source of truth for `device_registry.json` (`E-05`) and protocol ABI (`E-02`) |
| Encapsulation | One owner mutates each state machine or retained block | Recovery state machine owned exclusively by `uwb_task`; ISR/callbacks only publish counters |
| Fail fast, fail closed | Reject invalid lengths, MTUs, CRCs, unknown board IDs, and unverified flash operations | Unknown `NRF_FICR->DEVICEID` disables UWB; gateway disconnects if ATT MTU is below threshold |
| Determinism & causality | Exact integer math, fixed-width types, no rounding drift, zero future-leakage | Step 28B exact integer 60 Hz grid (0.0 ppm drift); reboot cache invalidation |
| Bounded work | Every loop, retry, queue, watchdog, and recovery escalation has an explicit finite limit | `COMP971_REC_MAX_ATTEMPTS`, I2C 25 ms timeout, 8000 ms hardware watchdog, 3-reset loop guard |
| Static memory in firmware | Prefer static allocation; zero `malloc`/`free` inside ISRs or hot sensor/radio loops | Fixed-size rings (`COMP971_FAIL_RING_SIZE`, `COMP971_SNAPSHOT_RING_SIZE`) and packet structs |

## 2. Principles That Do Not Apply Here

| Pattern | Why Not |
|---|---|
| Microservices / distributed event buses | One MCU + one gateway + local host capture tools; network brokers add latency and failure modes with zero benefit |
| Runtime dynamic plugin loaders on MCU | All sensor drivers and roles are known at compile time on constrained Cortex-M4F flash/RAM |
| Web ORM / multi-tenant RBAC frameworks | No user accounts, HTTP database backend, or cloud control plane exist in this repository |
| Heavy smoothing in acquisition firmware | Raw sensor fidelity and explicit outlier/age flags are mandatory for downstream ML evaluation |

## 3. When Principles Conflict

Resolve trade-offs in this strict priority order (higher wins):

1. **Hardware & calibration safety** (protect Sectors 126–127, UICR, and physical power rails)
2. **Measurement correctness, honesty & causality** (no fake success, no silent drops, no drift)
3. **Simplicity & determinism**
4. **Clarity over cleverness or premature DRY**
5. **Performance, only when measured empirically**

## 4. Self-Review Before Each Commit

- [ ] Can I state each new module/function's purpose without "and"?
- [ ] Are all external inputs (BLE lengths, serial frames, JSON fields, paths) validated before use?
- [ ] Does every loop, retry, queue, and recovery timer have an explicit finite bound?
- [ ] Is there zero dynamic allocation or blocking SPI/I2C/BLE wait inside ISRs or reset trip paths?
- [ ] Are shared state mutations single-owner or properly synchronized across tasks/ISRs?
- [ ] Are errors surfaced via explicit return codes, counters, or diagnostics (never silently swallowed)?
- [ ] Do all comments explain *why* (timing, hardware quirk, safety constraint), not *what*?
- [ ] Do docs and specs still match actual code behavior?
