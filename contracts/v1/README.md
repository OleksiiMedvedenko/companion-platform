# Simulation contracts v1 — partial AC-002

These application-owned contracts describe local simulation, not a vendor API. The JSON Schema documents expected input; the C# DTO and validator enforce the supported subset at runtime.

## Events

`POST /api/sim/events` (Development only). Content-Type `application/json`, maximum body 4096 bytes. Non-empty UUIDs, `v: 1`, UTC `ts`, `source: simulator`. IDs are unique per logical event. Retry the identical envelope to deduplicate; a reused ID with different normalized content returns 409. Caller timestamp is metadata; cooldowns use host time.

| Event | Payload | Effect |
|---|---|---|
| `sensor.head_touch` | `zone` 1–3, `gesture: tap` | Blush and mood change |
| `desktop.login` | `{}` | Visual greeting; never implies identity |
| `simulation.idle_check` | `{}` | Manual eligibility/probability check; may produce a neutral `lookAround` face |
| `control.mute` | `{}` | Block audio and motion policy; retain display |
| `control.unmute` | `{}` | Clear mute only |
| `control.stop` | `{}` | Latch stop and invalidate old output |
| `control.resume` | `{}` | Clear stop; retain mute |

Normal events enter a FIFO channel with 64 pending slots. Full or closed admission returns 503; retry the identical event ID. Control events bypass the normal queue and share the state lock. Events expiring in the queue, stopped events and cooldown suppression consume their ID. Duplicate/conflict includes current state rather than original state and never replays a reaction. Cancellation before processing does not consume an ID; completed transitions are not rolled back.

## Response and reaction command

Successful event requests return HTTP 200 with `eventId`, `correlationId`, `outcome`, `state`, `reaction`, and `command`. Outcomes: `applied`, `suppressed`, `duplicate`; HTTP 409 for `conflict`. Control events may be applied with no reaction or command. Existing reaction and state fields remain; `isMuted`, `isStopped`, `outputGeneration`, `lastIdleCheckAt`, `lastSpontaneousAt` are additive state fields. An eligible idle check updates the state even when its random sample produces no command.

`reaction-command.schema.json` describes the optional `command` object: `v`, `id`, `type: device.reaction`, `correlationId`, `issuedAt`, `ttlMs: 2000`, `outputGeneration`, `payload` (emotion/animation). The host supplies issuance time and command ID. `ReactionCommand.IsExecutable` checks TTL, current generation and display policy. At the TTL boundary or after stop/resume the old command is invalid. No physical commands are dispatched by this API.

Invalid input: 400; non-loopback or disallowed origin: 403; production simulation route: 404; reused ID with changed content: 409; oversized body: 413; admission rejected: 503. See verification log for observed vs expected outcomes.

Replay cache: last 1024 unique accepted IDs per process, FIFO eviction; reset on restart. Cooldown touch 2 seconds, greeting 30 seconds; guest default, no audio/motion/AI execution. Clock rollback may prolong cooldown. Durable idempotency, handshake, ACK/completion, heartbeat, sequence, authenticated WebSocket lifecycle and physical resource dispatch remain open. Keep binary media separate.

## Dialogue v1 (Development HTTP)

`POST /api/chat` accepts [dialog-request.schema.json](dialog-request.schema.json) and returns [dialog-response.schema.json](dialog-response.schema.json). The server also enforces 600 UTF-16 code units (JSON Schema length counts code points), nonblank text, the existing 4096-byte HTTP body limit, nonempty UUID, exact JSON properties and supported locales. No private data or tools are accepted.

- `completed` / `fallback`: HTTP 200, text and emotion metadata; `suppressed`: HTTP 200, no text or emotion; `busy`: HTTP 503, no text or emotion. Invalid input: HTTP 400.
- Explicit mode > tutor target > reliable markers > previous reliable locale > configured default. A caller retains `language.lastReliableLocale` from a successful turn and resets it for a new session. No server-side history.
- A reply is not a device command. Mute/stop suppress dialogue; no playback, state mutation or physical action occurs. `correlationId` is tracing metadata, not a deduplication key.
- UTF-8 examples: `examples/dialog-uk.json`, `examples/dialog-pl.json`, `examples/dialog-en.json`. The provider is `fake` in this release.

`GET /api/personality` returns the [v1 read-only personality snapshot](personality-response.schema.json) in Development only, with the current validated configuration and provider name. No profile write route is exposed.
