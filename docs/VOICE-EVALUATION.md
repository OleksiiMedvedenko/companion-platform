# Voice evaluation — AC-020/021/024

## Custom local Piper voices

Place each Piper `.onnx` model and its matching `.onnx.json` in a local
directory on D:. Use `docs/piper-voices.example.json` as a template for
`KoKo-Temp/piper-voices/voices.local.json` (the data directory is next to the
repository). Edit each `name` and `model`. Relative paths are resolved from
the configuration file; absolute local paths also work. An optional
`sha256` field verifies the model file. Omit a locale to disable it.

Optional `speed` accepts 0.5–2.0 (1.0 is normal speed). Optional `speaker`
selects a nonnegative speaker ID in a multi-speaker Piper model. Use the
model's speaker map to choose an ID. For example, add `"speed": 1.1,
"speaker": 0` to an entry. Single-speaker models can omit `speaker`.

The launcher detects this file automatically. Use `-PiperConfig <path>` for
another file. `-PiperVoice` requires all three locales. Without a custom
file, the launcher uses its pinned defaults. Restart Host and Studio after
editing. Models are loaded locally; no download occurs at startup.

Use the voice catalog at https://huggingface.co/rhasspy/piper-voices to find
compatible voices. Check each MODEL_CARD and license before use. The matching
JSON is supplied with the model and must keep the `.onnx.json` suffix.
Other TTS engines require a separate adapter.

## Name of the robot

In conversation and in the voice samples the robot is called Companion. A private name goes into
`src/Companion.Host/appsettings.Local.json`, which Git ignores: `{ "Companion": { "Name": "Robi",
"SpokenUkrainian": "Робі" } }`. The name is one word. `SpokenUkrainian` is optional and only for the
Ukrainian voice, which reads Latin letters badly. Restart the Host after a change.

## Three local voices — 2026-12-19

Studio now uses Piper for all three locales, including the Expression Lab.
Browser speech synthesis and its voice picker were removed. The original
synthetic WAV fixtures remain tracked for historical test provenance and are
no longer played by Studio.

The provisional voices are [Oleksa](https://huggingface.co/rhasspy/piper-voices/tree/main/uk/uk_UA/oleksa/high),
[Darkman](https://huggingface.co/rhasspy/piper-voices/tree/c6f97394e50f7b497d4c739188a49a0f1b532767/pl/pl_PL/darkman/medium)
and [Joe](https://huggingface.co/rhasspy/piper-voices/tree/c6f97394e50f7b497d4c739188a49a0f1b532767/en/en_US/joe/medium).
The Polish and English model cards list CC0 datasets and the rdh base.
Their model SHA-256 values match the upstream LFS pointers at that revision.
The launcher pins both model and configuration hashes. Piper runtime and
models stay under the project-adjacent D: data directory.

The launcher detects installed models automatically. `-PiperVoice` additionally
requires all three. Studio matches replies by locale and allows a fixed voice
for matching-language replies. Use Try voice to compare pronunciation and tone.
Owner listening review for Darkman and Joe remains pending. No claim of
identical character or final voice acceptance is made.

## Ukrainian PC preview — 2026-12-19

The owner selected Oleksa provisionally in [the audition](history/VOICE-AUDITION-20261218.md).
The Studio integration uses Piper 1.9.2 and
[Oleksa high](https://huggingface.co/rhasspy/piper-voices/tree/main/uk/uk_UA/oleksa/high).
The model and configuration SHA-256 values are pinned in the launcher. Runtime
and model files live under the project-adjacent `KoKo-Temp` on D:. The model card
lists Apache 2.0 for its dataset; Piper is GPL-3.0-or-later. Review notices and
redistribution separately. No audio or model files are committed.

From the project root, add `-PiperVoice` to the usual `Start-Companion.ps1` command.
Open Live simulation, choose Piper · Oleksa · uk-UA or match by language, and
use Try voice. Enable reading new replies explicitly. Stop cancels playback.
The speed factor is 1.18. Pause shortening from the earlier audition is pending.

An isolated Host request produced a valid 22,050 Hz WAV in approximately 2.2 s
on the test PC. Integrated listening, privacy review of dependencies and longer
utterances remain owner review items. No physical device was connected.

**Checkpoint note (2026-12-16):** Historical candidate shortlist, not a new evaluation or installation. Voice remains deferred to its gated milestone; validate current licensing, availability and performance when work resumes.


## Objective

Select a warm, playful, non-robotic character voice with natural Ukrainian (uk-UA), Polish (pl-PL) and English (en-US) pronunciation. Ukrainian is a required locale, not a translation or Russian fallback. Prefer local processing; a cloud benchmark is optional with explicit consent and cost review. Keep voice synthesis independent of the face renderer.

## Shortlist (2026-12-14)

| Candidate | UK / PL / EN | Decision | Evidence |
|---|---|---|---|
| OHF Piper | Listed / listed / listed | First local audition | [Public samples](https://rhasspy.github.io/piper-samples/), [voice catalog](https://github.com/OHF-Voice/piper1-gpl/blob/main/docs/VOICES.md) |
| Ukrainian Piper high | Ukrainian only for these models | Audition Tetiana, Mykyta and Oleksa | [Announcement and sample links](https://github.com/OHF-Voice/piper1-gpl/discussions/212) |
| Ukrainian TTS / RAD-TTS++ | Ukrainian specialist | Compare pronunciation and stress | [ESPNET](https://github.com/robinhad/ukrainian-tts), [RAD-TTS++](https://github.com/egorsmkv/tts_uk) |
| Coqui XTTS-v2 | No declared UK / yes / yes | Not a sole provider | [Model card](https://huggingface.co/coqui/XTTS-v2) |
| Azure Speech | Listed / listed / listed | Optional cloud and timed-viseme benchmark | [Language support](https://learn.microsoft.com/en-us/azure/ai-services/speech-service/language-support?tabs=tts) |
| ElevenLabs | Listed / listed / listed | Optional expressive cloud benchmark | [Models](https://elevenlabs.io/docs/overview/models/) |
| eSpeak | Existing EN/PL fixtures only | Reject as product voice | Developer feedback: robotic timbre |

Catalog support does not establish voice quality. No candidate has been installed, auditioned or benchmarked in this increment. Piper engine licensing differs from the archived MIT repository; review GPL obligations, each voice model license, dataset rights and deployment implications. Coqui model terms are separate from engine terms. Do not copy upstream recordings or clone a person's voice without the required rights and consent.

## Audition protocol

Use 10–20 original phrases per locale: greeting, joke, question, soft reassurance, surprise, technical sentence, names/numbers, mixed-language words, and short interruptions. Include stress-sensitive Ukrainian words and a native-speaker review. Compare matched playback loudness and the same intent across languages. Record provider/model version, voice identifier, hardware, sample text, duration, first-audio latency, real-time factor, CPU/RAM/GPU and license decision.

Score 1–5 for naturalness, pronunciation, character fit, prosody, consistency and intelligibility. Proposed acceptance: at least 4/5 for naturalness and pronunciation in every required locale, no critical pronunciation errors on the agreed phrase set, measured latency against the roadmap target, explicit approval of the selected voices. These are targets, not results. Use the same character across languages where practical; do not force identical timbre at the expense of pronunciation.

## Integration boundary

At v0.3, evaluate a small TTS provider port in the existing application/infrastructure boundary and a local media worker only where justified. The speech presentation consumes audio-clock-aligned envelope frames; timed viseme IDs can be layered on when supported. Cancellation, mute, stop, and device disconnect must cancel playback and mouth output. No automatic external requests, secrets in frontend, paid services or cloud setup in v0.1.

## Delivery order

I-005.3.1 closes the bounded face-polish review. I-005.4 live host integration, I-005.5 dialogue UI, I-005.6 quality and I-006 acceptance retain their scope. Full TTS selection and integration remain v0.3.

## Timed mouth cues — FACE-001 / AC-024

Compare [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync) authored mouth shapes and offline audio-to-cue export with provider-supplied visemes. Rhubarb's phonetic recognizer is language-independent but less precise than its English recognizer; validate Polish and Ukrainian rather than assuming equivalent accuracy. [StackChan MCP gateway](https://github.com/kisaragi-mochi/stackchan-mcp/blob/main/gateway/README.md) documents a sequence of mouth shapes with durations; review as a device-side playback pattern. Preserve independent expressions during speaking. Record cue timing accuracy, closure quality, CPU cost and cancellation, and compare with the current envelope fallback. No code or asset import at this increment; review exact license/revision before adoption.
