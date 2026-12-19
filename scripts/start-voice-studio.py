"""Windows-only development helper. Use installed tools, no model downloads."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time
from urllib.request import build_opener, ProxyHandler, HTTPRedirectHandler


class LocalOnly(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def listening(port):
    with socket.socket() as sock:
        sock.settimeout(0.5)
        return sock.connect_ex(("127.0.0.1", port)) == 0


def wait_for(port, child):
    for _ in range(90):
        if child.poll() is not None:
            raise ValueError(f"Startup failed on {port}. See its console.")
        if listening(port):
            return
        time.sleep(0.5)
    raise ValueError(f"Port {port} is not ready. See its console.")


def choose(tags):
    for model in ("qwen3:8b", "qwen3:4b"):
        if any(item.get("name") == model for item in tags.get("models", [])):
            return model
    raise ValueError("No approved local Qwen3 model. No model was downloaded.")


def main():
    if os.name != "nt":
        raise ValueError("This launcher is for Windows.")
    root = Path(__file__).resolve().parents[1]
    web = root / "src/Companion.Web"
    if not (web / "node_modules/vite/bin/vite.js").is_file():
        raise ValueError("Existing Studio dependencies are required.")
    env = dict(os.environ, ASPNETCORE_ENVIRONMENT="Development", DOTNET_ENVIRONMENT="Development",
               Ai__Provider="ollama", Ai__Ollama__BaseUrl="http://127.0.0.1:11434",
               OLLAMA_HOST="127.0.0.1:11434", OLLAMA_NO_CLOUD="1")
    def start(args, path, port):
        child = subprocess.Popen(args, cwd=path, env=env, creationflags=subprocess.CREATE_NEW_CONSOLE)
        wait_for(port, child)

    if not listening(11434):
        start(["ollama", "serve"], root, 11434)
    else:
        print("Reusing existing Ollama. Its cloud setting is unchanged.")
    http = build_opener(ProxyHandler({}), LocalOnly())
    with http.open("http://127.0.0.1:11434/api/tags", timeout=5) as response:
        model = choose(json.loads(response.read(1048576)))
    env["Ai__Ollama__Model"] = model
    if not listening(5080):
        print("Starting local Host with", model, flush=True)
        start(["dotnet", "run", "--project", "src/Companion.Host", "-c", "Release",
               "--no-restore", "--no-launch-profile"], root, 5080)
    else:
        print("Existing Host on 5080 unchanged. Check provider in Studio.")
    if not listening(5173):
        start(["node", "node_modules/vite/bin/vite.js"], web, 5173)
    print("Open http://127.0.0.1:5173/ and verify the provider is ollama.")
    print("Stop new console processes with Ctrl+C when finished.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"STOP: {error}")
