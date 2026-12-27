"""Check the H3 trial plan offline and, once unlocked, read the robot before a trial.

UNREVIEWED FOR DEVICE USE. --snapshot stays locked by REVIEWED_FOR_DEVICE until a
separate review and the owner's approval. This tool never writes flash.
"""
import argparse
import importlib.util
from pathlib import Path, PureWindowsPath
import shutil
import subprocess
import tempfile

from H29ImagePlan import FLASH, OtaState, require
from H3ReturnPlan import boots
from H3TrialPlan import ABORTED, TrialPlan

SPEC = importlib.util.spec_from_file_location("h3_return_tool", Path(__file__).with_name("Restore-H213-From-H3.py"))
base = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(base)

REVIEWED_FOR_DEVICE = False
SCRATCH = Path(__file__).resolve().parents[3] / "KoKo-Temp"
# Rebuilt images need new pins here and a new review.
VARIANTS = {
    "no-camera": ("H3-stage2-no-camera", "73f983236a4ccc1f9ab38bfad482fef0c4aa7ef5a6108ab9de2dc76d9b07046d"),
    "camera": ("H3-stage2", "c26eb9f24d38f459c5f7e695a1f8e79ba6f4f667a3b87e688ed011e1acd4cf8c"),
}
REVISION = "857abe0d351c571ccc4bf44c4afbe0c8d939a3a52ce0e143a5f01c96a16a4ae6"
READ_PHRASE = "READ KOKO BEFORE H3"
PREFIX = "h3-before-"


def load_app(scratch, variant):
    stem, digest = VARIANTS[variant]
    app = (scratch / f"{stem}-app.bin").read_bytes()
    report = (scratch / f"{stem}-review.txt").read_text(encoding="utf-8")
    require(base.sha(app) == digest and REVISION.encode("ascii") in app, "H3 app differs from the reviewed build")
    require("\nAudit: PASS\n" in report and f"\nApp SHA256: {digest} " in report and
            f"\nCamera compiled in: {variant == 'camera'}\n" in report, "H3 build review differs")
    return app


def describe(plan):
    for w in plan.writes():
        print(f"A trial would write [{w.start:#x},{w.start + len(w.data):#x}) sha256={base.sha(w.data)}")
    print("Start after install (model, not device evidence):", boots(plan.image(OtaState.NEW)))
    for name, state in (("reset during the trial", OtaState.PENDING), ("trial already refused", ABORTED)):
        print(f"Start after {name} (model):", boots(plan.image(state)))


def snapshot(device, plan, ask=input):
    require(ask(f"Type {READ_PHRASE} to stop KoKo and read all flash: ") == READ_PHRASE, "Not authorized")
    device.verify_identity()
    print("Reading all flash (16 MiB). Do not disconnect.", flush=True)
    live = device.read(0, FLASH, "before-full.bin")
    plan.preflight(live)
    base.save_once(device.folder / "preflight.json", {
        "beforeSha256": base.sha(live), "newSha256": base.sha(plan.image(OtaState.NEW)),
        "pendingSha256": base.sha(plan.image(OtaState.PENDING)), "validSha256": base.sha(plan.image(OtaState.VALID)), "writes": 0})
    print("Factory firmware still in OTA0:", "ota0" not in plan.changed(live))
    print("PASS exact H2.13 and a fresh full backup. No writes, no reset.")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--variant", choices=VARIANTS, required=True)
    parser.add_argument("--snapshot", action="store_true", help="locked until reviewed; reads flash after consent")
    parser.add_argument("--port")
    args = parser.parse_args(argv)
    if args.snapshot:
        require(REVIEWED_FOR_DEVICE, "Device mode is locked: this tool is not reviewed for device use")
        require(args.port, "Snapshot needs --port")
    reference, mac = base.load_reference(base.RECOVERY)
    plan = TrialPlan(reference.reference, load_app(SCRATCH, args.variant))
    print("PASS pinned H2.13 VALID reference and H3 app.", flush=True)
    describe(plan)
    if not args.snapshot:
        print("OFFLINE PLAN ONLY. NO USB / NO FLASH WRITES.")
        return 0
    root = base.BACKUPS.resolve()
    require(PureWindowsPath(str(root)).drive.upper() == "D:", "Evidence must stay on D:")
    require(shutil.disk_usage(root).free > 8 * FLASH, "Not enough free space for backups")
    folder = Path(tempfile.mkdtemp(prefix=PREFIX, dir=root))
    print("Private evidence folder:", folder, flush=True)
    snapshot(base.Device(args.port, folder, mac), plan)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.CalledProcessError, KeyboardInterrupt) as error:
        if isinstance(error, subprocess.CalledProcessError) and error.output:
            print(error.output)
        raise SystemExit(f"STOP: {error}. No writes and no automatic reset.") from None
