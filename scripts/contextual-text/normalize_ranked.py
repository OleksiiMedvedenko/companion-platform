"""Apply only high-margin, non-overlapping proposals in the evaluation corpus."""

import argparse
import json
import re
from pathlib import Path


def normalize(text: str, ranked: list[dict]) -> dict:
    if any(marker in text for marker in ("`", "://", "\\", "/", "_")):
        return {"text": text, "edits": []}
    spans = []
    for item in ranked:
        if not item["suggest"]:
            continue
        source, candidate = item["source"], item["candidate"]
        if not source or not candidate or len(candidate) > 40:
            continue
        matches = list(re.finditer(r"(?<!\w)" + re.escape(source) + r"(?!\w)", text))
        if len(matches) != 1:
            continue
        start, end = matches[0].span()
        if any(start < b and end > a for a, b, _, _ in spans):
            continue
        spans.append((start, end, source, candidate))
    spans = sorted(spans[:2], reverse=True)
    normalized = text
    for start, end, _, candidate in spans:
        normalized = normalized[:start] + candidate + normalized[end:]
    return {"text": normalized, "edits": [{"source": a, "candidate": b} for _, _, a, b in spans]}


def main() -> None:
    parser = argparse.ArgumentParser()
    for name in ("cases", "ranked", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    cases = json.loads(args.cases.read_text(encoding="utf-8-sig"))
    ranked = json.loads(args.ranked.read_text(encoding="utf-8-sig"))
    result = {case["id"]: normalize(case["text"], ranked.get(case["id"], [])) for case in cases}
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
