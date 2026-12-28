"""Follow an H3 trial for Studio: one JSON line for each step. Reads the port only.
No writes to the robot, no reset, no flash, no credentials. Ends when its input closes.
"""
import argparse
import io
import json
import os
from pathlib import Path
import re
import sys
import threading

sys.path.insert(0, str(Path(__file__).resolve().parent))
from companion_trial_guide import follow

ROOT = Path(__file__).resolve().parents[1]


def tell(step, left=None):
    print(json.dumps({"step": step, "left": left}), flush=True)


def leave_with_studio():
    while os.read(0, 1024):  # unbuffered, so the end of the program is clean
        pass
    os._exit(0)


class Replay:
    """A recorded log instead of the robot, for checks on the PC."""
    def __init__(self, path):
        self.lines = [line[9:] for line in path.read_text("ascii", errors="replace").splitlines()]

    def readline(self, _):
        if not self.lines:
            raise EOFError
        return self.lines.pop(0).encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="COM3")
    parser.add_argument("--replay", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"COM[1-9][0-9]*", args.port):
        parser.error("invalid port")
    threading.Thread(target=leave_with_studio, daemon=True).start()
    if args.replay:
        try:
            follow(Replay(args.replay), io.StringIO(), lambda _: None, tell=tell)
        except EOFError:
            pass
        return
    try:
        import serial
        dev = serial.Serial(port=None, baudrate=115200, timeout=0.3)
        dev.dtr = dev.rts = False  # opening must not reset the robot
        dev.port = args.port
        dev.open()
    except (ImportError, OSError, ValueError):
        tell("noPort")
        return
    try:
        with open(ROOT.parent / "KoKo-Temp" / "H3-guide.log", "w", encoding="ascii", errors="replace") as log:
            follow(dev, log, lambda _: None, tell=tell)
    except OSError:
        tell("lost")
    finally:
        dev.close()


if __name__ == "__main__":
    main()
