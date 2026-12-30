"""Local, bounded contextual spelling worker. Standard output is a JSONL protocol."""

import json
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import torch
from spylls.hunspell import Dictionary
from transformers import AutoModelForMaskedLM, AutoTokenizer

from context_ranker import rank
from lexical_candidates import LOCALES as LANGUAGES, candidates, frequency
from normalize_ranked import normalize

LOCALES = {"uk-UA": "uk_UA", "pl-PL": "pl_PL", "en-US": "en_US"}


def unknown_words(text: str, locale: str, dictionary) -> list[str]:
    """Words that no dictionary knows. Names, short words and words with a hyphen are left alone."""
    words = re.findall(r"(?<![\w'’-])[^\W\d_]+(?:['’][^\W\d_]+)*(?![\w'’-])", text)
    return list(dict.fromkeys(
        word for word in words
        if len(word) >= 4 and word[0].islower() and frequency(word.replace("’", "'"), LANGUAGES[locale]) < 2.5
        and not dictionary.lookup(word.replace("’", "'"))))[:5]


def process(message: dict, model, tokenizer, dictionaries: dict) -> dict:
    text, locale = message.get("text"), message.get("locale")
    history = message.get("history") or []
    if not isinstance(text, str) or not 1 <= len(text) <= 600 or locale not in LOCALES:
        raise ValueError("invalid input")
    if message.get("check") is True:
        return {"unknownWords": unknown_words(text, locale, dictionaries[locale])}
    if not isinstance(history, list) or len(history) > 3 or any(
        not isinstance(turn, dict) or any(not isinstance(turn.get(k), str) or len(turn[k]) > 600
                                         for k in ("user", "assistant")) for turn in history
    ):
        raise ValueError("invalid history")
    lookup = message.get("lookup")
    if lookup is not None:
        if not isinstance(lookup, str) or not lookup.isalpha() or not 5 <= len(lookup) <= 32 or lookup not in text:
            raise ValueError("invalid lookup")
        term = lookup.lower()
        unknown = (frequency(term, LANGUAGES[locale]) == 0 and not dictionaries[locale].lookup(term)
                   and not dictionaries[locale].lookup(lookup))
        return {"edits": [], "unknown": unknown}
    case = {"text": text, "locale": locale, "history": history}
    proposals = candidates(text, locale)
    ranked = rank(case, proposals, model, tokenizer, 1.0, True, dictionaries[locale])
    ranked.sort(key=lambda item: -item["gain"])
    result = normalize(text, ranked)
    if result["edits"] and len(result["edits"]) < 2 and any(
            item["kind"] == "long_typo" and not item["suggest"] for item in ranked):
        follow_case = {**case, "text": result["text"]}
        follow = rank(follow_case, candidates(result["text"], locale), model, tokenizer,
                      1.0, True, dictionaries[locale])
        follow.sort(key=lambda item: -item["gain"])
        additional = normalize(result["text"], follow)
        if len(additional["edits"]) == 1:
            result["text"] = additional["text"]
            result["edits"].extend(additional["edits"])
        ranked = follow
    tentative = []
    for item in ranked:
        if item["suggest"] or item["gain"] < 2.0 or frequency(item["source"], LANGUAGES[locale]) >= 1.0:
            continue
        for alternative in item["alternatives"]:
            tentative.append({"source": item["source"], "candidate": alternative})
    return {"edits": result["edits"], "tentative": tentative[:8]}


def main() -> None:
    data = Path(sys.argv[1]).resolve()
    os.environ["HF_HUB_OFFLINE"] = "1"
    os.environ["TRANSFORMERS_OFFLINE"] = "1"
    os.environ["HF_HUB_DISABLE_TELEMETRY"] = "1"
    torch.set_num_threads(4)
    model_path = data / "xlm-roberta-experiment"
    tokenizer = AutoTokenizer.from_pretrained(model_path, local_files_only=True)
    model = AutoModelForMaskedLM.from_pretrained(model_path, local_files_only=True,
                                                 use_safetensors=True).eval()
    dictionaries = {locale: Dictionary.from_files(str(data / "dialog-dictionaries" / name))
                    for locale, name in LOCALES.items()}
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    sys.stdin.reconfigure(encoding="utf-8")
    print("READY", flush=True)
    while True:
        line = sys.stdin.readline(32769)
        if not line:
            break
        if len(line) > 32768 or not line.endswith("\n"):
            break
        try:
            result = process(json.loads(line), model, tokenizer, dictionaries)
        except (ValueError, KeyError, TypeError, RuntimeError):
            result = {"edits": []}
        print(json.dumps(result, ensure_ascii=False), flush=True)


if __name__ == "__main__":
    main()
