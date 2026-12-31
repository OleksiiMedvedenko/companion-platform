# Companion hardware foundation plan

## Decision

Approved by the owner on 2026-12-22, including the task split below. The approval
covers code, documentation, builds and local commits. It does not cover flashing,
motor power, camera or audio trials, soak tests, push or cloud use.

Prioritize a staged, integrated hardware foundation before further open-ended dialogue tuning. Keep the current H2.13 image and local dialogue pipeline as the working baseline. Build and verify a guarded candidate for display, head touch and motion, camera, microphone and speaker. Enable each physical capability separately after its own review. Combine them only after the individual gates pass. Then return to measured dialogue quality and memory improvements.

This plan changes the brain-first ordering in the current roadmap. Existing release gates and task IDs remain in force. It grants no permission to flash, energize motors, capture media or enable autonomous movement. Each physical trial needs an explicit owner decision on the exact artifact and test scope.

## Findings that shaped this revision

Source and file review on 2026-12-22, not verified on the unit:

- The H3 full link passed using a temporary space-free drive mapping.
- The servo rail is switched by the base I/O expander. Vendor initialization turns
  it on, so it stays unused. Its state after boot and warm reset is read first in stage 3.
- M5GFX display startup also changes the camera and audio amplifier reset lines.
  Disabled means not configured and not used; it does not mean unpowered.
- Vendor code configures the head sensor before reading it. The current probe only reads.
- The vendor library supports an INA226 current monitor. Use it if present on the unit.
- Recovery files and the H2.13 application match their recorded hashes. The full
  image is on C:. Keep the original and add a verified copy on D:.

## Evidence and limits

| Area | Evidence available | Still open |
|---|---|---|
| Display and transport | H2.13 exact readback, fresh VALID boot, 12/12 expression ACKs, four touches and reactions, both Stops; owner confirmed visual effects and everyday H2/A2 checks. | Long 2 h and mixed 8 h soak, cold-boot pairing/time and loss recovery measurements. Boot provisioning requires an explicit physical grant. |
| Camera and shared buses | K151 pin checks, ESP32-S3 compile and partial link; native mocks cover frame return, cancellation, contention and faults. SCCB binary has an ownership guard. | Linked image audit and M5GFX runtime integration. Actual shared-bus serialization, SDK cleanup, stop latency and physical capture unverified. |
| Head touch and motion | Upstream board and BSP review, head-read candidate; factory operation reported by owner. | Actual board wiring, touch behavior, servo rail defaults, calibration, safe limits, watchdog and disconnect behavior unverified. BSP initialization can enable servo power. No motor trial approved. |
| Speech | PC push-to-talk faster-whisper and local TTS exist; [local auditions](LOCAL-VOICE-AUDITIONS.md) record owner selection of Ukrainian Speaker_84, Piper Kusal English and MC Speech Polish. PC mouth preview is separate from physical audio. | Physical mic/speaker interfaces and power, codec setup, acoustic feedback, audio quality and physical lip sync unverified. Verify current installed voice configuration before testing. |
| Dialogue | Local provider and contextual text pipeline, synthetic regression cases and owner feedback exist. | Humor, factuality, continuity and language errors remain; 120-case development set had 86 exact matches and two incorrect edits. This is not a held-out result. |

Evidence sources include [status](STATUS.md), [H213 effects](H213-EFFECTS.md), [physical evidence](H2-PHYSICAL-EVIDENCE.md), [A2](A2-DIALOGUE-EXPRESSIONS.md), [H3 review](H3-HARDWARE-REVIEW.md), [voice evaluation](VOICE-EVALUATION.md), [contextual text](CONTEXTUAL-TEXT.md) and [brain priorities](ai/brain-priorities.md). Historical checkpoint sections may describe older acceptance states; use the latest evidence and owner reports above.

## Stage 1 — establish the baseline and safety boundary

