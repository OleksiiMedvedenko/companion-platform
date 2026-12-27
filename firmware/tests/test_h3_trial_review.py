"""Synthetic-only tests of the H3 trial plan, the locked preflight and H3 provisioning labels."""
import contextlib
import importlib.util
import io
from pathlib import Path
import re
import tempfile
import unittest
from unittest.mock import patch

import test_h3_return_review as shared
from H29ImagePlan import APP_START, META_START, OtaState, ota_record
from H3ReturnPlan import boots
from H3TrialPlan import ABORTED, RECORD_START, SLOT_SIZE, SLOT_START, TrialPlan, trial_record

ROOT = Path(__file__).resolve().parents[2]


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


P = load(ROOT / "firmware/tools/Prepare-H3-ReadOnly.py")
PLAN = TrialPlan(shared.REFERENCE, shared.H3_APP)


class Tests(unittest.TestCase):
    def test_only_the_factory_slot_and_first_record_change(self):
        new = PLAN.image(OtaState.NEW)
        self.assertEqual(new[APP_START:], shared.REFERENCE[APP_START:])
        self.assertEqual(new[:RECORD_START], shared.REFERENCE[:RECORD_START])
        self.assertEqual(new[META_START:SLOT_START], shared.REFERENCE[META_START:SLOT_START])
        self.assertEqual(new[RECORD_START:META_START], ota_record(3, OtaState.NEW))
        self.assertEqual([start for start, _ in PLAN.writes()], [SLOT_START, RECORD_START])
        self.assertEqual(shared.patched(shared.REFERENCE, *PLAN.writes()), new)

    def test_every_interruption_and_failed_trial_starts_h213(self):
        (_, app), (_, record) = PLAN.writes()
        for size in range(0, len(app), 4096):
            erased = app[:size] + b"\xff" * (len(app) - size)
            self.assertEqual(boots(shared.patched(shared.REFERENCE, (SLOT_START, erased))), "ota1")
        written = shared.patched(shared.REFERENCE, (SLOT_START, app))
        for size in range(32):
            torn = record[:size] + b"\xff" * (4096 - size)
            if torn != record:
                with self.subTest(size=size):
                    self.assertEqual(boots(shared.patched(written, (RECORD_START, torn))), "ota1")
        self.assertEqual(boots(PLAN.image(OtaState.PENDING)), "ota1")
        self.assertEqual(boots(PLAN.image(ABORTED)), "ota1")
        for state in (OtaState.NEW, OtaState.VALID):
            self.assertEqual(boots(PLAN.image(state)), "ota0")

    def test_record_matches_the_firmware_constants(self):
        source = (ROOT / "firmware/h3-stable/SlotReview.hpp").read_text(encoding="utf-8")
        crc = int.from_bytes(trial_record(OtaState.PENDING)[28:32], "little")
        self.assertRegex(source, rf"candidate\.sequence != 3 \|\| candidate\.crc != {crc:#x}\b")

    def test_bad_inputs_are_refused(self):
        for reference, app in ((shared.trial(), shared.H3_APP), (shared.REFERENCE[:-1], shared.H3_APP),
                               (shared.REFERENCE, shared.H3_APP[:-1]), (shared.REFERENCE, b""),
                               (shared.REFERENCE, shared.app(0x55, SLOT_SIZE)),
                               (shared.patched(shared.REFERENCE, (APP_START + 64, b"x")), shared.H3_APP)):
            with self.assertRaises(ValueError):
                TrialPlan(reference, app)
        for at in (0, 0x9000, RECORD_START, SLOT_START, APP_START, 0xE00000):
            with self.assertRaises(ValueError):
                PLAN.preflight(shared.patched(shared.REFERENCE, (at, b"\x00")))

    def test_snapshot_reads_only_and_needs_the_exact_image(self):
        def run(flash, ask=shared.consent, mac=shared.MAC):
            with tempfile.TemporaryDirectory(dir=shared.SCRATCH if shared.SCRATCH.is_dir() else None) as folder:
                fake = shared.FakeEsptool(flash)
                fake.mac = mac
                error = None
                with contextlib.redirect_stdout(io.StringIO()):
                    try:
                        P.snapshot(P.base.Device("COM9", Path(folder), shared.MAC, fake), PLAN, ask)
                    except ValueError as caught:
                        error = str(caught)
                self.assertEqual((fake.writes, fake.resets), ([], 0))
                return error, fake, (Path(folder) / "preflight.json").exists()
        self.assertEqual(run(shared.REFERENCE)[::2], (None, True))
        self.assertIn("not the exact accepted H2.13", run(shared.trial())[0])
        self.assertEqual(run(shared.REFERENCE, mac="02:00:00:00:00:02")[0], "Wrong device")
        error, fake, _ = run(shared.REFERENCE, ask=lambda _: "yes")
        self.assertEqual((error, fake.calls), ("Not authorized", [["version"]]))

    def test_device_mode_is_locked(self):
        self.assertFalse(P.REVIEWED_FOR_DEVICE)
        with patch.object(P.base, "Device", side_effect=AssertionError), self.assertRaisesRegex(ValueError, "locked"):
            P.main(["--variant", "camera", "--snapshot", "--port", "COM9"])

    def test_app_and_review_are_pinned(self):
        app = shared.H3_APP + P.REVISION.encode()
        digest = P.base.sha(app)
        report = f"X\nAudit: PASS\nCamera compiled in: True\nApp SHA256: {digest} (two builds)\n"
        with tempfile.TemporaryDirectory() as name, patch.dict(P.VARIANTS, {"camera": ("x", digest)}):
            folder = Path(name)
            def put(data, text):
                (folder / "x-app.bin").write_bytes(data)
                (folder / "x-review.txt").write_text(text, encoding="utf-8")
            put(app, report)
            self.assertEqual(P.load_app(folder, "camera"), app)
            for data, text in ((app + b"x", report), (app, report.replace("PASS", "FAIL")), (app, report.replace("True", "False"))):
                put(data, text)
                with self.assertRaises(ValueError):
                    P.load_app(folder, "camera")
        wire = (ROOT / "firmware/device/DeviceWire.hpp").read_text(encoding="utf-8")
        self.assertIn(P.REVISION, wire)

    def test_provisioner_knows_the_h3_label(self):
        profile = (ROOT / "firmware/h3-stable/DeviceProfile.hpp").read_text(encoding="utf-8")
        label = re.search(r'KOKO_FIRMWARE_LABEL "(\w+)"', profile)[1]
        self.assertIn(f'"{label}"', re.search(r'"--revision",choices=\(([^)]*)\)',
                      (ROOT / "scripts/provision-h2-trial.py").read_text(encoding="utf-8"))[1])
        main = (ROOT / "firmware/h3-stable/StableMain.cpp").read_text(encoding="utf-8")
        for text in ('" state=%u ', '" READY FOR USB PROVISION"', '" PROVISION ACCEPTED; WIFI STARTING"', '" STOPPED;'):
            self.assertIn("KOKO_FIRMWARE_LABEL " + text, main)


if __name__ == "__main__":
    unittest.main()
