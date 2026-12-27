# Agent Workflow

How an AI coding agent or human engineer picks up, executes, verifies, and hands over work in `dwm3001cdk-firmware`.

## 1. Start

1. Read [AGENTS.md](../../AGENTS.md), the [Product North Star](../PRODUCT_NORTH_STAR.md), the [roadmap](../plan/roadmap.md), and the standards for the area you are changing.
2. Read the **actual source code and tests** — do not rely on older status notes alone if code has moved.
3. Run `git status` and `git branch -vv`. Confirm you are branching off the right base (`plan` for docs, `dev` for engineering work). If there is uncommitted or untracked work you did not create, leave it untouched and ask before acting on it.
4. Run the relevant existing checks once to establish your starting baseline.
5. Check whether physical hardware is attached before planning any flashing or Hardware-in-the-Loop (HIL) step.

## 2. During Execution

- **Smallest change that meets the need**, accompanied by its tests and doc updates.
- **Stay strictly on a short-lived branch** (`docs/<topic>` off `plan`; `feat/`, `fix/`, `refactor/`, `chore/`, `test/`, `ci/`, `docs/` off `dev`). Never commit directly to `plan`, `dev`, or `main`.
- **Two agents never edit the same file concurrently.**
- **Log unrelated defects in [roadmap.md](../plan/roadmap.md)** instead of silently fixing them in passing.
- **Stop and ask for human approval before:**
  - Flashing any physical DWM3001CDK board or nRF52840 gateway dongle
  - Running commands that delete files, rewrite git history, or modify GitHub rulesets/settings
  - Making architectural pivots, wire-protocol breaking changes, or large downloads
  - Committing, pushing, or merging when the user has asked to review first

## 3. Finish & Handover Report

Meet the [Definition of Done](engineering-standards.md#7-definition-of-done), then report using this exact structure:

```markdown
- Summary:
- Behaviour / doc changes:
- Commands run, with results:
- NOT RUN, and why (explicitly state HIL / hardware status):
- Remaining defects, risks, and assumptions:
```

## 4. Pre-PR Review Checklist

- [ ] Scope matches the requested task and aligns with the [Product North Star](../PRODUCT_NORTH_STAR.md).
- [ ] Branch name and commit/PR title follow [CONTRIBUTING.md](../../CONTRIBUTING.md).
- [ ] [Design self-review](design-principles.md#4-self-review-before-each-commit) passes.
- [ ] Tests cover success, failure, and boundary cases (and fail without the fix).
- [ ] Any skipped, removed, or weakened test is named explicitly with justification.
- [ ] Zero secrets, large binary dumps, local machine paths, or proprietary SDK files were added.
- [ ] Flash safety rule preserved (`--sectorerase` only; Sectors 126–127 and UICR untouched).
- [ ] Claims in all updated docs match what the code does today.
