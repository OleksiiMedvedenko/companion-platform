# Engineering roadmap

## Active hardware-first sequence

The owner approved the [hardware foundation plan](HARDWARE-FOUNDATION-PLAN.md)
on 2026-12-22. It replaces the brain-first order. Work follows its task table,
starting with stage 1. Existing task IDs and release gates remain in force.
Flashing and every peripheral trial need separate approval.
Since 2026-12-27 the plan also has [documents and Studio](HARDWARE-FOUNDATION-PLAN.md#documents-and-studio): Studio becomes the control panel of the robot.

## Historical priority - brain evaluation (2026-12-21)

Dialogue intelligence is the primary workstream. Measure the current local
model, improve the largest verified failures, then design persistent memory.
Park H3 camera work. Keep H4 audio and H3 motion as separate capability checks.
Cloud selection remains open. See [brain priorities](ai/brain-priorities.md).

Dialogue quality follow-up (2026-12-21) — record owner feedback on Ukrainian
humor, grammar and lost joke context. Compare session history and local/cloud
providers with synthetic fixtures and measured token budgets. Cloud evaluation
requires explicit approval. Persistent memory remains under AC-033/034.
See [evaluation plan](ai/dialogue-quality-follow-up.md).

H3 display integration (2026-12-21) — shared display access candidate and
native contention test added. Resolve Windows toolchain paths for the inert
full-link review. Camera and motion hardware gates remain open.

H3 camera lifecycle (2026-12-21) — compile-only SDK binding and native mock
tests cover start, frame handling, cancellation and stop. Next map M5GFX bus
access, audit SDK cleanup and link the guarded target. Motion remains a
separate safety gate.

H3 coordination (2026-12-21) — scoped nonblocking bus gate candidate tested
with native mocks and compiled for ESP32-S3. Next review actual call sites and
camera cleanup before full linking. Hardware gates remain open.

H3 follow-up (2026-12-21) — ownership guard found in the installed SCCB binary.
Retain the SDK candidate; verify borrowed-bus cleanup and serialization with
mocks before full initialization linkage. See REF-033.

H3 SCCB audit (2026-12-21) — direct calls required a follow-up ownership review.

H3 preparation (2026-12-21) — K151 pin mapping and compile-only camera
configuration checked. Next audit shared I2C ownership, serialization and full
initialization linkage. Physical capture and motion remain separately gated.

Baseline: 2026-12-13. Adapted into English from the supplied engineering blueprint, Markdown roadmap and repository instructions. Product-neutral naming and task prefix `AC-` replace the original project naming; numeric task IDs and release gates are retained. The source documents remain outside this repository. This is a working specification, not a claim of completed functionality.

## Current priority — 2026-12-19 (after H2.13 checkpoint)

2026-12-21 H3 / AC-010–015: source review and local SDK inventory completed.
The ESP32-S3 interface probe and camera partial link passed. Direct init/deinit
effects were reviewed. Next verify K151 pin mapping and shared I2C ownership
before a guarded initialization build. See
[H3 hardware review](H3-HARDWARE-REVIEW.md). Game reactions are deferred at the
owner's request. Physical motion and audio remain separate gates.

2026-12-20 owner decision for AC-020/021/022/023/024. Include contextual
text processing in builds and enable it by default for local Ollama launches.
Release checks must verify packaged worker files, the D: language installation,
fallback with missing assets and long-reply speech cancellation. Real speech
and factuality evaluation remain open. See ADR-0026 and STATUS.md.

2026-12-21 AC-022/023: qualified multilingual input readings are an
experimental development slice. The 120-case synthetic regression set yielded
86 exact matches and two incorrect edits. Complete a fresh independent
intent/safety evaluation, owner STT samples and end-to-end p95 latency
measurement before promoting broader ambiguity handling. Factuality and
natural dialogue quality remain separate from spelling repair.

The owner reports everyday H2 reconnect and A2 physical dialogue checks passed.
PC local voices and push-to-talk are implemented for Studio review. Long-duration soak measurements
remain open as separate evidence. See [ADR-0022](adr/0022-local-ukrainian-piper-preview.md).

H2.13 is the accepted physical display baseline after exact readback, owner visual confirmation and fresh VALID boot (see [STATUS](STATUS.md), [H213-EFFECTS](H213-EFFECTS.md), [VERIFICATION](VERIFICATION.md)). H1, H29 and H212 recovery remain available; do not reflash for routine software development. Keep the existing task identifiers, release gates and ADR-0013 sequencing. The following delivery sequence is a plan, not completed implementation.

| Order | Workstream | Scope and completion evidence |
|---|---|---|
| 0 | Operations / repository | Three scoped source/ops/docs commits, push, green CI, clean tree, clear new-chat handoff. Keep all large builds, tests, snapshots, logs and model files on D:. Verify backup migration before any C: cleanup; no silent deletions. |
| 1 | H2 reliability and UX | Normal power-cycle/boot and H213 reconnect, physical taps/Stop, longer 2 h then mixed 8 h soak with heap/PSRAM, ACK latency, frame timing, Wi-Fi failure/recovery and no replay. One-console launcher/shutdown, explicit firmware selection, secure pairing/time recovery and opt-in owner-approved provisioning convenience without loosening TLS. No flash unless a demonstrated defect needs a new reviewed build. |
| 2 | A2 / AC-022/023 | Connect the existing fake/Ollama dialogue flow to allowlisted physical expressions using the existing authenticated generation/TTL gates. Explicit physical mode, local-first, manual Stop preemption, busy/drop policy, no model-driven arm or raw commands. Unit/loopback/physical smoke, UK/PL/EN and latency evidence. Prefer host-only changes if existing wire suffices. |
| 3 | H4 / AC-021/024 voice preparation | PC-only voice audition and measurement first: choose local UK/PL/EN STT/TTS, PTT, bounded audio, cancellation, privacy and lip-sync envelope. Then separately reviewed robot microphone/speaker capability tests; half-duplex streaming before wake word/echo cancellation. No claims from factory operation alone. |
| 4 | H3 / AC-010–015 hardware sensors | Review actual pinned hardware interfaces and power, identify head touch versus LCD, camera capture opt-in, local-only processing and visible consent. Read-only diagnostics first. No servo outputs during camera/sensor validation. |
| 5 | H3 motion | Separate motion approval: verified motor-controller/rail defaults, physical support and limits, current/power observation, watchdog, safe neutral, Stop/disconnect and no stale movement. Start one bounded axis; expand only after measured evidence. |
| 6 | Character and persistence | Context-aware idle reactions, deterministic policy/cooldowns and opt-in dialogue history; SQLite migrations, profiles, memory provenance/permissions/export/delete and guest isolation. Existing Studio expression design remains canonical. |
| 7 | Desktop and integrations | Read-only Windows events, privacy-aware music analysis, permitted game logs and coding lifecycle; later explicit scoped approvals for tools. No game automation, arbitrary commands or covert media. |
| 8 | Release / optional cloud | Close remaining v0.1 gates, document installation/rollback, signed/verified future OTA design, secure local autostart, packaging, diagnostics, long soak. Cloud/remote functionality optional with separate cost/security approval. |

PC voice research may overlap H3 preparation but no H3/H4 device activation without separate evidence and owner authorization. Do not substitute simulation, ACKs or factory behavior for observed hardware evidence. See [NEXT-CHAT](NEXT-CHAT.md) for the next concrete task; archived checkpoints below are historical.

Head motion belongs to H3 motion, after read-only hardware review and separate motion approval. Start with one bounded axis and verify power, limits, watchdog, neutral, Stop and disconnect. Later AC-031/032 behavior can select small emotion-linked head turns and varied idle looking around, with cooldowns, no-action outcomes and no stale commands. Keep gaze and head motion independently controllable.

Voice quality backlog (AC-020/021/024, v0.3): add natural Ukrainian speech and replace the robotic PC voices with higher-quality Ukrainian, Polish and English options. Audition locally with native-language samples, assess pronunciation, latency, license and offline availability, and retain interruption and language matching. Evaluate audio timing and mouth cues with the selected voices. Physical audio and lip sync remain separately gated for H4. Keep this work alongside H3 head motion preparation.

For AC-031/032, include repeated petting as a contextual example. Depending on
mood and recent reactions, Companion may respond with a light sarcastic remark,
show a facial reaction or stay quiet. Evaluate anti-repeat behavior and
stop/mute handling before enabling speech through the audio gate.


### Language switching follow-up

For AC-020/023, evaluate spoken requests to change speech recognition and
reply language. Let the local model interpret varied phrasing as a structured
intent with an allowlisted locale. Apply explicit requests, ask for
clarification when ambiguous, and retain manual controls. Consider
context-sensitive suggestions as an opt-in preference. Test multilingual
commands and unintended switches before enabling automatic behavior.
Current microphone and reply language controls remain independent.

### Owner ideas and acceptance notes

The full list is in [IDEAS](IDEAS.md). Keep these examples visible when reviewing the corresponding milestones.
Examples describe desired behavior and do not prescribe fixed dialogue.

| Idea | Milestone and current state |
|---|---|
| Turn the head with an emotion, and occasionally look around while waiting. Keep eye gaze independent from head motion. | H3 motion, then AC-031/032. Planned. Verify power, limits, watchdog, neutral, Stop and disconnect before physical movement. Idle behavior may choose no action. |
| Respond differently to repeated petting. Sometimes squint, show affection, make a friendly sarcastic remark, or stay quiet. | BEH-001 / AC-031/032. Planned beyond the existing tap reaction. Use mood, recent reactions and humor settings, with a separate rate limit. |
| Keep a witty, occasionally sarcastic companion character. Serious requests should receive direct, useful answers. Humor can use natural UK/PL/EN wordplay and self-irony. | AC-022/023. Profile and tone guidance exist; qualitative evaluation remains open. Test changes of mood and humor settings across turns. |
| Interpret varied spoken requests to change language, such as asking to switch to Ukrainian. Ask when ambiguous and retain manual controls. | AC-020/023. Planned. Recognition and reply language are currently independent controls. |
| Remember useful information across sessions with owner control. | AC-030/033/034. SQLite, permissions, provenance, export/delete and guest isolation are planned. |
| React naturally after power-on and reconnect with minimal manual steps. | H2 reliability and UX. Everyday reconnect was owner-confirmed; automatic provisioning/activation convenience remains subject to secure pairing and explicit output policy. |
| Keep replies in the requested language, including Ukrainian rather than Russian. | AC-023. Language checks and retry exist; detection is imperfect and needs continued testing. |

### Dialogue quality backlog

- **AC-022/023 — Ukrainian humor refinement:** evaluate natural Ukrainian punchlines, situational dry sarcasm, self-irony and clear Ukrainian–English wordplay across varied turns. Avoid forced metaphors, invented personal observations and repetitive greetings. Compare humor on/off, serious follow-ups and profile/mood changes. Keep examples broad and record owner reading feedback. Quality remains model-dependent; no fixed joke templates.
- **Next delivery:** review real PC push-to-talk in Ukrainian, Polish and English; measure recognition and latency on 10–20 owned phrases per language. Then evaluate bounded physical audio under H4 and separately prepare H3 read-only hardware review. Long-duration H2 soak remains separate. Preserve H213.

## Product and constraints

Build a local-first, multilingual desktop AI companion for a simulated device and, later, the M5Stack StackChan K151 (CoreS3 / ESP32-S3, EAN 6972934176455). It should have a recognizable personality, persistent state, local reactions, text/voice dialogue, privacy-aware memory, desktop and game events, music reactions and carefully scoped agent tools. The physical board is not required for v0.1. No foundation model training, hidden surveillance, game automation, unrestricted shell or autonomous financial operations. Simulated emotional state is not consciousness.

P0: simulator, transport, three languages, physical reactions, basic voice, local memory and security. P1: desktop/music/game/learning/proactive behavior. P2: approved tools, cloud and remote access.

## Architecture

Use .NET 10 / ASP.NET Core, one local host, typed contracts and a deterministic reducer. Application owns event routing, orchestration, policies, jobs and action arbitration; Domain owns state and rules without I/O; Infrastructure owns SQLite, external AI, OS/media and device adapters when needed; Host owns transport and composition. React + TypeScript + Vite for UI. Python only where speech/vision libraries justify IPC, C++ with verified firmware SDK for the physical device. No broker or microservices for the first release. Use EF Core/SQLite later; cloud is optional and not a dependency for local behavior.

Target pipeline: ingress → validate → normalize → reduce context → policy → select reaction → arbiter → device/voice. Use correlation IDs, bounded channels, deterministic clock, backpressure, cancellation, retries and structured redacted logs. Device control target: versioned WebSocket JSON event/command envelopes; binary audio and on-demand video separate. Handshake, capabilities, sequence, ACK/completion/error, heartbeat, deduplication, TTL, bounded queues, reconnect with backoff and jitter; never replay expired motion. UI uses HTTP and later SignalR/SSE. The simulator uses the same semantic contract, initially over local HTTP. MQTT is deferred to optional cloud telemetry/control.

## Character, languages and behavior

Traits (0–100): friendliness 90, care 90, humor 90, sarcasm 65, grumpiness 35, self-irony 85, curiosity 80, initiative 55, talkativeness 45, playfulness 85. Traits are configuration, separate from mood, energy, boredom, curiosity, familiarity, context, active speaker and last interaction. Never let a model change permissions or personality arbitrarily. Humor targets situations and the companion itself, not human vulnerabilities. Stop teasing immediately on request. Do not guilt-trip or invent observations. Work: concise; games: playful; learning: patient; serious conversation: no sarcasm. Profile-specific humor settings must not leak private memory.

Languages: Ukrainian (`uk-UA`), Polish (`pl-PL`), English (`en-US`). UI and dialog language are independent. `LanguageMode`: Auto/Ukrainian/Polish/English. Precedence: explicit override > learning mode > reliable detection > last reliable language or profile default (Ukrainian). Ambiguous short words retain the last language. Use localized strings and fixtures, not machine translation against explicit settings. Fake AI first; later `IAiProvider.GenerateAsync` returning validated speech text, locale, emotion, gesture and allowlisted tool requests. Claude/Ollama/other providers are interchangeable; never require paid API access for local reactions. The planned local-first intelligence extension (AI-001–008) is described in [AI-ARCHITECTURE.md](AI-ARCHITECTURE.md); it expands existing provider and desktop tasks without changing their release gates.

Touch: mood up, boredom down, blush/nod; arrival: debounced greeting; game death: contextual reaction with cooldown; completed task: verified acknowledgement; idle: bounded proactive behavior; quiet/mute: stop speech and dance. Context flags can coexist. Priorities: safety/stop > privacy/mute > explicit command > conversation > notification > proactive talk > dance/idle. Resource arbiter owns audio, motion and display. No endless AI loop. Cooldowns establish minimum spacing, not scheduled reactions. Spontaneous behavior is a context-weighted probability with a no-action outcome; use an injected random sample for reproducible tests. See ADR-0006.

## Release backlog and acceptance gates

| Release | Tasks | Gate |
|---|---|---|
| v0.1 Foundation + languages | AC-001 repo/CI; AC-002 contracts; AC-003 reducer/arbiter; AC-004 simulator UI; AC-005 UK/PL/EN text routing and localized UI; AC-006 tests | Touch → face; login → greeting; explicit override + UK→PL→EN; fake provider; no physical board. |
| v0.2 Hardware | AC-010 inventory/recovery; AC-011 BSP build; AC-012 pairing; AC-013 touch/LCD/RGB/servo; AC-014 audio/camera spike; AC-015 offline/reconnect | Gate H: verified connection, touch, display, two axes, RGB, audio, safe servo behavior, telemetry, reconnect and no stale commands. |
| v0.3 Voice + conversation | AC-020 PTT/STT; AC-021 three voices; AC-022 Claude/Ollama; AC-023 dialog/language routing; AC-024 mute/echo | Gate L: three spoken languages, reliable override, API outage fallback, measured quality/latency and bounded budgets. |
| v0.4 Living pet + memory | AC-030 SQLite; AC-031 traits/state; AC-032 proactive rules; AC-033 profiles/permissions; AC-034 memory retrieval; AC-035 tutor | Restart persistence; guest isolation; quiet hours; spaced repetition. |
| v0.5 Desktop companion | AC-040 Windows login/idle; AC-041 music; AC-042 PoE2 logs; AC-043 coding hooks; AC-044 face tracking; AC-045 integration settings | One real scenario per adapter, FPS baseline and policy compliance. |
| v0.6 Safe agent | AC-050 job queue; AC-051 read-only tools; AC-052 preview/approval; AC-053 cancel/retry/audit; AC-054 MCP; AC-055 local sandbox write | No unauthorized execution, replay dedupe and cancellation. |
| v0.7 Cloud lab | AC-060 Terraform/IAM/budget; AC-061 IoT gateway; AC-062 telemetry; AC-063 auth/remote dashboard; AC-064 restore/destroy | TLS, scoped policies, offline behavior and cost report. |
| v1.0 Integrated release | AC-070 real/sim regression; AC-071 voice/vision soak; AC-072 UI polish; AC-073 packaging/autostart; AC-074 docs/video; AC-075 release | Daily-use acceptance, capability matrix and passing privacy tests. |

## Upstream evaluation checkpoints

Use [UPSTREAM-REFERENCES.md](UPSTREAM-REFERENCES.md) as the reference register. Review the relevant entries before starting each task; record a decision to adapt, integrate, defer or reject. The release gates and local-first architecture remain unchanged.

| Task | Reference | Evaluation deliverable |
|---|---|---|
| AC-003/006 | REF-001, REF-002 | Compare worker shutdown, bounded admission and cancellation against official .NET/xUnit guidance. |
| AC-005 | REF-005, REF-008, REF-009 | Review persona configuration and separation of character traits from dialogue generation; retain the fake provider and language precedence. I-004 implements a typed profile, conservative language router and local chat endpoint; see ADR-0007. |
| AC-004 | REF-005 | Prototype procedural blinking, gaze and expression blending in the simulator; respect reduced motion. I-005.1 delivers the original Soft Pixel face lab and read-only state panel; see FACE-DESIGN.md and ADR-0008. |
| AC-010/011/013/015 | REF-003, REF-004, REF-005, REF-007 | Compare firmware and BSP options, pin compatible versions, check recovery, local behavior and safe motion. |
| AC-022/023 | REF-008, REF-021 | Evaluate Ollama on the reported RTX 4070; compare providers, model lifecycle, resource policy, privacy and fallback (AI-001–008). |
| AC-012/014/020/021/024 | REF-006, REF-005, REF-019/020 | Compare session lifecycle, audio framing, cancellation, playback and latency; evaluate timed mouth families (FACE-001). |
| AC-031/032 | REF-003, REF-005 | Evaluate context-weighted idle behavior, expression variation, randomized eligibility and no-action outcomes. |
| AC-044 | REF-007 | Assess local face tracking with explicit consent and measured resource usage. |

These are research checkpoints within existing tasks, not new milestones or approval to import dependencies. Preserve the existing contracts unless a reviewed ADR changes them.

## Hardware and media

See `HARDWARE-SETUP.md`. Do not choose a firmware SDK from an unpinned moving branch. Start with factory firmware inventory, recovery and owner approval. Evaluate upstream firmware, Arduino BSP and local community examples; pin exact revision, SDK and licenses. Implement a thin adapter using actual headers. Verify combined camera/audio/animation load, heap and stack, dropped frames, reconnect, brownout, watchdog and safe motion. Keep heavy AI/vision on PC. Offline device can provide basic expressions, sensor responses and preloaded sounds, not guaranteed full dialogue.

Voice v0.3: PTT → VAD → multilingual faster-whisper transcription → language/confidence → dialog → TTS → audio. Evaluate the maintained Piper successor, Ukrainian neural voice candidates and optional cloud benchmarks per [VOICE-EVALUATION.md](VOICE-EVALUATION.md); same timbre is not guaranteed. Initial STT format 16 kHz mono PCM; resample output to verified firmware requirements. Half-duplex first, then echo cancellation, interruption and wake word. Gate L: 10–20 real phrases per language, accents/noise/mixed language, short utterances, switching; target >=90% correct language on a clean owned dataset, manual override always works. Measure WER, time-to-first-audio and voice quality.

## Memory, access and data

SQLite in per-user app-data, EF Core migrations, foreign keys, short transactions, WAL only after verification, online backup API. UTC persistence, local display time. Separate profiles, conversations/messages, memories, state/settings, redacted events, tasks/approvals, learning and usage/audit. Filter permissions and scope before retrieval, then relevance and token budget. Model may propose facts; validate provenance and consent. Sensitive facts require confirmation. Support export/delete and retention; event retention target 14–30 days, raw audio/video not retained by default. Separate session history and caches; no guest/private leakage even to external provider payloads. Owner/partner/guest/shared profiles; manual/PIN selection first, biometrics/BLE/NFC are hints only. Private speech needs confirmed owner and private context.

## Integration, UI and deployment

Windows is an unverified working assumption. Desktop adapter starts after user login, read-only OS signals, idle/lock/sleep/resume, deduped greetings. No service-session audio assumption. Game adapter reads permitted logs only, with fixtures, rotation and dedupe; verify current GGG policy before implementing. No process memory, injection or game input automation. Music: opt-in WASAPI loopback or mic, local RMS/FFT/onset first, later beat tracking, low-priority safe motion; do not send raw music to cloud. Coding hooks: start with mock agent lifecycle events; verify actual installed hook interfaces. Safe tools need scoped credentials, preview, explicit parameter confirmation, audit and idempotent jobs; no arbitrary shell. First write tool limited to local sandbox note.

UI v0.1: overview, simulated face, status, touch/login event injection, chat, language selector, live state, mute/stop. Localized UK/PL/EN, responsive, keyboard and reduced motion, WCAG AA target. Later pages: personality, memory/people, integrations, approvals, device/settings and observability. Host is source of truth; no direct servo control or API keys in UI. Target endpoints: health, state, dev sim events, chat, settings and live channel. Atomic settings validation and optimistic concurrency later.

Local deployment: one host, UI dev proxy, optional self-contained publish/static SPA and user-session autostart. No exposed internet ports. Optional AWS learning track: MFA/IAM least privilege, Terraform state encryption, budgets, IoT X.509/MQTT TLS scoped topics, minimal telemetry, authenticated remote dashboard, expiring commands, OIDC deployment, restore/destroy exercises. Local state authoritative initially. No retained motion commands or raw media via IoT. Paid resources require approval and current cost check. Application quotas/circuit breakers for AI, alerts are not hard spending caps.

## Quality targets (not verified)

- Local touch→animation p95 <=250 ms; ACK p95 <=500 ms; reconnect <=15 s in defined LAN test; replay 100 events without duplicate jobs.
- Voice p95 time-to-first-audio target <=4 s depending on measured provider; measure STT/LLM/TTS independently.
- Firmware 2 h baseline and 8 h mixed workload soak without crash/brownout; gaming overhead target <5% FPS loss against a measured baseline.
- Guest isolation, stop safety and language gates are mandatory. No hardware evidence can be substituted by simulation.
- Definition of Done: runnable vertical slice, positive/negative tests, exact run commands/results, known limitations, redacted demo and appropriate metrics, no secrets, green CI, reviewable commit and rollback where applicable.

## Deferred experiments

Wake-word model, full duplex, phoneme scoring, uniform multilingual voice, precise gaze, external webcam/mmWave, printed arms and additional powered servos, mobile PWA, OTA with rollback, always-on mini-PC. Not part of first MVP. Hardware revision, exact CPU SKU, installed Windows build, driver and audio/network devices, voices, quotas and cloud budget remain open decisions. The developer-reported PC profile is recorded in AI-ARCHITECTURE.md.

## Execution order

`STATUS.md` tracks evidence and next tasks. First increment: AC-001 foundation and the smallest AC-002/003 touch/login simulation slice, plus corresponding tests (partial AC-006). Do not start hardware, cloud, database or external AI before reviewing the v0.1 gate. Follow-up increments complete bounded ingress, action arbitration, safety and contract lifecycle; then fake text provider/languages and React UI; then integration tests and demo. See ADRs for deviations from the target architecture.


## I-005 — Studio delivery sequence

| Increment | Scope |
|---|---|
| I-005.1 | React/Vite foundation, typed read client, localized shell and first original face lab (implemented; verification in STATUS.md). |
| I-005.2 | Expressive Face: blended poses, gradient and dot-matrix renderers, twelve expressions, animated markers and natural idle motion (implemented; frontend checks pending). |
| I-005.3 | Speech mouth layer, local audio envelope preview, hollow mouth in both styles, tear impact rings, Dot Matrix default. Full Studio layout review moves to I-005.4/6. |
| I-005.3.1 | One bounded speech/tear polish pass and voice candidate review; no provider integration. |
| I-005.4 | Live host-driven event controls, command TTL/generation and stop/mute handling (implemented; verification in STATUS.md). |
| I-005.5 | Multilingual dialogue UI, client-owned continuity and persona presentation (9/9 developer manual acceptance checks). |
| I-005.6 | Component/browser tests, idle diagnostics, dependency review, lockfile, CI and acceptance evidence (implemented; verification pending). |

The local expression lab is intentionally separate from live mode. Host state remains authoritative; the visual prototype does not expand the v1 emotion enum or implement autonomous behavior. Review REF-005 and FACE-DESIGN.md during face refinement. I-005.2 prioritizes the expression system based on the design review; see ADR-0009.

### Speech acceptance checkpoints

- AC-004 / I-005.3: verify local audio-driven mouth animation, pauses, preserved expression, hollow center, cleanup and reduced motion. REF-005/013.
- AC-004 / I-005.4: connect the host-driven simulation with explicit local-preview versus live-output ownership.
- AC-020/021/024 / v0.3: evaluate UK/PL/EN voice quality, playback timing, interruption and provider-supplied visemes. Use audio envelope as fallback; no fixed speech schedule.

I-005.3.1 is the final planned preview polish before I-005.4. Further cosmetic tuning and real multilingual voice selection belong to I-005.6 or AC-020/021/024 (v0.3); they must not displace live host integration. Fix regressions before advancing.

### Planned intelligence and mouth-cue additions

- AI-001–006/008: local provider and capacity benchmark, routing, model lifecycle, fallback and cloud privacy policy belong to AC-022/023 at v0.3; AC-033/034 extends privacy checks for memory at v0.4. AI-003/005/007 integrate the gaming profile, resource telemetry and Intelligence Center at AC-040/042/045 in v0.5. See AI-ARCHITECTURE.md.
- FACE-001: replace repetitive oval/tilt speech with audio-clock-aligned mouth families during AC-024; compare Rhubarb and device mouth sequence references in VOICE-EVALUATION.md. Carry the open design issue forward without delaying I-005.5/6.
- Device connection remains v0.2 (AC-010–015). See HARDWARE-SETUP.md for the staged Wi-Fi, authenticated bridge, recovery and hardware evidence plan. No firmware or real AI is required to close v0.1.

### Behavior backlog — repeated touch and idle diagnostics

- **BEH-001 — Playful repeated-touch response (AC-031/032, v0.4):** distinguish normal affection from rapid repeated touches and sustained interaction. Occasionally respond with a playful squint, skeptical expression or localized witty remark. Example (PL): “Ej, głaszczesz mnie czy próbujesz zresetować?” (illustrative, not a fixed response). Select from varied responses and allow no reaction; do not make every burst trigger sarcasm. Use a separate rate limit and context/trait gating, respect humor opt-out, mute/stop and privacy, and do not award extra mood points for suppressed touches. Distinguish teasing from genuine rejection; avoid guilt or insults. Voice requires the approved v0.3 speech path. Add deterministic tests for thresholds, random choice, cooldown and controls.
- **BEH-002 — Idle probe diagnostics (AC-006, I-005.6):** distinguish policy suppression, eligible no-action roll and emitted command in development diagnostics; test positive and negative outcomes without real-time waiting using injected clock/random. Keep manual probes separate from autonomous behavior. Do not expose private context or change production behavior merely to make a demo react.
- Autonomous, context-weighted behavior remains AC-031/032 (v0.4). No fixed schedule or mandatory output after cooldown; quiet is a valid outcome. I-005.5 text UI manual acceptance passed; I-005.6 adds diagnostic receipts without changing probabilities.

### I-005.5 checkpoint

- AC-004/005: local text dialogue UI and actual read-only personality snapshot implemented; 9/9 developer manual acceptance checks passed. Full automated verification pending.
- AC-006: I-005.6 quality and integration implementation complete; run QUALITY-GATE.md checks, then I-006 v0.1 acceptance. FACE-001, BEH-001 and AI-001–008 retain their existing milestones. BEH-002 diagnostics implemented, verification pending.


### I-006 release review checkpoint (2026-12-14)

- AC-004/005/006: Windows Release build, 117 backend tests, 50 web tests, lint/typecheck/build and full browser/Production isolation runner passed. See VERIFICATION.md and QUALITY-GATE.md.
- v0.1 remains in release review until supported Node 24/dependency and lockfile evidence, I-005.5 proxy smoke, remaining manual review and CI evidence are recorded.
- Preserve the existing milestone order and deferred FACE-001, BEH-001 and AI-001–008 tasks. Hardware delivery remains a prerequisite for physical validation.

### Owner-approved feasibility amendment (2026-12-16)

ADR-0013 brings forward a narrow subset of AC-010–015 and AC-022/023 without renumbering milestones or closing v0.1. A1 local text provider first; H2 only after A1 review and shared device protocol freeze; A2 only after H2. H0/H1 and hardware recovery remain separately gated. No memory, cloud, model orchestration, voice or motion expansion. See [A1 local AI](A1-LOCAL-AI.md). All original acceptance gates remain in force.

## Spike checkpoint — 2026-12-16

A1 owner-side verification passed (see A1-LOCAL-AI.md). H1 first physical boot demonstrated display, blinking and PSRAM telemetry; rollback to factory OTA0 occurred after the unconfirmed application was reset. H0/H1 stay open. Next narrow slice: complete post-boot evidence review and design safe OTA acceptance, LCD/head-touch diagnostics and React-derived Affection hearts. Head touch and hearts are not in the current H1 source; no motor commands authorized. Freeze one device/v1 contract before transport and maintain loopback-only development APIs/Ollama. A2 only after H2. No change to milestone numbering or release gates.

OPS backlog (proposal, not implemented): one-command Windows startup with local process ownership/port checks, health/recovery, optional tray/autostart and local AI warm-up. Never enable LAN/cloud, kill unrelated processes or auto-download models implicitly.

## Spike checkpoint — 2026-12-18

H1.2 RC confirmed through one warm reset. H2.1 is limited to the offline contract draft and shared scenarios under AC-002 and ADR-0013. The next decision is the complete device lifecycle and clock model. Existing Studio, local Ollama and simulation routes stay unchanged. H2 physical testing and A2 remain gated.

2026-12-18 | Narrow early AC-021/024 computer audition approved in the existing Studio. No change to physical H2, H3, H4 or v0.3 acceptance. Continue the H2.1 lifecycle review.

H2.2 increment (2026-12-18): real opt-in Host TLS gateway loopback profile per ADR-0015, no LAN/hardware gate change. Verify owner-side Kestrel probe and installed radio/TLS SDK, then implement native transport after reviewed pairing/time/storage. Keep H3/H4 and production/recovery gates unchanged.

H2.4 (2026-12-18): link the real station driver, TLS date callback, bounded frame codec, strict device JSON decoder and unchanged H1 renderer with existing core and all application write wrappers in a non-deployable review sketch. Next, resolve any linked write bypasses and the trusted local provisioning/validated TLS + WebSocket upgrade worker; retain mock and actual Host evidence. H2 LAN and physical gate remain open; H3/H4 are not included.

H2.5: actual SDK TLS/HTTP upgrade and WebSocket channel linked-review candidate under ADR-0016. Await target compile evidence, then trusted volatile provisioning and DeviceClient worker integration with actual Host mock, and complete calibration/write isolation decision before separate first physical approval. No H3/H4 scope expansion.

H2.6: integrated device network/session/presentation pipeline, bounded reconnect and explicit private gateway profile. Review Windows ELF and backend loopback probe, then finish local USB provisioning and scoped first physical trial with independent recovery/flash safety decision. Do not treat simulated ACK or link as hardware evidence. No H3/H4 implementation or external endpoint.

H2.7: pending-OTA-only display/radio trial candidate with volatile USB consent and enforced timeout. Finish one app-only target build and read-only recovery capture; review exact hashes and linked paths before new explicit approval. Then physical WSS/renderer/interruptions test and byte-for-byte H1 recovery. Do not start H3 motion/camera or H4 audio until H2 evidence is reviewed. PC voice audition can remain independent.

H2.8: H27 USB pacing correction succeeded; H27 actual network worker stopped before Host reported a connected session. Restore verified H1; build a separate diagnostic trial retaining all guards. Observe association/DHCP/disconnect reason, TCP, TLS and HTTP upgrade stages before changing any connection policy. No further speculative H27 retries or H3/H4 acceleration until physical WSS/ACK evidence.

H2.8 checkpoint (2026-12-19): restored H1, identified and resolved local Windows TCP Query User block, confirmed HTTP reachability across both Wi-Fi bands. Target diagnostic build and artifact review pass; single H28 trial with approved exact-sector deployment/recovery pending. First prove authenticated WSS, display ACK, physical input and safe output stop/reconnect, then A2 and subsequently staged speech and motion per existing roadmap. No milestone closure from LAN probe alone.

H2.8 physical transport checkpoint: actual Wi-Fi/DHCP/TCP/TLS/authenticated WebSocket upgrade passed; first trial stopped, likely second sustained LCD hold. One exact-metadata-only retry needs separate owner approval to verify application session, LCD event, display ACK and Stop. Do not close H2 merely on transport success.
