# Changelog

## Next robot build

- Robot: offended Companion turns its head away every time, also while it is still being petted. The angry part before that is short.
- Robot: an offence lasts 50 to 90 seconds. Afterwards Companion stays wary for 15 to 30 seconds, then takes one careful stroke, and only then shows hearts again.
- Robot, Studio: a live camera picture above the joystick, also while the head moves. It is off at first, ends when nobody looks for 5 seconds, and nothing is stored. A photo waits until it is off. The robot of today keeps the photo after each stop.

## 2026-12-30 | Memory of the owner

- Studio, page "Character and look": the companion can remember short facts that the owner states. Off at first. Every fact can be seen,
  confirmed, forgotten or saved as a copy. The file stays on this computer. See [ADR-0030](docs/adr/0030-local-memory.md).
- The conversation keeps eight turns instead of three.

## 2026-12-30 | Honest, better at listening and at Ukrainian

- When the offline Wikipedia finds nothing, the companion says so instead of guessing. The article with the exact title comes first, and the words of the question are searched too.
- With llama.cpp the model stops writing as soon as it decides to search: a fact takes 3.2 s instead of 4 s.
- Automatic speech recognition uses a wider search on the graphics card. It heard "мій кактус" instead of "ми яктус", without extra time.
- Before a Ukrainian reply is spoken, the spelling worker looks for words that no dictionary knows ("вопреки", "сорри"). Such a reply is rewritten once.
- Humour: first a human reaction, wit only when it fits, no jokes about processors.
- New questions: `heldout-cases-4.json`.

## 2026-12-30 | A move for each feeling, on the robot

- Robot: the face decides the move while petted. Hearts: one or two nods. Shy: the head goes down a little and up again, once or twice. One open eye: at most one small lift, not always. Smile: no move. All of these with a fine vibration during the move, none after it. Angry: a slight turn and a short shake. Skeptical: a slight turn. Offended: the head turns fully to one side, stays there, and comes back to the middle when it forgives.
- Robot: the first two or three strokes after a break always bring hearts, and it takes two more strokes to annoy it.

## 2026-12-30 | Feelings, on the robot

- Contract: `device.state` reports how petting feels (`pleased`, `enough`, `annoyed`, `offended`) and a count of pettings; new face `crying`. The Host still accepts the robot of today.
- Robot: petting follows a state with chance and mood, takes offence and forgives; every stroke with a fond face gets at least one nod, how many is chance, also with the head already up, after a quick second stroke or when the hand cut it short; quick strokes annoy sooner; every stroke draws its own face, hearts mostly, shy, a smile and a wink never twice in a row; a stronger purr; too much petting makes it angry, then only offended, 20 to 60 seconds, never in tears, and it does not look around meanwhile. New face `offended`. Crying has its own face, a tear, and turns away.
- Host: nice petting lifts the mood, too much lowers it, a good mood fades slowly, a bad one is over within a minute, after several insults within three, by chance. Hurtful words in a conversation lower the mood by 15; the face is angry, offended or crying, by chance and mood: never crying in a good mood, mostly in a bad one.
- Studio: a sarcastic remark after too much petting, written by the local model and spoken by the PC, with a switch, off by default; a photo after each stop of the joystick, with a switch; the Emotions page marks which faces Companion shows by itself and which only a button shows.

## 2026-12-30 | Faster replies

- Speech recognition runs on the graphics card with a larger model: 0.5 s instead of 5.6 s and fewer wrong words. Short phrases such as "Добре" are no longer rejected.
- The same Gemma model runs through llama.cpp, thinks shorter and is warmed up at start. See ADR-0029.
- The offline Wikipedia picks articles by the words of the question.
- Without the new files on D: everything works as before.

## 2026-12-30 | The model decides for itself

- Removed the stored jokes, the stored science notes and the word lists that chose when to think. The model decides how much to think and invents its own jokes.
- The model reports `Hurt` when the user insults or rejects the companion.
- A third set of questions, `heldout-cases-3.json`.
- The model can look into an offline Ukrainian Wikipedia before it names a fact, see ADR-0028. It is off when the data is missing.
- A hurt reply answers the words that were said instead of repeating "it hurts".
- The Ukrainian voice skipped numbers written in digits. Its worker now turns them into words: numbers, times, dates, years, percents.

## 2026-12-29 | A smarter companion

- The conversation model is `gemma4:26b-a4b-it-qat`; `-Model qwen3.5:9b` is the way back.
- The character is written in the language of the reply, not as a list of English rules.
- Questions with numbers, conditions, choices or explanations get a short hidden thought before the answer.
- A joke on request comes from a small tested set; a word of two alphabets is written again.
- Two new sets of questions with automatic checks in `scripts/dialogue-evaluation`.

