"""Owner-local, hash-pinned trial installer/recovery. Requires explicit consent.
Only the reviewed OTA1 sectors and second OTA metadata sector can be written.
No network, credential, bootloader, partition table, NVS, erase-all or eFuse changes.
"""
import argparse
import binascii
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

PROJECT = Path(__file__).resolve().parents[2]
SCRATCH = PROJECT.parent / "KoKo-Temp"
BACKUP_NAME = "H27-before-20261218-165307"
MAC = "7c:4f:ad:af:a7:a4"
FLASH = 0x1000000
APP_START = 0x510000
APP_END = 0x62d000
META_START = 0xe000
META_END = 0xf000
APP_SIZE = 1165216
H1_SIZE = 481184
PINS = {
    "liveSha256": "83258d34cf80c1233e2fcd3b4a2267161b6d482147d2b8b7bb8466aa7a23211e",
    "reviewedBaselineSha256": "d88f3c14711f11519ac80805c77840fcc115b71070e3435dcadd5576e857d0f1",
    "h1AppSha256": "1d8979d75101be92b2bc02fd0e8705a1a6d18e8bfae6a1fb75bb30200aaef0c1",
    "h1SlotSha256": "b4e2c776335be8ad0c5fd00e435e8921ef6c6aff1a7642a289eb13695ae5bac5",
    "h1MetaSectorSha256": "27d37171903e36378b7298a5917998c7282bb21a270484860a7e83f41a00a214",
    "trialAppSha256": "5b71f4ebd40d580d5f54b9410bd6a1106ed2c880d6fb42adeeec474ccde65c1f",
    "partitionSha256": "48da0866f56d9d8eb1fe786412984d8f1a4a01b3f13f965621fcb916761e1a4b",
}
ELF_HASH = "b6338f85bc0be00a2d09637113f0e684a2dc68cb6bb0ba6becbcf58b62df4202"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def ota_record(sequence, state):
    crc = binascii.crc32(struct.pack("<I", sequence), 0xffffffff)
    return struct.pack("<I20sII", sequence, b"\xff" * 20, state, crc) + b"\xff" * (4096 - 32)


def require_protected(current, original):
    require(len(current) == len(original) == FLASH, "Unexpected flash length")
    for start, end in ((0, META_START), (META_END, APP_START), (APP_END, FLASH)):
        require(current[start:end] == original[start:end],
                f"Protected flash changed in range {start:#x}..{end:#x}; STOP without writes")


def trial_image(original, app):
    require(len(original) == FLASH and len(app) == APP_SIZE, "Unexpected snapshot or app length")
    require(original[0xd000:0xf000] == ota_record(1, 2) + ota_record(2, 2), "H1 metadata differs")
    padded = app.ljust(APP_END - APP_START, b"\xff")
    expected = bytearray(original)
    expected[APP_START:APP_END] = padded
    expected[META_START:META_END] = ota_record(2, 0)
    require_protected(expected, original)
    return padded, bytes(expected)


def read_inputs(folder, restore=False):
    meta = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
    require(all(meta.get(k) == v for k, v in PINS.items()), "Recovery manifest differs from reviewed report")
    require(meta.get("mac") == MAC and meta.get("flashBytes") == FLASH and
            meta.get("trialAppBytes") == APP_SIZE and meta.get("writes") == 0 and
            meta.get("secureBoot") == meta.get("flashEncryption") == "disabled",
            "Review metadata differs")
    full = (folder / "h1-live-full.bin").read_bytes()
    require(len(full) == FLASH and sha(full) == PINS["liveSha256"], "Full H1 snapshot hash mismatch")
    slot = (folder / "h1-ota1-full.bin").read_bytes()
    sector = (folder / "h1-otadata-sector2.bin").read_bytes()
    require(slot == full[APP_START:0xa00000] and sha(slot) == PINS["h1SlotSha256"], "H1 OTA1 copy mismatch")
    require(sector == full[META_START:META_END] and sha(sector) == PINS["h1MetaSectorSha256"], "H1 metadata copy mismatch")
    require(sha(full[APP_START:APP_START + H1_SIZE]) == PINS["h1AppSha256"] and
            full[0xd000:0xf000] == ota_record(1, 2) + ota_record(2, 2), "H1 image/metadata differs")
    if restore:
        return full, None
    app = (SCRATCH / "H27-trial-app.bin").read_bytes()
    require(len(app) == APP_SIZE and sha(app) == PINS["trialAppSha256"] and app[0] == 0xe9, "Trial image differs")
    review = (SCRATCH / "H27-trial-review.txt").read_text(encoding="utf-8")
    require("ELF SHA256=" + ELF_HASH in review and "app SHA256: " + PINS["trialAppSha256"] in review
            and "partitions SHA256: " + PINS["partitionSha256"] in review, "Trial report differs")
    return full, app


