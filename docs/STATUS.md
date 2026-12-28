# Engineering status

## Now (2026-12-27)

**On the robot: H3 camera build `e0c3248c` in OTA0, VALID.** H2.13 in OTA1 is the fallback.
Factory firmware is only in the backups. Evidence for each trial: [H3-PHYSICAL-EVIDENCE](H3-PHYSICAL-EVIDENCE.md).

What Companion does, with or without the PC:

- looks around by itself in all four directions, at varying speed; a touch stops a move;
- after 15 minutes without company it fights sleep, after 30 it sleeps; a stroke wakes it;
- smiles at a touch, shows hearts for a stroke and lifts its head into the hand.

With the PC: expressions, conversation with push-to-talk and PC voices, single photos, Stop.

**Next build `05c02dc9`, 2026-12-28: tested on the PC. Its first version `951a6f76` was tried and could not take photos.** It holds everything in the
[package](HARDWARE-FOUNDATION-PLAN.md#next-robot-build). The image audit passed, two builds are equal, and install and
return were rehearsed on saved images. The deepest drawing path of the main loop needs 3600 bytes, before 4736, and static memory is within 300 bytes of the accepted build.

Open: photos in a dim room are dark until that build is accepted (3.2e); the normal 30 minutes until sleep and an expression from
the PC while drowsy are not seen on the robot yet; the long soak; microphone and speaker of the robot (stage 5).

Checks on the PC: 45 native C++, 170 firmware Python, 356 .NET and 141 Studio tests. The browser check of Studio is to be repeated with the new pages. They do not prove
hardware behavior. Studio has the new layout, see [STUDIO-HUB](STUDIO-HUB.md);
it was tried with the real robot on 2026-12-28 and works. The PC side is named Companion; the firmware tasks
follow with the next build. Next work: the [plan](HARDWARE-FOUNDATION-PLAN.md#documents-and-studio).

## Hardware foundation stage 1 (2026-12-22)

The owner approved the [plan and task split](HARDWARE-FOUNDATION-PLAN.md). Engineering
work for stage 1 is complete. The owner reviewed and approved the stage 2 rules from:

- the [safety baseline](H3-H4-SAFETY-BASELINE.md), including its section 6 questions;
- the [draft capability contract](../contracts/device/v2-capabilities/WIRE.md) and
  [ADR-0027](adr/0027-device-capability-contract.md), questions O-1 to O-8.

Evidence: the inert H3 link repeated with one ELF hash and passed the image audit;
31 H3 Python tests passed; the draft contract verifier passed 55 scenarios and 37
removed-rule checks. This proves internal consistency, not firmware or Host behavior.
Native C++, .NET and Studio suites were not run because their code did not change.
A verified H2.12 recovery copy and a rebuilt H2.13 VALID image are stored on D:.

Open before the first H3 flash: a failed H3 trial is expected to boot factory
firmware, which powers the servo rail, and no reviewed tool restores H2.13 from H3.
H2.13 remains the accepted display baseline. No device access or flash.

## Previous brain evaluation priority (2026-12-21)

The owner prioritized dialogue quality and capability measurement. The local
DialogueEvaluation Release build passed with zero warnings and errors. Ollama
reported qwen3.5:9b on loopback port 11435. No new inference results or hardware
tests are claimed. See [brain priorities](ai/brain-priorities.md).

## Dialogue owner feedback (2026-12-21)

The owner reported awkward Ukrainian humor and failure to explain a prior joke.
Session context delivery and persistent memory need separate evaluation.
Provider comparison and cost estimates are recorded in
[dialogue-quality-follow-up](ai/dialogue-quality-follow-up.md). No cloud calls ran.

## H3 display integration candidate (2026-12-21)

The display access mock passed. The M5GFX integration candidate awaits target
compilation and full linking because Windows Arduino recipes failed on paths
with spaces. See H3-HARDWARE-REVIEW.md for the failed build and limitations.

## H3 camera lifecycle candidate (2026-12-21)

The SDK binding and lifecycle controller compile for ESP32-S3. Native mock
tests cover frame return, cancellation and failure states. The SDK partial link
is not a full firmware link. Display integration, cleanup on real SDK failure,
stop latency and physical capture remain unverified. See H3-HARDWARE-REVIEW.md.

## H3 shared bus gate candidate (2026-12-21)

Native MSVC mock test passed and ESP32-S3 compilation passed. The scoped gate
is compile-only and has no hardware integration. SDK cleanup and actual
serialization remain unverified. See H3-HARDWARE-REVIEW.md.

## H3 SCCB ownership clarification (2026-12-21)

The pinned binary contains an ownership flag and a conditional branch before
bus deletion. The prior borrowed-bus risk assessment was too strong. Eight
review tests passed. Runtime teardown and shared-bus serialization remain open.
See H3-HARDWARE-REVIEW.md and REF-033.

## H3 SCCB lifecycle (2026-12-21)

Direct SDK relocations show a possible bus deletion path during SCCB teardown.
The reproducible audit passed; shared ownership and serialization remain open.
See H3-HARDWARE-REVIEW.md. No hardware access was performed.

## H3 K151 pin map (2026-12-21)

The compile-only camera candidate and pin assertions passed on ESP32-S3.
Partial linking resolved four camera API symbols with 68 dependencies remaining.
Shared I2C ownership and serialization remain unverified. No hardware was
accessed. See H3-HARDWARE-REVIEW.md for the next audit and limitations.

## H3 partial link and initialization review (2026-12-21)

The ESP32-S3 partial link resolved four camera API symbols with 67 SDK symbols
still unresolved. Direct init/deinit relocations show GPIO, SCCB/I2C, DMA and
allocation effects. Indirect paths and flash-write isolation remain unverified.
Five SDK/review tests passed. The generic compiler's earlier big-endian object
was corrected by selecting the ESP32-S3 toolchain and validating ELF metadata.
No device was accessed. See [H3 review](H3-HARDWARE-REVIEW.md).

## H3 interface compilation (2026-12-21)

The head-touch read and camera interface probe compiled to an ESP32-S3 object.
Exhaustive decoder and frame boundary assertions compiled for the target;
three SDK inventory tests passed. No linking, device access or flashing took
place. Native CI execution is pending. See [H3 review](H3-HARDWARE-REVIEW.md).

## H3 source review (2026-12-21)

The read-only source and installed SDK inventory is complete. Three inventory
unit tests passed, and the local SDK hashes matched. No device was accessed.
Head touch, camera operation, power isolation and motion remain unverified.
See [H3 hardware review](H3-HARDWARE-REVIEW.md) for the next compile-only probe.
Game reactions remain deferred.

## Browser CI and normalization regression set (2026-12-21)

The browser/Production isolation suite passed locally after switching the
Expression Lab playback test to tracked synthetic WAV responses. CI has no
speech models; remote confirmation remains pending. Real synthesis needs a
configured-host test.

The offline 120-case normalization set matched 86 targets versus 69 unchanged
inputs. It missed 32 corrections and made two incorrect edits. Definition
questions now preserve the requested term. The set informed development and
cannot serve as independent acceptance evidence. See
[results](ai/multilingual-t9-results.md) for timings and limitations.

## Multilingual input normalization review (2026-12-21)

The existing offline worker now returns selected and uncertain candidate
readings while Studio and Host retain the original submitted text. Host
revalidates edits and protects critical words and technical identifiers.
The existing `-NoContextualText` option bypasses it. A second contextual
pass repaired the synthetic `розкаєени муні щось цікаве` to
`розкажи мені щось цікаве`; all uncertain alternatives remain disabled in
live dialogue after a paired build-question regression. The experimental
`COMPANION_CONTEXT_AMBIGUOUS=1` switch can test Ukrainian alternatives. No new
model or hardware code was added.

241 .NET and 82 Studio tests passed, with lint, typecheck, build, 16 worker
smoke cases, a 53-case offline review and an isolated Host probe. Twelve real
Qwen Host prompts were compared with correction off and on; the final sample
understood the canonical request, but factual hallucinations and awkward
Polish remained. Independent acceptance, owner speech and the end-to-end latency
p95 gate remain open. See [design](ai/multilingual-normalization-design.md),
[results](ai/multilingual-t9-results.md) and [rollout](ai/multilingual-t9-rollout.md).

Last update: 2026-12-21 | Release: v0.1 Foundation + languages (release gate remains open).

## Current verification

223 .NET tests and 81 Studio tests passed, with lint, typecheck and Vite build.
The real isolated loopback gateway probe passed, including explicit dialogue mode,
correlated expression and Stop. The owner reports physical dialogue checks passed.
The owner reports H2/A2 everyday physical checks passed. Long soak telemetry has
not been supplied. H3 head motion follows read-only review and separate approval.

## Local PC voices

The current PC preview also includes Polish Darkman and US English Joe.
Studio uses local Piper synthesis for all three languages and no longer
offers browser voices. Owner listening review for the new voices remains open.

Piper 1.9.2 runs locally for Studio playback. Oleksa uses a 1.18 speed factor;
pause editing from the earlier audition is not yet applied. Integrated listening
review remains open. Physical audio and microphone remain unimplemented.
## Dialogue and speech preview increment

Language markers cover common UK/PL/EN requests. The Ollama adapter retries clear
writing-system mismatches once within the existing deadline. Studio speech
presentation follows local playback and blends the current face pose.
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

## Local voice audition checkpoint

Ryan High and MC Speech passed local WAV synthesis and are selected in the owner configuration. Ukrainian remains Piper pending listening review of HolosTTS and Qwen. Qwen offline neutral synthesis passed on RTX 4070, with approximately 17 seconds per short sample. See LOCAL-VOICE-AUDITIONS.md for limitations and the next step.


## Selected local voices

The owner selected HolosTTS Speaker_84 for Ukrainian, Kusal Medium for English and MC Speech Medium for Polish. Host loopback synthesis and cancellation were checked. See ADR-0023 for voice rights and runtime limitations.


## PC push-to-talk checkpoint

The development Studio supports explicit hold-to-talk with local faster-whisper
small. Audio is bounded to 15 seconds and kept in memory; transcription fills
the draft without sending it. The launcher detects the D: runtime and model.
187 .NET and 78 Studio tests, lint, typecheck, build, synthetic STT and a
loopback HTTP smoke passed. Real microphone quality and language accuracy
remain for owner review. One synthetic Ukrainian sample had word errors with
both small and medium; medium was slower. See ADR-0024. Physical audio and
H4 acceptance remain open.

## PC speech language correction

Owner testing exposed incorrect Polish output for short Ukrainian phrases
and an intermittent generic error. The microphone now defaults to Ukrainian
with an independent language selector. Automatic mode reports uncertain
language and the UI separates permission and service errors. Synthetic
Ukrainian samples and loopback HTTP passed. Owner microphone review remains open.

## Combined local launcher

Start-CompanionAll delegates to the existing launcher with a local Ollama model
on port 11435. Wrapper option tests and an isolated Ollama/model discovery
check passed. Full startup verification was blocked in the test environment
by access denied to the protected gateway profile. Owner-side startup remains
to be verified. See WINDOWS-RUNBOOK.md.

## Automatic speech language review

Owner reports Polish and English samples acceptable, with occasional Polish
transcription of Ukrainian in Auto. The worker now compares Ukrainian and
Polish candidate decoding scores for related language detections. Four
language tests and the local synthetic STT test passed. Six synthetic
samples selected the expected locale. Real microphone retesting and latency
measurement remain open.

## Dialogue robustness review

Four 34-case local Qwen passes completed with valid structured replies. Manual
review found persistent invented meanings, misread technical phrases and uneven
humor control. Gemma and Aya each completed 14 difficult cases and also invented
unknown terms. No experimental prompt was promoted. See
[DIALOGUE-ROBUSTNESS](DIALOGUE-ROBUSTNESS.md) for reproduction and limitations.
Next evaluate a conservative correction approach with false-correction checks.
## Earlier contextual correction experiment

The local correction prototype completed the 34-case Qwen run and ten-case
Gemma and Aya comparisons. Ten guard checks passed. The prototype sometimes
corrupted valid words and failed the original noisy follow-up. It remains in the
evaluation tool only. See ADR-0025 and DIALOGUE-ROBUSTNESS.md for commands,
results and limitations. Next evaluate a verified dictionary or contextual
interpretation with explicit false-correction checks.

## Default contextual text and long-reply voice review

The Windows Ollama launchers enable correction when the D: installation
is present. Use `-NoContextualText` to compare. Original drafts stay visible.
The published Host includes the contextual worker and Holos script.
See [contextual text](CONTEXTUAL-TEXT.md) and [local fact notes](LOCAL-FACTS.md).

- 223 .NET tests, 81 Studio tests, lint, typecheck and Vite build passed.
  The launcher option test and explicit data-present check passed.
- 14 worker cases, five speech language tests, synthetic STT with silence,
  a long Holos WAV and an isolated Host with a loopback Ollama stub passed.
  The stub received a corrected spelling and a known term. The adapter
  requested context for an unfamiliar synthetic term without forwarding it.
- A 537-character synthetic reply previously failed synthesis. Warm Host
  produced that full WAV in 2.27 seconds and its 113-character opening in
  0.53 seconds in one run. Local warm-up took 5.92 seconds. Studio prepares
  one clip ahead and cancels pending clips on Stop. Browser playback with
  the owner's speaker and real microphone retesting remain open.
- Masked scoring now projects only the selected tokens. One Ukrainian
  boundary case with history went from 7.72 to 1.09 seconds in local trials.
  Replaying the 53 synthetic inputs preserved prior edit decisions. These
  measurements are illustrative, not accuracy or latency guarantees.
- Real local Qwen samples corrected a false premise on follow-up. Unrelated
  invented details, awkward Ukrainian and mistaken corrections remain possible.
  The bounded thinking-mode experiment exhausted its token limit in six
  probes and remains disabled. No hardware gate changed.

Next review held-out owner speech, sentence transitions, Stop during
prefetch, first-audio latency and factual follow-ups. Preserve local-only
processing and measure false corrections before expanding the rules.

## Dialogue language and continuity review

Added a bounded Ukrainian prose check for common Russian language markers.
One retry is allowed before rejecting a repeated mismatch. The prompt now asks
the model to explain the actual previous joke and accept user corrections.
227 .NET tests passed, including Russian retry and rejection cases.
Language heuristics can miss mixed or ambiguous text. Live model review remains open.

## 2026-12-20 local model comparison

Ran Qwen 3.5 9B, Gemma 3 12B and Aya Expanse 8B on the same 12 cases through
the current Ollama adapter, followed by eight repeated cases per model.
All 60 adapter calls completed. The harness supplies conversation history but
does not run Studio, microphone recognition or the contextual worker. This is
a small manual review, not a statistically reliable ranking.

Qwen had the best overall technical clarification in this sample and a useful
unknown-term response, but invented meanings for typos and once reversed the
CI/local distinction. It also missed the original open request in one noisy
case. Gemma produced a clear Oct 31 / Dec 25 joke and explained it, but sometimes
returned incomplete or very short replies. Aya was quick but often generic,
invented definitions and claimed to have checked sources it could not access.
All three sometimes mishandled uncertain words. None is ready for an
unconditional quality claim.

Median first-pass adapter latency across 12 cases, including initial load,
was 1.11 s for Qwen, 2.04 s for Gemma and 1.17 s for Aya. Model loading,
sampling and machine load affect timing. Reports are in D: KoKo-Temp as
review-*.jsonl and review-repeat-*.jsonl.

Keep Qwen as the provisional default. Evaluate held-out multi-turn conversations
with the complete pipeline before changing the default. Prioritize grounded
answers, language consistency, clarification and truthful uncertainty.

## 2026-12-20 full local review

- Release .NET: 227 passed. Studio: 81 tests, lint, typecheck and build passed.
- STT language: 5 passed. Real synthetic STT, silence and invalid input passed.
  Holos worker passed including 600-character audio and invalid input.
  Piper configuration and combined launcher checks passed.
- Browser and Production isolation gate passed with real loopback Host,
  built Studio and configured local Piper voices. The initial browser run
  lacked voice configuration; the rerun passed. Playwright and Chromium are
  installed in D: KoKo-Temp for this review. Node was v26.15.0, outside the
  supported 22/24 range, so this is not release-toolchain evidence.
- Real Host dialogue: 8 sequential turns per configuration, Qwen without
  and with contextual correction, and Gemma with correction. All 24 requests
  completed. Reports are in D: KoKo-Temp/pipeline-review.jsonl.
- Qwen with correction still invented a grammar joke and an explanation;
  without correction it interpreted the noisy open request as a place name.
  Gemma handled the code clarification but sometimes ended mid-sentence.
  Both contextual configurations asked about the unknown term.
- The first HTTP harness encoded Unicode as escapes and hit 413. It was
  corrected to use UTF-8 and the Studio request-size limit before the
  successful rerun. No inference about Studio failures follows from that run.
- Live owner speech, physical hardware and exhaustive factual accuracy remain
  unverified. Keep the current model default pending broader held-out review.

## 2026-12-20 response completion review

The Ollama adapter now retries once when prose of 30 or more characters lacks
terminal punctuation. A repeated mismatch is rejected within the existing
deadline. This is a conservative heuristic and cannot detect all incomplete
or semantically incorrect replies. It can also retry a valid unpunctuated reply.

229 .NET tests passed. Nine selected real adapter cases each passed for Qwen
and Gemma after the change. A separate 72-response experiment compared English
and Ukrainian instructions on eight short conversations per model. Neither
variant reliably resolved invented facts or missed context, so the production
prompt and default model remain unchanged. Reports are on D: in KoKo-Temp.
The evaluation did not establish general conversational quality.

## Local candidate review

Tested Mistral Small 3.2 24B, MamayLM v2 12B Q4, Gemma 4 12B,
Lapa 0.1.2 Q4 and Qwen 3.5 27B and Qwen 3 30B MoE. Each used the same
ten short conversation scenarios. The latter five ran twice. These were direct
local Ollama JSON-schema requests with a prompt resembling Companion, without the
Host correction layer. Reports and timings are in D: KoKo-Temp.

Mistral invented a definition for an unknown word and failed to explain a joke.
Mamay had natural phrasing but fabricated facts and sometimes left jokes
unfinished. Gemma 4 often added irrelevant material and cut replies short.
Lapa invented a botanical definition for the unknown term. Qwen 27B had
approximately 15.2 s median latency and still produced inconsistent facts.
Qwen 30B MoE had 9 JSON parsing failures in 40 requests and invented a
definition for the unknown term. These samples are small and not a formal ranking.

All six candidate models were removed using Ollama from their individual
test stores. The original model store was untouched. No candidate met the
conversation quality bar. Keep Qwen 3.5 9B provisional and prioritize a
held-out evaluation of the existing pipeline before downloading more models.

## Local model cleanup and thinking-mode review

Removed previously evaluated Gemma 3 12B and Aya Expanse 8B from the
KoKo-Temp Ollama store after the owner requested removal of unsuccessful
models. Qwen 3.5 9B remains. Six prior isolated trial stores contain no model
files. Free space increased by approximately 12.3 GiB.

Compared Qwen 3.5 9B on six direct synthetic inputs with thinking disabled and
enabled, num_predict 1024 and identical JSON schema. The non-thinking calls
completed, but invented an unknown-term definition in one case. All six
thinking calls returned done_reason length and empty final content, around
13.8 seconds each. This direct probe did not exercise the Host context worker.
Thinking mode remains disabled. Report: D: KoKo-Temp/think-review.jsonl.
No satisfactory model or conversational quality gate has been established.

## Local model review: Ministral, Qwen 3, Qwen 2.5 and Q8

Ran two direct Ollama conversations per case against Ministral 3 14B,
Qwen 3 14B, Qwen 2.5 14B and Qwen 3.5 9B Q8, plus the existing Q4
baseline. Each used the same eight short synthetic scenarios in UK, PL
and EN, with up to three sequential turns. This was direct model inference
with a simplified prompt and JSON schema, not the full Studio/Host pipeline.

Ministral invented medication for an unknown word and misread a build as
machinery. Qwen 3 14B fabricated the word meaning and failed the build
and false-premise cases. Qwen 2.5 14B invented unknown-word meanings and
misread the build. Qwen 3.5 Q8 asked about the unknown word once but
proposed a fabricated alternative on repetition. Joke quality remained weak.
The existing Q4 baseline invented a drug definition on both attempts.
This sample does not establish a satisfactory model or a broad ranking.

All four newly downloaded candidates were removed from separate stores
using Ollama. The existing Qwen Q4 remains. Detailed reports are in D:
KoKo-Temp/model-trial-*-results.jsonl and ollama-models-results.jsonl.
Earlier, pre-existing Gemma 3 and Aya models were also removed at the
owner's request, recovering approximately 12.3 GiB.

## Bielik and Ukrainian model research

Tested official SpeakLeash Bielik 11B v3.2 Q4 using two runs of eight
synthetic conversation scenarios against local Ollama. This was direct
inference using a simplified JSON prompt, not the Host pipeline. It
answered a Polish compilation question usefully in both samples and
answered English in English. Ukrainian failures included repeated greetings,
invented definitions for a made-up word, an incorrect false-premise answer
and misreading a build as mechanical. The Polish evidence is limited to one
question per run. Removed the test model from its isolated store.

Zoria 31B is a potential Ukrainian-focused candidate. Its authors report
leaderboard results awaiting independent confirmation, using FP8 rather than
the Q4 GGUF. The Q4 download from Hugging Face was stopped after an estimated
download time exceeding two hours; the isolated partial files were removed.
Zoria remains untested. Source: https://huggingface.co/zoria-lm/Zoria-GGUF.
