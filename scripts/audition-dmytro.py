"""Generate local Ukrainian TTS audition files without changing Studio settings."""
import argparse
import io
import os
from pathlib import Path
import time


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, required=True)
    parser.add_argument("--text", default="Привіт! Я на зв’язку. Збірка готова, можна продовжувати роботу. Цього разу навіть без сюрпризів.")
    args = parser.parse_args()
    root = args.data.resolve()
    model = root / "ukrainian-tts-model"
    output = root / "voice-test-output" / "dmytro"
    if not model.is_dir() or not 1 <= len(args.text.strip()) <= 600:
        parser.error("Model directory or text is invalid")
    for key, directory in {
        "APPDATA": "tts-appdata", "STANZA_RESOURCES_DIR": "stanza-data",
        "HF_HOME": "hf-cache", "NLTK_DATA": "nltk-data",
        "NUMBA_CACHE_DIR": "numba-cache", "MPLCONFIGDIR": "matplotlib",
        "XDG_CACHE_HOME": "cache",
    }.items():
        os.environ[key] = str(root / directory)
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TRANSFORMERS_OFFLINE"] = "1"
    output.mkdir(parents=True, exist_ok=True)
    os.chdir(model)

    # The upstream package downloads Stanza on import. Dictionary stress does not need it.
    import stanza
    stanza.download = lambda *a, **kw: None
    import librosa
    import soundfile as sf
    from ukrainian_tts.tts import TTS, Voices, Stress

    start = time.monotonic()
    tts = TTS(cache_folder=str(model), device="cpu")
    wav = io.BytesIO()
    tts.tts(args.text, Voices.Dmytro.value, Stress.Dictionary.value, wav)
    wav.seek(0)
    samples, rate = sf.read(wav)
    sf.write(output / "dmytro-1.00.wav", samples, rate, subtype="PCM_16")
    for speed in (1.10, 1.20):
        stretched = librosa.effects.time_stretch(samples, rate=speed)
        sf.write(output / f"dmytro-{speed:.2f}.wav", stretched, rate, subtype="PCM_16")
    print(f"Auditions: {output} ({time.monotonic() - start:.1f}s)")


if __name__ == "__main__":
    main()