class Device:
    def __init__(self, port, folder):
        self.port = port
        self.folder = folder
        version = subprocess.check_output([sys.executable, "-m", "esptool", "version"], text=True)
        require(re.search(r"\b5\.7\.0\b", version), "Pinned esptool 5.7.0 required")

    def command(self, *args, reset=False):
        cmd = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "--port", self.port,
               "--after", "hard-reset" if reset else "no-reset", *map(str, args)]
        # Never pass externally supplied command options. Reset is limited to final flash-id.
        require(args[0] in ("get-security-info", "flash-id", "read-flash", "write-flash"), "Command denied")
        require(not reset or args == ("flash-id",), "Unexpected reset")
        if args[0] == "write-flash":
            require(len(args) == 3 and args[1] in (hex(APP_START), hex(META_START)), "Write outside allowed addresses")
            path = Path(args[2])
            require(path.parent == self.folder and path.stat().st_size ==
                    (APP_END - APP_START if args[1] == hex(APP_START) else META_END - META_START),
                    "Unexpected writable extent")
        return subprocess.check_output(cmd, text=True, errors="replace", stderr=subprocess.STDOUT)

    def verify_identity(self):
        info = self.command("get-security-info")
        require(re.search(r"(?im)^\s*MAC:\s*" + re.escape(MAC) + r"\s*$", info) and
                "Secure Boot: Disabled" in info and "Flash Encryption: Disabled" in info,
                "Unrecognized device or changed security")
        info = self.command("flash-id")
        require("Detected flash size: 16MB" in info and "quad (4 data lines)" in info,
                "Unexpected flash geometry")

    def read(self, offset, length, filename):
        path = self.folder / filename
        self.command("read-flash", hex(offset), hex(length), path)
        data = path.read_bytes()
        require(len(data) == length, "Short readback")
        return data

    def write(self, offset, data, filename):
        path = self.folder / filename
        path.write_bytes(data)
        print(self.command("write-flash", hex(offset), path), flush=True)

    def boot(self):
        # Only after exact readback. This is a reset, not a flash operation.
        print(self.command("flash-id", reset=True), flush=True)


def install(device, original, app, journal):
    padded, expected = trial_image(original, app)
    print("1/4 Verifying exact live baseline (16 MiB, about 75 seconds)...", flush=True)
    require(device.read(0, FLASH, "before.bin") == original, "Live flash changed since preflight")
    with journal.open("x", encoding="utf-8") as handle:
        json.dump({"trial": PINS["trialAppSha256"], "baseline": PINS["liveSha256"]}, handle)
    print("2/4 Writing reviewed OTA1 sectors only. Do not disconnect.", flush=True)
    device.write(APP_START, padded, "trial-app-sectors.bin")
    require(device.read(APP_START, len(padded), "app-readback.bin") == padded, "OTA1 readback mismatch")
    print("3/4 Selecting NEW trial in second metadata sector.", flush=True)
    device.write(META_START, expected[META_START:META_END], "trial-metadata.bin")
    print("4/4 Verifying entire flash before boot (about 75 seconds)...", flush=True)
    final = device.read(0, FLASH, "staged.bin")
    require(final == expected, "Unexpected staged flash bytes; do not boot")
    print("PASS exact staged image; booting pending H27 once. Do not reset again.", flush=True)
    device.boot()


