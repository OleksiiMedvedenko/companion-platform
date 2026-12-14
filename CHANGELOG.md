# Changelog

## Unreleased — v0.1 foundation

### I-004 — Fake dialogue and language routing (2026-12-14)

- Add a local provider port, fake multilingual replies, validated personality settings and explicit/tutor/auto language selection.
- Add Development-only chat endpoint with bounded admission, cooperative cancellation and stop/mute suppression.
- Add v1 schemas, UTF-8 fixtures, tests, smoke checks and ADR-0007.
- Record upstream design decisions; no dependency changes.

### I-003.2 — Upstream reference checkpoints

- Assign stable reference IDs and link research candidates to existing roadmap tasks.
- Record persona, procedural expression, idle motion, device transport and hardware evaluation notes.
- Add an adoption ledger and review requirements for third-party code and assets.
- Record developer-reported I-003.1 success; retain outstanding smoke and exact test evidence.
- No application or dependency changes.

### I-003.1 — Test cancellation compliance

- Pass the active xUnit cancellation token to all 20 previously uncovered simulation calls.
- Preserve test assertions, package versions and warnings-as-errors.
- Record the upstream reference review for upcoming milestones.
- Developer reported the build fix worked on 2026-12-14; exact test summary and smoke evidence remain open.

### I-003 — Bounded event processing and behavior policy

- Add single-reader bounded event ingress, backpressure, cancellation and queue expiry.
- Add stop/resume generations, mute/unmute controls and resource policy.
- Return versioned display commands with correlation IDs and TTL.
- Add a manual context-weighted idle check with deterministic test samples and no-action outcomes.
- Add unit cases, contract fixtures and a PowerShell smoke script.
- Build, tests and I-003 smoke verification pending.

### I-002 — Package restore configuration

- Restrict repository package sources to nuget.org and configure source mapping.
- Preserve central package versions and warnings-as-errors.
- Document package restore and startup project selection.
- Local host startup and head-touch API smoke passed on 2026-12-13; complete test results pending.

### I-001 — Foundation

- Establish the product-neutral repository, architecture, toolchain baseline and CI definition.
- Add a versioned simulator event subset, strict HTTP JSON validation and example fixtures.
- Add pure touch/login behavior, guest defaults, server-clock cooldown and bounded in-memory replay detection.
- Add local-only Development endpoints, 33 declared xUnit cases and reproducible smoke requests.
- Document architecture decisions, hardware readiness, status, verification status and ordered next tasks.
