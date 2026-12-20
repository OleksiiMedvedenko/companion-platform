# ADR-0023 — Local HolosTTS Ukrainian voice

Status: Accepted for PC Studio audition and dialogue, 2026-12-19.

The owner selected HolosTTS `Speaker_84` after listening to the local samples.
Use the pinned ONNX bundle at revision `5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f`
with the Ukrainian stress and IPA frontend. Keep the CPU worker warm between
requests. Cancellation or timeout stops the worker; the next request starts it
again. The launcher enables it when the local runtime and bundle exist.
Piper remains available for Polish and English and as Ukrainian fallback when
the Holos installation is absent. No physical audio or firmware changes occur.

The owner selected MC Speech Medium for Polish and Kusal Medium for English.
The [Kusal card](https://huggingface.co/rhasspy/piper-voices/tree/c6f97394e50f7b497d4c739188a49a0f1b532767/en/en_US/kusal/medium)
references the Mycroft Mimic 2 dataset; review its terms before redistribution.
HolosTTS's author cautions that preset voices lack owner consent for commercial
use. Obtain appropriate voice rights before shipping or select an authorized
voice. The model's MIT license alone does not establish voice rights.

Verification uses `scripts/test-holos-worker.py` and
`scripts/test-local-voice-host.py` with the project and data paths. The loopback
test exercises discovery, an aborted request, subsequent synthesis and all three
locales. The owner approved Ukrainian pronunciation and stress in Studio without further edits.
