# Engineering status

Last update: 2026-12-19 | Release: v0.1 Foundation + languages (release gate remains open).

## Current checkpoint — H2.13 Stable

This checkpoint is applied only after the local H213 accepted full-image receipt and fresh VALID monitor have been verified by the checkpoint installer.

| Area | State | Remaining work |
|---|---|---|
| Physical LCD and transport | H2.13 accepted OTA1 VALID, 12/12 applied expression ACKs, owner confirms all visual effects and smooth return, four LCD touches/four applied reactions, Host Stop and physical hold. | Full unplug/power-cycle, H213 reconnect, sustained Wi-Fi/heap/render soak and everyday provisioning. |
| Local network | Authenticated TLS/WSS, scoped gateway, explicit arm, no replay, original safety retained. | Cold-boot pairing/time and credential strategy; no unreviewed persistent secrets or open ports. |
| Software | Windows 163 .NET and 70 Node tests; real loopback WSS including 5 s audition/Stop; lint/typecheck/build, target link; 432 native/Studio samples. | Verify remote CI after push; release foundation gate remains open. |
| A1/A2 AI | A1 local Ollama and fake provider available. | A2 validated dialogue-to-expression physical output mode, no autonomous arm, audio or motion. |
| Audio, camera, head touch, motors | Reported working in factory mode, not integrated/validated under our firmware. | Separate H3 camera/head sensors/motion and H4 audio gates with read-only capability review, consent, safety and measured tests. |
| Storage | New acceptance evidence on D:; old C: recovery retained read-only. | Verified migration of older local backups and future provisioning storage; no deletion until separately approved. |

Original H1/H29/H212 recovery and factory OTA0 remain intact in verified readbacks. H213 metadata-only final acceptance compares exact full PENDING and VALID images and records fresh boot telemetry. Do not repeat flash/install/acceptance for routine use. Full hardware safety is not proven. Daily operation: see [WINDOWS-RUNBOOK](WINDOWS-RUNBOOK.md) and [H213-EFFECTS](H213-EFFECTS.md). New-chat starting point: [NEXT-CHAT](NEXT-CHAT.md). Next milestones: [ROADMAP](ROADMAP.md). Historical evidence: [VERIFICATION](VERIFICATION.md) and [H2-PHYSICAL-EVIDENCE](H2-PHYSICAL-EVIDENCE.md).
