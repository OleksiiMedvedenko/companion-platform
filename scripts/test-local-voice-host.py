"""Run an isolated loopback Host voice smoke test. Never connects hardware."""
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import time
from urllib.error import URLError
from urllib.request import Request, urlopen


def main():
    project, data = (Path(arg).resolve() for arg in sys.argv[1:3])
    with socket.socket() as check:
        check.bind(("127.0.0.1", 5080))
    env = os.environ.copy()
    env.pop("COMPANION_DEVICE_GATEWAY_CONFIG", None)
    env.update(ASPNETCORE_ENVIRONMENT="Development", DOTNET_ENVIRONMENT="Development",
               COMPANION_HOLOS_DATA=str(data), COMPANION_PIPER_PYTHON=str(data / "piper-voice-runtime/Scripts/python.exe"),
               TEMP=str(data / "test-tmp"), TMP=str(data / "test-tmp"), Ai__Provider="fake")
    folder = data / "piper-voices"
    config = json.loads((folder / "voices.local.json").read_text(encoding="utf-8-sig"))
    for locale, key in (("uk-UA", "UK"), ("pl-PL", "PL"), ("en-US", "EN")):
        env[f"COMPANION_PIPER_MODEL_{key}"] = str(folder / config[locale]["model"])
        env[f"COMPANION_PIPER_NAME_{key}"] = config[locale]["name"]
        env[f"COMPANION_PIPER_SPEED_{key}"] = str(config[locale].get("speed", 1))
        env[f"COMPANION_PIPER_SPEAKER_{key}"] = "-1"
    host = project / "src/Companion.Host"
    process = subprocess.Popen([str(host / "bin/Release/net10.0/Companion.Host.exe")], cwd=host,
                               env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            if process.poll() is not None:
                raise RuntimeError("Host exited before readiness")
            try:
                with urlopen("http://127.0.0.1:5080/api/voice", timeout=1) as response:
                    voices = json.load(response)["voices"]
                break
            except URLError:
                time.sleep(0.2)
        else:
            raise RuntimeError("Host readiness timed out")
        assert any(v["locale"] == "uk-UA" and v["name"] == "Speaker_84" and v["engine"] == "HolosTTS" for v in voices)
        assert any(v["locale"] == "en-US" and v["name"] == "Kusal" for v in voices)
        # Abort a cold request, then confirm the next request can synthesize.
        body = json.dumps({"text": "Привіт!"}).encode()
        with socket.create_connection(("127.0.0.1", 5080), timeout=2) as client:
            client.sendall(b"POST /api/voice/uk-UA HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                           b"Content-Type: application/json\r\nContent-Length: " +
                           str(len(body)).encode() + b"\r\n\r\n" + body)
            time.sleep(0.5)
            client.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("HH", 1, 0))
        time.sleep(2)
        for locale, phrase in (("uk-UA", "Привіт!"), ("uk-UA", "Збірка готова."),
                               ("pl-PL", "Cześć!"), ("en-US", "Hello!")):
            request = Request(f"http://127.0.0.1:5080/api/voice/{locale}",
                              data=json.dumps({"text": phrase}).encode(),
                              headers={"Content-Type": "application/json"})
            with urlopen(request, timeout=50) as response:
                wav = response.read()
            assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE"
        print("Host voice discovery and four local WAV requests passed")
    finally:
        if os.name == "nt" and process.poll() is None:
            subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
        elif process.poll() is None:
            process.terminate()
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


if __name__ == "__main__":
    main()