## 2026-12-28 | Joystick and a livelier robot, installed 2026-12-29

- Contract: `gateway.scene` carries the mood and a held joystick, `device.state` knows `steer`. The Host still accepts the robot of today.
- Studio: a joystick on "Moves and camera" for mouse, touch and arrow keys. Letting go, Stop, or a lost PC stops the head.
- Robot: quicker no; five answers to petting and an annoyed one; a purr under the hand; a speech bubble; a face for yes and no;
  sad without a tear and with a lowered head; a touch shorter than 0.7 s does not wake it; the USB report says what woke it.

## 2026-12-28 | Joystick, first part

- Design of the joystick for the head and `HeadSteer.hpp`: speed, range, smooth end, 500 ms limit for a lost PC. PC only, not in the robot image.

## 2026-12-28 | Order in the documents

- STATUS shows only the present. Its old checkpoints, the finished parts of ROADMAP, the old README and six finished documents are in `docs/history/`, unchanged.
- README is short: what it is, how to start, how to check. `docs/README.md` lists every document by topic.
- `scripts/check-doc-links.py` finds broken links and documents missing from the list.

## 2026-12-28 | New look of Studio

- Four themes with their own background: Night, Workshop (light), Forest and Evening. Chosen on "Character and look", kept in the browser.
- Switches instead of checkboxes; every color has a name in `styles/themes.css`, a test checks the contrast.
- Home: one large card with the face, emotion, sleep, quick actions and the switch for conversation faces. Conversation: the talk first, settings beside it.
- The pairing line says to restart Companion, which renews the pairing by itself.

## 2026-12-28 | Automatic renewal of the pairing

- The start of Companion renews the pairing with the robot when less than 2 days are left and keeps the previous folder.
  Allowed by the owner. The robot learns the new one over USB, once (`renew-pairing.py`).

## 2026-12-28 | One big robot build, tested on the PC only

- Contract: yes and no gestures, `gateway.scene` (color, style, the PC speaks) and `device.state` (what the robot shows and does).
- Robot: mouth moves while the PC speaks, color and style from Studio, named head moves with priority for the hub.
- Robot: faster and stronger answer to petting, small looks while drowsy, longer camera exposure in the dark.
- Host: sends the look to every session, nods or shakes for a plain yes or no, brightens dark photos up to four times.
- Studio: shows the face, sleep and moves the robot reports, with a short history. Three new trial steps.
- Rename the firmware tasks to Companion. The Host no longer accepts the first capability revision `64a6246c`.

## 2026-12-28 | First day of the hub with the real robot

- Guide the trial of a new robot build on the Checks page instead of in PowerShell.
- Show on the Companion page what is ready and what needs the owner, with one Start button (`GET /api/ready`).
- Show the conversation faces on the robot with one switch that also activates it.
- Load the AI model while Companion starts and keep it for 30 minutes; the first reply no longer times out.
- Offer "Check everything" on the real robot for the everyday checks.
- Never return a Russian or Belarusian reply: one such letter or word is enough to ask the model again, at most twice.
- Show the sound state of the PC in the bar and name the right start script in the help.

## 2026-12-27 | Companion Studio as the hub

- Replace the four tabs with seven pages and one bar with the robot state and a single Stop.
- Keep one list of emotions, marked by use, and test it against the Host and the firmware.
- Split the checks into everyday, new and rare ones; the photo is no longer an everyday check.
- Add the page Character and look; the face style and color apply everywhere and are remembered.
- Call the product Companion in all visible texts.
- Rename scripts, settings, headers and documents to Companion. Firmware names and the gateway name stay until the next build.
- Read a private name of the robot from the ignored `appsettings.Local.json`.
- Show the voice of each language on the Conversation page and use the installed voices in the simulator.
- Load the Piper worker next to the Host, like the HolosTTS one, so it also works in the simulator.

## 2026-12-26 | Hardware foundation stage 2, PC only

- Add firmware capability grants, Stop, camera, head touch and a candidate image. Not flashed.
- Add Host capability support, a simulated robot and the Studio Tests page.
- Add a locked H3-to-H2.13 return tool and a native C++ test runner.
- Report "stopped" in Studio only after the robot acknowledges Stop.
- Fix the firmware findings of the review; refuse a capture when memory is short.
- Record the independent review and the remaining tasks before a first trial.

## 2026-12-22 | Hardware foundation approved

- Record owner approval, source findings and the stage task split.
- Link the inert H3 image and audit its calls, constructors, size and hashes.
- Add the H3/H4 safety and recovery baseline.
- Draft the device capability contract, ADR-0027 and its verifier. Not frozen.

## Handoff documentation

- Consolidate the current handoff and preserve previous checkpoints.
- Clarify the proposed hardware-first sequence and historical brain plan.

