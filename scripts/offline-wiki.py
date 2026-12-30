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


def stems(text):
    """Word beginnings. Ukrainian words change their endings."""
    return {word[:5] for word in re.findall(r"[^\W\d_]{4,}", text.lower())}


def names(question):
    """Quoted titles, whole and without the case ending."""
    for name in re.findall(r"[«„“\"]([^«»„“”\"]{3,60})[»“”\"]", question):
        yield from (name, name[:-1], name[:-2]) if len(name) > 5 else (name,)


def find(archive, query, question="", count=3):
    # Titles first, then the full text.
    paths = []
    exact = None
    if archive.has_entry_by_title(query):
        exact = archive.get_entry_by_title(query).path
        paths.append(exact)
    for title in (query, *names(question)):
        paths += list(SuggestionSearcher(archive).suggest(title).get_results(0, 6))
    if archive.has_fulltext_index:
        paths += list(Searcher(archive).search(Query().set_query(query)).get_results(0, 12))
        # The words of the question, without the short ones such as "who" and "which".
        words = " ".join(re.findall(r"[^\W\d_]{5,}", question))
        if words:
            paths += list(Searcher(archive).search(Query().set_query(words)).get_results(0, 6))
    # One title often belongs to a book, a film and a band. The words of the question tell them apart.
    wanted, ranked = stems(question), []
    for order, path in enumerate(dict.fromkeys(getattr(path, "path", path) for path in paths)):
        title, text = article(archive, path)
        if not title.startswith(SKIP) and not path.startswith("_") and text:
            ranked.append((path != exact, -len(wanted & stems(f"{title} {text[:700]}")), order, title, text))
    notes, seen = [], set()
    for *_, title, text in sorted(ranked):
        if text[:80] in seen:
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
            request = json.loads(line)
            query, question = request["query"], str(request.get("question", ""))[:600]
            if not isinstance(query, str) or not 0 < len(query.strip()) <= 80:
                raise ValueError("Invalid query")
            response = {"notes": find(archive, query.strip(), question)}
        except Exception:
            response = {"error": True}
        print(json.dumps(response, ensure_ascii=True), flush=True)


if __name__ == "__main__":
    main()
