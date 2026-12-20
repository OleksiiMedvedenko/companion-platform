"""Check selected local Piper voices without retaining audio."""
import json
from pathlib import Path
import subprocess
import sys

root = Path(sys.argv[1])
project = Path(sys.argv[2])
voices = root / "piper-voices"
config = json.loads((voices / "voices.local.json").read_text(encoding="utf-8-sig"))
python = root / "piper-voice-runtime" / "Scripts" / "python.exe"
for locale, text in (("pl-PL", "Cześć, jak się masz?"), ("en-US", "Hello, how are you?")):
    entry = config[locale]
    result = subprocess.run(
        [str(python), "-B", str(project / "scripts" / "synthesize-piper.py"),
         str(voices / entry["model"]), locale, str(entry.get("speed", 1)), "-1"],
        input=text.encode(), capture_output=True, timeout=30, check=True,
    )
    assert result.stdout[:4] == b"RIFF" and result.stdout[8:12] == b"WAVE"
    print(locale, entry["name"], len(result.stdout), "WAV bytes")
