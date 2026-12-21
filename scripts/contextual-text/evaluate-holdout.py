"""Evaluate selected worker edits on a separate synthetic corpus without Ollama."""

import csv
import json
import os
import re
import statistics
import subprocess
import sys
import time
from pathlib import Path


def apply_edits(text: str, edits: list[dict]) -> str:
    spans = []
    for edit in edits:
        source, candidate = edit["source"], edit["candidate"]
        matches = list(re.finditer(r"(?<!\w)" + re.escape(source) + r"(?!\w)", text))
        if len(matches) != 1:
            return text
        start, end = matches[0].span()
        if any(start < right and end > left for left, right, _ in spans):
            return text
        spans.append((start, end, candidate))
    for start, end, candidate in sorted(spans, reverse=True):
        text = text[:start] + candidate + text[end:]
    return text


def main() -> None:
    data = Path(sys.argv[1]).resolve()
    if data.drive.upper() != "D:":
        raise ValueError("Evaluation data must be on D:")
    folder = Path(__file__).resolve().parent
    with (folder / "holdout.tsv").open(encoding="utf-8", newline="") as source:
        cases = list(csv.DictReader(source, delimiter="\t"))
    if len(cases) != 120 or len({case["id"] for case in cases}) != len(cases):
        raise ValueError("Expected 120 unique cases")
    env = dict(os.environ, TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"),
               HF_HOME=str(data / "context-hf-cache"), HF_HUB_OFFLINE="1",
               TRANSFORMERS_OFFLINE="1", HF_HUB_DISABLE_TELEMETRY="1")
    worker = subprocess.Popen([str(data / "context-runtime" / "Scripts" / "python.exe"),
                               "-I", "-B", str(folder / "worker.py"), str(data)],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL, text=True, encoding="utf-8", env=env)
    results = []
    try:
        if worker.stdout.readline().strip() != "READY":
            raise RuntimeError("Worker failed to start")
        for case in cases:
            started = time.monotonic()
            worker.stdin.write(json.dumps({"text": case["input"], "locale": case["locale"]},
                                          ensure_ascii=False) + "\n")
            worker.stdin.flush()
            response = json.loads(worker.stdout.readline())
            elapsed = time.monotonic() - started
            actual = apply_edits(case["input"], response["edits"])
            expected = case["input"] if case["expected"] == "=" else case["expected"]
            results.append({**case, "actual": actual, "target": expected,
                            "exact": actual == expected, "changed": actual != case["input"],
                            "critical_regression": case["critical"] == "yes" and actual != case["input"]
                            and actual != expected,
                            "missed_correction": actual == case["input"] and actual != expected,
                            "seconds": round(elapsed, 3)})
    finally:
        worker.terminate()
        worker.wait(timeout=10)
    report = data / "multilingual-t9-holdout.jsonl"
    with report.open("w", encoding="utf-8") as output:
        for result in results:
            output.write(json.dumps(result, ensure_ascii=False) + "\n")
    for locale in ("uk-UA", "pl-PL", "en-US", "mixed"):
        group = [r for r in results if (r["id"].startswith("mix") if locale == "mixed"
                                        else r["locale"] == locale and not r["id"].startswith("mix"))]
        times = sorted(r["seconds"] for r in group)
        print(json.dumps({"group": locale, "cases": len(group),
                          "exact": sum(r["exact"] for r in group),
                          "changed": sum(r["changed"] for r in group),
                          "missed_corrections": sum(r["missed_correction"] for r in group),
                          "critical_regressions": sum(r["critical_regression"] for r in group),
                          "p50_seconds": statistics.median(times),
                          "p95_seconds": times[min(len(times) - 1, (95 * len(times) + 99) // 100 - 1)]}))
    print(f"Report: {report}")


if __name__ == "__main__":
    main()
