# Previous handoff - historical checkpoints

This archive preserves earlier instructions and evidence. Use [NEXT-CHAT](../NEXT-CHAT.md) for current priorities.

# Companion — start here (H2.13 checkpoint)

## Proposed next priority

Read [hardware foundation plan](../HARDWARE-FOUNDATION-PLAN.md), STATUS and ROADMAP.
If approved, start with the inert H3/H4 baseline, toolchain and safety review.
Do not flash, power motors or capture media without separate scoped approval.
The earlier brain-first priority remains pending the owner's decision.

## Current priority — brain evaluation

Read `docs/ai/brain-priorities.md`. Start with repeatable local dialogue
evaluation using the existing harness and synthetic cases. The Release harness
build passed with zero warnings and errors. Live model quality has not yet been
measured in this increment. Camera work is parked, and hardware checks remain
separate. No cloud dispatch or flashing is authorized by this plan.

## Dialogue quality follow-up

Read `docs/ai/dialogue-quality-follow-up.md` for owner feedback, the context
limit and the proposed provider comparison. Cloud tests need explicit approval
and a spending limit. H3 remains open as described below.

## Latest H3 preparation

DisplayAccess and M5DisplayAdapter are candidates. Native mock passed. Full
linking is blocked by Windows Arduino path handling. See H3-HARDWARE-REVIEW.md.
No device access or flashing was performed.

CameraSession.hpp and SdkCameraAdapter.hpp provide a compile-only lifecycle
candidate. Read the camera session section in H3-HARDWARE-REVIEW.md. Next map
M5GFX bus access and audit SDK failure cleanup and stop latency.

SharedBusGate.hpp passed a native mock test and target compilation. Review
actual display/touch call sites and SDK failure cleanup next. The gate has no
hardware integration.

Read H3-HARDWARE-REVIEW.md. K151 pin mapping passed target checks. The SCCB
follow-up found an ownership guard in the installed binary. Next verify borrowed
cleanup and shared-bus serialization with mocks. Make local commits as work
completes. Push only when the owner requests it at the end of the day.

## Current H3 preparation

The ESP32-S3 partial link and K151 pin checks passed. Physical access, flashing
and motion require separate approval. Game reactions are deferred.

## Current multilingual normalization increment

Read `docs/ai/multilingual-normalization-design.md` and
`docs/ai/multilingual-t9-results.md`. Original chat text and qualified
correction readings are now separate. The canonical synthetic Ukrainian
phrase is repaired. The 120-case synthetic set yielded 86 exact matches and
two incorrect edits. It informed development and now serves as a regression
set. A fresh independent evaluation and model factuality remain open.
`-NoContextualText` is the rollback switch. Use D: for all generated data.

## Current contextual text review

See [CONTEXTUAL-TEXT](../CONTEXTUAL-TEXT.md) and ADR-0026. The Ollama launchers enable contextual text by default. Review spoken UK/PL/EN phrases, unknown terms and long audio playback after restart. See [local facts](../LOCAL-FACTS.md). No hardware changes were made.

Use this handoff after the H2.13 checkpoint commits and push. The repository is authoritative; do not replay archived commands or ingest the long chat. Start by reading AGENTS.md, docs/STATUS.md and docs/ROADMAP.md; inspect git status/log and the relevant code before proposing changes. If this file is supplied independently, confirm the checkpoint and fresh VALID telemetry actually completed; do not infer acceptance from a candidate build.

## Owner and working style

Olek, Windows, Ukrainian conversation; identifiers/docs in English. Project path: `D:\Olek\my projects\Assistant_Koko\companion-platform`. PowerShell 5.1, Python 3.12, .NET 10, Node/Vite React. Prefer one concise command and one logical change at a time; no stressful timed physical test scripts. Owner tests visuals manually in Studio. Stop and explain blockers; do not ask for Wi-Fi password repeatedly.

**D: data-drive rule:** all large new readbacks/backups/builds/test temp/model files on D: sibling KoKo-Temp/KoKoBackup; never silently use C:. Existing older C: backups and protected pairing profile remain untouched until verified migration. No credentials, raw flash, ELF/map, generated binaries or private logs in Git. No force push, no unreviewed flash.

## What is already working

