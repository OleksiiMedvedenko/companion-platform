"""Compare isolated real Host dialogue with contextual input disabled and enabled."""

import json
import os
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.request
import uuid
from pathlib import Path


data = Path(sys.argv[1]).resolve()
host = Path(sys.argv[2]).resolve()
ollama = Path(sys.argv[3]).resolve()
project = Path(__file__).resolve().parents[2] / "src" / "Companion.Host"
report = data / "multilingual-normalization-host-review.jsonl"
enabled_only = len(sys.argv) > 4 and sys.argv[4] == "enabled-only"
baseline_only = len(sys.argv) > 4 and sys.argv[4] == "baseline-only"
if enabled_only:
    report = data / "multilingual-normalization-host-review-v6.jsonl"
elif baseline_only:
    report = data / "multilingual-normalization-host-review-baseline-v5.jsonl"
cases = [
    ("greeting", "Привіт, як справи?", "Ukrainian"),
    ("uk-typo", "що цікавого муні розкажеш", "Ukrainian"),
    ("uk-phrase", "розкаєени муні щось цікаве", "Ukrainian"),
    ("uk-negation", "не вимикай Companion", "Ukrainian"),
    ("uk-unknown", "Що таке хрумбобляк?", "Ukrainian"),
    ("pl-typo", "opowec mi coś ciekawego", "Polish"),
    ("pl-negation", "nie wyłączaj Companion", "Polish"),
    ("en-typo", "tel me somthing interesting", "English"),
    ("uk-build-typo", "Сьогодні знову зламав збірку, де дивитися помлку?", "Ukrainian"),
    ("uk-technical", "Що означає QZPM у моєму логу?", "Ukrainian"),
    ("uk-sad", "Мені сумно", "Ukrainian"),
    ("mixed", "Companion sprawdź чи Ollama działa", "Ukrainian"),
]


def get_json(url: str, payload=None, timeout=5):
    body = None if payload is None else json.dumps(payload, ensure_ascii=False).encode("utf-8")
    request = urllib.request.Request(url, data=body,
        headers={"Content-Type": "application/json"} if body is not None else {})
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return json.load(response)


def await_ready(url: str, process: subprocess.Popen, seconds: int):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(f"Process exited before {url} became ready")
        try:
            return get_json(url)
        except (urllib.error.URLError, TimeoutError, ValueError):
            time.sleep(0.5)
    raise TimeoutError(f"Timeout waiting for {url}")


def stop(process: subprocess.Popen):
    process.terminate()
    try:
        process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


for port in (5080, 11435):
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", port))

common = dict(os.environ, TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"),
              PYTHONDONTWRITEBYTECODE="1", OLLAMA_NO_CLOUD="1",
              COMPANION_CONTEXT_AMBIGUOUS="0")
hidden = getattr(subprocess, "CREATE_NO_WINDOW", 0)
with (data / "normalization-ollama.log").open("w", encoding="utf-8") as ollama_log:
    ollama_env = dict(common, OLLAMA_HOST="127.0.0.1:11435",
                      OLLAMA_MODELS=str(data / "ollama-models"))
    server = subprocess.Popen([str(ollama), "serve"], env=ollama_env,
        stdout=ollama_log, stderr=ollama_log, creationflags=hidden)
    try:
        tags = await_ready("http://127.0.0.1:11435/api/tags", server, 60)
        if not any(model["name"] == "qwen3.5:9b" for model in tags["models"]):
            raise RuntimeError("The existing D: Qwen model is unavailable")
        with report.open("w", encoding="utf-8") as output:
            for enabled in ((True,) if enabled_only else (False,) if baseline_only else (False, True)):
                env = dict(common, ASPNETCORE_ENVIRONMENT="Development",
                           DOTNET_ENVIRONMENT="Development", Ai__Provider="ollama",
                           Ai__Ollama__BaseUrl="http://127.0.0.1:11435",
                           Ai__Ollama__Model="qwen3.5:9b")
                env.pop("COMPANION_DEVICE_GATEWAY_CONFIG", None)
                if enabled:
                    env["COMPANION_CONTEXT_DATA"] = str(data)
                else:
                    env.pop("COMPANION_CONTEXT_DATA", None)
                with (data / f"normalization-host-{'on' if enabled else 'off'}.log").open(
                        "w", encoding="utf-8") as host_log:
                    process = subprocess.Popen(["dotnet", str(host)], cwd=project, env=env,
                        stdout=host_log, stderr=host_log, creationflags=hidden)
                    try:
                        await_ready("http://127.0.0.1:5080/health", process, 60)
                        if enabled:
                            deadline = time.monotonic() + 120
                            while "Local context worker is ready." not in (
                                    data / "normalization-host-on.log").read_text(encoding="utf-8"):
                                if process.poll() is not None or time.monotonic() > deadline:
                                    raise TimeoutError("Context worker not ready")
                                time.sleep(0.5)
                        for name, text, mode in cases:
                            started = time.monotonic()
                            try:
                                reply = get_json("http://127.0.0.1:5080/api/chat", {
                                    "v": 1, "correlationId": str(uuid.uuid4()), "text": text,
                                    "mode": mode, "allowHumor": False}, timeout=45)
                                item = {"case": name, "enabled": enabled, "input": text,
                                        "outcome": reply["outcome"], "reply": reply.get("text"),
                                        "locale": reply["language"]["locale"],
                                        "seconds": round(time.monotonic() - started, 2)}
                            except (urllib.error.URLError, TimeoutError, ValueError) as error:
                                item = {"case": name, "enabled": enabled,
                                        "error": type(error).__name__,
                                        "seconds": round(time.monotonic() - started, 2)}
                            output.write(json.dumps(item, ensure_ascii=False) + "\n")
                            output.flush()
                            print(json.dumps({key: value for key, value in item.items()
                                              if key not in ("input", "reply")}), flush=True)
                    finally:
                        stop(process)
                        time.sleep(1)
    finally:
        stop(server)
print(f"Review report: {report}")