## Hardware foundation plan

- Document staged head motion, camera, audio, expressions and integrated tests.
- Preserve H2.13 and existing gates; request approval before changing priority.

## 2026-12-21 | Brain evaluation priority

- Record the owner’s priorities for dialogue, memory and hardware checks.
- Document the local evaluation build and park camera integration.

## 2026-12-21 | Dialogue quality follow-up

- Record owner feedback and plan continuity, humor and language evaluations.
- Document indicative API costs and memory/privacy milestones.

## 2026-12-21 | H3 display access candidate

- Add scoped display access and M5GFX adapter with DMA completion.
- Test display contention with native mocks and stage an inert link review.
- Record the Windows Arduino path blocker and reject unsupported paths early.

## 2026-12-21 | H3 camera lifecycle candidate

- Add scoped camera lifecycle, SDK binding and bounded frame copying.
- Test cancellation, cleanup and fault states with native fakes.
- Check direct frame paths for bus calls and compile for ESP32-S3.

## 2026-12-21 | H3 shared bus gate candidate

- Add scoped nonblocking bus coordination and native mock tests.
- Compile the test for ESP32-S3 and configure native CI coverage.

## 2026-12-21 | H3 SCCB ownership clarification

- Check the ownership flag and conditional branch in the SDK binary.
- Correct the earlier teardown assessment and record the upstream comparison.

## 2026-12-21 | H3 SCCB lifecycle audit

- Add a reproducible direct-relocation check and two unit tests.
- Record shared-bus teardown and serialization risks.

## 2026-12-21 | H3 K151 configuration review

- Add pinned camera pins and a compile-only RGB565 configuration candidate.
- Check pin conflicts and shared port selection in target assertions.
- Record partial-link evidence and unresolved I2C ownership risks.

## 2026-12-21 | H3 partial link and initialization review

- Select the ESP32-S3 toolchain and validate little-endian Xtensa ELF objects.
- Partially link the camera API and inspect direct initialization relocations.
- Record unresolved dependencies and limits of the static review.

## 2026-12-21 | H3 interface probe

- Cross-compile the Si12T read and camera interface checks for ESP32-S3.
- Add portable sample decoding and frame bounds checks to native firmware CI.

## 2026-12-21 | H3 read-only preparation

- Record pinned hardware references and the servo power initialization risk.
- Add a read-only SDK inventory with hash checks and three unit tests.

## 2026-12-21 | Multilingual normalization evaluation

- Add a 120-case synthetic regression corpus and offline timing report.
- Preserve terms in definition questions and add UK/PL/EN worker checks.

## 2026-12-21 | Browser CI speech fixtures

- Serve the tracked synthetic WAVs at the browser test API boundary so playback
  checks run on model-free CI hosts. Retain real browser decoding and Stop checks.

## 2026-12-21 | Qualified multilingual input readings

- Preserve submitted chat text and pass validated spelling readings to local
  Ollama as separate user data; do not silently replace the original.
- Extend bounded local candidates for long typos and rescore after a clear
  first repair. Protect negation and technical identifiers at the Host edge.
- Add offline worker, Host and real-model comparison probes. Record remaining
  factual hallucinations, Polish ambiguity and the open holdout gate.

## 2026-12-20 | Spoken dialogue and default correction

- Enable installed contextual correction in Windows Ollama launches and
  publish the worker with Host. Keep a comparison switch.
- Reduce masked scoring work and recover displaced Ukrainian word boundaries.
  Ask about isolated unknown terms and reassess short factual follow-ups.
- Start Ukrainian voice preparation when auto-read is enabled. Split long
  speech, prefetch one clip and cancel pending playback on Stop.

## 2026-12-20 | Optional contextual text processing

- Add a local, bounded spelling candidate and contextual scoring worker.
- Validate proposals in the Host and preserve the original on failure.
- Add an opt-in launcher switch, pinned D: installer and offline tests.
- Record synthetic results and remaining semantic and latency limitations.


## 2026-12-20 | Contextual correction experiment

- Add a guarded local transcript correction prototype to the evaluation tool.
- Record false corrections, latency and the decision to defer live adoption.


## 2026-12-20 | Local dialogue robustness review

- Add a repeatable local dialogue evaluation with live synthetic session history.
- Record prompt and model comparisons, including unresolved hallucinations.


## 2026-12-19 | Automatic speech language comparison

- Compare Ukrainian and Polish decoding scores when Auto detects related languages.
- Keep manual selection for uncertain results.

## 2026-12-19 | Combined local startup

- Add a single launcher for local Ollama, Host and Studio.
- Record future voice-command language switching in the roadmap.

## 2026-12-19 | Microphone language correction

- Default spoken-language selection to Ukrainian independently of reply language.
- Report uncertain automatic language detection and distinguish microphone and service failures.

