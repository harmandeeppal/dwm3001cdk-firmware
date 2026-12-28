# Architecture Decision Records (ADRs)

ADRs document significant technical decisions that are costly to reverse, along with the context, trade-offs, and rejected alternatives.

## Index

| ADR | Title | Status | Date |
|---|---|---|---|
| [0001](0001-unified-firmware-ficr-identity.md) | Unified Firmware Binary with Boot-Time FICR Identity Resolution | Accepted | 2026-10-07 |
| [0002](0002-qorvo-sdk-and-ram-flash-guard.md) | Official Qorvo QM33 SDK 1.1.1 with Shadow RAM Flash Guard | Accepted | 2026-10-01 |
| [0003](0003-six-node-fira-star-topology.md) | Six-Node FiRa One-to-Many DS-TWR Star Topology | Accepted (Phase 3 Baseline; target superseded by 0005) | 2026-10-07 |
| [0004](0004-framed-binary-telemetry-protocol-v1.md) | Framed Binary Telemetry Protocol v1 and Exact Integer 60 Hz Causal Alignment | Accepted | 2026-10-12 |
| [0005](0005-six-node-15-pair-uwb-mesh.md) | Six-Node 15-Pair Pairwise UWB Mesh via 5-Session Staggered FiRa One-to-Many | Proposed | 2026-12-28 |

## When to Write an ADR

Create a new numbered ADR (`NNNN-short-kebab-title.md`) whenever a change:

- Alters UWB topology, radio stack, or flash/calibration protection strategy.
- Introduces a breaking change to the wire protocol (`v1` → `v2`) or dataset schema.
- Changes hardware identity provisioning, MCU/RTOS choices, or gateway architecture.
- Accepts a notable long-term trade-off or constraint.

## Template

```markdown
# ADR-NNNN: <Short Decision Title>

- **Status:** Proposed | Accepted | Superseded by ADR-XXXX
- **Date:** YYYY-MM-DD
- **Decision Drivers:** <Key constraints or risks>

## Context
<What problem forced this decision and what facts mattered?>

## Decision
<What we chose to do.>

## Consequences
- **Positive:** <Benefits gained>
- **Negative / Risks:** <Trade-offs accepted and mitigations>

## Alternatives Rejected
- **<Option A>:** <Why rejected>
```
