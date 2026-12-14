# Changelog

## Unreleased — v0.1 foundation

### I-006 — Foundation release review (2026-12-14)

- Record Windows Release build, 117 passing backend tests, 50 passing web tests, lint and production build.
- Record successful full browser and Production isolation checks (25 PASS lines; no browser page errors).
- Retain outstanding supported-toolchain, dependency, smoke, accessibility and CI evidence before tagging v0.1.0.
- Documentation only; no application or dependency changes.

### I-005.3.1 — Speech articulation and optical tear polish (2026-12-14)

- Vary mouth spread and asymmetry with waveform activity, smoothed bounded random offsets and silence reset.
- Refine the Soft tear with clipped translucent shading, reflections and detached stretch; preserve impact rings and matrix style.
- Add four logic cases and document the multilingual neural voice shortlist and acceptance matrix.
- Retain the original I-005.4 live integration scope and defer final TTS to v0.3.
- No backend, lockfile, dependency or voice asset changes.

### I-005.3 — Speech preview and face refinement (2026-12-14)

- Default to Dot Matrix and preserve Soft as an alternative.
- Add local synthetic EN/PL playback, waveform-driven mouth motion, hollow contours and independent emotion effects.
- Refine the glass tear and add animated water impact rings in both renderers.
- Release playback resources on stop, reset, tab hiding and unmount.
- Record six new logic tests, ADR-0010, formatting preferences and voice acceptance checkpoints.
- No backend or package dependency changes.

### I-005.2 — Expressive Face (2026-12-14)

- Replace abrupt face changes with a shared cubic pose model and eased transitions.
- Add gradient soft and round-dot matrix styles, twelve expressions, animated tears, hearts, sleep, surprise and anger markers.
- Add randomized blink variation, double blinks, gaze, breathing, settling motion and a static reduced-motion frame.
- Extend the local pet effect to 3.2 seconds and restart it on repeat touches.
- Back off host state polling after connection failures; keep the API and package manifests unchanged.
- Record I-005.1 developer verification, ADR-0009, updated face design and nine new tests.

### I-005.1 — Studio foundation and Soft Pixel expression lab (2026-12-14)

- Add a React/TypeScript/Vite workspace, strict type checks, lint configuration and Web CI.
- Add an original SVG face with eight expressions, temporary affection on petting, adjustable color and optional pixel accents.
- Add randomized blink/gaze presentation, timer cleanup, reduced-motion support and EN/PL/UK interface catalogs.
- Add a validated, read-only host state panel with loopback proxy and reconnect polling. No backend changes or live event controls.
- Record 24 passing developer-reported backend smoke checks, upstream references, ADR-0008 and face design notes.
- Eight dependency-free frontend logic tests passed; npm lockfile, full frontend checks and browser acceptance pending.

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

## I-005.4 — Live host integration (2026-12-14)

- Separate Live Simulation and Expression Lab; default to live view.
- Add validated v1 event submission, command mapping, confirmed state, TTL, revision and generation checks.
- Add touch zones, login/idle events, mute/unmute, stop/resume and event receipt. Stop preempts pending output and failed confirmation retains local hold.
- Allow only exact local Studio origins in Development; keep host loopback binding and production isolation.
- Add eleven web tests, eleven .NET origin-policy cases and proxy smoke script; record verification status.
- Document FACE-001 (timed mouth cues) and AI-001–008 (local-first intelligence, hardware profile and future resources/routing). No model or firmware changes.

### I-005.4.1 — Acceptance notes and behavior backlog (2026-12-14)

- Record 15 passing developer proxy smoke checks and manual UI feedback.
- Clarify manual idle probe eligibility and distinguish suppression from an eligible no-action roll.
- Track playful repeated-touch responses and idle diagnostics (BEH-001/002).
- Documentation only; I-005.5 remains next.

### I-005.5 — Dialogue and personality UI

- Connect the existing v1 chat endpoint to Studio with localized per-turn language, tutor and humor controls.
- Validate reply identity, language continuity and policy; bound transient session history and cancel stale requests.
- Add read-only host personality snapshot and proxy smoke checks.
- Preserve the live face command boundary and document the idle no-action observation.

### I-005.6 — Quality and integration

- Record the nine passing I-005.5 manual acceptance scenarios, including offline session clearing.
- Distinguish blocked idle checks, eligible quiet results and commands accepted or declined for display; preserve existing behavior policy.
- Add deterministic idle outcome regression cases, narrow-layout safeguards and transcript focus styling.
- Add isolated browser and Production route checks, a dedicated CI workflow and an explicit release evidence checklist.
- Preserve runtime dependency versions and the existing npm lockfile; explicitly allow the two synthetic WAV fixtures in Git while keeping all other WAV files ignored. Automated integration and release verification remain pending.


### I-005.6.1 — Browser gate diagnostics

- Record the passing Windows Release build and all 117 xUnit cases.
- Detect an outdated Studio preview before running integration scenarios.
- Verify the idle HTTP response, event identity, suppression and absence of a command before asserting the localized receipt.
- Print event outcome and receipt details on failure. Preserve the existing behavior and release gate; full browser verification remains open.
