# H2.1 / AC-002 | device/v1 contract and review history

**Current checkpoint (2026-12-19):** H28 physically exercised the pinned revision `811056551580` (see [evidence](../../../docs/H2-PHYSICAL-EVIDENCE.md)). `WIRE.md`, schemas and `REVISION.sha256` are the canonical wire contract; earlier draft stages below are historical. The revision is unchanged by this documentation update. A future stable-device or capability change requires joint review, schema update and new revision.


Draft only. No listener or physical dispatch. The existing Host ReactionCommand remains canonical. The proposed envelope carries that object unchanged, so the existing command ID, correlation ID, UTC issue time, TTL, generation and reaction survive. This draft uses the existing device.reaction name at the envelope level for routing. Never synthesize one from PetState or direct Ollama output.

The example array is a fixture containing two separate messages in opposite directions. Each connection uses a fresh authenticated session. Sequences start at 1 independently in each direction and never wrap. The example starts mid-session. Only a selected, explicitly armed device can render. Use the original 2000 ms deadline. Reject at equality, on stale generation, Stop, untrusted clock or disconnection. Never restart TTL on receipt. The draft limits outputGeneration to the exact nonnegative JS safe-integer range even though the host type is Int64. Stop on overflow. The schema alone cannot enforce these runtime conditions.

An applied ACK follows an accepted display submission. Match session, outstanding command ID, correlation and generation. Never treat receipt, timeout or a late ACK as permission to resend. The result field currently covers display only. Mute allows visuals under the existing arbiter. Stop clears active and pending reactions and invalidates earlier work. No new behavior reducer.

| Host animation | Emotion | Existing Studio pose |
|---|---|---|
| blush | happy | affection |
| greeting | happy | happy |
| lookAround | neutral | curious |

This table describes Studio intent. H1 uses only neutral and happy. The affection pose alone does not establish animated heart parity.

## Offline validation from repository root

- `node --experimental-strip-types scripts/verify-h2-studio.mjs` uses the real Studio guards and presentation policy with fixed times.
- `python scripts/verify-h2-display.py` uses the optional development validator jsonschema 4.26.0 with referencing for local Draft 2020-12 resolution. No runtime package changes. Each negative tuple selects reaction or ack, a dot path and its replacement value.

## Before freeze

Review the complete lifecycle in [H2 design](../../../docs/H2-DEVICE-DESIGN.md). Define identity, TLS provisioning and trusted time, exact clock bounds, handshake, controls and control ACKs, telemetry, LCD provenance, message limits and disconnect rules. Add shared stateful negative fixtures including duplicate JSON keys before parsing, late ACKs and reconnect. Verify both codecs, then pin one reviewed revision before implementing transport. No H2 code may rely on the current draft as a frozen contract.

## Offline lifecycle review

Run `node scripts/verify-h2-lifecycle.mjs` to exercise a deterministic model with the Studio command fixture. The test makes the following provisional assumptions. Welcome consumes gateway sequence 1. A gap invalidates the session. Reconnect starts stopped, muted and disarmed. An explicit authorized arm is abstracted as a control in the model. There is one pending display slot. Policy and expiry are checked again at frame submission. A six-second lease models missed heartbeats. The model accepts a precomputed conservative deadline and authentication verdict as test inputs. Neither is trusted wire data. No heartbeat renewal, actual TLS, token verification, paired-device authority, complete control schema, ID replay window or real display is implemented by this test. The contract is still a draft.

## Candidate implementation: conservative display window (H2.1a)

`anchorSeq` references the most recent validated device-originated heartbeat request used by the sender. `remainingMs` is floor(2000 - max(original host monotonic age, UTC age)), in 11..2000. It is not a new lifetime. The future adapter must bind the anchor to this authenticated session, record the device monotonic send time before transmission, and use only a recent matching anchor (age < 2000 ms). Never accept an anchor time supplied by the gateway. The candidate local deadline is the device anchor send time + remainingMs - 10 ms. The anchor precedes host dispatch, so elapsed outbound and inbound transport time consumes rather than extends the budget. The 10 ms allowance for clock rate/quantization and scheduling is provisional; measure and bound it on hardware before approval. Host monotonic age must originate at original command issuance, not dispatch; do not authorize a command if that stamp is absent or clock consistency is uncertain. Recheck at actual submission and clear to neutral at expiry or Stop without blending the old pose back in.

`DisplayExchange` prepares an actual `ReactionCommand` and matches ACK identity; it is not a dispatcher and does not verify physical pairing, session sequence, anchor or ACK freshness. `DisplayWindow` is a typed C++ presentation gate with one pending/visible slot; it deliberately does not parse JSON, negotiate TLS or manage sessions/controls. New-session and authorize calls must be driven exclusively by the future authenticated lifecycle adapter; never call them directly from decoded untrusted data. The renderer must hard-cut to neutral at Stop/expiry. No blind resend, including after a lost ACK. A later adapter must reject duplicate IDs, sequence gaps, stale ACKs/control revisions and heartbeat lease expiry. No physical UI implementation in H1 has changed.

Run `python scripts/verify-h2-host.py` to compile the offline .NET probe and compare its serialized candidate frame to the shared fixture. Native check: `g++ -std=c++17 -Wall -Wextra -Werror -pedantic firmware/tests/display_window_test.cpp -o display-window-test` and run the test executable. The native test samples the existing C++ geometric renderer; this is not a display submission ACK or screen parity measurement. The draft is still unfrozen. The heartbeat/control/auth schemas and stateful codecs are the next task.

## H2.1b | complete wire review candidate

The eight wire message names are now specified by [message.schema.json](message.schema.json), the original display schema and [WIRE.md](WIRE.md). `REVISION.sha256` pins the normative schema/doc bytes (including the shared v1 ReactionCommand). `session.example.json` and `session.cases.json` exercise the two directions and both ACK shapes. This candidate is ready for joint review in the unified monorepo; no real listener or installed C++ networking. The old display example is a standalone mid-session fixture, not the new ordered session trace.

`DeviceInboundReader` validates inbound device frames and `DeviceIngress` checks authenticated principal/contract/session and exact sequence. `SessionWindow` provides the native typed presentation gate (auth verdict and schema/hash validation supplied by a future trusted adapter). Both are unregistered/offline. `verify-h2-wss-mock.py` runs a real ephemeral 127.0.0.1 TLS WebSocket mock, feeds gateway frames to the native test adapter and returns ACK after simulated geometry submission. It is not the eventual gateway, JSON C++ decoder or physical LCD. No network except loopback. `verify-h2-session-host.py` runs the new .NET probe separately on the pinned SDK.