- ESP32-S3 StackChan display firmware H2.13 (valid checkpoint gated by exact readback and fresh boot), physical LCD tap reactions, manual 12 poses including animated affection hearts, sad tear/ripple, anger mark, Zzz, surprise marks, thinking dots and smooth return. Up to 5 s explicit audition, final 400 ms fade, original 2 s freshness/reaction limit. Stop clears immediately.
- Scoped authenticated private Wi-Fi/TLS/WSS gateway (5081), host 5080 loopback, Studio 5173 loopback. Provisioning with USB COM3/physical hold using existing profile; no password prompts. Device data after cold boot stays volatile. Legacy H29/H212 contracts supported explicitly.
- H213 actual review 12/12 ACK, 4 taps/4 reactions, both Stops, READY at 174473 ms; owner confirms visuals and return. Windows regression 163 .NET / 70 Node, real WSS including long audition, typecheck/lint/build and target compile; host GCC/Node 432 full-face parity samples. Owner reports everyday H2 reconnect and A2 physical dialogue checks passed. Long soak telemetry remains open.
- Local fake/Ollama provider A1 and PC voice audition exist. Do not claim physical microphone/speaker, camera, head sensor or motors are integrated; these worked in factory mode per owner but our firmware has no approved adapters yet.

## Current dialogue increment

Local dialogue context and profile-aware tone are implemented. The Host and
Studio can explicitly enable dialogue expressions for an armed H213 session.
187 .NET and 75 Studio tests, lint, build and the isolated gateway probe passed
before the Piper increment. The owner reports physical dialogue checks passed. See
[A2](../A2-DIALOGUE-EXPRESSIONS.md) and [local dialogue evaluation](../LOCAL-DIALOGUE-EVALUATION.md).

Head turns and idle looking around belong to the separate H3 motion gate.
See [ROADMAP](../ROADMAP.md). No motor output was enabled in this increment.
## Daily run (no flash)

From repository root, same-user elevated PowerShell if needed:
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-Companion.ps1 -AiProvider fake -Connect -Firmware H213 -Port COM3
```
Physical LCD hold/release as prompted, open http://127.0.0.1:5173 → Physical Companion. When provisioned already, omit -Connect for Host restart; no auto arm. USB data only needed for provisioning/diagnostics; independent power is needed to disconnect USB. Ctrl+C stops launcher. No reinstall, no esptool and no historical trial tool in everyday operation.

## Recovery, exact images and security

H213 app SHA256 83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c. Accepted full SHA256 0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9. Exact scope OTA1 [0x510000,0x62f000), second metadata [0xe000,0xf000); factory OTA0 protected. Raw private recovery copies stay local, new H213 acceptance output in D: sibling KoKoBackup/H213-before-dpohf_iu. Earlier H212 exact full SHA256 b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845; legacy recovery on C: only read until migration. Replacing OTA1 means factory rollback is not an H212 recovery guarantee. No runtime flash write claim beyond observed evidence; do not bypass TLS, arm or Stop.

## Next steps

1. Restart the launcher and review Studio hold-to-talk with a real microphone.
   Allow microphone access, hold the button while speaking, then release.
   Review the draft before sending. Test UK/PL/EN and manual language selection.
2. Measure recognition and latency on 10–20 owned phrases per language.
   The local synthetic test passed with some word errors. See ADR-0024.
3. Ukrainian Holos Speaker_84 was approved by the owner. Kusal and MC Speech
   are provisionally acceptable and may be replaced later.
4. Physical audio H4 and H3 sensors/motion remain separate gates. Preserve H213,
   long H2 soak and D: storage rules. No firmware flash is needed for PC PTT.

## Current microphone review

Restart Host and Studio, then test the microphone with Ukrainian selected.
The reported short phrases passed on synthetic Ukrainian audio. Automatic
mode can request a manual language choice when uncertain. Actual microphone
accuracy and the cause of the earlier intermittent failure remain unverified.

## Combined startup and language switching

Run scripts/Start-CompanionAll.ps1 for local Ollama, Host and Studio. Add -Connect
after a robot cold boot when provisioning is needed. See WINDOWS-RUNBOOK.md.
Full startup needs owner-side verification because the test environment could
not access the protected gateway profile. Future voice-command language
switching is recorded in ROADMAP.md and remains unimplemented.

## Auto language retest

Restart Companion to load the updated Whisper worker, select Automatic in Local
microphone, and repeat Ukrainian, Polish and English phrases. Check accuracy
and latency. Manual language selection remains available.

## Dialogue robustness follow-up

The LLM rewrite from ADR-0025 remains evaluation-only. ADR-0026 covers the
separate live spelling algorithm. Keep raw drafts editable. Check the first
spoken phrase, Stop mid-reply, subsequent playback, and factual accuracy.
Use `-NoContextualText` for comparison. Keep model assets on D:.