## 2026-12-19 | Local PC push-to-talk

- Add explicit microphone capture in Studio, bounded local Whisper transcription and editable drafts.
- Support automatic or selected Ukrainian, Polish and English. Keep physical audio and firmware unchanged.

## 2026-12-19 | Custom Piper voices

- Allow local per-language Piper models and display names through a JSON configuration.
- Keep pinned defaults when no custom configuration is present; support optional model SHA-256 verification.

## 2026-12-19 | Polish and English local voices

- Add Piper Darkman (pl-PL) and Joe (en-US) alongside Oleksa, with pinned model and configuration hashes.
- Remove browser voice playback and use Piper in dialogue and Expression Lab previews. Keep historical WAV fixtures unreferenced.

## 2026-12-19 | Local Ukrainian voice

- Add opt-in Piper Oleksa synthesis to Studio with local-only playback, cancellation and speech presentation.
- Validate the pinned model and configuration when launching with `-PiperVoice`. Keep physical audio separate.

## 2026-12-19 | Situational humor

- Give higher-sarcasm profiles more room for friendly dry wit in playful contexts, with restraint at low mood or during serious requests.
- Allow clear Ukrainian–English wordplay when it fits. Keep humor opt-out and existing personality values intact.

## 2026-12-19 | Dialogue language routing

- Expand Ukrainian, Polish and English request markers, including common humor requests.
- Retry once within the existing deadline when a reply clearly uses the wrong writing system. Ask for jokes directly without a generic introduction.

## 2026-12-19 | Studio dialogue facial presentation

- Connect local browser speech events to the Live simulation mouth and show completed dialogue emotion.
- Blend speaking mouth contours into the current pose and preserve its curvature. Physical firmware remains unchanged.

## 2026-12-19 | Dialogue personality and mood

- Apply the Host personality traits and current simulated mood to local dialogue style.
- Preserve per-turn humor and tutor overrides while allowing useful examples.

## 2026-12-19 | Local dialogue evaluation

- Enable recent session context by default with a visible opt-out, and clarify the single language and tone prompt.
- Add optional D-drive local model launching and a reproducible synthetic dialogue benchmark. Record observed quality limitations.

## 2026-12-19 | H2.13 Stable physical expression checkpoint

- Complete original 12 expression visual effects, 5 s manual presentation and 400 ms natural transition; retain immediate Stop and exact legacy revision compatibility.
- Actual manual Studio review: owner confirmed visuals, 12 ACKs, four touches/reactions and both Stops, READY at 174473 ms. Exact scoped H213 VALID acceptance and fresh boot are local checkpoint prerequisites.
- Add D-drive-only finalization evidence, clear historical vs daily runbooks, prioritized roadmap and compact new-chat handoff. No new audio, motion or camera.

## 2026-12-19 | H2.13 visual quality candidate

- Complete original Studio pixel glyphs and animation cycles; verify 432 full-face samples spanning all twelve poses.
- Add separate exact 5 s audition revision with unchanged 2 s admission, 400 ms natural fade, immediate Stop and prior protocol compatibility.
- Record H212 VALID baseline. Target build, exact recovery and manual Studio hardware review are still required.

## 2026-12-19 | H2.12e completed physical review finalization

- Record H212 actual 12 expressions, fresh session, LCD and both Stop PASS before runtime deadline. Original acceptance refused after deadline before writes.
- Add single-trial exact pinned receipt/stopped-evidence finalization, unchanged runtime deadline and scoped metadata-only acceptance. Six mocked tests passed; actual finalization requires separate typed consent.

## 2026-12-19 | H2.12d hash-pinned physical expression trial tools

- Record actual H29 read-only recovery PASS; pin all three H212 full image hashes from the reviewed preflight, enforce scoped install/readback and exact H29 restore.
- Add guided physical review for all twelve poses, fresh session, LCD reactions and both Stops, with separately authorized metadata-only VALID acceptance. Explicit H212 provisioning profile, H29 default unchanged. Nine mock deployment tests pass. No device write in package application.

## 2026-12-19 | H2.12c exact H29 recovery preflight

- Record Windows H2.12b regression and connected legacy GUI evidence; permanently include the test-only unused-variable correction.
- Add exact previously accepted H29 VALID recovery plan against pinned historical H1 and H29 bytes, separate read-only USB capture, verified local recovery copies and hash-only receipt. Eight synthetic tests and prior H29 image/deployment tests pass. No device write adapter or installation approval.

## 2026-12-19 | H2.12b physical expression operator candidate

