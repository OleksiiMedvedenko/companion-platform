# ADR-0012 — Studio dialogue session and personality presentation

Date: 2026-12-14 | Status: Accepted | Scope: I-005.5 / AC-004, AC-005, AC-006

## Context

The existing local chat endpoint provides language selection and semantic emotion, not physical commands. The Studio needs a text conversation surface without creating a second behavior engine or pretending to have persistent memory.

## Decision

- Use the existing v1 chat endpoint and a typed HTTP adapter. Validate correlation, provider, privacy, result shape, locale precedence and continuity. Treat a structured 503 busy response as a normal outcome, not a reason to retry automatically.
- Keep up to 30 confirmed turns and the last reliable locale in browser memory only. Only current text, request options and the last reliable locale go to the server. Clear session and leaving Live reset the transcript and continuity. No local storage, cloud or persistent history.
- One outstanding request. Cancel on local control actions, hidden tab, permission changes, clear and disposal; discard late responses. Confirm current host state before accepting text. A request failure leaves the draft available for a deliberate retry. Do not retry automatically.
- Keep the existing immutable host profile; expose a Development-only read-only v1 `/api/personality` snapshot with no-store. UI permits per-turn language, tutor target and humor settings only. Profile editing and persistence are later tasks; do not make a client-side slider masquerade as an applied host setting.
- Chat displays semantic emotion as metadata, not a device command. Live face remains owned by the event command path. Text-only waiting is a UI state, not actual listening, speaking or TTS. No automatic voice playback.

## Consequences

The UI can exercise all three languages and actual host configuration without provider credentials. The fake provider is stateless and cannot understand prior messages. Local cancellation and post-response state checks reduce stale presentation; these are not an atomic distributed output guarantee. External mute/unmute between observations or a host restart with the same generation can be indistinguishable to the client. A versioned output epoch and final dispatch arbitration remain future device/voice work. Browser and Production isolation checks remain I-005.6.

REF-005/008/009 remain the persona/provider boundaries; REF-011 and REF-022 guide effect cleanup and Minimal API DI. No new packages or upstream code.
