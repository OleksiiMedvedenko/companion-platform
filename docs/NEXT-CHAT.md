# KoKo — start here (H2.13 checkpoint)

Use this handoff after the H2.13 checkpoint commits and push. The repository is authoritative; do not replay archived commands or ingest the long chat. Start by reading AGENTS.md, docs/STATUS.md and docs/ROADMAP.md; inspect git status/log and the relevant code before proposing changes. If this file is supplied independently, confirm the checkpoint and fresh VALID telemetry actually completed; do not infer acceptance from a candidate build.

## Owner and working style

Olek, Windows, Ukrainian conversation; identifiers/docs in English. Project path: `D:\Olek\my projects\Assistant_Koko\companion-platform`. PowerShell 5.1, Python 3.12, .NET 10, Node/Vite React. Prefer one concise command and one logical change at a time; no stressful timed physical test scripts. Owner tests visuals manually in Studio. Stop and explain blockers; do not ask for Wi-Fi password repeatedly.

**D: data-drive rule:** all large new readbacks/backups/builds/test temp/model files on D: sibling KoKo-Temp/KoKoBackup; never silently use C:. Existing older C: backups and protected pairing profile remain untouched until verified migration. No credentials, raw flash, ELF/map, generated binaries or private logs in Git. No force push, no unreviewed flash.

## What is already working

- ESP32-S3 StackChan display firmware H2.13 (valid checkpoint gated by exact readback and fresh boot), physical LCD tap reactions, manual 12 poses including animated affection hearts, sad tear/ripple, anger mark, Zzz, surprise marks, thinking dots and smooth return. Up to 5 s explicit audition, final 400 ms fade, original 2 s freshness/reaction limit. Stop clears immediately.
- Scoped authenticated private Wi-Fi/TLS/WSS gateway (5081), host 5080 loopback, Studio 5173 loopback. Provisioning with USB COM3/physical hold using existing profile; no password prompts. Device data after cold boot stays volatile. Legacy H29/H212 contracts supported explicitly.
- H213 actual review 12/12 ACK, 4 taps/4 reactions, both Stops, READY at 174473 ms; owner confirms visuals and return. Windows regression 163 .NET / 70 Node, real WSS including long audition, typecheck/lint/build and target compile; host GCC/Node 432 full-face parity samples. Full H213 reconnect/power-cycle and soak remain open.
- Local fake/Ollama provider A1 and PC voice audition exist. Do not claim physical microphone/speaker, camera, head sensor or motors are integrated; these worked in factory mode per owner but our firmware has no approved adapters yet.

## Current dialogue increment

Local dialogue context and profile-aware tone are implemented. The Host and
Studio can explicitly enable dialogue expressions for an armed H213 session.
177 .NET and 72 Studio tests, lint, build and the isolated gateway probe passed.
Physical dialogue acceptance and longer reliability tests remain open. See
[A2](A2-DIALOGUE-EXPRESSIONS.md) and [local dialogue evaluation](LOCAL-DIALOGUE-EVALUATION.md).

Head turns and idle looking around belong to the separate H3 motion gate.
See [ROADMAP](ROADMAP.md). No motor output was enabled in this increment.
## Daily run (no flash)

From repository root, same-user elevated PowerShell if needed:
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Start-KoKo.ps1 -AiProvider fake -Connect -Firmware H213 -Port COM3
```
Physical LCD hold/release as prompted, open http://127.0.0.1:5173 → Physical KoKo. When provisioned already, omit -Connect for Host restart; no auto arm. USB data only needed for provisioning/diagnostics; independent power is needed to disconnect USB. Ctrl+C stops launcher. No reinstall, no esptool and no historical trial tool in everyday operation.

## Recovery, exact images and security

H213 app SHA256 83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c. Accepted full SHA256 0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9. Exact scope OTA1 [0x510000,0x62f000), second metadata [0xe000,0xf000); factory OTA0 protected. Raw private recovery copies stay local, new H213 acceptance output in D: sibling KoKoBackup/H213-before-dpohf_iu. Earlier H212 exact full SHA256 b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845; legacy recovery on C: only read until migration. Replacing OTA1 means factory rollback is not an H212 recovery guarantee. No runtime flash write claim beyond observed evidence; do not bypass TLS, arm or Stop.

## Next steps (not yet implemented)

1. Verify checkpoint/push and CI; first short H213 cold-boot/re-pair/reconnect smoke, followed by soak and D-drive recovery migration verification. Preserve exact H213 baseline. Fix only demonstrated blockers.
2. A2: local dialogue-to-physical-expression orchestration with existing typed allowlist, explicit owner physical mode, Stop/TTL/ACK, no new firmware if avoidable. Fake first, then local Ollama. Ukrainian/Polish/English.
3. PC voice evaluation → bounded physical audio H4. H3 sensors/camera read-only and privacy; motion separately gated by verified power/limits/Stop. No automatic movement or recording.
4. Context-aware personality and memory, privacy-aware desktop/music/game integrations, packaging/CI and optional cloud only by approval. Follow the detailed ROADMAP and original task IDs; do not close foundation or hardware gates prematurely.

Suggested new chat prompt: “Продовжуємо KoKo з H2.13 checkpoint. Прочитай AGENTS.md, docs/NEXT-CHAT.md, STATUS.md та ROADMAP.md. Перевір Git і починай наступний вузький крок H2 reliability / A2. Без перепрошивки без потреби, без великих файлів на C:, ручні фізичні перевірки через Studio.”
