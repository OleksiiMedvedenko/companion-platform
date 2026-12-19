# Engineering status

Last update: 2026-12-19 | Release: v0.1 Foundation + languages (release gate remains open) | Active increment: H2.11 Windows regression and physical LCD behavior/Stop PASS; combined launcher syntax passed, independent Ctrl+C cleanup not yet reported. H2.12 physical expression audition next. H2.9 firmware unchanged.

## Current checkpoint

| Area | State | Remaining work |
|---|---|---|
| Foundation / Studio | Existing I-006 browser/Production isolation gates passed previously; local H2.11 regression PASS (145 .NET, 67 Studio, lint/typecheck/build). | Remote browser CI rerun on Ubuntu 24.04 pending; release gate open. |
| A1 local AI | Local Ollama manual and backend verification passed. | A2 physical dialogue orchestration after LCD behavior integration. |
| H0/H1 | H1.2 RC display/LCD diagnostic confirmed; exact H1 snapshot restored after H28. | H1 remains the exact saved recovery image; retain factory OTA0. |
| H2 transport feasibility | PASS physical authentic WSS, correlated display ACK, physical LCD events, Stop state and fresh reconnect. | H29 permanent OTA1 VALID confirmed after exact full image readback and reboot. Physical reconnect, display ACK, two LCD events and both Stops passed. Physical H2.11 LCD behavior and Stop passed; full power-cycle/soak, autonomous credential/time bootstrap and remaining physical capabilities open. |
| Voice audition | Owner selected Oleksa B provisionally on PC; no device audio. | H4/AC-021/024 voice path, speech rate/naturalness, microphone/speaker and actual lip sync. |
| Motion/head sensors | Not implemented or authorized. | H3 board interface/power/limit review and separately approved motion prototype; head touch is not LCD. |

See [H2 physical evidence](H2-PHYSICAL-EVIDENCE.md) and [verification](VERIFICATION.md). Historical H28 recovery matched all 16 MiB of the saved H1 image. H29 acceptance compared the entire live PENDING and final VALID images; only reviewed OTA1/second metadata sectors differ from the H1 snapshot. Factory OTA0 and protected storage remain unchanged in observed readbacks. H29 is the current installed firmware; no further installation/acceptance/retry operations needed. This does not prove every runtime path. No voice, motors, camera, head sensor or new behavior engine was enabled. The local gateway is available only through the dedicated authenticated TLS route; development APIs and Ollama remain loopback-only.

## Next increment: Physical KoKo Studio / AC-010–015

1. Repository checkpoint complete: seven scoped commits ending at `d4f5396`; local backend/web, synthetic deployment and contract regression passed. Remote browser job failed during browser installation, not test execution. Pin its runner to Ubuntu 24.04; confirm rerun. Keep private evidence and builds outside Git.
2. H2.9 permanent acceptance completed ([runbook](H2-STABLE.md), [ADR-0018](adr/0018-guarded-permanent-firmware.md)). Preserve this exact build and recovery. Confirm ordinary full power-cycle/offline tap and VALID re-pairing as a short smoke check; no flash writes. Keep extended soak and autonomous pairing/time gates open.
3. [H2.10 physical Studio smoke](H2-STUDIO.md) passed for connected GUI, applied ACK, eight LCD events and disarmed/muted Stop state. H2.11 authenticated LCD event, bounded Blush display and correlated applied counter passed Windows and owner physical smoke. Single-console launcher syntax passed; process cleanup on Ctrl+C still requires owner observation. See ADR-0020.
4. Add explicit physical audition of all supported expressions in a separately reviewed wire/firmware increment, coordinated with the existing hardware milestones. Sequence A2, H3/H4 and voice/motion per [ROADMAP](ROADMAP.md) and ADR-0013; separately gate hardware activation. No milestone closure beyond the observed feasibility gate.

## Backlog and history

Original acceptance IDs and gates are retained in [ROADMAP](ROADMAP.md), [QUALITY-GATE](QUALITY-GATE.md) and [A1 local AI](A1-LOCAL-AI.md). See the [archived status log](history/STATUS-through-H2.8.md) for all historical increments I-001 through H2.8 preparation. Earlier task states and trial commands in history are not current instructions.