- Add exact legacy/extension revision negotiation, authenticated session-bound presentation-only operator poses, correlated expression ACK state and Stop cancellation, without changing semantic behavior.
- Add localized twelve-pose Physical Companion controls with capability and display-slot admission. Retain the unchanged legacy CLI status and H29 operation.
- H2.12a target build and app/ELF evidence reviewed; 70 Node tests and contract check pass. Windows .NET/loopback, lint/typecheck/build, H29 smoke and separate H212 recovery/deployment approval remain open. No firmware source changes or USB/flash operations.

## 2026-12-19 | H2.12a expression audition candidate

- Add separate hashed extension for twelve explicit expression poses and its guarded firmware decoder/profile; preserve legacy wire and existing TTL, single display slot, Stop, ACK and freshness checks.
- Add separate target compile mode and portable legacy/new profile tests; candidate target link and Host/Studio integration remain pending. No firmware deployment or flash writes.

## 2026-12-19 | H2.11 LCD reaction and combined launcher

- Route authenticated physical LCD taps via Application to the existing Blush pose; preserve cooldown, Stop, TTL, bounded deduplication and H2.9 wire revision. Report matching applied LCD ACKs separately from total taps; keep legacy CLI status intact.
- Add one-console Windows Host/Studio start, occupied-port refusal and optional explicit cold-boot pairing. Preserve standalone launch scripts, private configuration and scoped network rules.
- Windows 145 .NET and 67 Node tests, lint/build, PowerShell parser, real WSS probe and owner physical LCD reaction/Stop passed. Launcher Ctrl+C cleanup not yet reported. All-expression audition is deferred to a separate reviewed wire/firmware increment. No flash writes or hardware activation in this patch.

## 2026-12-19 | H2.10 physical Studio operator

- Add opt-in Physical Companion view to the existing React Studio with connection, LCD count, memory telemetry, latest display ACK and explicit Arm/Greet/Stop.
- Reuse authenticated local operator route via strict Vite development middleware; keep credentials server-side, session-bind commands, prohibit preview and cross-origin control. No firmware or dependency changes.
- Owner Windows Node 66/66, .NET loopback probe, lint/typecheck/build and actual physical Studio connection/ACK/eight taps/Stop state PASS. Next: authenticated LCD behavior routing.

## 2026-12-19 | H2.9 Stable accepted

- Complete physical reconnect, applied display ACK, two LCD events and both Stop paths after one metadata-only retry.
- Confirm OTA1 VALID via explicit owner approval, exact pre/post 16 MiB readback and second-sector-only write; observe fresh VALID telemetry after reset.
- Record current operational runbook, recovery baseline and pending power-cycle/soak; no new firmware build or runtime changes. Next authenticated LCD behavior and Studio physical integration.

## 2026-12-19 | H2.9 first physical trial and one reattempt

- Record exact staged image, real reconnect (4 to 8 attempts), authenticated fresh session and physical applied greeting; LCD review stopped before eligibility.
- Add one explicit metadata-only retry of the same pinned H29 image after full exact readback, with no automatic retry and no app writes. Report each admitted LCD tap and abort on session loss.
- Add six synthetic tests; no new firmware build or target operation by this change. VALID and physical LCD/Stop review remain open.

## 2026-12-19 | H2.9 reviewed deployment and acceptance tools

- Record actual H29 Windows build and independently checked app/ELF/report hashes, checksum, wrapper symbols and exact write ranges.
- Add hash-pinned install/exercise/accept/restore/monitor tool, guided owner LCD/reconnect/Stop checks and private review receipt. Explicit authorization for each write, no automatic retry.
- Add existing gateway Host launcher and synthetic deployment tests; runtime firmware image unchanged. Physical PENDING trial and VALID reboot pending.

## 2026-12-19 | H2.9 Stable candidate

- Separate pending/VALID read-only firmware entry point, boot-local LCD grant/short release/Stop policy, bounded reconnect and current-session trial-review evidence.
- Preserve all NVS/flash deny wrappers and existing wire revision. Test PC-only exact PENDING-to-VALID metadata plan; no deployment/acceptance adapter or hardware operation yet.
- Reuse the private PC DPAPI pairing with a one-command USB provisioner; add Linux native regression and Firmware policy CI. Target build and physical acceptance remain open.

## 2026-12-19 | Repository regression and browser CI runner fix

- Record 142/142 backend and 56/56 Studio tests, successful lint/typecheck/build and seven local checkpoint commits.
- Pin Integration CI to Ubuntu 24.04 for the existing Playwright 1.57.0 dependency; preserve browser/isolation tests and dependency versions. Remote rerun pending.

## 2026-12-19 | H2.8 physical feasibility checkpoint and workspace consolidation

- Record actual authenticated display ACK, admitted LCD events, disarm/mute on Stop, fresh reconnect after Host restart and byte-exact H1 storage recovery.
- Promote one current engineering checkpoint and physical evidence; archive retired trial commands and historical status rather than leave conflicting active instructions.
- Preserve reviewed firmware/tool paths and versioned contracts unchanged; keep private files and generated evidence excluded from Git.

