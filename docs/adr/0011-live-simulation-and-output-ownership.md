# ADR-0011 — Live simulation and output ownership

Status: Accepted for implementation (I-005.4), verification pending.
Date: 2026-12-14

## Context

The Studio previously rendered only local preview expressions and read host state. The browser now needs to inject simulated events and display real host decisions without taking over behavior or replaying invalid commands.

## Decision

- Separate Live Simulation (default) and Expression Lab views. The lab remains offline, with its own local speech preview. Switches unmount the lab and discard pending live output; local appearance controls do not change backend policy.
- Use existing v1 HTTP routes. Generate unique event/correlation UUIDs and exact payloads, validate responses, confirm current state with a separate GET before displaying a command. No automatic POST retries or command replay from polling. An expired or mismatched revision/generation command is discarded.
- `LiveSession` owns polling, submission, local hold and cancellation; `livePolicy` owns TTL/command mapping. Stop preempts an in-flight normal request, invalidates the response ticket, clears presentation immediately, and requires explicit resume; resume waits for outstanding requests to settle. If stop cannot be confirmed, retain the local hold and show the request error. Mute permits visual output. Local time and monotonic elapsed time bound command lifetime. An active command gets a short poll interval; idle reads back off on failures. Hide/unmount releases output, timers and requests.
- Permit only exact numeric loopback Studio origins (5173 and 4173) in Development in addition to the existing host origin policy. Keep Kestrel loopback binding and Development route isolation. Do not rewrite Origin or add permissive CORS.
- No additional npm/NuGet dependencies, backend wire enum or firmware changes. Keep the existing renderer and local previews. Authenticated device transport remains v0.2.

## Consequences

A GET after POST adds latency but prevents displaying a reply already superseded by a known state transition. Cross-client updates are observed through polling, not a real-time guarantee. Requests that time out may already have reached the server; do not imply cancellation of a remote operation. Local hold is per browser session, not a persistent or physical emergency stop. Host restarts are not identified by a server instance ID in v1; full restart/session fencing and authenticated ACK/heartbeat are hardware protocol work. Live mode never receives externally initiated transient commands; only this client's correlated event responses produce presentation effects. Future push transport must retain the same validation/policy semantics. Full browser, origin and Release verification are required before the v0.1 gate.
