# ADR-0007 — Local dialogue and personality boundary

Date: 2026-12-14 | Status: Accepted | Scope: AC-005, AC-006 (I-004)

## Context

The simulator needs three-language text dialogue without a physical device or a paid AI account. Character configuration should not be coupled to a provider SDK, physical expressions or session history. REF-005 demonstrates a useful separation of character packs from dialogue and presentation. REF-008 describes interchangeable chat clients.

## Decision

- Use an application-owned `IAiProvider` port and a stateless `FakeAiProvider` in Host. Introduce Infrastructure when real I/O exists. No extra NuGet dependencies.
- Keep validated immutable traits under `Personality` in Host `appsettings.json`. A separate pack format is deferred; `prompts/personality.md` defines the character guide for the real-provider spike. Fake replies use humor and playfulness thresholds and respect per-turn humor/tutor settings; other traits are data for future behavior work.
- The domain `LanguageRouter` chooses explicit mode, tutor locale, conservative marker detection, previous reliable locale, or profile default in that order. Mixed/short/unrecognized input does not establish a new locale. The client owns the last reliable locale and resets it when switching sessions. No global session or conversation history.
- Expose Development-only loopback `POST /api/chat` using strict v1 JSON, a correlation ID, 600 UTF-16 code-unit input/output limits and existing 4096-byte body limit. No private memory, tool requests, persistent messages or physical output. One turn at a time; reject concurrent turns with 503. A cooperative five-second provider cancellation deadline and localized fallback handle expected provider failures and malformed replies. Caller cancellation propagates.
- Suppress dialogue under mute/stop. Compare a separate permission generation before and after the provider call so mute/unmute or stop/resume cannot revive a stale in-flight reply. This does not invalidate existing display commands on mute or make HTTP delivery atomic with controls. The future UI must discard stale presentation after a local control; audio/device dispatch requires its own final arbitration and cancellation.
- Report semantic emotion metadata only; do not mutate pet state or dispatch a command from a chat reply yet.

## Consequences

Local dialogue can be tested independently of external services. Marker detection is deliberately limited to known examples; it is not a general language classifier or a measured accuracy claim. The fake provider is a fixture, not an intelligent conversation engine. Provider streaming, history, real language detection, structured tools, full tutor behavior, action dispatch and per-profile settings are deferred to their roadmap tasks.

Revisit the provider adapter at AC-022/023 and persona packs at AC-031/033. Do not import upstream code or dependencies without an adoption review.

The local marker list now covers additional common requests in all three languages. The Ollama adapter makes one corrective request for clearly mismatched writing systems within the existing deadline. This check excludes code snippets and cannot distinguish Polish from English by script alone. Short or mixed input can still retain the previous locale.
