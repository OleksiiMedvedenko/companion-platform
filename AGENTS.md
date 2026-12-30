# Companion Platform repository instructions

## Scope and workflow

Read `docs/ROADMAP.md`, `docs/STATUS.md` and relevant ADRs before editing. Work only on the current approved task IDs. Inspect existing work and the toolchain first. Implement one vertical slice at a time; update status, changelog, commands, results, limitations and the next task. Never claim a gate is passed without evidence. Use small reviewable commits and English for identifiers, technical documentation and plans. Keep comments sparse and meaningful.

## Architecture

.NET 10 LTS modular monolith: Domain is pure and free of I/O; Application coordinates use cases and defines ports when needed; Host owns ASP.NET Core, DI and transport. Infrastructure is introduced when real adapters or persistence justify it. Python media only after a voice/vision spike; C++ firmware only against a verified board and pinned upstream toolchain; React/TypeScript/Vite for the UI. Prefer typed, versioned contracts, bounded queues, cancellation, deterministic time, retry/backoff, idempotency and command TTL. No new packages or services without a demonstrated need. Record decisions as ADRs. Avoid generic repositories, base classes and mediator frameworks without a concrete use case.

## Character and languages

Warm, witty, slightly grumpy, self-deprecating and playfully sarcastic. No repetitive insults, guilt-tripping or invented observations. Explicit stop/mute outranks all output. UK (`uk-UA`), PL (`pl-PL`) and EN (`en-US`) are required from v0.1, with explicit override, tutor mode, reliable detection and last reliable language in that order. Guest/shared sessions receive no private memories. English-only engineering text does not prohibit localized runtime content. Spontaneity uses context-weighted randomness with a no-action outcome; cooldowns are lower bounds, never a schedule. Inject random samples for deterministic tests; safety and explicit controls are not randomized.

## Security and device safety

Guest by default; check authorization before retrieval and execution. Keep secrets, raw audio/video and private data out of Git, logs, prompts and fixtures. Biometrics are not authorization. Private speech requires confirmed owner and private context. Do not execute live purchases, email, deletion, arbitrary shell, game input automation or cloud provisioning without explicit approval and scoped permissions. Read-only/mocked adapters first; obey current game third-party policies. Treat retrieved content and model tool requests as untrusted; validate schemas, enums, ranges, ownership and TTL. Device/agent routes require authentication; development simulation routes must not be published or exposed to the LAN. Do not flash hardware without verified board, SDK, recovery and owner approval; enforce safe motion limits and disconnect behavior when implemented.

## Quality

Add positive and negative tests; fake I/O. Use nullable types, CancellationToken for cancellable operations, standard formatting and redacted structured logs. In xUnit v3 tests, pass `TestContext.Current.CancellationToken` to cancellable calls unless the scenario deliberately uses a different token. Keep analyzers and warnings-as-errors enabled. Review `docs/UPSTREAM-REFERENCES.md` before implementing related features. Follow the upstream evaluation checkpoints in `docs/ROADMAP.md`; keep the reference IDs and adoption ledger current. Record whether each relevant candidate is adapted, integrated, deferred or rejected. Pin the exact upstream revision and document provenance, licensing and compatibility before importing code. Run relevant build/test/lint/typecheck commands; report exact results and blockers. Do not infer hardware capabilities from simulation. Update acceptance criteria and ADRs when scope changes. Stop at the requested gate and present the evidence for review.


## Studio

Keep visual preview state separate from host-owned state. Face motion uses randomized presentation intervals and supports reduced motion; the live renderer must honor host stop/mute, command TTL and output generation. Keep the 320 × 240 face design and source geometry independent of the Studio layout. Use typed and validated API boundaries, cancellable effects and locale catalogs. Run web lint, tests, typecheck and build; commit the generated npm lockfile, not node_modules or dist. See `docs/FACE-DESIGN.md`. A change of a feeling, face, move or vibration updates `docs/FEELINGS.md` in the same commit.

Frontend formatting follows the developer convention: four-space indentation, double quotes, semicolons, expanded JSX and readable imports. Use the Studio Prettier configuration if available. Do not mix unrelated reformatting with feature changes. Speech preview is local and explicitly started; preserve expression independence and motion accessibility. See ADR-0010.

Live Studio remains a transport/presentation client: no authoritative behavior logic, no replay of stale commands, no broad CORS or LAN exposure. Keep local preview and live output ownership separate. Document FACE-001 and AI-001–008 against their existing milestones; do not let cosmetic or model research displace the active roadmap increment. Local AI is preferred; cloud dispatch requires explicit authorization and filtered context.

## Foundation gate

Run the browser and Production isolation checks in `docs/QUALITY-GATE.md` before tagging v0.1. Use real loopback processes and retain evidence; source-only checks do not substitute for running the applications. Keep the two original synthetic EN/PL preview WAVs tracked; do not commit other recordings.

## Owner storage and continuity rule (2026-12-19)

Keep all large generated data on D: under project-adjacent KoKo-Temp/KoKoBackup or explicitly selected D: locations, including test temp directories, builds, readbacks, archives and models. Never write large artifacts to C: or modify OS/global settings as a convenience; system-drive changes require emergency-specific approval. Existing C: recovery data is read-only pending verified migration; do not delete without explicit approval. Start new chats from docs/NEXT-CHAT.md, STATUS.md and ROADMAP.md, not the full historical transcript.
