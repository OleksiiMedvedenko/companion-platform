# ADR-0022 — Local Piper voice preview

Status: Accepted for PC audition, 2026-12-19.

## Decision

Use the Development Host and a bounded local Python worker for Ukrainian,
Polish and English speech. The launcher detects installed models and verifies
their pinned hashes. The optional `-PiperVoice` switch requires all three.
Runtime and model files remain in the D: data directory. Text enters on stdin
and WAV leaves on stdout. No microphone or physical audio is enabled.

Studio matches the reply locale to a local Piper voice. Remove browser speech
synthesis from dialogue and use Piper for the Expression Lab. Stop, hidden
tabs and permission changes cancel playback and pending synthesis. Host checks
dialogue permission before and after synthesis and bounds concurrency, time
and output size. The face follows playback events with estimated articulation.

## Consequences

Piper 1.9.2 is GPL-3.0-or-later. Review redistribution obligations before
shipping the runtime. Model cards list Apache 2.0 for the Oleksa dataset and
CC0 for the Darkman and Joe datasets and their rdh base. Review rights and
notices before redistribution. No model or runtime is committed.

The original synthetic WAV fixtures remain tracked for historical provenance
and are no longer played by Studio. A process per utterance adds startup
latency. The Ukrainian speed factor is 1.18, with earlier pause editing still
pending. Owner listening review remains open for all three voices.
Physical audio, audio-clock lip sync, STT and device cancellation remain
separate gates.