Under H3 / AC-010–015 and H4 / AC-021/024, inventory the actual K151 board revision, power arrangement, camera, touch, servo and audio interfaces against the pinned SDK and upstream references. Check the existing H2.13 recovery image, hashes, partition boundaries and recovery procedure on D:. Preserve factory and recovery data. Record what can be verified without energizing peripherals. Identify every initialization path that could power a servo or start a camera or microphone.

Define the test firmware capabilities and host contract before implementation. Start disarmed with motors disabled, no capture and no recording. Require explicit permission per capability and session. Specify authenticated commands, bounded queues and buffers, TTL, generation, ACK/error, stop priority and disconnect behavior. Document emergency stop and independent physical power isolation where available. Establish power and thermal measurement points and agree acceptable limits from hardware documentation and calibration. Exit with a reviewed wiring and safety checklist and rollback plan.

## Stage 2 — build an inert integrated candidate

Resolve the toolchain path issue using explicit existing D: paths. Pin the toolchain and dependencies, complete the full target link, audit initialization and flash scope, and record image hashes. Integrate the display, touch, camera and audio interfaces behind disabled capabilities. Keep shared display/touch/camera bus operations on one owner context; verify DMA completion, borrowed SCCB cleanup and bounded cancellation. Keep capture waits outside the bus lease. Faulted sessions require explicit recovery.

Test native and host fakes for startup, failed initialization, busy bus, frame return, cancellation, expired and duplicate commands, stale ACKs, disconnect and Stop. Test that disabled capabilities cannot be activated by startup or model output. Build the actual target and retain redacted evidence on D:. A compile or mock pass does not establish hardware behavior. Request approval of the exact candidate before any flash.

## Stage 3 — display, touch and camera, one capability at a time

After approved flashing and a fresh valid boot, verify display geometry, all existing expressions, touch, Stop, recovery and no regression against H2.13. Keep motors and audio off. Record heap/PSRAM, frame time, ACK latency and reconnect behavior. If the checkpoint fails, stop and use the reviewed recovery procedure.

Read the head touch sensor separately from LCD touch. Verify touch, release, debouncing, simultaneous access and missing-sensor behavior with servo power disabled. Confirm that a touch event cannot arm motion. Check RGB output if the verified board exposes it, under its own power limit.

With separate capture permission, test a single camera frame and a local preview. Confirm orientation, dimensions, color and freshness; check cancellation, repeated start/stop, failed capture and memory recovery. No continuous streaming, saving or face recognition by default. Camera failure must leave display and Stop responsive. Add a visible capture indicator and ensure disconnect stops capture. No inference about camera quality from mocks.

## Stage 4 — bounded head motion

Review servo power, mechanical clearance, neutral position and safe per-axis ranges on the actual unit. Keep the unit supported. Agree a physical stop method and test power isolation before motion. Request separate owner approval for one axis and a small bounded excursion. Verify direction, current, mechanical clearance, watchdog, stop and disconnect before expanding range or adding the second axis. Never send raw motor commands from a model.

Add allowlisted actions for a small nod, turn toward a requested direction and return to neutral. Test limits, duplicate/expired commands, interrupted moves and loss of host. After these pass, allow small emotion-linked movements and varied idle looking around with cooldowns and a no-action outcome. Gaze and head movement remain independently controllable. No automatic face tracking in this stage.

## Stage 5 — microphone, speaker and speech

Confirm the actual audio interface, codec, power budget and SDK support. Test speaker playback with a short known sample at low volume and microphone capture with explicit push-to-talk. Compare local transcription in UK/PL/EN against known phrases, noise and pauses. Record latency, clipping and intelligibility. Keep raw audio in bounded transient buffers and out of Git and logs. Verify release, cancellation, mute and disconnect clear pending audio.

