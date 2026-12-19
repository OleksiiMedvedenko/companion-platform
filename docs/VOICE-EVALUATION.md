# Voice evaluation — AC-020/021/024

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
