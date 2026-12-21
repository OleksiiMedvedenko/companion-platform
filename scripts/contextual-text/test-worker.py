"""Offline integration smoke test. Pass the KoKo-Temp directory on D:."""

import json
import os
import subprocess
import sys
from pathlib import Path

data = Path(sys.argv[1]).resolve()
python = data / "context-runtime" / "Scripts" / "python.exe"
worker = Path(__file__).with_name("worker.py")
cases = [
    {"text": "що цікавого муні розкажеш", "locale": "uk-UA", "history": []},
    {"text": "tell me somethng", "locale": "en-US", "history": []},
    {"text": "sprawdzam build loklnie", "locale": "pl-PL", "history": []},
    {"text": "Open `Muni_42`", "locale": "en-US", "history": []},
    {"text": "Muni", "locale": "en-US", "history": []},
    {"text": "Учора була помилка узбір ці проєкту. Як знайти причину?", "locale": "uk-UA",
     "history": [{"user": "Що нового?", "assistant": "Ми оновили залежності."}]},
    {"text": "Помилка всисте мі.", "locale": "uk-UA", "history": []},
    {"text": "Знову все злому в здається, я професіонал своєї справи.", "locale": "uk-UA",
     "history": [{"user": "Що зі збіркою?", "assistant": "Перевір логи та останні зміни."}]},
    {"text": "Захист від злому в мережі.", "locale": "uk-UA", "history": []},
    {"text": "Після злому в мене нічого не працює.", "locale": "uk-UA", "history": []},
    {"text": "Слово «муні» у лапках.", "locale": "uk-UA", "history": []},
    {"text": "Звіти у збірці за минулий рік.", "locale": "uk-UA", "history": []},
    {"text": "Не видаляй цей файл.", "locale": "uk-UA", "history": []},
    {"text": "invalid", "locale": "xx", "history": []},
    {"text": "розкаєени муні щось цікаве", "locale": "uk-UA", "history": []},
    {"text": "opowec mi coś ciekawego", "locale": "pl-PL", "history": []},
    {"text": "What does fandorix mean?", "locale": "en-US", "history": []},
    {"text": "Що таке фандорікс?", "locale": "uk-UA", "history": []},
    {"text": "Co oznacza fandoryks?", "locale": "pl-PL", "history": []},
]
env = dict(os.environ, TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"),
           HF_HOME=str(data / "context-hf-cache"), HF_HUB_OFFLINE="1",
           TRANSFORMERS_OFFLINE="1", HF_HUB_DISABLE_TELEMETRY="1")
result = subprocess.run([str(python), "-I", "-B", str(worker), str(data)],
                        input="".join(json.dumps(case, ensure_ascii=False) + "\n" for case in cases),
                        text=True, encoding="utf-8", capture_output=True, timeout=180, env=env, check=True)
lines = result.stdout.splitlines()
assert lines[0] == "READY" and len(lines) == len(cases) + 1
outputs = [json.loads(line)["edits"] for line in lines[1:]]
tentative = [json.loads(line).get("tentative", []) for line in lines[1:]]
assert {"source": "муні", "candidate": "мені"} in outputs[0], outputs[0]
assert {"source": "somethng", "candidate": "something"} in outputs[1], outputs[1]
assert outputs[3:5] == [[], []]
assert outputs[5] == [{"source": "узбір ці", "candidate": "у збірці"}], outputs[5]
assert outputs[6] == [{"source": "всисте мі", "candidate": "в системі"}], outputs[6]
assert outputs[7] == [{"source": "злому в", "candidate": "зламав"}], outputs[7]
assert not any(outputs[8:14]), outputs[8:14]
assert all(len(edits) <= 2 for edits in outputs)
assert {"source": "розкаєени", "candidate": "розкажи"} in outputs[14], outputs[14]
assert {"source": "муні", "candidate": "мені"} in outputs[14], outputs[14]
assert {"source": "opowec", "candidate": "opowiedz"} in tentative[15], tentative[15]
assert not any(outputs[16:]), outputs[16:]
print(f"Context worker smoke passed for {len(cases)} synthetic cases.")
