# Engineering status

Last update: 2026-12-19 | Release: v0.1 Foundation + languages (release gate remains open) | Active spike: H2.8 physical feasibility PASS, H1 restored.

## Current checkpoint

| Area | State | Remaining work |
|---|---|---|
| Foundation / Studio | Existing I-006 browser/Production isolation gates passed previously; local checkpoint regression PASS (142 .NET, 56 Studio, lint/typecheck/build). | Remote browser CI rerun on Ubuntu 24.04 pending; release gate open. |
| A1 local AI | Local Ollama manual and backend verification passed. | A2 physical dialogue orchestration after stable H2. |
| H0/H1 | H1.2 RC display/LCD diagnostic confirmed; exact H1 snapshot restored after H28. | Confirm H1 physical face/touch after latest restore; retain factory recovery. |
| H2 transport feasibility | PASS physical authentic WSS, correlated display ACK, physical LCD events, Stop state and fresh reconnect. | Stable/reviewed H2 firmware lifecycle and persistence; production hardening, TTL/Stop visual and extended soak; no permanent H28 install. |
| Voice audition | Owner selected Oleksa B provisionally on PC; no device audio. | H4/AC-021/024 voice path, speech rate/naturalness, microphone/speaker and actual lip sync. |
| Motion/head sensors | Not implemented or authorized. | H3 board interface/power/limit review and separately approved motion prototype; head touch is not LCD. |

See [H2 physical evidence](H2-PHYSICAL-EVIDENCE.md) and [verification](VERIFICATION.md). All 16 MiB matched the saved H1 image before reset. This does not prove all runtime radio/storage paths or that H28 was accepted as a permanent OTA. No voice, motors, camera, head sensor or new behavior engine was enabled. H28 trial is closed; do not rerun its pinned installers or historical recovery/retry commands. The device is back on H1.2 RC storage state. The local gateway is available only through the dedicated authenticated TLS route; development APIs and Ollama remain loopback-only.

## Next increment: stable H2 / AC-010–015

1. Repository checkpoint complete: seven scoped commits ending at `d4f5396`; local backend/web, synthetic deployment and contract regression passed. Remote browser job failed during browser installation, not test execution. Pin its runner to Ubuntu 24.04; confirm rerun. Keep private evidence and builds outside Git.
2. Review permanent device lifecycle: recoverable application acceptance, protected storage boundaries, provision/reconnect without retyping credentials or unsafe persistence, explicit Stop/Mute and operator controls in existing Studio. Freeze any protocol change jointly in `contracts/device/v1`. Implement no speculative firmware behavior or network trust bypass.
3. Connect authenticated LCD events through the existing Application behavior engine with explicit LCD semantics, cultural/localization policy and TTL. Keep renderer presentation-only and reuse Studio Dot Matrix geometry. Validate actual device output and disconnect/reconnect again.
4. Sequence A2, H3/H4 and voice/motion per [ROADMAP](ROADMAP.md) and ADR-0013; separately gate hardware activation. No milestone closure beyond the observed feasibility gate.

## Backlog and history

Original acceptance IDs and gates are retained in [ROADMAP](ROADMAP.md), [QUALITY-GATE](QUALITY-GATE.md) and [A1 local AI](A1-LOCAL-AI.md). See the [archived status log](history/STATUS-through-H2.8.md) for all historical increments I-001 through H2.8 preparation. Earlier task states and trial commands in history are not current instructions.
