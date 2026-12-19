"""Synthetic-only tests of exact plan, read-only adapter and local receipt."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
from H29ImagePlan import ImagePlan, OtaState, FLASH, APP_START, META_START, META_END, ota_record
from H212ImagePlan import UpgradePlan, APP_END

spec = importlib.util.spec_from_file_location("preflight", TOOLS / "Prepare-H212-ReadOnly.py")
preflight = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preflight)


class PreflightTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        synthetic = bytearray(b"\xFF"*FLASH)
        synthetic[0xD000:META_END] = ota_record(1, OtaState.VALID)+ota_record(2, OtaState.VALID)
        cls.h1 = bytes(synthetic)
        cls.old = b"\xe9"+b"o"*1168703
        cls.new = b"\xe9"+b"n"*1169135
        cls.previous = ImagePlan(cls.h1, cls.old).image(OtaState.VALID)
        cls.plan = UpgradePlan(cls.h1, cls.old, cls.previous, cls.new)

    def test_exact_images_and_recovery(self):
        for state in OtaState:
            trial = self.plan.image(state)
            self.assertEqual(trial[APP_START:APP_START+len(self.new)], self.new)
            self.assertEqual(trial[APP_START+len(self.new):APP_END], b"\xff"*(APP_END-APP_START-len(self.new)))
            self.assertEqual(trial[META_START:META_END], ota_record(2, state))
            app, meta, restored = self.plan.recovery(trial)
            self.assertEqual(app, self.previous[APP_START:APP_END])
            self.assertEqual(meta, self.previous[META_START:META_END])
            self.assertEqual(restored, self.previous)

    def test_previous_must_be_exact_valid_and_extent(self):
        for bad in (ImagePlan(self.h1, self.old).image(OtaState.PENDING), self.previous[:-1],
                    self.previous[:100]+b"\x00"+self.previous[101:]):
            with self.assertRaises(ValueError):
                UpgradePlan(self.h1, self.old, bad, self.new)
        with self.assertRaises(ValueError):
            UpgradePlan(self.h1, self.old, self.previous, b"\xe9other")

    def test_protected_changes_never_recover(self):
        staged = self.plan.image(OtaState.NEW)
        for offset in (0, 0xD000, META_END, APP_START-1, APP_END, FLASH-1):
            corrupt = staged[:offset]+bytes([staged[offset]^1])+staged[offset+1:]
            with self.assertRaises(ValueError):
                self.plan.recovery(corrupt)
            with self.assertRaises(ValueError):
                self.plan.verify_live(corrupt)

    def test_readonly_command_allowlist(self):
        with tempfile.TemporaryDirectory() as name, patch.object(subprocess, "check_output", return_value="esptool v5.7.0") as call:
            dev = preflight.ReadOnlyDevice("COM3", Path(name))
            for args in (("write-flash", "0xe000", "x"), ("erase-flash",), ("read-flash", "0", "16", "x"),
                         ("flash-id", "--after", "hard-reset")):
                with self.assertRaises(ValueError):
                    dev.command(*args)
            self.assertEqual(call.call_count, 1)
            dev.command("flash-id")
            self.assertIn("no-reset", call.call_args.args[0])
            self.assertNotIn("hard-reset", call.call_args.args[0])

    def test_capture_requires_matching_security_and_geometry(self):
        with tempfile.TemporaryDirectory() as name, patch.object(subprocess, "check_output", return_value="esptool v5.7.0"):
            dev = preflight.ReadOnlyDevice("COM3", Path(name))
            mac = "7c:4f:ad:af:a7:a4"
            security = f"MAC: {mac}\nSecure Boot: Disabled\nFlash Encryption: Disabled"
            with patch.object(dev, "command", side_effect=[security.replace(mac, "00:00:00:00:00:00")]) as call:
                with self.assertRaises(ValueError): dev.capture(mac)
                self.assertEqual(call.call_count, 1)
            with patch.object(dev, "command", side_effect=[security, "Detected flash size: 8MB"]) as call:
                with self.assertRaises(ValueError): dev.capture(mac)
                self.assertEqual(call.call_count, 2)

    def test_offline_plan_requires_pinned_artifacts_and_one_accepted_readback(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            old = root / "old"
            accepted = old / "h29-accept-mock"
            accepted.mkdir(parents=True)
            valid = accepted / "valid.bin"
            valid.write_bytes(self.previous)
            elf_hash = "ab"*32
            new = bytearray(self.new)
            new[176:208] = bytes.fromhex(elf_hash)
            new[256:320] = preflight.REVISION.encode("ascii")
            new = bytes(new)
            app_hash = preflight.sha(new)
            report = ("H2.12 EXPRESSIONS CANDIDATE - NOT APPROVED\nELF SHA256="+elf_hash+
                      "\napp SHA256: "+app_hash+"\npartitions SHA256: mock\n").encode()
            app_file = root / "H212-expressions-app.bin"
            app_file.write_bytes(new)
            (root / "H212-expressions-review.txt").write_bytes(report)
            h29 = SimpleNamespace(BACKUP_NAME="old", APP_SIZE=len(self.old), APP_HASH=preflight.sha(self.old),
                                  PINS={"partitionSha256": "mock"}, MAC="mock",
                                  baseline=lambda _: self.h1, check_marker=lambda _: None)
            with patch.object(preflight, "h29_tools", return_value=h29), patch.multiple(
                    preflight, APP_HASH=app_hash, REPORT_HASH=preflight.sha(report), ELF_HASH=elf_hash):
                plan, mac = preflight.load_plan(root, root)
                self.assertEqual(mac, "mock")
                self.assertEqual(plan.previous, self.previous)
                app_file.write_bytes(new[:-1]+b"x")
                with self.assertRaises(ValueError):
                    preflight.load_plan(root, root)
                app_file.write_bytes(new)
                valid.write_bytes(self.plan.image(OtaState.PENDING))
                with self.assertRaises(ValueError):
                    preflight.load_plan(root, root)
                valid.write_bytes(self.previous)
                extra = old / "h29-accept-extra"
                extra.mkdir()
                (extra / "valid.bin").write_bytes(self.previous)
                with self.assertRaises(ValueError):
                    preflight.load_plan(root, root)

    def test_receipt_requires_verified_private_copies(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            receipt = folder / "preflight.txt"
            (folder / "h29-live-full.bin").write_bytes(self.previous)
            result = preflight.evidence(self.plan, self.previous, "mock", folder, receipt)
            self.assertEqual(result["writes"], 0)
            self.assertEqual(result["h29LiveSha256"], preflight.sha(self.previous))
            self.assertEqual(json.loads(receipt.read_text()), result)
            self.assertEqual(result["h212NewFullSha256"], preflight.sha(self.plan.image(OtaState.NEW)))
            self.assertNotIn(str(folder), receipt.read_text())
            self.assertEqual((folder / "h29-ota1-reviewed-extent.bin").read_bytes(), self.previous[APP_START:APP_END])
            with self.assertRaises(ValueError):
                preflight.evidence(self.plan, self.previous, "mock", folder, receipt)

    def test_mismatch_does_not_publish_receipt(self):
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            receipt = folder / "preflight.txt"
            with self.assertRaises(ValueError):
                preflight.evidence(self.plan, self.plan.image(OtaState.PENDING), "mock", folder, receipt)
            self.assertFalse(receipt.exists())
            self.assertFalse((folder / "manifest.json").exists())


if __name__ == "__main__":
    unittest.main()