def retry(device, original, app, journal):
    """One additional approved boot using exactly the existing candidate."""
    require(json.loads(journal.read_text(encoding="utf-8")) ==
            {"trial": PINS["trialAppSha256"], "baseline": PINS["liveSha256"]}, "Missing reviewed trial attempt")
    marker = journal.with_name("h27-retry-attempt.json")
    require(not marker.exists(), "Retry already attempted; restore H1 or review")
    _, expected = trial_image(original, app)
    print("1/3 Reading exact post-trial flash (about 75 seconds)...", flush=True)
    live = device.read(0, FLASH, "before-retry.bin")
    require_protected(live, original)
    require(live[:META_START] == expected[:META_START] and live[META_END:] == expected[META_END:],
            "Trial app or non-metadata bytes changed; do not retry")
    require(live[META_START:META_END] in (ota_record(2, 1), ota_record(2, 4)),
            "Expected trial PENDING or ABORTED metadata; do not retry")
    with marker.open("x", encoding="utf-8") as handle:
        json.dump({"trial": PINS["trialAppSha256"], "baseline": PINS["liveSha256"]}, handle)
    print("2/3 Selecting the same app for one new trial. Only second metadata sector is written.", flush=True)
    device.write(META_START, expected[META_START:META_END], "retry-metadata.bin")
    print("3/3 Verifying entire flash before boot (about 75 seconds)...", flush=True)
    require(device.read(0, FLASH, "retry-staged.bin") == expected, "Unexpected staged flash bytes; do not boot")
    print("PASS exact staged image; booting same H27 once. Do not reset again.", flush=True)
    device.boot()


def restore(device, original, journal):
    require(json.loads(journal.read_text(encoding="utf-8")) ==
            {"trial": PINS["trialAppSha256"], "baseline": PINS["liveSha256"]}, "Missing reviewed trial attempt")
    print("1/4 Reading post-trial flash before recovery (about 75 seconds)...", flush=True)
    live = device.read(0, FLASH, "post-trial.bin")
    require_protected(live, original)
    if live != original:
        print("2/4 Restoring exact original H1 app sectors.", flush=True)
        old_app = original[APP_START:APP_END]
        device.write(APP_START, old_app, "restore-app.bin")
        require(device.read(APP_START, len(old_app), "restore-app-readback.bin") == old_app, "H1 app readback mismatch")
        print("3/4 Restoring exact original VALID metadata sector.", flush=True)
        device.write(META_START, original[META_START:META_END], "restore-metadata.bin")
        print("4/4 Comparing entire flash to saved H1 image (about 75 seconds)...", flush=True)
        require(device.read(0, FLASH, "restored.bin") == original, "H1 restoration mismatch; do not boot")
    else:
        print("Flash already exactly matches the accepted H1 backup; no writes needed.", flush=True)
    print("PASS exact H1 full flash; booting H1. Confirm H1.2 RC telemetry separately.", flush=True)
    device.boot()
    journal.rename(journal.with_name("h27-attempt-restored-" + datetime.now().strftime("%Y%m%d-%H%M%S") + ".json"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--plan", action="store_true")
    action.add_argument("--install", action="store_true")
    action.add_argument("--restore", action="store_true")
    action.add_argument("--retry", action="store_true")
    parser.add_argument("--port", default="COM3")
    args = parser.parse_args()
    require(bool(re.fullmatch(r"COM[1-9][0-9]*", args.port)), "Expected Windows COM port")
    folder = Path.home() / "KoKoBackup" / BACKUP_NAME
    original, app = read_inputs(folder, restore=args.restore)
    journal = folder / "h27-attempt.json"
    if args.plan:
        trial_image(original, app)
        print("PASS local H1 snapshot, trial app and exact sector plan. NO USB / NO WRITES.")
        print(f"OTA1 [{APP_START:#x},{APP_END:#x}); metadata [{META_START:#x},{META_END:#x})")
        return
    require(args.restore or args.retry or not journal.exists(), "Prior trial attempt exists; review/recover instead")
    if args.retry:
        require(journal.is_file() and not journal.with_name("h27-retry-attempt.json").exists(), "No eligible first trial or retry already attempted")
    # Explicit, operation-specific consent. Never default to a write action.
    keyword = "RESTORE H1.2 RC" if args.restore else ("RETRY H27 TRIAL" if args.retry else "INSTALL H27 TRIAL")
    print(f"Authorized retry range only: [{META_START:#x},{META_END:#x})." if args.retry else
          f"Authorized ranges only: [{APP_START:#x},{APP_END:#x}) and [{META_START:#x},{META_END:#x}).")
    require(input(f"Type {keyword} to authorize this operation: ") == keyword, "Not authorized")
    stage = Path(tempfile.mkdtemp(prefix="h27-restore-" if args.restore else ("h27-retry-" if args.retry else "h27-install-"), dir=folder))
    print("Local evidence:", stage, flush=True)
    device = Device(args.port, stage)
    device.verify_identity()
    if args.restore:
        restore(device, original, journal)
    elif args.retry:
        retry(device, original, app, journal)
    else:
        install(device, original, app, journal)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError, KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic recovery or boot. If USB was used, leave connected and report.")
