"""H212 offline plan and read-only capture of the exact accepted H29.
No flash writes, erases, boot confirmation, automatic reset or network changes.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from H29ImagePlan import APP_START, META_START, META_END, FLASH, OtaState, require
from H212ImagePlan import APP_END, UpgradePlan

PROJECT = Path(__file__).resolve().parents[2]
SCRATCH = PROJECT.parent / "KoKo-Temp"
APP_SIZE = 1169136
APP_HASH = "a3178241c6d20113b2a57352f2e0eb7ec8b3d23aef3ac58af4c1d44aaaf8f790"
ELF_HASH = "e231ab51f5143988d9a2267a876426d8c5186736a73d77305e4c0d950d3f7229"
REPORT_HASH = "155268b1514c988e9feb9d2667e6ffad2e14dce072a3f2fe5712a77163e7e783"
REVISION = "cf39e9aef47d6abdab571885a8b2126b1f20e37987de3bf91a8d1fca2bcea82f"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def h29_tools():
    spec = importlib.util.spec_from_file_location("h29_review", Path(__file__).with_name("Deploy-H29-Stable.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def load_plan(backup, scratch):
    h29 = h29_tools()
    prior = backup / h29.BACKUP_NAME
    for marker in ("h29-attempt.json", "h29-staged.json", "h29-accept-attempt.json"):
        h29.check_marker(prior / marker)
    h1 = h29.baseline(prior)
    # The previously observed full VALID readback is the recovery authority.
    # Do not depend on a rebuild or substitute a different H29 image.
    accepted = sorted(prior.glob("h29-accept-*/valid.bin"))
    require(len(accepted) == 1, "Expected exactly one accepted H29 full VALID readback")
    previous = accepted[0].read_bytes()
    old_app = previous[APP_START:APP_START+h29.APP_SIZE]
    require(len(old_app) == h29.APP_SIZE and sha(old_app) == h29.APP_HASH, "Accepted H29 app hash differs")

    app = (scratch / "H212-expressions-app.bin").read_bytes()
    report = (scratch / "H212-expressions-review.txt").read_bytes()
    require(len(app) == APP_SIZE and sha(app) == APP_HASH and sha(report) == REPORT_HASH,
            "H212 reviewed app/report hash differs; do not rebuild or substitute")
    require(app[176:208] == bytes.fromhex(ELF_HASH) and REVISION.encode("ascii") in app and
            all(s in report.decode("utf-8") for s in (
                "ELF SHA256="+ELF_HASH, "app SHA256: "+APP_HASH,
                "partitions SHA256: "+h29.PINS["partitionSha256"],
                "H2.12 EXPRESSIONS CANDIDATE - NOT APPROVED")), "H212 review mismatch")
    return UpgradePlan(h1, old_app, previous, app), h29.MAC


class ReadOnlyDevice:
    def __init__(self, port, folder):
        require(re.fullmatch(r"COM[1-9][0-9]*", port), "Expected Windows COM port")
        self.port = port
        self.folder = folder.resolve()
        version = subprocess.check_output([sys.executable, "-m", "esptool", "version"], text=True)
        require(re.search(r"(?<!\w)v?5\.7\.0(?![\w.\-])", version), "Pinned esptool 5.7.0 required")

    def command(self, *args):
        require(args in (("get-security-info",), ("flash-id",)) or
                args == ("read-flash", "0x0", "0x1000000", str(self.folder / "h29-live-full.bin")),
                "Read-only command guard")
        return subprocess.check_output(
            [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", self.port,
             "--after", "no-reset", *args], text=True, errors="replace", stderr=subprocess.STDOUT)

    def capture(self, mac):
        security = self.command("get-security-info")
        require(re.search(r"(?im)^\s*MAC:\s*"+re.escape(mac)+r"\s*$", security) and
                "Secure Boot: Disabled" in security and "Flash Encryption: Disabled" in security,
                "Wrong device or security configuration")
        flash = self.command("flash-id")
        require("Detected flash size: 16MB" in flash and "quad (4 data lines)" in flash, "Unexpected flash geometry")
        path = self.folder / "h29-live-full.bin"
        require(not path.exists(), "Local recovery destination already exists")
        print("Reading exact live H29 flash (16 MiB, about 75 seconds). Do not disconnect.", flush=True)
        self.command("read-flash", "0x0", "0x1000000", str(path))
        return path.read_bytes()


def evidence(plan, live, mac, folder, report_path):
    plan.verify_live(live)
    require(not report_path.exists(), "Existing H212 preflight receipt; review before repeating")
    # Keep raw data private; publish only hashes and exact ranges.
    app = live[APP_START:APP_END]
    meta = live[META_START:META_END]
    (folder / "h29-ota1-reviewed-extent.bin").write_bytes(app)
    (folder / "h29-otadata-sector2.bin").write_bytes(meta)
    for name, value in (("h29-live-full.bin", live), ("h29-ota1-reviewed-extent.bin", app),
                        ("h29-otadata-sector2.bin", meta)):
        require((folder / name).read_bytes() == value, "Local recovery copy verification failed")
    details = {
        "mac": mac, "flashBytes": FLASH, "h29LiveSha256": sha(live),
        "h29RecoveryExtentSha256": sha(app), "h29MetadataSha256": sha(meta),
        "h212AppSha256": APP_HASH, "h212ContractHash": REVISION,
        "h212NewFullSha256": sha(plan.image(OtaState.NEW)),
        "h212PendingFullSha256": sha(plan.image(OtaState.PENDING)),
        "h212ValidFullSha256": sha(plan.image(OtaState.VALID)),
        "appRange": [APP_START, APP_END], "metadataRange": [META_START, META_END],
        "protectedRegions": "exact historical H29 VALID match",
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
    plan, mac = load_plan(backup, SCRATCH)
    print(f"PASS exact previously accepted H29 VALID and reviewed H212 app/report. OTA1 [{APP_START:#x},{APP_END:#x}); metadata [{META_START:#x},{META_END:#x}).", flush=True)
    if args.plan:
        print("PASS offline recovery/deployment plan only. NO USB / NO FLASH WRITES.")
        return
    report_path = SCRATCH / "H212-preflight.txt"
    require(not report_path.exists(), "Existing H212 preflight receipt; review before repeating")
    print("READ ONLY. USB enters ROM loader and stops running H29; no reset at end.", flush=True)
    require(input("Type READ H29 RECOVERY to authorize read-only snapshot: ") == "READ H29 RECOVERY", "Not authorized")
    folder = Path(tempfile.mkdtemp(prefix="H212-before-", dir=backup))
    print("Private local recovery folder:", folder, flush=True)
    live = ReadOnlyDevice(args.port, folder).capture(mac)
    result = evidence(plan, live, mac, folder, report_path)
    print("H29 live SHA256="+result["h29LiveSha256"])
    print("PASS exact H29 VALID and recovery copies; all protected bytes match.")
    print("PASS H212 read-only preflight. ROM loader remains active. NO FLASH WRITES.")
    print("Send H212-preflight.txt only; never raw backups. Do not disconnect or reset until review.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.CalledProcessError, KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No writes or automatic reset. If USB was used, leave connected and report.") from None
