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
from H3ReturnPlan import boots, image_ok
from H3TrialPlan import ABORTED, RECORD_START, SLOT_SIZE, SLOT_START, TrialPlan, trial_record

ROOT = Path(__file__).resolve().parents[2]


def load(path):
    spec = importlib.util.spec_from_file_location(path.stem.replace("-", "_"), path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


P = load(ROOT / "firmware/tools/Prepare-H3-ReadOnly.py")
T = load(ROOT / "firmware/tools/Run-H3-Trial.py")
PLAN = TrialPlan(shared.REFERENCE, shared.H3_APP)


class Tests(unittest.TestCase):
    def test_only_the_factory_slot_and_first_record_change(self):
        new = PLAN.image(OtaState.NEW)
        self.assertEqual(new[APP_START:], shared.REFERENCE[APP_START:])
        self.assertEqual(new[:RECORD_START], shared.REFERENCE[:RECORD_START])
        self.assertEqual(new[META_START:SLOT_START], shared.REFERENCE[META_START:SLOT_START])
        self.assertEqual(new[RECORD_START:META_START], ota_record(3, OtaState.NEW))
        self.assertEqual([w.region for w in PLAN.writes()], ["ota0", "otadata-first"])
        self.assertEqual(shared.patched(shared.REFERENCE, *((w.start, w.data) for w in PLAN.writes())), new)

    def test_every_interruption_and_failed_trial_starts_h213(self):
        app, record = (w.data for w in PLAN.writes())
        for size in (0, 4096, 0x9000, 0x100000, len(app) - 4096):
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
        for at in (0, 0x9000, RECORD_START, APP_START, 0xE00000):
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
        # The image on the robot may be older than the current contract, but the Host must know it.
        host = (ROOT / "src/Companion.Host/Device/GatewaySettings.cs").read_text(encoding="utf-8")
        self.assertIn(P.REVISION, host)

    def test_provisioner_knows_the_h3_label(self):
        profile = (ROOT / "firmware/h3-stable/DeviceProfile.hpp").read_text(encoding="utf-8")
        label = re.search(r'KOKO_FIRMWARE_LABEL "(\w+)"', profile)[1]
        self.assertIn(f'"{label}"', re.search(r'"--revision",choices=\(([^)]*)\)',
                      (ROOT / "scripts/provision-h2-trial.py").read_text(encoding="utf-8"))[1])
        self.assertRegex((ROOT / "scripts/connect-companion.py").read_text(encoding="utf-8"), rf'choices=\([^)]*"{label}"')
        self.assertIn(f"'{label}')]", (ROOT / "scripts/Start-Companion.ps1").read_text(encoding="utf-8-sig"))
        main = (ROOT / "firmware/h3-stable/StableMain.cpp").read_text(encoding="utf-8")
        for text in ('" state=%u ', '" READY FOR USB PROVISION"', '" PROVISION ACCEPTED; WIFI STARTING"', '" STOPPED;'):
            self.assertIn("KOKO_FIRMWARE_LABEL " + text, main)

    def run_tool(self, fake, action, planner, kind=None, ask=shared.consent):
        """Returns the error text, or whether something was written."""
        tmp = tempfile.TemporaryDirectory(dir=shared.SCRATCH if shared.SCRATCH.is_dir() else None)
        self.addCleanup(tmp.cleanup)
        with contextlib.redirect_stdout(io.StringIO()):
            try:
                return T.execute((kind or T.RecordDevice)("COM9", Path(tmp.name), shared.MAC, fake), action, planner, ask)
            except (ValueError, shared.PowerLoss) as error:
                return str(error)

    def install(self, fake, plan=PLAN, **options):
        return self.run_tool(fake, "INSTALL H3", T.install_plan(plan), T.InstallDevice, **options)

    def test_install_accept_restore(self):
        fake = shared.FakeEsptool(shared.REFERENCE)
        self.assertIs(self.install(fake), True)
        self.assertEqual(bytes(fake.flash), PLAN.image(OtaState.NEW))
        self.assertEqual(fake.writes, ["write-ota0.bin", "write-otadata-first.bin"])
        self.assertIn("not the exact PENDING", self.run_tool(fake, "ACCEPT H3", PLAN.accept))
        fake.flash[:] = PLAN.image(OtaState.PENDING)
        self.assertIs(self.run_tool(fake, "ACCEPT H3", PLAN.accept), True)
        self.assertEqual(bytes(fake.flash), PLAN.image(OtaState.VALID))
        self.assertIs(self.run_tool(fake, "RESTORE H213", PLAN.restore), True)
        self.assertEqual(PLAN.changed(bytes(fake.flash)), ("ota0",))
        self.assertEqual(boots(bytes(fake.flash)), "ota1")
        self.assertEqual(fake.writes[2:], ["write-otadata-first.bin"] * 2)
        self.assertIs(self.run_tool(fake, "RESTORE H213", PLAN.restore), False)
        self.assertEqual(fake.resets, 3)
        # Another variant can follow, and factory firmware can come back.
        other = TrialPlan(shared.REFERENCE, shared.BIG_APP)
        self.assertIs(self.install(fake, other), True)
        self.assertEqual(bytes(fake.flash), other.image(OtaState.NEW))
        self.assertIs(self.run_tool(fake, "RESTORE H213", lambda live: PLAN.restore(live, True)), True)
        self.assertEqual(bytes(fake.flash), shared.REFERENCE)

    def test_interrupted_runs_start_h213_and_can_be_undone(self):
        for name, cut in (("ota0", 0x5000), ("otadata-first", 0), ("otadata-first", 6), ("otadata-first", 30)):
            fake = shared.FakeEsptool(shared.REFERENCE)
            fake.cut = (name, cut)
            self.assertEqual(self.install(fake), "power lost")
            self.assertEqual((boots(bytes(fake.flash)), fake.resets), ("ota1", 0))
            fake.cut = None
            self.assertIsInstance(self.run_tool(fake, "RESTORE H213", PLAN.restore), bool)
            self.assertLessEqual(set(PLAN.changed(bytes(fake.flash))), {"ota0"})
            self.assertTrue(image_ok(bytes(fake.flash[SLOT_START:APP_START])) or
                            "ota0" not in PLAN.changed(bytes(fake.flash)))

    def test_restore_selects_h213_before_factory_returns(self):
        for state in (OtaState.NEW, OtaState.PENDING, OtaState.VALID, ABORTED):
            live = PLAN.image(state)
            writes, expected = PLAN.restore(live, True)
            self.assertEqual([w.region for w in writes], ["otadata-first", "ota0"])
            self.assertEqual(expected, shared.REFERENCE)
            for size in range(33):
                torn = writes[0].data[:size] + b"\xff" * (4096 - size)
                self.assertEqual(boots(shared.patched(live, (RECORD_START, torn))), "ota1")
        dump = shared.patched(PLAN.image(ABORTED), (0xE00000, b"dump"), (0x9100, b"x"))
        self.assertEqual(PLAN.restore(dump)[1], shared.patched(dump, (RECORD_START, shared.REFERENCE[RECORD_START:META_START])))
        for at in (0, 0x8000, META_START, APP_START):
            with self.assertRaisesRegex(ValueError, "protected"):
                PLAN.restore(shared.patched(PLAN.image(ABORTED), (at, b"\x00")))

    def test_refusals_never_write_or_reset(self):
        for change, flash, ask, text in (
                ({}, shared.trial(), shared.consent, "not the exact accepted H2.13"),
                ({}, PLAN.image(OtaState.VALID), shared.consent, "not the exact accepted H2.13"),
                ({}, shared.REFERENCE, lambda _: "yes", "Not authorized"),
                ({}, shared.REFERENCE, lambda p: "READ KOKO FOR INSTALL H3" if "READ" in p else "INSTALL H3", "Not authorized"),
                ({"mac": "02:00:00:00:00:02"}, shared.REFERENCE, shared.consent, "Wrong device")):
            fake = shared.FakeEsptool(flash)
            vars(fake).update(change)
            self.assertIn(text, self.install(fake, ask=ask))
            self.assertEqual((fake.writes, fake.resets), ([], 0))
        for fault, name in (("corrupt", "readback-ota0"), ("corrupt", "restored"), ("short", "readback-otadata")):
            fake = shared.FakeEsptool(shared.REFERENCE)
            setattr(fake, fault, name)
            self.assertIsInstance(self.install(fake), str)
            self.assertEqual(fake.resets, 0)

    def test_watch(self):
        status = "H3 state={} ota={} net={} error=0 guard_denies=0 review={} uptime_ms={} heap=9 psram=9"
        good = status.format(3, "PENDING", "STOPPED", "READY", "{}")
        rail = "H3 rail display x released=1 capabilities=ALLOWED"
        def watch(*lines, wanted=T.STOPPED_TRIAL):
            feed, ticks = [line.encode() + b"\r\n" for line in lines], iter(range(1000))
            class Port:
                def readline(self):
                    return feed.pop(0) if feed else b""
            return T.watch(Port(), wanted, clock=lambda: next(ticks))
        self.assertEqual(watch("noise", good.format(5), rail, good.format(9)), rail)
        for lines in ((good.format(5), rail), (good.format(5), good.format(9)), (good.format(5), rail, good.format(4)),
                      (good.format(5).replace("READY", "WAIT"), rail), ("H3 BLOCKED: x",),
                      (good.format(5).replace("H3", "H213"), rail)):
            with self.assertRaises(ValueError):
                watch(*lines)
        old = status.replace("H3", "H213").format(0, "VALID", "IDLE", "WAIT", "{}")
        self.assertEqual(watch(old.format(1), old.format(2), wanted=T.RETURNED), "")

    def test_write_modes_are_locked(self):
        self.assertFalse(T.REVIEWED_FOR_DEVICE)
        for mode in ("--install", "--accept", "--restore"):
            with patch.object(T, "open_serial", side_effect=AssertionError), \
                    patch.object(T.base, "Device", side_effect=AssertionError), self.assertRaisesRegex(ValueError, "locked"):
                T.main([mode, "--variant", "camera", "--port", "COM9"])


if __name__ == "__main__":
    unittest.main()