## 2026-12-19 | Local Wi-Fi provisioning convenience

- Add opt-in Windows user-bound DPAPI Wi-Fi profile outside Git; no plaintext credential storage or logging. Preserve manual input and volatile firmware provisioning. Add PC mock checks; no device/firmware changes.

## 2026-12-19 | H2.8 physical transport evidence and retry preparation

- Record first H28 physical Wi-Fi, IP, TCP, TLS and authenticated WebSocket upgrade; local trial stopped before application ACK evidence.
- Add single exact-app, metadata-only retry with separate authorization and four synthetic regression cases; no firmware rebuild, no automatic USB access or flash.

## 2026-12-19 | H2.8 reviewed single-trial deployment preparation

- Record byte-exact H27 recovery and actual LAN diagnosis/fix; preserve Public profile and scoped gateway exception. Both bands reached expected direct-IP HTTP 400.
- Record verified H28 application and ELF evidence; add independent hash-pinned H28 installer/recovery and six synthetic flash tests. Retain H27 tooling unchanged.
- No USB or flash writes in source sync; single H28 trial and later exact restoration require separate owner approval.

## 2026-12-18 | H2.8 network failure diagnostics

- Record successful H27 paced USB and worker startup with no Host session. Add redacted Wi-Fi event, IP, TCP, TLS and WebSocket failure and success diagnostics. Separate H28 trial build, preserve original H27 binary and all guards. No physical deployment in this update.

## 2026-12-18 | H2.7 physical USB provisioning retry preparation

- Record verified installed trial and physical LCD grant followed by STOPPED/IDLE provision refusal. Preserve Public profile with scoped gateway rule. Pace USB provision writes, add single exact-metadata-only retry and synthetic coverage; no app changes or further device writes.

## 2026-12-18 | H2.7 scoped deployment preparation

- Record actual H2.7 target build and exact live H1 preflight. Prepare fingerprint-pinned install/restore, fail-closed readback and loopback operator tooling. Four synthetic recovery tests passed; no physical writes or deployment approval.

## 2026-12-18 | H2.7 guarded physical trial preparation

- Record H2.6a actual target and real Host loopback evidence. Add a separate physically gated volatile USB provisioner, pending-OTA-only trial and bounded shutdown. Compile-only target review plus read-only H1 recovery capture; no flash writes, LAN listener, actuator or media changes.

## 2026-12-18 | H2.3 native JSON device adapter and radio safety review

- Record successful H2.2 actual Host WSS probe. Add bounded C++ gateway decoder, outbound device frames and display lifecycle adapter; test actual native JSON through TLS loopback mock. Record enabled PHY storage risk; add read-only Xtensa object and archive inspection tool. No SDK changes, radio or hardware deployment.

## 2026-12-18 | H2.2 real Host gateway loopback profile

- Record H2.1b owner build/probe and radio SDK evidence. Add default-off dedicated Host WSS, isolated listener, separate operator/device credentials, explicit arm, control/greeting/telemetry/ACK lifecycle using existing Application state and real Kestrel integration probe. Improve read-only SDK inventory. No LAN, firmware or physical behavior changes.

## 2026-12-18 | H2.1b wire lifecycle and loopback WSS mock

- Record successful owner H2.1a build. Add complete review-candidate session schema/hash, Host inbound codec/ordering, portable C++ session gate and authenticated TLS loopback fixture harness. Record bounded lifecycle and trust provisioning requirements; add read-only SDK inventory. No deployment, hardware operations, new runtime dependencies or LAN exposure.

## 2026-12-18 | H2.1a candidate display window

- Add conservative anchor/remaining lifetime fields, offline typed C++ display gate and .NET command preparation probe. Preserve existing behavior and H1.2 RC. Record physical LCD observation and provisional Oleksa B selection. No transport or deployment approval.
## 2026-12-18 | LCD observation

- Clarify Studio output boundaries and report each real LCD tap and distinct timeout outcomes. Record the Oleksa pace audition.

## 2026-12-18 | PC voice preview and H2.1 tests

- Add local-only Studio guest reply audition, Windows development helper, short passive H1 serial observation and an offline session test model. Hardware and backend binaries unchanged.

## 2026-12-18 | H1.2 RC and H2.1 draft

- Synchronize the installed sketch and native tests. Record confirmation and a warm restart. Keep deployment tools and binary backups outside the repository.
- Propose a display and ACK envelope reusing the v1 reaction schema. Check the existing Studio mapping and expiry policy with offline fixtures. No listener, runtime dependency or app changes.

## Unreleased — v0.1 foundation

