"""Offline Wikipedia worker. One JSON request and one JSON response per line. No network."""
import html
import json
import re
import sys

from libzim.reader import Archive
from libzim.search import Query, Searcher
from libzim.suggestion import SuggestionSearcher

SKIP = ("Категорія:", "Вікіпедія:", "Шаблон:", "Файл:", "Портал:")


def article(archive, path):
    entry = archive.get_entry_by_path(path)
    page = bytes(entry.get_item().content).decode("utf-8", "ignore")
    page = re.sub(r"(?s)^.*?<body[^>]*>", "", page)
    page = re.sub(r"(?s)<(style|script|table|sup)\b.*?</\1>", " ", page)
    text = html.unescape(re.sub(r"<[^>]+>", " ", page)).replace("\u0301", "")
    text = re.sub(r"\s+", " ", text)
    text = re.sub(r"У Вікіпедії є статті про інші значення цього терміна: .*?\. |У Вікісловнику є сторінка \S+ \.? ?"
                  r"|This page is issued.*$|\bПрихован[аі] категорі[яї]:.*$|\bКатегорі[яї]:.*$", "", text)
    return entry.title, re.sub(r" ([.,;:)»])", r"\1", text).strip()


def find(archive, query, count=3):
    # Titles first, then the full text.
    paths = list(SuggestionSearcher(archive).suggest(query).get_results(0, 6))
    if archive.has_fulltext_index:
        paths += list(Searcher(archive).search(Query().set_query(query)).get_results(0, 4))
    notes, seen = [], set()
    for path in paths:
        title, text = article(archive, getattr(path, "path", path))
        if title.startswith(SKIP) or not text or text[:80] in seen:
            continue
        seen.add(text[:80])
        notes.append(f"{title}: {text[:700]}")
        if len(notes) == count:
            break
    return notes


def main():
    sys.stdin.reconfigure(encoding="utf-8")
    archive = Archive(sys.argv[1])
    print("READY", flush=True)
    for line in sys.stdin:
        try:
            query = json.loads(line)["query"]
            if not isinstance(query, str) or not 0 < len(query.strip()) <= 80:
                raise ValueError("Invalid query")
            response = {"notes": find(archive, query.strip())}
        except Exception:
            response = {"error": True}
        print(json.dumps(response, ensure_ascii=True), flush=True)


if __name__ == "__main__":
    main()
