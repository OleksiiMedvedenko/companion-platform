"""Record worker decisions on the existing synthetic dialogue corpus, without Ollama."""

import json
import os
import subprocess
import sys
import time
from pathlib import Path


data = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[2]
cases = json.loads((root / "scripts" / "dialogue-evaluation" / "cases.json").read_text(encoding="utf-8-sig"))
python = data / "context-runtime" / "Scripts" / "python.exe"
worker = Path(__file__).with_name("worker.py")
env = dict(os.environ, TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"),
           HF_HOME=str(data / "context-hf-cache"), HF_HUB_OFFLINE="1",
           TRANSFORMERS_OFFLINE="1", HF_HUB_DISABLE_TELEMETRY="1")
payload = "".join(json.dumps({key: case.get(key) for key in ("text", "locale", "history")},
                             ensure_ascii=False) + "\n" for case in cases)
started = time.monotonic()
run = subprocess.run([str(python), "-I", "-B", str(worker), str(data)], input=payload,
                     text=True, encoding="utf-8", capture_output=True, timeout=300,
                     env=env, check=True)
lines = run.stdout.splitlines()
if lines[0] != "READY" or len(lines) != len(cases) + 1:
    raise RuntimeError("Unexpected worker response count")
report = data / "multilingual-normalization-corpus.jsonl"
with report.open("w", encoding="utf-8") as output:
    for case, line in zip(cases, lines[1:]):
        decision = json.loads(line)
        item = {"id": case["id"], "locale": case["locale"], "input": case["text"],
                "edits": decision.get("edits", []),
                "tentative": decision.get("tentative", [])}
        output.write(json.dumps(item, ensure_ascii=False) + "\n")
changed = sum(bool(json.loads(line).get("edits")) for line in lines[1:])
tentative = sum(bool(json.loads(line).get("tentative")) for line in lines[1:])
print(json.dumps({"cases": len(cases), "changed": changed, "tentative": tentative,
                  "wall_seconds": round(time.monotonic() - started, 2),
                  "report": str(report)}))
