"""Exercise the development Host with an offline worker and a loopback Ollama stub."""

import json
import os
import socket
import subprocess
import sys
import threading
import time
import urllib.request
import uuid
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

data, host = map(Path, sys.argv[1:3])
port = int(sys.argv[3]) if len(sys.argv) > 3 else 5080
project = Path(sys.argv[4]) if len(sys.argv) > 4 else Path(__file__).resolve().parents[2] / "src" / "Companion.Host"
with socket.socket() as probe:
    probe.bind(("127.0.0.1", port))
received = []


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.headers.get("Transfer-Encoding", "").lower() == "chunked":
            chunks = []
            while True:
                size = int(self.rfile.readline().split(b";", 1)[0].strip(), 16)
                if size == 0:
                    self.rfile.readline()
                    break
                chunks.append(self.rfile.read(size))
                self.rfile.read(2)
            raw = b"".join(chunks)
        else:
            raw = self.rfile.read(int(self.headers["Content-Length"]))
        body = json.loads(raw)
        received.append(body["messages"][-1]["content"])
        payload = {"done": True, "done_reason": "stop", "message": {
            "role": "assistant", "content": json.dumps(
                {"text": "Усе добре.", "locale": "uk-UA", "emotion": "neutral"}, ensure_ascii=False)}}
        encoded = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        self.wfile.write(encoded)

    def log_message(self, *_):
        pass


server = HTTPServer(("127.0.0.1", 11436), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
env = dict(os.environ, ASPNETCORE_ENVIRONMENT="Development", DOTNET_ENVIRONMENT="Development",
           COMPANION_CONTEXT_DATA=str(data), Ai__Provider="ollama",
           Ai__Ollama__BaseUrl="http://127.0.0.1:11436", Ai__Ollama__Model="qwen3.5:9b",
           TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"))
for key in list(env):
    if key.startswith("COMPANION_") and key != "COMPANION_CONTEXT_DATA":
        del env[key]
log_path = data / f"context-host-integration-{uuid.uuid4().hex}.log"
try:
    with log_path.open("w", encoding="utf-8") as log:
        process = subprocess.Popen(["dotnet", str(host.resolve())], cwd=project, env=env, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 120
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise RuntimeError("Host exited; review the D: integration log.")
                if "Local context worker is ready." in log_path.read_text(encoding="utf-8"):
                    break
                time.sleep(0.5)
            else:
                raise TimeoutError("Worker startup timed out.")
            for text in ("що цікавого муні розкажеш", "розкаєени муні щось цікаве",
                         "Ти знаєш що таке мундоракс?", "Що таке фотосинтез?"):
                request = urllib.request.Request(f"http://127.0.0.1:{port}/api/chat",
                    data=json.dumps({"v": 1, "correlationId": str(uuid.uuid4()), "text": text,
                                     "mode": "Ukrainian"}).encode("utf-8"),
                    headers={"Content-Type": "application/json"})
                with urllib.request.urlopen(request, timeout=40) as response:
                    reply = json.load(response)
                assert reply["outcome"] == "completed"
                if "мундоракс" in text:
                    assert "мундоракс" in reply["text"] and "?" in reply["text"]
            first = json.loads(received[0])
            assert first["originalUserText"] == "що цікавого муні розкажеш", first
            assert first["correctedReading"] == "що цікавого мені розкажеш", first
            canonical = json.loads(received[1])
            assert canonical["originalUserText"] == "розкаєени муні щось цікаве", canonical
            assert canonical.get("correctedReading") == "розкажи мені щось цікаве", canonical
            assert received[2] == "Що таке фотосинтез?", received
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
finally:
    server.shutdown()
    server.server_close()
print("Host integration passed with a loopback Ollama stub.")
