# Engineering Standards

These rules bind all firmware, gateway code, Python host tooling, PowerShell scripts, tests, configuration, and documentation in `dwm3001cdk-firmware`. CI enforces what tools can check; code review enforces the rest. Change a rule only via a reviewed PR explaining why.

## 1. Correctness & Safety

- **Validate at every boundary.** Check BLE notification lengths, negotiated ATT MTU, serial frame sync/header/length/CRC, JSON config schemas, and filesystem paths where data enters. Fail closed on malformed or truncated inputs.
- **Never swallow errors.** Check every SDK, driver, I2C, BLE, subprocess, and file I/O return value. Handle narrowly, retry within explicit bounds, or propagate/count the failure with context.
- **No fake success.** Status, delivery %, loss counts, battery/health, drift, and pass/fail verdicts must come from actual measurements. If something was not measured, report it as unknown or `NOT RUN`.
- **No silent flash writes.** Production firmware links `comp971_qflash_ram_guard.c`; flashing scripts use `--sectorerase` only.
- **No blocking calls on ISR or reset-trip paths.** Live SPI transactions (e.g., DW3000 register reads), mutex waits, or logging bursts must never execute inside ISRs or the `NVIC_SystemReset()` trip path.
- **Exact time and integer math.** Use exact integer arithmetic for sampling grids and timestamp conversions (no accumulating floating-point step drift).

## 2. Embedded C11 Standards (Wearable Nodes & Gateway)

| Rule | Target / Check |
|---|---|
| Compiler warnings | Treat warnings as errors (`-Wall -Wextra -Werror`) on host-compiled pure C modules |
| Static analysis | `cppcheck` (zero high/error findings on project-owned C files) |
| Formatting | `.clang-format` (consistent indentation, 100-col limit, clean brace style) |
| Types | Use fixed-width `stdint.h` types (`uint8_t`, `int16_t`, `uint32_t`, `int64_t`) and `bool` |
| Wire structs | `__attribute__((packed))`, explicit endianness comment, and `_Static_assert` on `sizeof` / `offsetof` |
| Memory | No `malloc`/`free` in runtime loops or ISRs; bound all arrays, ring buffers, and queues |
| Concurrency | Mark ISR/cross-task shared globals `volatile` (or atomic/critical-section protected); document task owner |
| Units in names | Include units in identifiers (`_ms`, `_us`, `_hz`, `_cm`, `_rstu`, `_dtu`, `_bytes`) |

## 3. Python 3.12+ Standards (Decoders, Pipelines, Validation, Host Tests)

| Rule | Target / Check |
|---|---|
| Formatting & lint | `ruff format --check` and `ruff check` (including bugbear/security rules once configured) |
| Type checking | `mypy` over new/core Python modules |
| Tests & coverage | `pytest` with coverage >= 80% on core library/pipeline modules (enforced once CI lands) |
| Determinism | No hidden wall-clock or network dependencies inside unit/pipeline tests |
| Error handling | Avoid bare `except:` and broad `except Exception:` except at top-level CLI boundaries with clear logging |
| Paths | Use `pathlib.Path` relative to `__file__` or CLI arguments — never hardcode user-specific absolute paths |

## 4. PowerShell Script Standards (`tools/*.ps1`)

- Start every operational script with `$ErrorActionPreference = 'Stop'`.
- Derive repository paths from `$PSScriptRoot` and external SDK paths from environment variables with clear error messages (never hardcode `C:\Users\<name>\...`).
- Check `$LASTEXITCODE -ne 0` after every native CLI invocation (`cmake`, `mingw32-make`, `nrfjprog`, `python`, `gh`).
- Any script that touches hardware must validate the J-Link serial number against `config/device_registry.json` and enforce `--sectorerase` (never `--chiperase`).

## 5. Structure & Naming

- Aim for one clear purpose per file, keeping new files focused (target under ~450 lines where practical) and functions readable (target under ~50 lines when not forced by flat switch/dispatch tables).
- Comments explain *why* (hardware errata, SoftDevice priority constraint, timing budget), not *what* the next line literally executes.
- No commented-out dead code. Any `TODO` must reference an ID in [docs/plan/roadmap.md](../plan/roadmap.md) (e.g., `// TODO(D-01): ...`).

## 6. Git, PRs & Documentation

- Follow the 3-branch model (`plan`, `dev`, `main`) and Conventional Commits in [CONTRIBUTING.md](../../CONTRIBUTING.md).
- Each fact lives in one authoritative document; link to it instead of copying.
- Update documentation in the same PR as behavior changes. Every command pasted in docs should work as written.
- Record costly-to-reverse technical decisions as an ADR under [docs/adr/](../adr/README.md).
- Claim only what the code actually does today; future work belongs in [docs/plan/roadmap.md](../plan/roadmap.md).

## 7. Definition of Done

A change is done only when all five hold:

1. Behavior works through its real entry point (or host harness where hardware is unavailable).
2. Automated tests cover success, failure, and boundary cases, and the relevant suite passes.
3. Configured linters, formatters, type checks, and static checks pass.
4. Related docs, [roadmap](../plan/roadmap.md), and [changelog](../plan/changelog.md) match the change.
5. Anything not executed (especially physical HIL tests) is explicitly reported as `NOT RUN` with the reason.
