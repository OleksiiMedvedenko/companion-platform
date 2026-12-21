"""Generate optional spelling candidates for synthetic dialogue evaluation."""

import argparse
import json
import re
from functools import lru_cache
from importlib.metadata import version
from pathlib import Path

from wordfreq import top_n_list, zipf_frequency

ALPHABETS = {
    "uk": "абвгґдеєжзиіїйклмнопрстуфхцчшщьюя",
    "pl": "aąbcćdeęfghijklłmnńoópqrsśtuvwxyzźż",
    "en": "abcdefghijklmnopqrstuvwxyz",
}
WORDS = re.compile(r"[^\W\d_]+(?:['’][^\W\d_]+)*", re.UNICODE)
LOCALES = {"uk-UA": "uk", "pl-PL": "pl", "en-US": "en"}


@lru_cache(maxsize=100_000)
def frequency(word: str, language: str) -> float:
    return zipf_frequency(word, language)


def edits(word: str, alphabet: str) -> set[str]:
    splits = [(word[:i], word[i:]) for i in range(len(word) + 1)]
    return (
        {a + b[1:] for a, b in splits if b}
        | {a + b[1] + b[0] + b[2:] for a, b in splits if len(b) > 1}
        | {a + c + b[1:] for a, b in splits if b for c in alphabet}
        | {a + c + b for a, b in splits for c in alphabet}
    ) - {word}


@lru_cache(maxsize=3)
def frequent_prefixes(language: str) -> dict[str, list[str]]:
    alphabet = ALPHABETS[language]
    grouped: dict[str, list[str]] = {}
    for word in top_n_list(language, 50_000):
        if 6 <= len(word) <= 24 and all(char in alphabet for char in word):
            grouped.setdefault(word[:3], []).append(word)
    return grouped


def bounded_distance(left: str, right: str, limit: int = 3) -> int:
    if abs(len(left) - len(right)) > limit:
        return limit + 1
    previous = list(range(len(right) + 1))
    for index, character in enumerate(left, 1):
        current = [index]
        for column, other in enumerate(right, 1):
            current.append(min(current[-1] + 1, previous[column] + 1,
                               previous[column - 1] + (character != other)))
        if min(current) > limit:
            return limit + 1
        previous = current
    return previous[-1]


def longer_typo_candidates(word: str, language: str) -> list[str]:
    if len(word) < 6 or frequency(word, language) >= 1.0:
        return []
    alternatives = []
    for candidate in frequent_prefixes(language).get(word[:3], []):
        distance = bounded_distance(word, candidate)
        if distance <= 3 and frequency(candidate, language) >= 3.5:
            alternatives.append((distance, -frequency(candidate, language), candidate))
    return [candidate for _, _, candidate in sorted(alternatives)[:5]]


def candidates(text: str, locale: str) -> list[dict]:
    language = LOCALES[locale]
    alphabet = ALPHABETS[language]
    if any(marker in text for marker in ("`", "://", "\\", "/", "_")):
        return []
    # A term being defined is the subject of the question and must remain exact.
    if re.fullmatch(r"\s*(?:(?:ти знаєш[,]? )?(?:що таке|що означає)|"
                    r"(?:czy wiesz[,]? )?co (?:to(?: jest)?|oznacza)|"
                    r"what (?:is(?: an?)?|does))\s+[\w]+(?:\s+mean)?[.?! ]*\s*", text, re.IGNORECASE):
        return []
    matches = list(WORDS.finditer(text))
    proposals = []
    for i, match in enumerate(matches):
        word = match.group()
        if not word.islower() or len(word) < 3 or len(word) > 24 or any(c not in alphabet for c in word):
            continue
        if (match.start() and text[match.start() - 1] in "@#«\"“") or (
                match.end() < len(text) and text[match.end()] in "@»\"”"):
            continue
        score = frequency(word, language)
        if score < 3.0:
            alternatives = [(frequency(candidate, language), candidate) for candidate in edits(word, alphabet)]
            ranked = [candidate for value, candidate in sorted(alternatives, reverse=True)
                      if value >= 3.5 and value - score >= 1.5][:3]
            long_typo = not ranked
            if long_typo:
                ranked = longer_typo_candidates(word, language)
            if ranked:
                proposals.append((3.0 - score, {"source": word, "alternatives": ranked,
                                                "kind": "long_typo" if long_typo else "edit"}))
            for cut in range(1, len(word)):
                a, b = word[:cut], word[cut:]
                fa, fb = frequency(a, language), frequency(b, language)
                if min(fa, fb) >= 3.0 and fa + fb - 9 - score >= 1.0:
                    proposals.append((fa + fb - 9 - score, {"source": word, "alternatives": [a + " " + b]}))
        if i + 1 < len(matches):
            following = matches[i + 1]
            tail = following.group()
            gap = text[match.end():following.start()]
            if gap == " " and tail.islower() and len(tail) <= 3 and all(c in alphabet for c in tail):
                joined = word + tail
                # A detached final в can turn a past-tense verb into two valid words.
                if (language == "uk" and tail == "в" and 4 <= len(word) <= 16
                        and word.endswith(("у", "о")) and i > 0
                        and matches[i - 1].group().lower() in {"я", "він", "усе", "все", "знову"}):
                    stem = word[:-1]
                    variants = {stem}
                    for pos, char in enumerate(stem):
                        if char in "оу":
                            variants.add(stem[:pos] + "а" + stem[pos + 1:])
                    verbs = sorted({base + ending for base in variants for ending in ("ав", "ив")
                                    if frequency(base + ending, language) >= 3.5})
                    if verbs:
                        proposals.append((3.5, {"source": word + " в", "alternatives": verbs}))
                # Recover displaced boundaries such as a preposition attached to a noun.
                if language == "uk" and score < 2.0 and len(word) >= 4 and word[0] in "увіз":
                    noun = joined[1:]
                    if frequency(noun, language) >= 2.5:
                        proposals.append((4.0, {"source": word + " " + tail,
                                                "alternatives": [word[0] + " " + noun]}))
                gain = frequency(joined, language) + 9 - score - frequency(tail, language)
                if frequency(joined, language) >= 2.5 and gain >= 1.5:
                    proposals.append((gain, {"source": word + " " + tail, "alternatives": [joined]}))
    return [proposal for _, proposal in sorted(proposals, key=lambda x: -x[0])[:6]]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--cases", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    if version("wordfreq") != "3.1.1":
        raise RuntimeError("The evaluation requires wordfreq 3.1.1")
    cases = json.loads(args.cases.read_text(encoding="utf-8-sig"))
    result = {case["id"]: candidates(case["text"], case["locale"]) for case in cases}
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
