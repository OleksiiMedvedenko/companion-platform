# ADR-0029 — llama.cpp and speech recognition on the graphics card

Status: accepted, 2026-12-30. Not yet heard by the owner.

## Why

The owner called the waiting time unacceptable. Measured on this PC (RTX 4070 12 GB, i7-14700KF) from the end of a phrase to the voice:
about 5.6 s went to speech recognition, 2 to 10 s to the model and 0.3 to 1.4 s to the voice.

## Decision

- **Speech recognition**: `faster-whisper` with `large-v3-turbo` on the graphics card (int8_float16, about 1 GB) instead of `small` on the
  processor. 12 synthetic Ukrainian phrases: 0.5 s instead of 5.6 s, 7 wrong words of 64 instead of 24. If the files or the card are not
  available, the worker uses the small model as before. The Host loads the model at start, without any sound.
- **Language of a short phrase**: when Ukrainian and Polish score alike, the detected sound decides. "Добре" and "Як справи?" were
  rejected before. Russian and Belarusian are still never an output language.
- **Model server**: the launcher runs the same Gemma file through `llama-server` of llama.cpp b13810. It keeps the attention of all layers
  on the card and only the experts of 15 layers in RAM: 61 tokens/s instead of 40. It listens on 127.0.0.1:11435 with a random key for
  each start. Without its files the launcher uses Ollama as before.
- **Shorter thoughts**: the model still chooses the length, but knows that every word delays the reply. The limit is 900 characters.
- **Warm-up**: the Host sends one hidden greeting after the model loads. The first real reply took 13.4 s before and 1.5 s after.
- **Offline Wikipedia**: articles are ranked by the words of the question, so a film is not mistaken for a book of the same name.

## Memory

Together with recognition and the desktop the card holds about 10.9 of 12 GB. A full card made replies three times slower, so 15 layers of
experts stay in RAM. If other programs need the card, raise `--n-cpu-moe` in `Get-CompanionLlama`.

## Rejected

- The MTP drafter: no clear gain once recognition shares the card.
- Letting llama.cpp fill the card by itself (`--fit`): it left too little for recognition, 20 tokens/s.
- `large-v3-turbo` on the processor: 16 s for one phrase.

## Files on D:, outside Git

- `KoKo-Temp\llama-runtime\b13810`: the CUDA 13 build from the [llama.cpp releases](https://github.com/ggml-org/llama.cpp/releases), MIT.
- `KoKo-Temp\stt-gpu\env`: Python with faster-whisper 1.2.1, ctranslate2 4.9.5 and the NVIDIA cuBLAS and cuDNN packages for CUDA 12.
- `KoKo-Temp\stt-gpu\turbo`: faster-whisper-large-v3-turbo-ct2, MIT.
