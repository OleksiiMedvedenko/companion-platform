"""Pin H213 app and exact accepted H212, then optionally capture live recovery.
Read-only USB only after typed consent. Never writes flash or resets at end.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from H29ImagePlan import ImagePlan, APP_START, META_START, META_END, FLASH, OtaState, require

PROJECT = Path(__file__).resolve().parents[2]
SCRATCH = PROJECT.parent / "KoKo-Temp"
OLD_PATH = Path("H212-before-5v1xggz7/h212-completed-accept-nxk26q0f/valid.bin")
OLD_FULL = "b568d637598c80dddfd21f7be74c19c89839916c39bbe867e796a7dd9100c845"
OLD_APP_SIZE = 1169136
OLD_APP = "a3178241c6d20113b2a57352f2e0eb7ec8b3d23aef3ac58af4c1d44aaaf8f790"
APP_END = 0x62F000
APP_SIZE = 1174992
APP_HASH = "83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c"
ELF_HASH = "b4c87f1fc224eed5c0a82f9f0771295903b22efbc418d0e6f486d5e81bfdbfa1"
REPORT_HASH = "a36aabf088df965836d0e7f3e608278c5bf3731150628d0e0e4c560cab5b1f42"
PARTITIONS = "48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b"
REVISION = "c1acc4a552fc41d3cfe0048d74710f01ef07eaaa3594af8eb76e64153a5fc097"
MAC = "7c:4f:ad:af:a7:a4"

def sha(data):
    return hashlib.sha256(data).hexdigest()


def load_plan(backup, scratch):
    previous = (backup / OLD_PATH).read_bytes()
    require(len(previous) == FLASH and sha(previous) == OLD_FULL and
            sha(previous[APP_START:APP_START+OLD_APP_SIZE]) == OLD_APP,
            "Accepted H212 exact full recovery differs")
    app = (scratch / "H213-effects-app.bin").read_bytes()
    report = (scratch / "H213-effects-review.txt").read_bytes()
    require(len(app) == APP_SIZE and sha(app) == APP_HASH and sha(report) == REPORT_HASH,
            "Reviewed H213 app/report hash differs; do not rebuild or substitute")
    require(app[176:208] == bytes.fromhex(ELF_HASH) and REVISION.encode("ascii") in app and
            hashlib.sha256(app[:-32]).digest() == app[-32:] and
            all(s in report.decode("utf-8") for s in (
                "ELF SHA256="+ELF_HASH, "app SHA256: "+APP_HASH,
                "partitions SHA256: "+PARTITIONS,
                "H2.13 EFFECTS CANDIDATE - NOT APPROVED")), "H213 review mismatch")
    plan = ImagePlan(previous, app)
    require(plan.app_end == APP_END, "Unexpected expanded sector extent")
    return plan


class ReadOnlyDevice:
    def __init__(self, port, folder):
        require(re.fullmatch(r"COM[1-9][0-9]*", port), "Expected Windows COM port")
        self.port = port
        self.folder = folder.resolve()
        version = subprocess.check_output([sys.executable, "-m", "esptool", "version"], text=True)
        require(re.search(r"(?<!\w)v?5\.7\.0(?![\w.\-])", version), "Pinned esptool 5.7.0 required")

    def command(self, *args):
        require(args in (("get-security-info",), ("flash-id",)) or
                args == ("read-flash", "0x0", "0x1000000", str(self.folder / "h212-live-full.bin")),
                "Read-only command guard")
        return subprocess.check_output(
            [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", self.port,
             "--after", "no-reset", *args], text=True, errors="replace", stderr=subprocess.STDOUT)

    def capture(self):
        security = self.command("get-security-info")
        require(re.search(r"(?im)^\s*MAC:\s*"+re.escape(MAC)+r"\s*$", security) and
                "Secure Boot: Disabled" in security and "Flash Encryption: Disabled" in security,
                "Wrong device or security configuration")
        flash = self.command("flash-id")
        require("Detected flash size: 16MB" in flash and "quad (4 data lines)" in flash, "Unexpected flash geometry")
        path = self.folder / "h212-live-full.bin"
        require(not path.exists(), "Local recovery destination already exists")
        print("Reading exact live H212 flash (16 MiB, about 75 seconds). Do not disconnect.", flush=True)
        self.command("read-flash", "0x0", "0x1000000", str(path))
        return path.read_bytes()


def evidence(plan, live, folder, report_path):
    require(live == plan.original, "Live flash differs from reviewed H212 VALID; STOP")
    require(not report_path.exists(), "Existing H213 preflight receipt; review before repeating")
    extent, meta = live[APP_START:APP_END], live[META_START:META_END]
    for name, value in (("h212-expanded-ota1-extent.bin", extent), ("h212-otadata-sector2.bin", meta)):
        with (folder / name).open("xb") as file:
            file.write(value)
    for name, value in (("h212-live-full.bin", live), ("h212-expanded-ota1-extent.bin", extent),
                        ("h212-otadata-sector2.bin", meta)):
        require((folder / name).read_bytes() == value, "Local recovery copy verification failed")
    details = {
        "mac": MAC, "flashBytes": FLASH, "h212LiveSha256": sha(live),
        "h212RecoveryExtentSha256": sha(extent), "h212MetadataSha256": sha(meta),
        "h213AppSha256": APP_HASH, "h213ContractHash": REVISION,
        "h213NewFullSha256": sha(plan.image(OtaState.NEW)),
        "h213PendingFullSha256": sha(plan.image(OtaState.PENDING)),
        "h213ValidFullSha256": sha(plan.image(OtaState.VALID)),
        "appRange": [APP_START, APP_END], "metadataRange": [META_START, META_END],
        "protectedRegions": "exact historical H212 VALID match",
        "secureBoot": "disabled", "flashEncryption": "disabled", "flashType": "quad",
        "writes": 0, "after": "ROM loader; no reset"
    }
    for path in (folder / "manifest.json", report_path):
        with path.open("x", encoding="utf-8") as file:
            json.dump(details, file, indent=2)
            file.write("\n")
    return details


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true")
    mode.add_argument("--snapshot", action="store_true")
    parser.add_argument("--port", default="COM3")
    args = parser.parse_args()
    require(re.fullmatch(r"COM[1-9][0-9]*", args.port), "Expected Windows COM port")
    backup = Path.home() / "KoKoBackup"
    plan = load_plan(backup, SCRATCH)
    print(f"PASS exact accepted H212 VALID and H213 app/report. OTA1 [{APP_START:#x},{APP_END:#x}); metadata [{META_START:#x},{META_END:#x}).", flush=True)
    if args.plan:
        print("PASS offline plan. NO USB / NO FLASH WRITES.")
        return
    report_path = SCRATCH / "H213-preflight.txt"
    require(not report_path.exists(), "Existing H213 preflight receipt; review before repeating")
    print("READ ONLY. USB enters ROM loader and stops running H212; no reset at end.", flush=True)
    require(input("Type READ H212 RECOVERY to authorize read-only snapshot: ") == "READ H212 RECOVERY", "Not authorized")
    folder = Path(tempfile.mkdtemp(prefix="H213-before-", dir=backup))
    print("Private local recovery folder:", folder, flush=True)
    live = ReadOnlyDevice(args.port, folder).capture()
    result = evidence(plan, live, folder, report_path)
    print("H212 live SHA256="+result["h212LiveSha256"])
    print("PASS exact H212 VALID and expanded recovery copies; all protected bytes match.")
    print("PASS H213 read-only preflight. ROM loader remains active. NO FLASH WRITES.")
    print("Send H213-preflight.txt and local folder name only; never raw backups. Do not disconnect or reset until review.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.CalledProcessError, KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No writes or automatic reset. If USB was used, leave connected and report.") from None
