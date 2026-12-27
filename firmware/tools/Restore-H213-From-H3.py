"""Return KoKo from an H3 trial image to the accepted H2.13 VALID image.

UNREVIEWED FOR DEVICE USE. Tested offline with synthetic images only. The device
mode stays locked by REVIEWED_FOR_DEVICE until a separate review, and even then
needs owner approval for the exact run. Default and --plan never use USB.

Power loss before the last verification can boot factory firmware from OTA0,
which powers the servo rail. A run is never retried or reset automatically.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import subprocess
import sys
import tempfile

from H29ImagePlan import APP_START, FLASH, META_END, META_START, require
from H3ReturnPlan import EXTENT, OPTIONAL, ORDER, ReturnPlan, boots

REVIEWED_FOR_DEVICE = False
BACKUPS = Path(__file__).resolve().parents[3] / "KoKoBackup"
RECOVERY = BACKUPS / "H212-recovery-copy"
VALID_FULL = "0fc921f0eee299764f6a57627073a39111d691797f0dd94a57910dbfd91f90c9"
APP_SIZE = 1174992
APP_HASH = "83c7699d59c8edf804207ff1b473717f2f0bcc9763a1d29d9904336b2bf11a7c"
READ_PHRASE = "READ KOKO FOR H213 RETURN"
PREFIX = "h3-return-"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def save_once(path, value):
    with path.open("xb") as file:
        file.write(value if isinstance(value, bytes) else (json.dumps(value, indent=2) + "\n").encode())
        file.flush()
        os.fsync(file.fileno())


def load_reference(folder):
    manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
    mac = manifest.get("mac")
    require(manifest.get("h213ValidFullSha256") == VALID_FULL and manifest.get("h213AppSha256") == APP_HASH and
            manifest.get("flashBytes") == FLASH and
            manifest.get("secureBoot") == manifest.get("flashEncryption") == "disabled" and
            isinstance(mac, str) and re.fullmatch(r"(?:[0-9a-f]{2}:){5}[0-9a-f]{2}", mac),
            "Private recovery manifest differs")
    reference = (folder / "h213-valid-full.bin").read_bytes()
    require(len(reference) == FLASH and sha(reference) == VALID_FULL and
            sha(reference[APP_START:APP_START + APP_SIZE]) == APP_HASH, "H2.13 reference image differs")
    return ReturnPlan(reference), mac


class Device:
    """Runs only exact pinned esptool commands. Writes need authorize() after consent."""

    order = ORDER

    def __init__(self, port, folder, mac, runner=subprocess.check_output):
        require(re.fullmatch(r"COM[1-9][0-9]*", port), "Expected Windows COM port")
        self.port, self.folder, self.mac, self.runner = port, folder.resolve(), mac, runner
        self.pending = []
        self.started = self.verified = False
        version = self.run("version")
        require(re.search(r"(?<!\w)v?5\.7\.0(?![\w.\-])", version), "Pinned esptool 5.7.0 required")

    def run(self, *args):
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("ESPTOOL")}
        return self.runner([sys.executable, "-m", "esptool", *args], text=True, errors="replace",
                           stderr=subprocess.STDOUT, cwd=self.folder, env=env)

    def command(self, *args, reset=False):
        if reset:
            require(args == ("flash-id",) and self.verified and not self.pending, "Reset before full verification")
        elif args not in (("get-security-info",), ("flash-id",)):
            require(len(args) == 4 and args[0] == "read-flash" or len(args) == 3 and args[0] == "write-flash",
                    "Command denied")
            path = Path(args[-1])
            require(str(path) == args[-1] and path.resolve() == path and path.parent == self.folder and
                    re.fullmatch(r"[a-z0-9-]+\.bin", path.name), "Path outside operation folder")
            if args[0] == "read-flash":
                ranges = [(0, FLASH)] + [EXTENT[name] for name in self.order]
                require(args[1:3] in [(hex(a), hex(b - a)) for a, b in ranges], "Read outside planned ranges")
                require(not path.exists(), "Readback already exists")
            else:
                require(self.pending and args[1] == hex(self.pending[0].start), "Write outside authorized order")
                require(path.read_bytes() == self.pending[0].data, "Write content differs from plan")
                self.pending.pop(0)
                self.started, self.verified = True, False
        return self.run("--chip", "esp32s3", "--port", self.port,
                        "--after", "hard-reset" if reset else "no-reset", *args)

    def verify_identity(self):
        info = self.command("get-security-info")
        macs = {m.lower() for m in re.findall(r"(?im)^\s*MAC:\s*(\S+)\s*$", info)}
        require(macs == {self.mac}, "Wrong device")
        require(re.search(r"(?m)^\s*Secure Boot: Disabled\s*$", info) and
                re.search(r"(?m)^\s*Flash Encryption: Disabled\s*$", info), "Unexpected security state")
        info = self.command("flash-id")
        require(re.search(r"(?m)^\s*Detected flash size: 16MB\s*$", info) and "quad (4 data lines)" in info,
                "Unexpected flash geometry")

    def read(self, start, length, name):
        path = self.folder / name
        self.command("read-flash", hex(start), hex(length), str(path))
        data = path.read_bytes()
        require(len(data) == length, "Short flash readback")
        return data

    def authorize(self, writes):
        require(not self.started and not self.pending, "Writes already authorized")
        for write in writes:
            require(write.region in self.order and
                    (write.start, write.start + len(write.data)) == EXTENT[write.region], "Unplanned write extent")
        require([w.region for w in writes] == [n for n in self.order if n in {w.region for w in writes}],
                "Unsafe write order")
        self.pending = list(writes)

    def write(self, write):
        path = self.folder / f"write-{write.region}.bin"
        save_once(path, write.data)
        self.command("write-flash", hex(write.start), str(path))
        require(self.read(write.start, len(write.data), f"readback-{write.region}.bin") == write.data,
                f"Readback mismatch in {write.region}")

    def verify(self, expected):
        self.verified = self.read(0, FLASH, "restored-full.bin") == expected
        require(self.verified, "Full image mismatch; DO NOT BOOT")

    def boot(self):
        self.command("flash-id", reset=True)


def phrase(plan):
    ranges = "".join(f"{w.start:#x}+{len(w.data):#x}:{sha(w.data)};" for w in plan.writes)
    return "RESTORE H213 " + sha((ranges + sha(plan.expected)).encode())[:12]


def describe(plan, live):
    print("Changed regions:", ", ".join(plan.changed) or "none")
    print("Next reset would select (model, not device evidence):", boots(live))
    if plan.kind == "stop":
        print("STOP: a protected region differs. This tool must not write.")
    elif plan.kind == "choice":
        print("CHOICE NEEDED: give --restore or --keep for:", ", ".join(plan.undecided))
    elif plan.kind == "nothing":
        print("NOTHING TO DO: no region selected for restore differs.")
    for write in plan.writes:
        print(f"Write {write.region} [{write.start:#x},{write.start + len(write.data):#x}) sha256={sha(write.data)}")


def check_history(root, reviewed, prefix=PREFIX):
    unfinished = {p.parent.name for p in root.glob(prefix + "*/attempt.json")
                  if not (p.parent / "complete.json").exists()}
    require(unfinished <= set(reviewed), "Unfinished earlier attempt; review it, then name it with --reviewed-attempt")


def execute(device, planner, restore=(), keep=(), ask=input):
    """Fresh backup, plan, consent, ordered verified writes, full verification, one reset."""
    require(ask(f"Type {READ_PHRASE} to stop KoKo and read all flash: ") == READ_PHRASE, "Not authorized")
    device.verify_identity()
    print("Reading a fresh full backup (16 MiB). Do not disconnect.", flush=True)
    live = device.read(0, FLASH, "before-full.bin")
    plan = planner.plan(live, restore, keep)
    save_once(device.folder / "backup.json", {"beforeSha256": sha(live), "kind": plan.kind, "changed": plan.changed,
                                              "restore": list(restore), "keep": list(keep)})
    describe(plan, live)
    if plan.kind != "restorable":
        return plan.kind
    text = phrase(plan)
    require(ask(f"Type {text} to write only these ranges, verify and boot: ") == text, "Not authorized")
    save_once(device.folder / "attempt.json", {"plan": text, "expectedSha256": sha(plan.expected),
                                               "regions": [w.region for w in plan.writes]})
    device.authorize(plan.writes)
    for write in plan.writes:
        print(f"Writing and verifying {write.region}. Do not disconnect.", flush=True)
        device.write(write)
    print("Verifying all 16 MiB before reset.", flush=True)
    device.verify(plan.expected)
    save_once(device.folder / "complete.json", {"plan": text, "restoredSha256": sha(plan.expected)})
    print("PASS exact planned image. Booting H2.13 once.", flush=True)
    device.boot()
    return "restored"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--plan", type=Path, metavar="READBACK", help="offline: classify a full 16 MiB readback")
    mode.add_argument("--device", action="store_true", help="locked until reviewed; writes flash after consent")
    parser.add_argument("--port")
    parser.add_argument("--restore", action="append", default=[], choices=OPTIONAL)
    parser.add_argument("--keep", action="append", default=[], choices=OPTIONAL)
    parser.add_argument("--reviewed-attempt", action="append", default=[], metavar="FOLDER")
    args = parser.parse_args(argv)
    if args.device:
        require(REVIEWED_FOR_DEVICE, "Device mode is locked: this tool is not reviewed for device use")
        require(args.port, "Device mode needs --port")
    planner, mac = load_reference(RECOVERY)
    print("PASS pinned H2.13 VALID reference.", flush=True)
    if args.plan:
        require(args.plan.stat().st_size == FLASH, "Unexpected readback length")
        live = args.plan.read_bytes()
        plan = planner.plan(live, args.restore, args.keep)
        describe(plan, live)
        print("OFFLINE PLAN ONLY. NO USB / NO FLASH WRITES.")
        return {"stop": 1, "choice": 2}.get(plan.kind, 0)
    if not args.device:
        print(f"Restore extents: OTA1 [{APP_START:#x},{EXTENT['ota1'][1]:#x}), "
              f"metadata last [{META_START:#x},{META_END:#x}). NO USB / NO FLASH WRITES.")
        return 0
    root = BACKUPS.resolve()
    require(PureWindowsPath(str(root)).drive.upper() == "D:", "Evidence must stay on D:")
    require(shutil.disk_usage(root).free > 8 * FLASH, "Not enough free space for backup and readbacks")
    check_history(root, args.reviewed_attempt)
    folder = Path(tempfile.mkdtemp(prefix=PREFIX, dir=root))
    print("Private evidence folder:", folder, flush=True)
    kind = execute(Device(args.port, folder, mac), planner, args.restore, args.keep)
    if kind != "restored":
        print("No writes and no reset. KoKo stays in the ROM loader.")
    return {"stop": 1, "choice": 2}.get(kind, 0)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.CalledProcessError,
            KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry or reset. If USB was used, keep KoKo connected "
                         "and powered, and report: a reset now can boot factory firmware.") from None
