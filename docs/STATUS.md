# Engineering status

Last update: 2026-12-19 | Release: v0.1 Foundation + languages (release gate remains open).

## Current verification

187 .NET tests and 75 Studio tests passed, with lint, typecheck and Vite build.
The real isolated loopback gateway probe passed, including explicit dialogue mode,
correlated expression and Stop. Physical dialogue acceptance remains open.
H3 head motion follows read-only hardware review and separate motion approval.
## Dialogue and speech preview increment

Language markers cover common UK/PL/EN requests. The Ollama adapter retries clear
writing-system mismatches once within the existing deadline. Studio speech
presentation follows local browser speech events and blends the current face pose.
Owner confirmed mouth motion in Studio. Ukrainian humor and situational sarcasm
remain a qualitative refinement task under AC-022/023. Real local samples confirmed
language switching, with uneven humor quality. Physical speech remains unimplemented.

## Local dialogue evaluation

The Ollama adapter now uses the configured personality and current simulated
mood to shape tone. Humor remains optional and examples are encouraged when useful.
See [evaluation](LOCAL-DIALOGUE-EVALUATION.md) for limitations.

Studio defaults to sending up to three recent completed turns to the local provider,
with an operator toggle. The prompt names the language and distinguishes humor
from straightforward replies. Three additional local models were evaluated on
synthetic Ukrainian cases. None consistently met the desired conversational
quality. See [evaluation](LOCAL-DIALOGUE-EVALUATION.md) for results, limitations
and the optional launcher. Physical firmware is unchanged.

## Current checkpoint — H2.13 Stable

This checkpoint is applied only after the local H213 accepted full-image receipt and fresh VALID monitor have been verified by the checkpoint installer.

| Area | State | Remaining work |
|---|---|---|
| Physical LCD and transport | H2.13 accepted OTA1 VALID, 12/12 applied expression ACKs, owner confirms all visual effects and smooth return, four LCD touches/four applied reactions, Host Stop and physical hold. | Full unplug/power-cycle, H213 reconnect, sustained Wi-Fi/heap/render soak and everyday provisioning. |
| Local network | Authenticated TLS/WSS, scoped gateway, explicit arm, no replay, original safety retained. | Cold-boot pairing/time and credential strategy; no unreviewed persistent secrets or open ports. |
| Software | Windows 163 .NET and 70 Node tests; real loopback WSS including 5 s audition/Stop; lint/typecheck/build, target link; 432 native/Studio samples. | Verify remote CI after push; release foundation gate remains open. |
| A1/A2 AI | A1 local providers; A2 host and Studio opt-in dialogue expressions implemented, fake loopback verified. | Physical dialogue review and Ollama multilingual/latency checks remain open. See [A2](A2-DIALOGUE-EXPRESSIONS.md). |
| Audio, camera, head touch, motors | Reported working in factory mode, not integrated/validated under our firmware. | Separate H3 camera/head sensors/motion and H4 audio gates with read-only capability review, consent, safety and measured tests. |
| Storage | New acceptance evidence on D:; old C: recovery retained read-only. | Verified migration of older local backups and future provisioning storage; no deletion until separately approved. |

Original H1/H29/H212 recovery and factory OTA0 remain intact in verified readbacks. H213 metadata-only final acceptance compares exact full PENDING and VALID images and records fresh boot telemetry. Do not repeat flash/install/acceptance for routine use. Full hardware safety is not proven. Daily operation: see [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) and [H213-EFFECTS](H213-EFFECTS.md). New-chat starting point: [NEXT-CHAT](NEXT-CHAT.md). Next milestones: [ROADMAP](ROADMAP.md). Historical evidence: [VERIFICATION](VERIFICATION.md) and [H2-PHYSICAL-EVIDENCE](H2-PHYSICAL-EVIDENCE.md).
