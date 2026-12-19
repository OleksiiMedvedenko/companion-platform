"""Authenticated local operator for the dedicated H2 gateway.
No token on the command line, no redirects/proxy, no LAN operator connection.
"""
import argparse
import http.client
import json
from pathlib import Path
import re


def execute(config, action):
    token = json.loads(config.read_text(encoding="utf-8"))["operatorToken"]
    if not isinstance(token, str) or not re.fullmatch(r"[a-f0-9]{64}", token):
        raise ValueError("Invalid local operator credential")
    connection = http.client.HTTPConnection("127.0.0.1", 5080, timeout=3)
    try:
        connection.request("GET" if action == "status" else "POST",
                           "/device/operator/" + action, headers={"Authorization": "Bearer " + token})
        result = connection.getresponse()
        data = result.read(4097)
        if len(data) > 4096 or result.status not in (200, 202, 409):
            raise RuntimeError(f"Local operator request refused: HTTP {result.status}")
        content = json.loads(data)
        if action == "status":
            fields = ("connected", "sessionId", "armed", "muted", "touchCount", "freeHeap", "freePsram", "lastDisplayAck")
            if not isinstance(content, dict) or set(content) != set(fields):
                raise ValueError("Unexpected status shape")
            print(json.dumps({key: content[key] for key in fields}, indent=2))
        else:
            print(f"{action}: {'ACCEPTED (check status/ACK)' if result.status == 202 else 'NOT ACCEPTED'}")
            if result.status != 202:
                raise RuntimeError("Device is disconnected or control rejected")
    finally:
        connection.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True)
    parser.add_argument("action", choices=("status", "arm", "greet", "stop"))
    args = parser.parse_args()
    execute(args.config, args.action)
