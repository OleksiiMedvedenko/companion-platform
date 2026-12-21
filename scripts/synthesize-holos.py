"""Offline HolosTTS worker. One JSON request and WAV response per line."""
import base64
import contextlib
import io
import json
import os
from pathlib import Path
import sys
import re

REVISION = "5d40fbaa99e55ebd3359a161bc86728ffdbd5c5f"


def speech_parts(text, limit=150):
    text = text.strip()
    while len(text) > limit:
        breaks = [m.end() for m in re.finditer(r"[.!?…](?=\s)|\n", text[:limit + 1])
                  if 30 <= m.end() <= limit]
        cut = breaks[-1] if breaks else text.rfind(" ", 30, limit + 1)
        if cut < 0:
            cut = limit
        yield text[:cut].strip()
        text = text[cut:].lstrip()
    if text:
        yield text


def main():
    root = Path(sys.argv[1]).resolve()
    if not root.is_dir():
        raise ValueError("Missing local data directory")
    for key, directory in {
        "APPDATA": "tts-appdata", "STANZA_RESOURCES_DIR": "stanza-data",
        "HF_HOME": "hf-cache", "TORCH_HOME": "torch-cache",
        "XDG_CACHE_HOME": "cache", "NUMBA_CACHE_DIR": "numba-cache",
    }.items():
        os.environ[key] = str(root / directory)
    os.environ["TEMP"] = os.environ["TMP"] = str(root / "test-tmp")
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TRANSFORMERS_OFFLINE"] = "1"
    os.environ["OPENBLAS_NUM_THREADS"] = "2"
    bundle = (root / "hf-cache" / "hub" / "models--patriotyk--HolosTTS" /
              "snapshots" / REVISION / "onnx")
    if not (bundle / "holos_onnx.json").is_file():
        raise FileNotFoundError("Missing pinned HolosTTS bundle")

    protocol = sys.stdout
    with contextlib.redirect_stdout(sys.stderr):
        from holos_onnx import HolosTTS
        from ipa_uk import ipa
        from ukrainian_word_stress import Stressifier
        import soundfile as sf

        model = HolosTTS(str(bundle), providers=["CPUExecutionProvider"])
        stress = Stressifier()
        voice = "Speaker_84"
        if voice not in model.list_voices():
            raise ValueError("Selected voice is unavailable")
    protocol.write("READY\n")
    protocol.flush()
    for line in sys.stdin:
        try:
            if len(line) > 5000:
                raise ValueError("Request too large")
            request = json.loads(line)
            text = request["text"]
            if not isinstance(text, str) or not text.strip() or len(text) > 600:
                raise ValueError("Invalid text")
            with contextlib.redirect_stdout(sys.stderr):
                buffer = io.BytesIO()
                with sf.SoundFile(buffer, mode="w", samplerate=model.sample_rate, channels=1,
                                  format="WAV", subtype="PCM_16") as output:
                    for part in speech_parts(text):
                        phonemes = ipa(stress(part))
                        if not phonemes.strip():
                            continue
                        audio = model.generate(phonemes, voice=voice, speed=1.1)
                        output.write(audio)
                        if output.tell() * 2 + 44 > 8 * 1024 * 1024:
                            raise ValueError("Audio too large")
                    if not output.tell():
                        raise ValueError("Empty audio")
                wav = buffer.getvalue()
            if len(wav) > 8 * 1024 * 1024:
                raise ValueError("Audio too large")
            response = {"wav": base64.b64encode(wav).decode("ascii")}
        except Exception:
            response = {"error": True}
        protocol.write(json.dumps(response, ensure_ascii=True) + "\n")
        protocol.flush()


if __name__ == "__main__":
    main()
