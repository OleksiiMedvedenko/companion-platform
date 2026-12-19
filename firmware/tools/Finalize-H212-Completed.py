"""One reviewed delayed acceptance of the completed H212 PENDING trial.

Not a general expiry waiver. Exact owner-supplied successful review and later
stopped telemetry are pinned. No radio enable, reset before exact flash review,
app write, retry, or acceptance of an incomplete review.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

spec = importlib.util.spec_from_file_location("h212_deploy", Path(__file__).with_name("Deploy-H212-Expressions.py"))
D = importlib.util.module_from_spec(spec)
spec.loader.exec_module(D)

RECEIPT = {
    **D.IDENTITY, "poses": list(D.POSES),
    "initialSession": "514b028c-9c1d-48a7-a9c3-d404aa8a9e9c",
    "session": "e0e4c44c-5a16-4f35-bd21-198dc78718b2",
    "touches": 2, "reactions": 2, "hostStop": True, "uptime": 580072
}
AFTER_UPTIME = 726875
RADIO = "H212 radio attempts=7 assoc=1 ip=1 disconnects=0 reason=0 ip_timeouts=0 start=0 reconnect=0 stop=0"
WSS = "H212 wss tcp=3 tls=3 ws=3 sessions=3 failures=4 stage=OPEN code=0 flags=00000000"


def verify_receipt(folder):
    D.check_marker(folder, "attempt")
    D.check_marker(folder, "staged")
    for action in ("accept-attempt", "restore-attempt"):
        D.require(not D.marker(folder, action).exists(), "Prior acceptance or recovery attempt; STOP")
    receipt = json.loads(D.marker(folder, "review").read_text(encoding="utf-8"))
    D.require(receipt == RECEIPT and type(receipt["hostStop"]) is bool and
              all(type(receipt[k]) is int for k in ("touches", "reactions", "uptime")) and
              0 < receipt["uptime"] < 600000, "Completed pre-deadline review differs")
    return receipt


def verify_stopped(dev, timeout=12, clock=time.monotonic):
    end = clock()+timeout
    last = None
    status = None
    radio_seen = False
    while clock()<end:
        line = D.H.read_line(dev)
        if line.startswith("H212 BLOCKED") or line.startswith(("H29 ", "H1 ")):
            raise ValueError("Unexpected boot or firmware")
        m = D.STATUS.fullmatch(line)
        if m:
            state, ota, net, error, denies, review, uptime, heap, psram = m.groups()
            D.require(state=="3" and ota=="PENDING" and net=="STOPPED" and error=="0" and denies=="0" and
                      review=="WAIT" and int(uptime)>=AFTER_UPTIME and int(heap)>0 and int(psram)>0,
                      "Not the recorded expired but stopped PENDING trial")
            status = int(uptime)
            radio_seen = False
        elif status is not None and line.startswith("H212 radio "):
            D.require(line==RADIO, "Radio counters changed after completed review")
            radio_seen = True
        elif status is not None and line.startswith("H212 wss "):
            D.require(radio_seen and line==WSS, "Transport counters changed after completed review")
            if last is not None:
                D.require(status>last, "Uptime not increasing")
                return status
            last = status
            status = None
            radio_seen = False
    raise ValueError("Two complete matching stopped telemetry samples not received")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true")
    mode.add_argument("--accept-completed", action="store_true")
    parser.add_argument("--port", default="COM3")
    args = parser.parse_args()
    D.require(re.fullmatch(r"COM[1-9][0-9]*", args.port), "Expected COM port")
    folder = Path.home()/"KoKoBackup"/D.FOLDER
    plan = D.load(folder)
    verify_receipt(folder)
    print("PASS exact H29 recovery, H212 image plan and completed review at 580072 ms.", flush=True)
    if args.plan:
        print("PASS offline delayed-acceptance plan only. NO USB / NO WRITES.")
        return
    print("The 600 s runtime limit stands. Only the already completed, stopped trial is eligible.")
    print("Authorized write range: [0xe000,0xf000) only.")
    D.require(input("Type ACCEPT COMPLETED H212 REVIEW to authorize: ")=="ACCEPT COMPLETED H212 REVIEW",
              "Not authorized")
    with D.H.monitor(args.port) as dev:
        uptime = verify_stopped(dev)
    print(f"PASS two increasing stopped PENDING telemetry samples, counters unchanged, uptime={uptime}.",flush=True)
    work = Path(tempfile.mkdtemp(prefix="h212-completed-accept-", dir=folder))
    print("Local evidence:",work,flush=True)
    D.H.save_once(work/"completed-review.json", {"review":RECEIPT,"stoppedUptime":uptime,"radio":RADIO,"wss":WSS})
    device = D.H.Device(args.port,work,metadata_only=True)
    device.verify_identity()
    # Existing accept() rechecks attempt/staged guards and exact full PENDING
    # bytes, saves one-time journal, writes second metadata and checks full VALID.
    D.accept(device,plan,folder)
    print("Run original --monitor to verify fresh H212 VALID. No further flash writes.")


if __name__=="__main__":
    try: main()
    except (OSError,ValueError,TypeError,KeyError,AttributeError,RuntimeError,subprocess.CalledProcessError,KeyboardInterrupt) as error:
        if isinstance(error,subprocess.CalledProcessError) and error.output: print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry/recovery/reset. Leave USB connected and report.") from None
