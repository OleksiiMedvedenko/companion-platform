"""Renew the private pairing with the robot when it is about to expire.
Runs at every start of Companion, before the Host. The previous folder is kept.
Never contacts the robot; it learns the new pairing over USB.
"""
import argparse
from datetime import datetime, timedelta, timezone
import importlib.util
import json
from pathlib import Path
import shutil

from cryptography.hazmat.primitives.serialization import pkcs12

LEFT = timedelta(days=2)
KEPT, FAILED, EXPIRED = 0, 1, 2

_spec = importlib.util.spec_from_file_location("prepare", Path(__file__).with_name("prepare-h2-gateway.py"))
prepare = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(prepare)


def expiry(folder):
    gateway = json.loads((folder / "gateway.json").read_text(encoding="utf-8"))
    _, leaf, _ = pkcs12.load_key_and_certificates(
        (folder / "gateway.pfx").read_bytes(), gateway["certificatePassword"].encode("ascii"))
    return gateway["deviceAddress"], leaf.not_valid_after_utc


def restore(folder):
    # A power loss between the two renames leaves only the previous folder.
    if folder.exists(): return
    kept = sorted(folder.parent.glob(folder.name + "-replaced-*"))
    if kept: kept[-1].rename(folder)


def renew(folder, address, now):
    wifi = (folder / "wifi.json").read_bytes()
    fresh = folder.with_name(folder.name + "-new")
    if fresh.exists(): shutil.rmtree(fresh)  # left by an interrupted renewal, never used
    prepare.generate(fresh, address, final=folder)
    with open(fresh / "wifi.json", "xb") as stream: stream.write(wifi)
    _, until = expiry(fresh)
    kept = folder.with_name(f"{folder.name}-replaced-{now:%Y%m%d-%H%M%S}")
    folder.rename(kept)
    try: fresh.rename(folder)
    except OSError:
        kept.rename(folder)
        raise
    return until


def run(folder, now=None, say=print):
    now = now or datetime.now(timezone.utc)
    until = None
    try:
        restore(folder)
        address, until = expiry(folder)
        if until - now >= LEFT:
            say(f"Pairing with the robot is valid until {until.astimezone():%Y-%m-%d %H:%M}.")
            return KEPT
        until = renew(folder, address, now)
        say(f"Pairing renewed until {until.astimezone():%Y-%m-%d %H:%M}. The previous one is kept.")
        say("The robot does not know it yet: restart the robot, then run connect-companion.py --revision H3 once.")
        return KEPT
    except Exception as error:
        # The type only: messages could name private paths or data.
        say(f"Pairing was not renewed ({type(error).__name__}). Nothing was lost.")
        return EXPIRED if until and until <= now else FAILED


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--private", type=Path, default=Path.home() / "KoKoBackup/H27-private")
    raise SystemExit(run(parser.parse_args().private.resolve()))


if __name__ == "__main__": main()
