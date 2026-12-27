"""Create private Ukrainian voice auditions using a pinned HolosTTS bundle."""
import argparse
from html import escape
import os
from pathlib import Path
import time

REVISION = "5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", type=Path, required=True)
    args = parser.parse_args()
    root = args.data.resolve()
    os.environ["HF_HOME"] = str(root / "hf-cache")
    os.environ["APPDATA"] = str(root / "tts-appdata")
    os.environ["STANZA_RESOURCES_DIR"] = str(root / "stanza-data")
    from huggingface_hub import snapshot_download
    from holos_onnx import HolosTTS
    from ipa_uk import ipa
    from ukrainian_word_stress import Stressifier
    import soundfile as sf

    bundle = Path(snapshot_download("patriotyk/HolosTTS", revision=REVISION,
                                    allow_patterns=["onnx/*"])) / "onnx"
    model = HolosTTS(str(bundle), providers=["CPUExecutionProvider"])
    voices = model.list_voices()
    print("Voices:", voices, flush=True)
    stress = Stressifier()
    phrase = "Привіт! Я на зв’язку. Збірка готова, можемо продовжувати роботу."
    marked = "Приві́т! Я на зв’язку́. Збі́рка гото́ва, мо́жемо продо́вжувати робо́ту."
    phonemes = ipa(stress(phrase))
    output = root / "voice-test-output" / "holos"
    output.mkdir(parents=True, exist_ok=True)
    rows = []
    for index, voice in enumerate(voices):
        start = time.monotonic()
        audio = model.generate(phonemes, voice=voice, speed=1.1)
        filename = f"voice-{index + 1}-auto.wav"
        sf.write(output / filename, audio, model.sample_rate)
        rows.append(f'<section><strong>{index + 1}. {escape(str(voice))}</strong>'
                    f'<audio controls preload="none" src="{filename}"></audio></section>')
        print(f"{index + 1}: {voice}, {time.monotonic() - start:.2f}s", flush=True)
    if voices:
        audio = model.generate(ipa(marked), voice=voices[0], speed=1.1)
        sf.write(output / "voice-1-marked.wav", audio, model.sample_rate)
    page = ('<!doctype html><html lang="uk"><meta charset="utf-8">'
            '<title>Companion — HolosTTS</title><style>body{font:16px system-ui;max-width:760px;'
            'margin:2rem auto;padding:1rem;background:#17212b;color:#edf5ff}'
            'section{display:flex;align-items:center;justify-content:space-between;gap:1rem;'
            'padding:.6rem;border-bottom:1px solid #435260}audio{max-width:65%}</style>'
            '<h1>Голоси HolosTTS</h1><p>Одна фраза, швидкість 1.10×. '
            'Натисни ▶ і запиши номер голосу.</p>' + ''.join(rows) + '</html>')
    (output / "index.html").write_text(page, encoding="utf-8")
    print("Auditions:", output)


if __name__ == "__main__":
    main()
