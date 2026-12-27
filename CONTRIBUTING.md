# Contributing Guide

This guide defines how humans and AI agents contribute to `dwm3001cdk-firmware`. For agent onboarding and inviolable hardware safety rules, start with [AGENTS.md](AGENTS.md).

## 1. Branch Model (Strictly Three Long-Lived Branches)

| Branch | Purpose | Allowed Source Branches | Direct Commits |
|---|---|---|---|
| `plan` | Product North Star, specs, roadmaps, standards, ADRs, and written docs | `docs/<topic>` | Forbidden |
| `dev` | Integration branch for active firmware, gateway, tools, and CI development | `feat/*`, `fix/*`, `refactor/*`, `chore/*`, `test/*`, `ci/*`, `docs/*`, `plan`, `dependabot/*` | Forbidden |
| `main` | Stable, verified, release-ready baseline | `dev` only | Forbidden |

**Lifecycle rule:** Create a short-lived branch from the target integration branch, open a Pull Request, pass required checks, merge, and **immediately delete the temporary branch**. Never force-push to `plan`, `dev`, or `main`.

See [docs/BRANCH_PROTECTION_SETUP.md](docs/BRANCH_PROTECTION_SETUP.md) for the GitHub Rulesets backing these rules.

## 2. Commit & PR Title Convention

All commit messages and PR titles follow [Conventional Commits](https://www.conventionalcommits.org/):

```text
<type>(<scope>): <lowercase concise summary>
```

**Allowed types:** `feat`, `fix`, `refactor`, `test`, `docs`, `chore`, `ci`, `perf`, `build`, `style`, `revert`

**Recommended scopes:**

| Scope | Area |
|---|---|
| `firmware` | Shared wearable node application (`main.c`, task wiring, identity) |
| `gateway` | nRF52840 USB dongle BLE central / USB CDC bridge |
| `uwb` | FiRa DS-TWR ranging, scheduling, recovery state machine |
| `imu` | ICM-20948 TWIM1 I2C driver and 60 Hz sampling |
| `ble` | SoftDevice S113 GATT telemetry service and notifications |
| `protocol` | Wire format headers, framing (`0xC9 0x71`), ABI locks |
| `tools` | Build, flash, live viewer, capture, and decoder scripts |
| `pipeline` | Offline dataset alignment (Step 28B) and calibration scripts |
| `config` | `device_registry.json`, profiles, shared node tables |
| `docs` | North Star, roadmap, standards, ADRs, technical monographs |
| `ci` | GitHub Actions workflows, rulesets, pre-commit hooks |
| `hardware` | Board bring-up records, calibration measurements, backups index |

## 3. Working Rules

1. **One logical change per PR.** Keep refactors, formatting-only sweeps, and functional changes separate.
2. **Stay within scope.** Log unrelated defects you discover in [docs/plan/roadmap.md](docs/plan/roadmap.md) instead of fixing them silently in passing.
3. **Update docs in the same PR.** If behavior, protocol fields, pin assignments, or commands change, update the matching documentation and [docs/plan/changelog.md](docs/plan/changelog.md) in the same PR.
4. **Never commit secrets or large binary dumps.** Check `git diff --cached --stat` before committing. Raw captures > 5 MB or proprietary vendor files (`official_docs/`) must not be committed.
5. **Preserve calibration safety.** Never add `--chiperase` to any script or instruction. Never disable `comp971_qflash_ram_guard.c` without an approved ADR.

## 4. Pull Request Checklist

Include the following in every PR description:

- [ ] **Aligned with North Star:** Change supports [docs/PRODUCT_NORTH_STAR.md](docs/PRODUCT_NORTH_STAR.md) and does not introduce out-of-scope features.
- [ ] **Scope & Commits:** Single focused topic; Conventional Commit title and clean diff.
- [ ] **Tests & Coverage:** Appropriate automated tests added/updated (see [docs/standards/testing.md](docs/standards/testing.md)). Bug fixes include a regression test.
- [ ] **Static Checks:** Relevant linters, formatters, type checks, and C static checks pass.
- [ ] **Hardware / Flash Safety (if touching firmware or flashing tools):**
  - Confirmed `--sectorerase` only; Sectors 126–127 (`0x0007E000`–`0x0007FFFF`) and UICR untouched.
  - Confirmed no unguarded NVMC/flash writes or dynamic allocation in ISRs/hot paths.
  - Confirmed firmware version / config hash compatibility across Pelvis and Controlees.
- [ ] **Verification Disclosure:** Lists exact commands run with results, **and** lists everything `NOT RUN` (with reasons — explicitly noting when real-hardware HIL tests were not run).
- [ ] **Docs & Records:** [roadmap](docs/plan/roadmap.md), [changelog](docs/plan/changelog.md), and ADRs updated where applicable.
