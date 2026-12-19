"""Synthetic full-flash tests only; never imports esptool or accesses hardware."""
import contextlib
import io
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("deploy", Path(__file__).resolve().parents[1] / "tools/Deploy-H28-Trial.py")
D = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(D)


class MockDevice:
    def __init__(self, flash):
        self.flash = bytearray(flash)
        self.writes = []
        self.booted = False

    def read(self, offset, length, filename):
        return bytes(self.flash[offset:offset + length])

    def write(self, offset, data, filename):
        self.writes.append((offset, len(data)))
        self.flash[offset:offset + len(data)] = data

    def boot(self):
        self.booted = True


class TrialTest(unittest.TestCase):
    def setUp(self):
        full = bytearray(b"\xff" * D.FLASH)
        full[0xd000:0xf000] = D.ota_record(1, 2) + D.ota_record(2, 2)
        full[D.APP_START:D.APP_START + 64] = b"H" * 64
        self.original = bytes(full)
        self.candidate = b"\xe9" + bytes(D.APP_SIZE - 1)

    def test_trial_and_restore_exact(self):
        device = MockDevice(self.original)
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            D.install(device, self.original, self.candidate, journal)
            self.assertTrue(device.booted)
            self.assertEqual(device.flash[D.META_START:D.META_END], D.ota_record(2, 0))
            self.assertEqual(device.writes, [(D.APP_START, D.APP_END - D.APP_START), (D.META_START, 4096)])
            device.flash[D.META_START:D.META_END] = D.ota_record(2, 1)
            device.booted = False
            D.restore(device, self.original, journal)
            self.assertEqual(device.flash, self.original)
            self.assertTrue(device.booted)
            self.assertFalse(journal.exists())

    def test_changed_before_install(self):
        device = MockDevice(self.original)
        device.flash[0x9000] = 0
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(ValueError, "changed since preflight"):
                D.install(device, self.original, self.candidate, Path(tmp) / "attempt.json")
        self.assertEqual(device.writes, [])
        self.assertFalse(device.booted)

    def test_restore_refuses_protected_delta(self):
        _, staged = D.trial_image(self.original, self.candidate)
        device = MockDevice(staged)
        device.flash[0x9000] = 0
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            journal.write_text(json.dumps({"trial": D.PINS["trialAppSha256"], "baseline": D.PINS["liveSha256"]}))
            with self.assertRaisesRegex(ValueError, "Protected flash changed"):
                D.restore(device, self.original, journal)
        self.assertEqual(device.writes, [])
        self.assertFalse(device.booted)

    def test_restore_refuses_delta_at_new_extent_boundary(self):
        _, staged = D.trial_image(self.original, self.candidate)
        device = MockDevice(staged)
        device.flash[D.APP_END] = 0
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            journal.write_text(json.dumps({"trial": D.PINS["trialAppSha256"], "baseline": D.PINS["liveSha256"]}))
            with self.assertRaisesRegex(ValueError, "Protected flash changed"):
                D.restore(device, self.original, journal)
        self.assertEqual(device.writes, [])
        self.assertFalse(device.booted)

    def test_aligned_extent_and_factory_metadata_preserved(self):
        padded, staged = D.trial_image(self.original, self.candidate)
        self.assertEqual(D.APP_END, 0x62e000)
        self.assertEqual(len(padded), 0x11e000)
        self.assertEqual(padded[:D.APP_SIZE], self.candidate)
        self.assertEqual(padded[D.APP_SIZE:], b"\xff" * (len(padded) - D.APP_SIZE))
        self.assertEqual(staged[:D.META_START], self.original[:D.META_START])
        self.assertEqual(staged[D.META_END:D.APP_START], self.original[D.META_END:D.APP_START])
        self.assertEqual(staged[D.APP_END:], self.original[D.APP_END:])

    def test_one_metadata_only_retry(self):
        _, staged = D.trial_image(self.original, self.candidate)
        device = MockDevice(staged)
        device.flash[D.META_START:D.META_END] = D.ota_record(2, 1)
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            journal.write_text(json.dumps({"trial": D.PINS["trialAppSha256"], "baseline": D.PINS["liveSha256"]}))
            D.retry(device, self.original, self.candidate, journal)
            self.assertEqual(device.writes, [(D.META_START, 4096)])
            self.assertEqual(device.flash, staged)
            self.assertTrue(device.booted)
            with self.assertRaisesRegex(ValueError, "Retry already attempted"):
                D.retry(device, self.original, self.candidate, journal)

    def test_retry_rejects_changed_trial_app(self):
        _, staged = D.trial_image(self.original, self.candidate)
        device = MockDevice(staged)
        device.flash[D.META_START:D.META_END] = D.ota_record(2, 1)
        device.flash[D.APP_START+1] ^= 1
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            journal.write_text(json.dumps({"trial": D.PINS["trialAppSha256"], "baseline": D.PINS["liveSha256"]}))
            with self.assertRaisesRegex(ValueError, "Trial app or non-metadata bytes changed"):
                D.retry(device, self.original, self.candidate, journal)
        self.assertEqual(device.writes, [])
        self.assertFalse(device.booted)

    def test_retry_rejects_protected_change(self):
        _, staged = D.trial_image(self.original, self.candidate)
        device = MockDevice(staged)
        device.flash[D.META_START:D.META_END] = D.ota_record(2, 1)
        device.flash[0x9000] = 0
        with tempfile.TemporaryDirectory() as tmp:
            journal = Path(tmp) / "attempt.json"
            journal.write_text(json.dumps({"trial": D.PINS["trialAppSha256"], "baseline": D.PINS["liveSha256"]}))
            with self.assertRaisesRegex(ValueError, "Protected flash changed"):
                D.retry(device, self.original, self.candidate, journal)
        self.assertEqual(device.writes, [])
        self.assertFalse(device.booted)

    def test_retry_device_denies_app_write_before_subprocess(self):
        # Bypass constructor's esptool version subprocess; command must refuse
        # before touching path or hardware.
        device = D.Device.__new__(D.Device)
        device.port = "COM3"
        device.folder = Path("unused")
        device.metadata_only = True
        with self.assertRaisesRegex(ValueError, "Retry may write metadata only"):
            device.command("write-flash", hex(D.APP_START), "unused/app.bin")

    def test_bad_app_readback_never_boots_or_selects_trial(self):
        class BadDevice(MockDevice):
            def read(self, offset, length, filename):
                data = super().read(offset, length, filename)
                return b"\x00" + data[1:] if filename == "app-readback.bin" else data

        device = BadDevice(self.original)
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaisesRegex(ValueError, "readback mismatch"):
                D.install(device, self.original, self.candidate, Path(tmp) / "attempt.json")
        self.assertEqual(device.flash[D.META_START:D.META_END], D.ota_record(2, 2))
        self.assertFalse(device.booted)


if __name__ == "__main__":
    print("SYNTHETIC FLASH TESTS ONLY — mocked device; no USB or writes to hardware", flush=True)
    with contextlib.redirect_stdout(io.StringIO()):
        unittest.main()
