# ADR-0027 — Device capability contract

Date: 2026-12-22 | Status: Accepted for stage 2 implementation, 2026-12-26. Not frozen.
Scope: H3 / AC-010–015, H4 / AC-021/024. Draft contract only. No firmware, Host, listener or device change.

## Context

H2.13 supports display and LCD touch. The [hardware foundation plan](../HARDWARE-FOUNDATION-PLAN.md) requires a host contract for head touch, camera, motion, speaker and microphone before implementation, each enabled separately. device/v1 permits only text messages up to 4096 bytes and forbids media. Accepted devices and revisions must keep working.

## Proposed decision

Add [v2-capabilities](../../contracts/device/v2-capabilities/WIRE.md) as a negotiated extension of the H2.13 revision. Reuse the v1 session, sequence, anchor, TTL, generation, arm, ACK and Stop rules. Add an expiring operator grant per capability, named motion actions, one-shot capture, push-to-talk and latched faults. Carry media on a second authenticated WSS connection.

Deviations from v1, with reasons:

| Deviation | Reason |
|---|---|
| Separate ACK type with reasons, plus an End message | v1 ACK has no reason field, and captures, moves and audio outlast their start |
| Grant and operation bounds separate from the 2 s TTL | TTL limits a stale start. It cannot describe a 10 s recording |
| Capability frames use a bounded outbox before the 4-slot send ring | Several ACKs, Ends and faults could otherwise overflow it and close the session |
| Late media is discarded for a bounded time | Control and media are not ordered with each other, and one ended operation must not end unrelated grants |
| Revoke and release have no TTL | Dropping a late request to reduce activity would be less safe |
| Capture indicator survives Stop until the sensor stops | Clearing it earlier would misreport an active sensor |
| Mute also ends microphone grants | The Host treats audio and motion as forbidden when muted. Applying it to input is the cautious reading |

## Media transport

| | A: second WSS connection (recommended) | B: chunks on the control connection |
|---|---|---|
| v1 rules | Control stays text-only and unchanged | Needs binary, or base64 with a third more data |
| Stop and heartbeat | Independent TCP stream and queue. Shares Wi-Fi and CPU | Stop waits behind speaker data already queued or lost in TCP. ACK and heartbeat wait behind camera and microphone data |
| Failure | Media can fail alone | A media error ends the control session |
| Memory | Second TLS context, task and buffers while a media grant is active | One TLS context |
| Complexity | Second handshake and session binding | Chunk scheduler, and larger device queues (send slots are now 512 bytes, four deep, 250 ms maximum age) |

Recommend A because Stop must not depend on media flow. Its risk is internal RAM. Recorded free heap was 264,208 bytes idle and about 154,500 bytes connected. That difference includes Wi-Fi, worker and TLS, so the cost of a second TLS context is unknown. If A does not fit, reconsider B with small chunks and one chunk in flight, as a new review.

Measure before freeze, on the target and with separate approval:

- Minimum free internal heap and largest free block with both connections, and during the second handshake.
- Second handshake time and its effect on frame time and heartbeat RTT.
- Time from Host Stop write to output cut and to ACK, idle and under camera, speaker and microphone load, including packet loss. Report p50, p99 and maximum for A, and for B if A is in doubt.
- Snapshot transfer time, audio start latency, underruns, and stop latency while frame acquisition blocks.

## Alternatives

- Change `gateway.control` to carry capability flags: rejected. It alters a frozen message and mixes one arm with several permissions.
- Let arm enable all capabilities: rejected. The plan requires separate permission.
- Raw or numeric motion parameters: rejected. Limits belong to calibrated firmware.
- HTTP upload or UDP audio: rejected. Another trust path without a shown need.
- Compressed images or audio: deferred. It adds a dependency before a measured need.
- RGB: deferred. The driver, bus path and power limit are not verified on this board. It gets its own small revision.

## Open questions for the owner

| ID | Question | Recommendation |
|---|---|---|
| O-1 | On Stop, does the servo hold or release torque? Also for disconnect, fault and idle. Holding keeps the head up but can press on a trapped finger and heats the servo. Releasing removes force but the head may drop. | Decide after a supported, unpowered drop check. Candidate: stop the trajectory, hold briefly at reduced torque, then release. Release at once on overcurrent. |
| O-2 | Motion range, speed, current and maximum move time | Leave TBD until calibration. Motion stays `notCalibrated`. |
| O-3 | Grant limits: 60 s camera, motion, microphone and 300 s head touch, speaker | Accept for the trials, review after use. |
| O-4 | Does mute also block the microphone? | Yes. |
| O-5 | Media on a second connection | Accept as the candidate, subject to measurements. |
| O-6 | Is the camera grant reusable until expiry or good for one snapshot? | Reusable for 60 s, one explicit request per snapshot. |
| O-7 | Defer RGB | Yes. |
| O-8 | Guest sessions and roles | Deferred. Owner only for now, see below. |

Owner decision, 2026-12-26: O-3 to O-7 accepted as recommended. O-8: everything is the owner for now. Do not build guest or role checks. They stay planned under AC-033 and must exist before anyone else uses the robot. Working choice for O-1 since 2026-12-27: end the move, release torque, motor power off; the owner confirms it before the first motor trial. O-1 and O-2 stay open and block any motion image.

Also TBD from measurement: head zone order and debounce, speaker volume limit, camera start, stale-frame, drain and End bounds, motion End bound, and the provisional 500 ms and 1 s audio buffers.

## Consequences and verification

The Host needs a second exact path, session-bound grants in the operator API and a new allowlisted hash. Firmware needs a second bounded connection, separate buffers and per-capability owners. The owner approved starting both on 2026-12-26. H2.13 behavior and all existing revision hashes stay unchanged.

`scripts/verify-h3-contract.py` checks schemas, shared cases and a deterministic model of the stateful rules. It proves internal consistency only. Memory, latency, wiring, power, motion safety, capture and audio remain unverified.
