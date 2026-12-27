# Branch Protection & GitHub Rulesets Setup

This document defines the **three-branch governance model** for `harmandeeppal/dwm3001cdk-firmware` and how GitHub Rulesets enforce it.

## 1. The Three Long-Lived Branches

No other permanent branches are allowed.

| Branch | Role | Direct Push | Force Push | Deletion | Allowed Merge Source |
|---|---|---|---|---|---|
| `plan` | North Star, specs, roadmaps, standards, ADRs, written docs | Blocked | Blocked | Blocked | `docs/*` |
| `dev` | Integration branch for active engineering, firmware, tools & CI | Blocked | Blocked | Blocked | `feat/*`, `fix/*`, `refactor/*`, `chore/*`, `test/*`, `ci/*`, `docs/*`, `plan`, `dependabot/*` |
| `main` | Stable, verified, HIL-qualified release baseline | Blocked | Blocked | Blocked | `dev` only |

Every temporary branch is **deleted immediately after merging**.

## 2. Planned GitHub Rulesets

Ruleset JSON definitions will be committed on `dev` under `.github/rulesets/` during the CI setup PR (Phase 2):

- `.github/rulesets/plan.json` — protects `refs/heads/plan`: no deletion, no non-fast-forward, PR required, review thread resolution required, merge commits allowed, required checks: `Validate Branch Promotion Path`, `Validate PR Title`, `Secret Scanning (TruffleHog)`.
- `.github/rulesets/dev.json` — protects `refs/heads/dev`: same protections + **strict** up-to-date branch required + required checks: branch promotion, PR title, secret scan, Python lint/type/test, C static checks + host ASan/UBSan tests, flash-safety guard.
- `.github/rulesets/main.json` — protects `refs/heads/main`: same protections as `dev`, plus release approval gate from repo owner before merging from `dev` (and HIL soak evidence documented in PR description).

> **Note:** Active GitHub Rulesets are applied *after* the corresponding workflow check names exist and have run green on GitHub, so PRs are never blocked on nonexistent status contexts.

## 3. Planned CI Workflows (`.github/workflows/`)

| Workflow | Purpose |
|---|---|
| `branch-protection-validator.yml` | Enforces allowed source → target branch promotion paths (`plan`, `dev`, `main`) |
| `pr-title-validator.yml` | Enforces Conventional Commit PR titles with lowercase subjects and valid scopes |
| `baseline-ci.yml` | Python (`ruff`, `mypy`, `pytest` + coverage, `validate_config.py`), C (`cppcheck`, `.clang-format`), host C unit tests (`-fsanitize=address,undefined`), protocol ABI contract tests, flash-safety guard |
| `security-gate.yml` | TruffleHog verified secret scan + GitHub Dependency Review on PRs |
| `codeql.yml` | CodeQL `security-and-quality` scan for `python` and host-compilable `c-cpp` |
| `weekly-audit.yml` | Weekly `pip-audit`, SBOM export, and full-history TruffleHog scan |

*Intentionally excluded from the reference template:* Docker build/publish workflows and web demo page deployment (this repo is embedded firmware + local serial tooling, not a containerized web service).

## 4. Applying Rulesets via `gh api` (After CI Is Live)

Run with explicit owner approval once `.github/rulesets/*.json` exist on `dev` and workflow check names are verified:

```powershell
gh api --method POST repos/harmandeeppal/dwm3001cdk-firmware/rulesets --input .github/rulesets/plan.json
gh api --method POST repos/harmandeeppal/dwm3001cdk-firmware/rulesets --input .github/rulesets/dev.json
gh api --method POST repos/harmandeeppal/dwm3001cdk-firmware/rulesets --input .github/rulesets/main.json
```

Verify active rulesets:

```powershell
gh api repos/harmandeeppal/dwm3001cdk-firmware/rulesets
```

## 5. Current Enforcement Status (28 December 2026)

- Strictly three long-lived branches exist on `origin`: `main`, `dev`, and `plan`.
- GitHub Actions CI workflows (`.github/workflows/`) are active on `dev` and `plan` (governance checks on `plan`; full embedded CI, security gate, CodeQL, and weekly audit on `dev`).
- GitHub Security & Analysis enabled: Dependency Graph / Vulnerability Alerts, Dependabot security updates, Secret Scanning, and Push Protection.
- GitHub Rulesets (`.github/rulesets/{plan,dev,main}.json`) are active and enforced for `plan`, `dev`, and `main`.