Start half-duplex to avoid the speaker being transcribed by the microphone. Route approved local TTS through a bounded audio path; align mouth movement with actual playback and stop it when playback stops. Check each locale and voice independently. Measure start latency and lip-sync drift. Test no-microphone, no-speaker, busy and interrupted playback cases. Wake words, continuous listening and echo cancellation remain separate decisions.

Owner, 2026-12-28, first with the voice of the PC (S.11), then here with the speaker: while Companion talks, the mouth of the robot moves with the voice; today it only
shows a still smile or a calm face. No blush and no wide smile while the mouth moves, on the PC and on the robot. The
smile and the blush may come before or after the sentence.

## Stage 6 — integrated physical demonstration and reliability

Run a short owner-supervised sequence: connect and arm explicitly, say “подивись на мене”, transcribe locally, resolve the allowlisted intent, turn within calibrated bounds, show an expression, and speak. Use fresh generation/TTL and ACKs; a missing or ambiguous intent asks for clarification. Camera capture is a separately authorized snapshot. Check a spoken Stop and physical Stop, mute, disconnect during motion/audio, reboot and reconnection. Stop must preempt output and stale commands must never replay.

Test combinations of head motion, display, camera and audio for shared-bus contention, power peaks, heat, memory pressure and timing. Then run the existing 2 h and mixed 8 h soak with owner agreement, redacted metrics and explicit failure criteria. Record measured baselines and agreed limits for latency, temperature, current, memory and stop response. No gate passes from simulation alone. Keep failed capabilities disabled and retain recovery evidence.

## Stage 7 — improve the brain on the verified foundation

Resume AI-001–008 and AC-022/023 with fresh held-out UK/PL/EN conversations. Measure factual correctness, coherence, context retention, correction precision, latency, humor on/off and owner preference. Include unknown words, typos, code switching, serious follow-ups, prior jokes and refusal to invent facts. Compare the current local baseline against candidates with identical prompts and budgets; report failures and resource use. Avoid accumulating fixed prompts and phrase templates. Keep original input alongside qualified corrections.

Design persistent memory under AC-033/034 with explicit consent, provenance, scope, retention, export/delete and guest isolation. First measure short session context separately from long-term memory. Cloud comparisons need explicit provider, data and spending approval. Keep personality settings and safety arbitration outside model control. Revisit spontaneous reactions after the hardware and dialogue gates, with context-weighted randomness and a no-action outcome.

## Review and acceptance

Each stage ends with evidence, limitations and a decision to proceed. Record exact commands, test counts, revisions, hashes and observed physical results in status and the relevant ADR or review. Keep large artifacts on D: and private data outside Git. Make scoped local commits; push only on owner request. Existing release gates, long soak and production isolation checks remain open until evidenced.

## Tasks

Run tasks one stage at a time. Subagents may work in parallel only on disjoint files.
The lead reviews every result, runs shared checks, updates status files and commits
each task separately. One operator works with the physical robot, with the owner present.

