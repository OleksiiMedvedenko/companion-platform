"""Exercise offline transcription with a synthetic sample and silence."""
import base64
import io
import json
from pathlib import Path
import subprocess
import sys
import wave

import numpy as np


def wav_bytes(pcm):
    output = io.BytesIO()
    with wave.open(output, "wb") as wav:
        wav.setparams((1, 2, 16000, 0, "NONE", "not compressed"))
        wav.writeframes(np.asarray(pcm, dtype="<i2").tobytes())
    return output.getvalue()


def main():
    root = Path(sys.argv[1]).resolve()
    with wave.open(str(root / "voice-test-output/holos/voice-1-auto.wav"), "rb") as wav:
        assert wav.getnchannels() == 1 and wav.getsampwidth() == 2
        rate = wav.getframerate()
        pcm = np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2")
    count = int(len(pcm) * 16000 / rate)
    resampled = np.interp(np.arange(count) * rate / 16000, np.arange(len(pcm)), pcm)
    audio = wav_bytes(resampled)
    silence = wav_bytes(np.zeros(16000))
    encode = lambda data: base64.b64encode(data).decode("ascii")
    requests = [{"language": "uk", "wav": encode(audio)}, {"language": "auto", "wav": encode(audio)},
                {"language": "uk", "wav": encode(silence)}, {"language": "xx", "wav": "AA=="}]
    worker = Path(__file__).with_name("transcribe-whisper.py")
    python = root / "stt-runtime/Scripts/python.exe"
    result = subprocess.run([str(python), "-I", "-B", str(worker), str(root)],
        input="".join(json.dumps(item) + "\n" for item in requests).encode("ascii"),
        capture_output=True, timeout=120, check=True)
    lines = result.stdout.decode("ascii").splitlines()
    assert lines[0] == "READY" and len(lines) == 5
    forced, auto, silent, invalid = (json.loads(line) for line in lines[1:])
    assert forced["locale"] == "uk-UA" and forced["text"]
    assert auto.get("text") and auto.get("locale") == "uk-UA"
    assert not silent.get("text") and invalid == {"error": True}
    print("Forced:", json.dumps(forced["text"], ensure_ascii=True))
    print("Auto:", json.dumps(auto["text"], ensure_ascii=True))
    print("Silence and invalid input rejected")


if __name__ == "__main__":
    main()
