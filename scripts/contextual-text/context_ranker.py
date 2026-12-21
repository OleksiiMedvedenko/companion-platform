"""Rank synthetic spelling candidates with a local masked language model."""

import argparse
import json
import re
import time
from pathlib import Path

import torch
from transformers import AutoModelForMaskedLM, AutoTokenizer


def score_span(model, tokenizer, text: str, start: int, end: int, history: str, full: bool) -> float | None:
    encoded = tokenizer(text, text_pair=history or None, return_offsets_mapping=True,
                        truncation=True, max_length=256, return_tensors="pt")
    offsets = encoded.pop("offset_mapping")[0].tolist()
    sequence = encoded.sequence_ids(0)
    span = {i for i, ((a, b), seq) in enumerate(zip(offsets, sequence))
            if seq == 0 and b > start and a < end}
    positions = [i for i, seq in enumerate(sequence) if seq == 0 and (full or i in span)]
    if not span or len(positions) > 100 or offsets[max(span)][1] < end:
        return None
    scores = {}
    with torch.inference_mode():
        for offset in range(0, len(positions), 16):
            batch = positions[offset:offset + 16]
            rows = range(len(batch))
            inputs = {key: value.repeat(len(batch), 1) for key, value in encoded.items()}
            target = inputs["input_ids"][rows, batch].clone()
            inputs["input_ids"][rows, batch] = tokenizer.mask_token_id
            # Only masked positions need the 250k-token vocabulary projection.
            hidden = model.roberta(**inputs).last_hidden_state[rows, batch]
            logits = model.lm_head(hidden)
            values = torch.log_softmax(logits, dim=-1)[rows, target].tolist()
            scores.update(zip(batch, values))
    local = sum(scores[i] for i in sorted(span)) / len(span)
    return 0.4 * local + 0.6 * sum(scores.values()) / len(scores) if full else local


def rank(case: dict, proposals: list[dict], model, tokenizer, margin: float, full: bool,
         dictionary=None, min_gap: float = 4.0) -> list[dict]:
    text = case["text"]
    history = " ".join(turn["user"] + " " + turn["assistant"] for turn in case.get("history", []))[-180:]
    results = []
    def score(value: str, start: int, end: int) -> float | None:
        return score_span(model, tokenizer, value, start, end, history, full)

    grouped = {}
    kinds = {}
    for proposal in proposals:
        grouped.setdefault(proposal["source"], set()).update(proposal["alternatives"])
        if proposal.get("kind") == "long_typo":
            kinds[proposal["source"]] = "long_typo"
    for source, candidates in grouped.items():
        if any(item["suggest"] and item["gain"] >= 4 and source in item["source"].split()
               for item in results):
            continue
        if dictionary and " " not in source and dictionary.lookup(source):
            continue
        if dictionary:
            candidates = {candidate for candidate in candidates
                          if all(dictionary.lookup(word) for word in candidate.split())}
        if not candidates:
            continue
        matches = list(re.finditer(r"(?<!\w)" + re.escape(source) + r"(?!\w)", text))
        if len(matches) != 1:
            continue
        start, end = matches[0].span()
        original_score = score(text, start, end)
        if original_score is None:
            continue
        alternatives = []
        for candidate in candidates:
            changed = text[:start] + candidate + text[end:]
            candidate_score = score(changed, start, start + len(candidate))
            if candidate_score is not None:
                alternatives.append((candidate_score, candidate))
        if not alternatives:
            continue
        alternatives.sort(reverse=True)
        best, candidate = alternatives[0]
        gain = best - original_score
        gap = best - alternatives[1][0] if len(alternatives) > 1 else None
        threshold = max(margin, 2.0) if source.endswith(" в") and source.replace(" ", "") != candidate else margin
        required_gap = 1.0 if kinds.get(source) == "long_typo" and gain >= 4.5 else min_gap
        results.append({"source": source, "candidate": candidate, "gain": round(gain, 3),
                        "gap": round(gap, 3) if gap is not None else None,
                        "alternatives": [value for _, value in alternatives[:5]],
                        "kind": kinds.get(source, "edit"),
                        "suggest": gain >= threshold and (gap is None or gap >= required_gap)})
    return results


def main() -> None:
    parser = argparse.ArgumentParser()
    for name in ("cases", "hints", "model", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--margin", type=float, default=1.0)
    parser.add_argument("--full", action="store_true")
    parser.add_argument("--dictionaries", type=Path)
    args = parser.parse_args()
    torch.set_num_threads(4)
    tokenizer = AutoTokenizer.from_pretrained(args.model, local_files_only=True)
    model = AutoModelForMaskedLM.from_pretrained(args.model, local_files_only=True,
                                                  use_safetensors=True).eval()
    dictionaries = {}
    if args.dictionaries:
        from spylls.hunspell import Dictionary
        for locale, name in {"uk-UA": "uk_UA", "pl-PL": "pl_PL", "en-US": "en_US"}.items():
            dictionaries[locale] = Dictionary.from_files(str(args.dictionaries / name))
    cases = json.loads(args.cases.read_text(encoding="utf-8-sig"))
    hints = json.loads(args.hints.read_text(encoding="utf-8-sig"))
    started = time.monotonic()
    result = {case["id"]: rank(case, hints.get(case["id"], []), model, tokenizer, args.margin, args.full,
                              dictionaries.get(case["locale"]))
              for case in cases}
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"Ranked {len(cases)} cases in {time.monotonic() - started:.2f}s")


if __name__ == "__main__":
    main()