### H1 post-boot evidence and local housekeeping (2026-12-16)

- Record actual Guard build, first physical Dot Matrix boot and observed fallback from unconfirmed OTA1 to factory OTA0; preserve open H0/H1 gates.
- Reconcile A1 owner-side acceptance evidence and preserve outstanding foundation, language and H2 contract gates.
- Add offline first-stage snapshot/OTA metadata audit and synthetic tests; no USB or flash access.
- Extend ignore rules for local knowledge, device backup and generated firmware review artifacts. Preserve tracked synthetic WAVs and lockfiles.
- No runtime firmware, React, backend, dependencies or network changes; no physical operation or deployment approval in this increment.

### A1 — Opt-in local Ollama dialogue spike (2026-12-16)

- Add ADR-0013 and local-only Ollama adapter; retain fake default and guest single-turn semantics.
- Expand provider allowlists and align server/client deadlines; add validation and cancellation coverage.
- Record 52 passing web logic tests; .NET, full web build and real-model acceptance pending. No firmware or LAN gateway changes.

### I-006 — Foundation release review (2026-12-14)

- Record Windows Release build, 117 passing backend tests, 50 passing web tests, lint and production build.
- Record successful full browser and Production isolation checks (25 PASS lines; no browser page errors).
- Retain outstanding supported-toolchain, dependency, smoke, accessibility and CI evidence before tagging v0.1.0.
- Documentation only; no application or dependency changes.

### I-005.3.1 — Speech articulation and optical tear polish (2026-12-14)

- Vary mouth spread and asymmetry with waveform activity, smoothed bounded random offsets and silence reset.
- Refine the Soft tear with clipped translucent shading, reflections and detached stretch; preserve impact rings and matrix style.
- Add four logic cases and document the multilingual neural voice shortlist and acceptance matrix.
- Retain the original I-005.4 live integration scope and defer final TTS to v0.3.
- No backend, lockfile, dependency or voice asset changes.

### I-005.3 — Speech preview and face refinement (2026-12-14)

- Default to Dot Matrix and preserve Soft as an alternative.
- Add local synthetic EN/PL playback, waveform-driven mouth motion, hollow contours and independent emotion effects.
- Refine the glass tear and add animated water impact rings in both renderers.
- Release playback resources on stop, reset, tab hiding and unmount.
- Record six new logic tests, ADR-0010, formatting preferences and voice acceptance checkpoints.
- No backend or package dependency changes.

### I-005.2 — Expressive Face (2026-12-14)

- Replace abrupt face changes with a shared cubic pose model and eased transitions.
- Add gradient soft and round-dot matrix styles, twelve expressions, animated tears, hearts, sleep, surprise and anger markers.
- Add randomized blink variation, double blinks, gaze, breathing, settling motion and a static reduced-motion frame.
- Extend the local pet effect to 3.2 seconds and restart it on repeat touches.
- Back off host state polling after connection failures; keep the API and package manifests unchanged.
- Record I-005.1 developer verification, ADR-0009, updated face design and nine new tests.

### I-005.1 — Studio foundation and Soft Pixel expression lab (2026-12-14)

- Add a React/TypeScript/Vite workspace, strict type checks, lint configuration and Web CI.
- Add an original SVG face with eight expressions, temporary affection on petting, adjustable color and optional pixel accents.
- Add randomized blink/gaze presentation, timer cleanup, reduced-motion support and EN/PL/UK interface catalogs.
- Add a validated, read-only host state panel with loopback proxy and reconnect polling. No backend changes or live event controls.
- Record 24 passing developer-reported backend smoke checks, upstream references, ADR-0008 and face design notes.
- Eight dependency-free frontend logic tests passed; npm lockfile, full frontend checks and browser acceptance pending.

### I-004 — Fake dialogue and language routing (2026-12-14)

- Add a local provider port, fake multilingual replies, validated personality settings and explicit/tutor/auto language selection.
- Add Development-only chat endpoint with bounded admission, cooperative cancellation and stop/mute suppression.
- Add v1 schemas, UTF-8 fixtures, tests, smoke checks and ADR-0007.
- Record upstream design decisions; no dependency changes.

### I-003.2 — Upstream reference checkpoints

- Assign stable reference IDs and link research candidates to existing roadmap tasks.
- Record persona, procedural expression, idle motion, device transport and hardware evaluation notes.
- Add an adoption ledger and review requirements for third-party code and assets.
- Record developer-reported I-003.1 success; retain outstanding smoke and exact test evidence.
- No application or dependency changes.

### I-003.1 — Test cancellation compliance

- Pass the active xUnit cancellation token to all 20 previously uncovered simulation calls.
- Preserve test assertions, package versions and warnings-as-errors.
- Record the upstream reference review for upcoming milestones.
- Developer reported the build fix worked on 2026-12-14; exact test summary and smoke evidence remain open.

