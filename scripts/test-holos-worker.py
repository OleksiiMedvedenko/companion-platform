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
    requests = [{"text": "Привіт! Я на зв’язку."}, {"text": "Збірка готова."}, {"text": ""}]
    result = subprocess.run([str(python), "-I", "-B", str(worker), str(data)],
                            input="".join(json.dumps(item) + "\n" for item in requests).encode("ascii"),
                            capture_output=True, timeout=60, check=True)
    lines = result.stdout.decode("ascii").splitlines()
    assert lines[0] == "READY" and len(lines) == 4
    for line in lines[1:3]:
        wav = base64.b64decode(json.loads(line)["wav"], validate=True)
        assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE" and len(wav) > 44
    assert json.loads(lines[3]) == {"error": True}
    print("Holos worker: ready, two WAV responses, invalid input rejected")


if __name__ == "__main__":
    main()
