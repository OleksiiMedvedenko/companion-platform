# ADR-0014 — Guest dialogue audition on the computer

2026-12-18 | Accepted for the owner-requested AC-021/024 preview. Physical output remains gated.

## Context

The owner wants to hear a real local reply while the device protocol is under review. ADR-0012 keeps text authoritative. ADR-0010 owns the separate sample-driven Expression Lab. Hardware voice, recognition and model-driven physical output are outside this preview.

## Decision

Use the existing React Live conversation. No new service, package or model. The user can audition fixed phrases and explicitly opt in to read only subsequent completed guest turns. Match the exact reply locale against a browser voice marked localService. Missing voice, mismatch, suppressed, busy or fallback means no automatic speech. Reset selection on Clear or leaving Live. Do not speak transcript history. Preserve the final Host permission read, cancel on local controls and invalidate on observed permission or generation loss, document hide, new send and disposal. No transcripts are added to logs or storage. No microphone or uploaded audio.

## Limitations

This relies on browser voice metadata. It cannot certify OS privacy settings, availability of installed voices or audio device behavior. A guest reply may be heard by people nearby. A fixed sample is a UI preview. Host state is polled, so externally initiated control transitions can be missed between observations. Browser cancellation and state polling provide no hard real-time safety guarantee. Do not reuse this as a physical audio dispatcher. Existing reaction and expression ownership is unchanged.

## Alternatives

REF-006, REF-019 and REF-020 remain deferred for hardware media and session design. No upstream implementation imported. Evaluate local dedicated TTS separately using VOICE-EVALUATION.md if the required locale is missing or the voice is unsuitable.