| Task | Result | Depends on |
|---|---|---|
| 1.1 | H3 build script, linked-image audit and tests | — |
| 1.2 | Wiring, power, risk and recovery baseline | — |
| 1.3 | Draft capability contract and ADR | — |
| 1.4 | Verified recovery copy on D: | — |
| 1.5 | Independent review of stage 1; owner reads 1.2 and 1.3 | 1.1–1.4 |
| 2.1 | Firmware grants, Stop, shared bus and camera control | 1.5 |
| 2.2 | Head sensor setup and reads, inert audio module | 1.5 |
| 2.3 | Host contract support and a simulated robot | 1.5 |
| 2.7 | Simple test page in Studio, for the simulator and later the robot | 2.3 |
| 2.4 | Integrated image, target build and audit | 2.1–2.3 |
| 2.6 | Return tool from H3 to H2.13, tested offline | 1.5 |
| 2.5 | Independent review: image not ready, see findings | 2.4, 2.6, 2.7 |
| 2.8a | F1: refuse a capture before camera init when memory is short, without a latched fault. Done | 2.5 |
| 2.8b | L6: wipe the last photo chunk. Done | 2.8a |
| 2.8c | L1: no needless `mediaUnavailable` right after media connects. Done | 2.8b |
| 2.8d | L7: media task quiet before the network worker is torn down. Done | 2.8c |
| 2.8e | L2: indicator draw failure detected, or the limit documented. Done | 2.8d |
| 2.8f | L3, L4: link and Stable audit improvements. Done | 2.8e |
| 2.8g | Rebuild and audit both image variants. Done, not on hardware | 2.8a–2.8f |
| 2.9 | Host and Studio: "stopped" only after the robot acknowledges it (F2) | 2.5 |
| 2.9b | Studio: restart advice for a locked fault (L8), wait for a confirmed Stop before starting, browser check; simulator key R. Done. Left for later: simulator drain and late media | 2.9 |
| 2.10a | Analysis: a safer trial sequence than a factory boot, with the owner decision it needs. Done: [H3-TRIAL-SEQUENCE](history/H3-TRIAL-SEQUENCE.md) | 2.8 |
| 2.10a2 | H3 slot check for the chosen layout; rebuild and audit. Done | 2.10a |
| 2.10b | Locked H3 preflight and provisioning (B1, B3), tested offline. Done | 2.10a2 |
| 2.10c | Locked H3 install and accept tools (B1), tested offline. Done | 2.10b |
| 2.10d | One-page [trial runbook](H3-TRIAL-RUNBOOK.md), including L5 and the visible red dot. Done | 2.10c |
| 2.11 | Short review of 2.8–2.10; exact artifact proposed to the owner. Done by the author, not independent; install, reset, return, accept and factory restore rehearsed on the real images in memory | 2.8–2.10 |
| 3.0 | Owner: answers below, tested power cut, rollback decision, artifact approval | 2.11 |
| 3.1 | First supervised trial: display only, camera and head sensor unused, record memory and stacks. Ran clean 2026-12-27: [evidence](H3-PHYSICAL-EVIDENCE.md) | 3.0 |
| 3.2a | [Head touch](H3-TRIAL-RUNBOOK.md#head-touch-task-32a) on the installed image. Passed 2026-12-27: [evidence](H3-PHYSICAL-EVIDENCE.md) | 3.1 |
| 3.2a2 | Done 2026-12-27. Owner request: react at once, not after release. The robot smiles when the touch starts and changes smoothly to a blush when it lasts about 0.7 s. The same for LCD taps: a paired robot ignores them while the PC is off (seen 2026-12-27), because it waits for the Host. In firmware, on the PC first; Stop and grants still win, and the Host must not repeat the reaction. A stroke across zones stays one touch with one reaction; the detector already works so, add a sliding test and tolerate a short gap between zones if 3.2a3 shows one | 3.2a |
| 3.2a4 | Done 2026-12-27, accepted. Install the 3.2a2 build: [steps](H3-TRIAL-RUNBOOK.md#update-h3-to-the-local-touch-build-task-32a4) | 3.2a2 |
| 3.2a3 | Done 2026-12-27: front 3, middle 2, back 1. One labeled check of the front, middle and back zones, and one stroke across all three: it must count as one touch | 3.2a |
| 3.2c | Done 2026-12-27, on the robot. Hearts appear as soon as the finger leaves the zone where the touch began (two samples in a row). A finger that only rests keeps the smile, also between two zones: owner decision. Moving within one zone does not count. The robot shows its own face for a head touch; the Host only updates the mood. No contract change | 3.2a4 |
| 3.2e | Done 2026-12-28 with `05c02dc9`, accepted by the owner. Before: photos stay dark in a dim room. First take photos of the same scene in daylight and with a lamp on, then compare brightness per frame over about 4 s. Then choose: longer settling, sensor exposure or gain settings, or brightening in Studio, which needs no write | 3.2d |
| 3.2d | Done 2026-12-27, accepted: [evidence](H3-PHYSICAL-EVIDENCE.md). Install and check 3.2b3 and 3.2c in one build, separate approval. In a dim room compare `luma_first` and `luma_last` on the serial `photo` line | 3.2b3, 3.2c |
| 3.2b3 | On the robot 2026-12-27, but it helps only a little, see 3.2e. Photos are dark in a dim room. The camera now runs for 1.5 s before the photo instead of 2 frames; Stop still ends it after the current frame. The time is provisional until measured | 3.2b2 |
| 3.2b2 | Done 2026-12-27, accepted. Install the camera build with non-blocking reports, remembered trial steps and a guided script, separate approval: [steps](H3-TRIAL-RUNBOOK.md#camera-build-with-a-reliable-end-task-32b2) | 3.2b |
| 3.2b | Camera works 2026-12-27, build not accepted: [evidence](H3-PHYSICAL-EVIDENCE.md). Approved separately. The camera variant needs a restore to H2.13 and a new install | 3.1 |
| 4.x | Owner request, 2026-12-27, plan only: during a long stroke with a blush the head lifts a little. After the motor stage has proven small, limited moves; same limits, Stop and fault rules as other emotion-linked moves. The hand is on the head then, so the move must be slow, small and stop on resistance | 3.2a2, stage 4 |
| 4.1–4.7 | Head motion in small tasks, including idle looks so that Companion seems alive (owner request, 2026-12-27): [motion plan](H3-MOTION-PLAN.md) | 3.2d |
| 4–6 | Physical stages above, each trial separately approved | 3.2b |
| 7 | Dialogue quality and memory | 6 |
| N.1–N.2, V.1 | Names and voices, see [below](#documents-and-studio) | N.2 with the next build |
| D.1–D.3 | Order in the documents, see [below](#documents-and-studio) | — |
| S.1–S.7 | Studio as the one control panel of the robot, see [below](#documents-and-studio) | S.1 first |

### Documents and Studio

Owner request, 2026-12-27, part of the main plan. Studio grew one feature at a time and similar things
are in different places. It is to become the control panel of the robot, with one structure and one standard.
PC only, no robot writes. The order inside S is a proposal, the owner decides after S.1.

Owner, 2026-12-27: a real hub. The four tabs work but are not intuitive, and the emotions differ from page
to page. Every emotion must show whether Companion uses it. The hub also shows what Companion feels and does now, and is
ready for the later emotions of the robot. Then work follows this plan; ideas wait, because many depend on the voice.

Emotions as the code has them on 2026-12-27:

| Emotion | Used by Companion itself | Where in Studio |
|---|---|---|
| neutral, happy | Yes: rest, touch, greeting, conversation | All pages |
| affection, curious | Yes: petting, looking around on the screen | Emotions |
| sleepy | Yes: sleep | Emotions |
| fighting sleep, one eye open | Yes, only the robot itself; the PC cannot send them | Emotions, only on the PC |
| sad, angry, surprised, shy, wink, skeptical, thinking | No, only by a button | Emotions |

The conversation can choose only neutral and happy. The robot does not tell the PC which face it shows by itself.

| Task | Result |
|---|---|
| D.1 | Done 2026-12-27: current state in STATUS, NEXT-CHAT and this plan |
| D.2 | Done 2026-12-28. Old checkpoints of STATUS and ROADMAP move to `history/`, so that both show only what is true now |
| D.3 | Done 2026-12-28, `scripts/check-doc-links.py` keeps it so. One short document for each topic; the README index lists all of them |
| S.1 | Done 2026-12-27, approved by the owner: [STUDIO-HUB](STUDIO-HUB.md) |
| S.2 | Done 2026-12-28, approved by the owner from a picture: named colors in one place, four themes, switches, a clearer Home and Conversation, shared styles for cards and buttons |
| S.3 | Done 2026-12-27. Move the views into the approved layout, one view per task, without losing a function |
| S.3b | Done 2026-12-27. One list of emotions for all pages, each marked: used by Companion and when, only by a button, or planned. A test keeps the list equal to the Host and the firmware |
| S.4 | Done 2026-12-27 for all that the robot reports; face and sleep wait for S.4b. Robot state always visible in the same place: connection, active, Stop, face, awake or asleep, permissions |
| S.4b | Done 2026-12-28 with `05c02dc9`. Monitor: the face, sleep and moves Companion chose by itself, live and as a short history. The robot does not report them to the PC yet, so this needs a contract change and a new build with its own approval |
| S.5 | Started 2026-12-27: everyday, new and rare checks are apart. More tests in the app: movement, petting, drowsiness and sleep, with plain results. Trials without PowerShell where the safety rules allow it; writes and approvals stay with the owner |
| S.6 | More by itself: reconnect, clear advice after an error, less to click before Companion is ready |
| S.7 | Later: color choice. The [joystick with the camera](H3-MOTION-PLAN.md#tasks) gets its place in S.1 |
| S.8 | Owner, 2026-12-27. When Studio and the Host start, they and the robot synchronize, perhaps by one button: versions, state, permissions, face and sleep. Studio shows each step and controls the robot only after it is complete |
| S.8a | Done 2026-12-28, works with the real robot. At the start Studio reads by itself: PC, AI model, voices, robot, its build, permissions, days left on the pairing certificate. One line for each with a tick or one clear advice. One button Start then activates the robot and the conversation faces. The button waits for the required lines; STOP always works |
| S.8b | Done 2026-12-28 with `05c02dc9`. With S.4b and a new build: the robot also reports face, sleep and its own moves, and both sides start from the same state |
| S.11 | Done 2026-12-28 with `05c02dc9`. Talking face in a new build: the PC reports the start and the end of its voice, the robot moves its mouth by itself for that time, without blush or wide smile. Needs a contract change in Host, simulator and firmware, a time limit on the robot, and Stop. Today the robot shows a face from the PC for 5 seconds at most, counted from the text, not from the voice; repeating it from the PC leaves gaps of up to 2 seconds. The speaker of the robot is not needed |
| S.9 | Done 2026-12-28 with `05c02dc9`. Owner, 2026-12-27. After S.8 the hub is in charge. The robot keeps living by itself (sleep, hearts, looking around), but a command of the hub goes first, and afterwards the robot returns to its own life. Needs S.4b and a new build with its own approval |
| S.10 | Done 2026-12-28, used for two real trials; the trial has five steps now. Pairing after a start still needs PowerShell. Owner, 2026-12-27. Trials and checks start in the hub, without PowerShell: the steps, live evidence and the result on the page. Extends S.5. Writing a build stays a separate step with the owner's approval |
| N.1 | Done 2026-12-27: the PC side is named Companion, a private name of the robot is a [local setting](VOICE-EVALUATION.md#name-of-the-robot) |
| N.2 | Task names done with `05c02dc9`. Open: keep the gateway name `koko-gateway.local` until pairing is renewed, because firmware and certificate must change together |
| V.1 | Done 2026-12-27: the Conversation page shows the voice of each language; the simulator uses the installed voices |

The new Studio was tried with the real robot on 2026-12-28, see the [evidence](H3-PHYSICAL-EVIDENCE.md).
The pairing certificate is renewed by the start of Companion when less than 2 days are left (2026-12-28, tested on temporary
folders; the first real renewal is expected from 2027-01-01). A robot that keeps its pairing without USB would need a new build and its
own decision about stored secrets.

Next, in this order: the package below (B.1 to B.7), then stage 5.
The owner starts each of them.

### Next robot build

Owner, 2026-12-29: no separate build for small changes; petting that behaves like a living being, together with a part of
the main plan. One package, "feelings", written on the PC first. The write needs a new approval of the exact build.

**B.1 to B.6 are done. Build `150eb7bb` was on the robot on 2026-12-30, accepted. The owner looked at the petting on 2026-12-30, see below; the other parts are still to be seen.**

**Build `cce34747`, "a move for each feeling", asked for by the owner after that look, is on the robot since the same evening, accepted, OTA0 VALID. The owner looked at the petting: good, the vibration too. Wishes for the next build, done in the source: an offence lasts 30 s longer, and hearts come back only after a wary time:** each face has its own move and vibration, two more strokes bring hearts, no shaking at the end. All of it: [FEELINGS](FEELINGS.md).

**Build `77843399` is on the robot since 2026-12-31, accepted, OTA0 VALID:** the longer offence, the turn away every time and the
live camera picture. The owner likes the picture. Still to look at: turning away under petting and the longer offence.
The owner's wishes from that look, for later: more pictures a second and less delay; a better looking joystick in Studio (they do not like the present one).

The stock firmware has no vibration of its own: under the hand it moves by 15 to 40 degrees with a new goal every 20 ms, each to be
reached in 20 ms. The fine vibration copies that sharpness: ±0.8 to ±1.8 degrees every 40 ms, a little different each time; the USB
report shows the last size as `buzz`, and the owner accepted it.

B.4 is off by default, the owner wants it later. The language model writes each remark ahead of time (`/api/remark`), the voice of the PC speaks it. Fixed lines in three languages replace a late or unusable one.
B.6 became a photo after each stop of the stick, off by default. A live picture during a move is
possible: the stock firmware does it (`hal_ws_avatar.cpp`, a frame every 350 ms, 700 ms in a call) with the camera on all the time. The shared
bus is busy only while the camera starts or stops; that a photo and a move exclude each other is our own choice.
Added the same evening: a nod with every fond face, a face drawn anew for each stroke, and the face `offended` until it forgives.
Written on 2026-12-30: [design](H3-MOTION-PLAN.md#live-camera-picture-48f).

| Task | Result | Where |
|---|---|---|
| B.1 | Petting follows a state, not a counter of the last minutes: pleased, had enough (skeptical, still allows it), annoyed (turns away), offended for 20 to 60 seconds (hardly answers, first angry, then only hurt), then forgives. How much it takes is drawn anew each time, more in a good mood; long holding counts too; rest calms it | Robot |
| B.2 | Every petting moves the head visibly at once; a stronger tremble that a finger feels, within the protection limits; shy and chance stay, one open eye stays rare | Robot |
| B.3 | The robot reports a petting and its state; gentle petting lifts the mood on the PC, annoying it lowers the mood, a good mood fades slowly, a bad one is over within 1 minute, or 3 after several insults, by chance (owner, 2026-12-30) | Contract, Host, simulator, robot |
| B.4 | Annoyed or offended: a short sarcastic remark by the voice of the PC, never the same twice in a row, not when muted, not too often | Host, Studio |
| B.5 | Sad and crying are two states. Crying: own face, a tear, the head turns away, its own button in Studio; never from petting, only from hurtful words in a conversation, more often in a bad mood. The model says whether the words were hurtful, the PC picks angry, offended or crying (owner, 2026-12-30) | Contract, Studio, robot |
| B.6 | From the main plan, 4.8f: a live picture beside the joystick. First measure on the PC if memory and time allow the camera during a move; if not, a new photo after each stop of the stick | Robot, Studio |
| B.7 | Tests, two equal builds, audit, rehearsal; then the owner's approval, a short trial, and the look | PC, robot |

After this build, in this order; the owner starts each:

1. A live picture beside the joystick, also during a move: written, goes into the next build together with the longer offence and the turn away that never fails.
2. Kind words shorten an offence: typed or said to the PC first.
3. Stage 5: microphone and speaker of the robot. Then the sarcastic remark may be switched on for good.
4. The language model picks a feeling for a reply from a fixed list. Moves while talking and color lights that fit the mood.

Not in this package: the speaker and the microphone (stage 5). They need their own trial and most of the free memory.

### Joystick build of 2026-12-28

**On the robot from 2026-12-29 to 2026-12-30, accepted.** App SHA256 `254592940f8a10f3eab3e326b8705ee71cf9c03986af8add984671e33af79884`, two equal
builds, audit passed, install and return rehearsed on copies. The short trial with one photo passed.

| In the package | Checked on the PC | Seen by the owner on 2026-12-29 |
|---|---|---|
| Joystick (4.8c-e) | Native tests, simulator, browser | Direction and speed right |
| Quicker shake for no | Native tests | Good |
| Petting: five answers by chance, mood and time; annoyed when petted too often | Native tests | Random answers liked, often too little head movement; annoyed came late |
| Purr under the hand | Fake head | Hardly felt |
| Speech bubble with three dots | Picture from the drawing code | Good |
| Glad face for yes, doubtful for no | Compiled, no own test | Good |
| Sad without a tear, the head hangs | Picture; the move has no own test | Good; a tear should come back as crying |
| A short touch does not wake it; the report names the cause | Native tests | Still open: a night asleep |

### Robot build of 2026-12-28

**On the robot since 2026-12-28 and accepted.**

Owner, 2026-12-28: collect the changes and load them once, as one package. Each part is written and tested on the
simulator first. The write itself needs the owner's approval of the exact build. Add new firmware wishes here.

| In the package | Task |
|---|---|
| Mouth moves while the PC speaks; the face lasts as long as the voice; no blush or wide smile meanwhile | S.11 |
| The robot reports its face, sleep and its own moves; both sides start from the same state | S.4b, S.8b |
| A command of the hub goes first, then the robot returns to its own life | S.9 |
| Companion names in the firmware; the gateway name only together with the pairing | N.2 |
| Brighter photos in a dim room: a longer exposure in the camera, and the PC lifts what is still dark | 3.2e |
| Nod for yes and shake for no, by a button and when a reply begins with a plain yes or no; left, right and center | 4.6f |
| Face color and style from Studio on the display | S.4b |
| Head answers a stroke within half a second and pushes back into the hand; small looks at every short wake-up while drowsy | [IDEAS](IDEAS.md) |

Seen and accepted by the owner on 2026-12-28 with `05c02dc9`: named moves and their sides, yes and no with a reply, the mouth
with the voice, color and soft style, a brighter photo in a dim room. Not confirmed one by one: the faster answer to a stroke.

**State on 2026-12-27, evening.** Stages 1–3 are done, except the dark photos (3.2e). Of stage 4 the
moves by itself, rest and sleep and the lift for petting are on the robot as `e0c3248c`, accepted in 4.7g.
Open in stage 4 since 2026-12-28: only the joystick (4.8), written and waiting for the install. Not started: stage 5 (microphone
and speaker), 6 and 7. Order: Studio (S), then stage 5, then the owner ideas in [IDEAS](IDEAS.md), because many
need the voice.
Keep token use low: few subagents, one at a time where possible, small scopes.

The owner answered the four physical questions on 2026-12-26; see the
[trial sequence](history/H3-TRIAL-SEQUENCE.md). On 2026-12-27 the owner accepted H3 in OTA0 with H2.13
as the fallback, and motors planned without a multimeter.

### Owner decisions, 2026-12-26

- Stage 2 rules are approved: code, tests and builds on the PC, no flashing.
- Access is owner only. Guest mode and roles are planned later under AC-033, before
  anyone else uses the robot. No access checks beyond the existing credentials now.
- Trials must be light and easy. The owner runs them from Studio with buttons and
  plain results, first against a simulated robot. Command line tools stay for developers.
- Stage 2 implements head touch and camera end to end. Speaker and microphone stay
  inert modules and are not advertised until stage 5.