### I-003 — Bounded event processing and behavior policy

- Add single-reader bounded event ingress, backpressure, cancellation and queue expiry.
- Add stop/resume generations, mute/unmute controls and resource policy.
- Return versioned display commands with correlation IDs and TTL.
- Add a manual context-weighted idle check with deterministic test samples and no-action outcomes.
- Add unit cases, contract fixtures and a PowerShell smoke script.
- Build, tests and I-003 smoke verification pending.

### I-002 — Package restore configuration

- Restrict repository package sources to nuget.org and configure source mapping.
- Preserve central package versions and warnings-as-errors.
- Document package restore and startup project selection.
- Local host startup and head-touch API smoke passed on 2026-12-13; complete test results pending.

### I-001 — Foundation

- Establish the product-neutral repository, architecture, toolchain baseline and CI definition.
- Add a versioned simulator event subset, strict HTTP JSON validation and example fixtures.
- Add pure touch/login behavior, guest defaults, server-clock cooldown and bounded in-memory replay detection.
- Add local-only Development endpoints, 33 declared xUnit cases and reproducible smoke requests.
- Document architecture decisions, hardware readiness, status, verification status and ordered next tasks.

## I-005.4 — Live host integration (2026-12-14)

- Separate Live Simulation and Expression Lab; default to live view.
- Add validated v1 event submission, command mapping, confirmed state, TTL, revision and generation checks.
- Add touch zones, login/idle events, mute/unmute, stop/resume and event receipt. Stop preempts pending output and failed confirmation retains local hold.
- Allow only exact local Studio origins in Development; keep host loopback binding and production isolation.
- Add eleven web tests, eleven .NET origin-policy cases and proxy smoke script; record verification status.
- Document FACE-001 (timed mouth cues) and AI-001–008 (local-first intelligence, hardware profile and future resources/routing). No model or firmware changes.

### I-005.4.1 — Acceptance notes and behavior backlog (2026-12-14)

- Record 15 passing developer proxy smoke checks and manual UI feedback.
- Clarify manual idle probe eligibility and distinguish suppression from an eligible no-action roll.
- Track playful repeated-touch responses and idle diagnostics (BEH-001/002).
- Documentation only; I-005.5 remains next.

### I-005.5 — Dialogue and personality UI

- Connect the existing v1 chat endpoint to Studio with localized per-turn language, tutor and humor controls.
- Validate reply identity, language continuity and policy; bound transient session history and cancel stale requests.
- Add read-only host personality snapshot and proxy smoke checks.
- Preserve the live face command boundary and document the idle no-action observation.

### I-005.6 — Quality and integration

- Record the nine passing I-005.5 manual acceptance scenarios, including offline session clearing.
- Distinguish blocked idle checks, eligible quiet results and commands accepted or declined for display; preserve existing behavior policy.
- Add deterministic idle outcome regression cases, narrow-layout safeguards and transcript focus styling.
- Add isolated browser and Production route checks, a dedicated CI workflow and an explicit release evidence checklist.
- Preserve runtime dependency versions and the existing npm lockfile; explicitly allow the two synthetic WAV fixtures in Git while keeping all other WAV files ignored. Automated integration and release verification remain pending.


### I-005.6.1 — Browser gate diagnostics

- Record the passing Windows Release build and all 117 xUnit cases.
- Detect an outdated Studio preview before running integration scenarios.
- Verify the idle HTTP response, event identity, suppression and absence of a command before asserting the localized receipt.
- Print event outcome and receipt details on failure. Preserve the existing behavior and release gate; full browser verification remains open.

### Documentation consolidation — 2026-12-16

- Consolidate canonical documentation under docs/; isolate private archived handoffs and evidence under ignored docs/_local/.
- Restore missing I-006 topical documents and ADRs without replacing newer versions; mark historical guidance and link current evidence.
- Record owner offline audit: 9/9 synthetic checks, real saved stage hashes and image-only change verified, both OTA CRCs valid; full post-boot comparison remains open.
- No application, firmware source, device transport, dependency or release changes.

## 2026-12-19 | Local voice auditions

- Record Ryan High and MC Speech selections and their license limitations.
- Add local HolosTTS and Ukrainian Qwen style audition tools and document latency.


## 2026-12-19 | Selected local voices

- Route Ukrainian Studio speech to HolosTTS Speaker_84 with a warm local worker.
- Select Kusal Medium for English and retain MC Speech for Polish.
- Verify local discovery, synthesis, cancellation and engine labels.

### Unreleased dialogue review

- Retry Ukrainian dialogue once when common Russian prose markers are detected.
- Improve instructions for joke explanations and user corrections.
