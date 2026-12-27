import json, urllib.request, time, sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
report = Path(sys.argv[1])

cases = [
    ("greeting", "Привіт, як ти сьогодні?", []),
    ("fact", "Що цікавого можеш розказати?", []),
    ("rain", "А чому дощ падає?", []),
    ("build", "Я знову зламав свою збірку. Мій тавант невечерпний.", []),
    ("clarify", "Збірку в сенсі збірку кодом, як же серйозно знайти причину?", [
        {"role":"user","content":"Я знову зламав свою збірку. Мій тавант невечерпний."},
        {"role":"assistant","content":"О, знову збірка! Що цього разу зламалося?"}]),
    ("explain", "Поясни жарт, я його не зрозумів. Що значить йорка?", [
        {"role":"user","content":"Розкажи щось дотепне про програмістів."},
        {"role":"assistant","content":"Програміст — це людина, яка купила йорка і почала писати код для нього."}]),
    ("unknown", "Що таке мундоракс?", []),
]
for model in ["qwen3.5:9b", "gemma3:12b", "aya-expanse:8b"]:
    for name, question, history in cases:
        body = {"model":model, "stream":False, "think":False,
                "format":{"type":"object","properties":{"text":{"type":"string"},
                "locale":{"type":"string","enum":["uk-UA"]},
                "emotion":{"type":"string","enum":["neutral","happy"]}},
                "required":["text","locale","emotion"],"additionalProperties":False},
                "messages":[{"role":"system","content":"You are Companion, a thoughtful companion. Reply in natural Ukrainian. Answer using the conversation. Understand likely speech errors silently. If unclear ask a short question. Check the premise. Never invent definitions. Explain the actual previous joke or admit it made no sense. Be witty when appropriate. Return JSON with text, locale and emotion."}] + history + [{"role":"user","content":question}],
                "options":{"num_ctx":4096,"num_predict":256,"temperature":0.35},"keep_alive":"5m"}
        start=time.monotonic()
        try:
            req=urllib.request.Request("http://127.0.0.1:11436/api/chat",json.dumps(body).encode(),{"Content-Type":"application/json"})
            with urllib.request.urlopen(req,timeout=90) as response:
                data=json.load(response)
            result = {"model":model,"case":name,"seconds":round(time.monotonic()-start,1),
                "reply":data["message"]["content"]}
        except Exception as exc:
            result = {"model":model,"case":name,"error":str(exc)}
        line = json.dumps(result,ensure_ascii=False)
        with report.open("a", encoding="utf-8") as output:
            output.write(line + "\n")
        print(line,flush=True)
