"""Exercise the local Holos worker protocol without saving recordings."""
import base64
import json
from pathlib import Path
import subprocess
import sys


def main():
    data = Path(sys.argv[1]).resolve()
    worker = Path(__file__).with_name("synthesize-holos.py")
    python = data / "holos-runtime312" / "Scripts" / "python.exe"
    long_text = ("Перевір журнал збірки та звір версії бібліотек. " * 13)[:600]
    requests = [{"text": "Привіт! Я на зв’язку."}, {"text": "Збірка готова."}, {"text": long_text}, {"text": ""}, {"text": long_text + "а"}]
    result = subprocess.run([str(python), "-I", "-B", str(worker), str(data)],
                            input="".join(json.dumps(item) + "\n" for item in requests).encode("ascii"),
                            capture_output=True, timeout=60, check=True)
    lines = result.stdout.decode("ascii").splitlines()
    assert lines[0] == "READY" and len(lines) == 6
    for line in lines[1:4]:
        wav = base64.b64decode(json.loads(line)["wav"], validate=True)
        assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE" and len(wav) > 44
    assert len(wav) > 500000 and int.from_bytes(wav[40:44], "little") == len(wav) - 44
    assert all(json.loads(line) == {"error": True} for line in lines[4:])
    print("Holos worker: ready, three WAV responses including 600 characters, empty and oversized input rejected")


if __name__ == "__main__":
    main()
