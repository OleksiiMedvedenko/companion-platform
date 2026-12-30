# ADR-0024 — Local PC push-to-talk

Status: Implemented for development Studio, 2026-12-19. Owner microphone review pending.
The model and the rule for close scores changed in [ADR-0029](0029-faster-replies.md).

Use explicit hold-to-talk in Studio for Ukrainian, Polish and English. Capture
mono PCM in the browser, resample to 16 kHz, and submit at most 15 seconds to the
loopback development Host. Put the transcript in the editable draft. Sending a
chat message remains a separate action. Release microphone tracks on release,
cancel, view teardown or page hiding. No audio files or microphone capture are
created by the Host.

Use a persistent, offline faster-whisper 1.2.1 worker with the multilingual
[`Systran/faster-whisper-small`](https://huggingface.co/Systran/faster-whisper-small)
model at revision `536b0662742c02347bc0e980a01041f333bce120`. Run CPU int8
with four threads, VAD and a single bounded request. Support automatic detection
and explicit language selection. The worker has a 60-second timeout and is
restarted after cancellation. Runtime and models live in the owner’s D: data
directory. The launcher enables the feature when the local runtime is present.

The [faster-whisper project](https://github.com/SYSTRAN/faster-whisper) and
model are distributed under MIT terms. Review dependencies and model terms
before packaging. A synthetic Ukrainian sample produced the same word errors
with small and medium; medium took roughly 6–12 seconds versus 3–4 seconds
for small on this machine. Retain small for the initial PC trial. These timings
are one sample, not a quality benchmark. The medium candidate remains local.

This development-only slice supports AC-020/021/024 preparation. Real microphone
quality, language accuracy and latency require owner review. Physical audio,
continuous listening, wake words and echo cancellation remain under H4.

## Language selection correction

Short Ukrainian phrases were sometimes transcribed as Polish in owner testing.
The microphone now has an independent spoken-language selector, initially set
to Ukrainian. Automatic mode requires a clear supported-language lead and
reports uncertainty for manual selection. Reply language remains independent.
The UI distinguishes microphone permission, device, service and empty-input
failures. Synthetic tests of the reported phrases passed with Ukrainian
selected. Real microphone verification remains pending.

## Automatic Ukrainian and Polish comparison

Owner review found occasional Polish transcription of Ukrainian speech.
For Ukrainian, Polish, Russian or Belarusian detection, Auto now compares
Ukrainian and Polish decoding scores and requires a margin of 0.15. An
unclear comparison requests manual selection. English retains normal
language detection. This adds decoding time and may misroute unsupported
languages. The returned confidence is the original detector probability,
which can be low when comparison selects Ukrainian.

Six synthetic samples selected the expected locale, including the reported
Ukrainian phrases. This small test does not establish real microphone
accuracy. Ukrainian word errors remain possible. Review with real speech.

## Explicit Ukrainian decoding

Use beam size 3 for manually selected Ukrainian. Leave Auto comparison,
Polish and English at 1. In a nine-phrase synthetic comparison, a merged
opening was recovered but other words still failed, including a project
noun. Real microphone accuracy and the speed trade-off remain under review.
