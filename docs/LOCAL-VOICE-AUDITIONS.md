# Local voice auditions

## Selected Piper voices

The owner selected Ryan High for en-US and MC Speech Medium for pl-PL.
The local `voices.local.json` selects these models; the previous configuration
is retained next to it. Both models produced valid WAV output in a local test.
The pinned upstream revision is `c6f97394e50f7b497d4c739188a49a0f1b532767`.
The [Ryan card](https://huggingface.co/rhasspy/piper-voices/tree/c6f97394e50f7b497d4c739188a49a0f1b532767/en/en_US/ryan/high)
lists CC BY-NC-SA 4.0 for the dataset. Review commercial use separately.
The [MC Speech card](https://huggingface.co/rhasspy/piper-voices/tree/c6f97394e50f7b497d4c739188a49a0f1b532767/pl/pl_PL/mc_speech/medium)
lists CC0 for the dataset and base.

## Ukrainian candidates

The owner found Dmytro robotic with poor stress. It is not selected.
`scripts/audition-holos.py` generated 27 local samples and an HTML player in
`KoKo-Temp/voice-test-output/holos`. HolosTTS is pinned to model revision
`5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f`. Its author cautions that preset
voices lack owner consent for commercial use. Review voice rights before shipping.

`scripts/audition-qwen-uk.py` generated neutral, happy, slightly happy and sad
samples in `KoKo-Temp/voice-test-output/qwen-uk`. The reference is a locally
synthesized Oleksa clip with its matching transcript. The model revision is
`117473bc495a17cde8d3198804d28dfa8a57d4a7`. The model card lists Apache-2.0
and prohibits impersonation. Use only references with appropriate rights.
The offline neutral test passed on an RTX 4070. Generation took about 17 seconds
for a 4.8-second sample; interactive latency needs optimization and measurement.
The upstream language ID is `russian` for this Ukrainian fine-tune.

Studio uses HolosTTS Speaker_84 for Ukrainian. The owner approved its pronunciation and stress after listening, with no further edits requested. Physical audio and firmware remain unchanged.

## Owner selection

Speaker_84 is now the Ukrainian Studio voice, with Kusal Medium for English and MC Speech Medium for Polish. See ADR-0023 for verification and licensing notes.
