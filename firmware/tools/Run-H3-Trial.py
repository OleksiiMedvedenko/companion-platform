"""Install, accept or undo an H3 trial in OTA0 beside the untouched H2.13 in OTA1.

UNREVIEWED FOR DEVICE USE. Tested offline with synthetic images only. Every mode stays
locked by REVIEWED_FOR_DEVICE until a separate review, and each run needs the owner's
approval of the exact artifact. Install replaces the factory firmware in OTA0.
"""
import argparse
import importlib.util
from pathlib import Path, PureWindowsPath
import re
import shutil
import subprocess
import tempfile
import time

from H29ImagePlan import FLASH, OtaState, require
from H3ReturnPlan import boots
from H3TrialPlan import TrialPlan

SPEC = importlib.util.spec_from_file_location("h3_prepare_tool", Path(__file__).with_name("Prepare-H3-ReadOnly.py"))
prepare = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(prepare)
base = prepare.base

REVIEWED_FOR_DEVICE = False
PREFIX = "h3-trial-"
STATUS = re.compile(r"(\w+) state=(\d+) ota=(\w+) net=(\w+) error=(-?\d+) guard_denies=(\d+) review=(\w+) "
                    r"uptime_ms=(\d+) heap=[1-9]\d* psram=[1-9]\d*")
# label, state, ota, net, error, guard_denies, review
FRESH_TRIAL = ("H3", "0", "PENDING", "IDLE", "0", "0", "WAIT")
STOPPED_TRIAL = ("H3", "3", "PENDING", "STOPPED", "0", "0", "READY")
ACCEPTED = ("H3", "0", "VALID", "IDLE", "0", "0", "WAIT")
RETURNED = ("H213", "0", "VALID", "IDLE", "0", "0", "WAIT")


class InstallDevice(base.Device):
    order = ("ota0", "otadata-first")


class RecordDevice(base.Device):
    order = ("otadata-first", "ota0")


def open_serial(port):
    import serial
    dev = serial.Serial(port=None, baudrate=115200, timeout=0.15)
    dev.dtr = dev.rts = False  # opening must not reset the robot
    dev.port = port
    dev.open()
    return dev


def watch(dev, wanted, timeout=30, clock=time.monotonic):
    """Two matching samples with rising uptime. Returns the last rail line."""
    end, last, matched, rail = clock() + timeout, None, 0, ""
    while clock() < end and (matched < 2 or not rail and wanted[0] == "H3"):
        line = dev.readline().decode("ascii", errors="replace").strip()
        require(" BLOCKED" not in line, f"Firmware refused to start: {line}")
        if line.startswith("H3 rail display "):
            rail = line
        sample = STATUS.fullmatch(line)
        if not sample:
            continue
        uptime = int(sample[8])
        require(sample.groups()[:7] == wanted, f"Unexpected state: {line}")
        require(last is None or uptime > last, "The robot restarted while watched")
        last, matched = uptime, matched + 1
    require(matched >= 2 and (rail or wanted[0] != "H3"), "Expected telemetry not received")
    return rail


def consent(ask, action, writes, expected):
    ranges = "".join(f"{w.start:#x}+{len(w.data):#x}:{base.sha(w.data)};" for w in writes)
    text = f"{action} " + base.sha((ranges + base.sha(expected)).encode())[:12]
    for w in writes:
        print(f"Write {w.region} [{w.start:#x},{w.start + len(w.data):#x}) sha256={base.sha(w.data)}")
    print("Start after this (model, not device evidence):", boots(expected))
    require(ask(f"Type {text} to write only these ranges, verify and boot: ") == text, "Not authorized")
    return text


def execute(device, action, planner, ask=input):
    """Full backup, plan, consent, ordered verified writes, full verification, one reset."""
    require(ask(f"Type READ KOKO FOR {action} to stop KoKo and read all flash: ") == f"READ KOKO FOR {action}",
            "Not authorized")
    device.verify_identity()
    print("Reading a fresh full backup (16 MiB). Do not disconnect.", flush=True)
    live = device.read(0, FLASH, "before-full.bin")
    writes, expected = planner(live)
    if not writes:
        print("NOTHING TO DO. No writes and no reset. KoKo stays in the ROM loader.")
        return False
    text = consent(ask, action, writes, expected)
    base.save_once(device.folder / "attempt.json", {"plan": text, "beforeSha256": base.sha(live),
                                                    "expectedSha256": base.sha(expected), "regions": [w.region for w in writes]})
    device.authorize(writes)
    for write in writes:
        print(f"Writing and verifying {write.region}. Do not disconnect.", flush=True)
        device.write(write)
    print("Verifying all 16 MiB before reset.", flush=True)
    device.verify(expected)
    base.save_once(device.folder / "complete.json", {"plan": text, "writtenSha256": base.sha(expected)})
    print("PASS exact planned image. Booting once.", flush=True)
    device.boot()
    return True


def install_plan(plan):
    def planner(live):
        plan.preflight(live)
        print("THIS REPLACES THE FACTORY FIRMWARE in OTA0. H2.13 in OTA1 is not written.")
        return plan.writes(), plan.image(OtaState.NEW)
    return planner


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--install", action="store_true", help="write H3 and start one trial")
    mode.add_argument("--accept", action="store_true", help="keep H3 after a completed trial stopped on the LCD")
    mode.add_argument("--restore", action="store_true", help="return to H2.13")
    parser.add_argument("--variant", choices=prepare.VARIANTS, required=True, help="the installed or tried variant")
    parser.add_argument("--factory", action="store_true", help="with --restore: also put factory firmware back in OTA0")
    parser.add_argument("--port", required=True)
    parser.add_argument("--reviewed-attempt", action="append", default=[], metavar="FOLDER")
    args = parser.parse_args(argv)
    require(REVIEWED_FOR_DEVICE, "Device mode is locked: this tool is not reviewed for device use")
    require(args.restore or not args.factory, "--factory needs --restore")
    reference, mac = base.load_reference(base.RECOVERY)
    plan = TrialPlan(reference.reference, prepare.load_app(prepare.SCRATCH, args.variant))
    root = base.BACKUPS.resolve()
    require(PureWindowsPath(str(root)).drive.upper() == "D:", "Evidence must stay on D:")
    require(shutil.disk_usage(root).free > 8 * FLASH, "Not enough free space for backups")
    base.check_history(root, args.reviewed_attempt, PREFIX)
    if args.accept:
        with open_serial(args.port) as dev:
            rail = watch(dev, STOPPED_TRIAL)
        require(rail.endswith("capabilities=ALLOWED"), f"Not acceptable: {rail}")
        print("PASS stopped, reviewed trial.", rail)
    folder = Path(tempfile.mkdtemp(prefix=PREFIX, dir=root))
    print("Private evidence folder:", folder, flush=True)
    if args.install:
        action, kind, planner, wanted = "INSTALL H3", InstallDevice, install_plan(plan), FRESH_TRIAL
    elif args.accept:
        action, kind, planner, wanted = "ACCEPT H3", RecordDevice, plan.accept, ACCEPTED
    else:
        action, kind, wanted = "RESTORE H213", RecordDevice, RETURNED
        planner = lambda live: plan.restore(live, args.factory)
    if execute(kind(args.port, folder, mac), action, planner):
        time.sleep(3)  # USB comes back after the reset
        with open_serial(args.port) as dev:
            print("PASS fresh telemetry.", watch(dev, wanted))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.CalledProcessError, KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No automatic retry or reset. If USB was used, keep KoKo connected "
                         "and powered, and report.") from None
