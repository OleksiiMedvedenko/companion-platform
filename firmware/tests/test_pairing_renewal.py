from datetime import datetime, timedelta, timezone
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock

SCRIPTS = Path(__file__).resolve().parents[2] / "scripts"
spec = importlib.util.spec_from_file_location("renew_pairing", SCRIPTS / "renew-pairing.py")
renewal = importlib.util.module_from_spec(spec)
spec.loader.exec_module(renewal)
NOW = datetime.now(timezone.utc)


class PairingRenewal(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.folder = self.root / "pairing"
        renewal.prepare.generate(self.folder, "192.168.0.10")
        (self.folder / "wifi.json").write_bytes(b"wifi")
        self.before = self.content(self.folder)
        self.said = []

    def content(self, folder): return {f.name: f.read_bytes() for f in folder.iterdir()}
    def kept(self): return list(self.root.glob("pairing-replaced-*"))
    def run_at(self, days): return renewal.run(self.folder, NOW + timedelta(days=days), self.said.append)

    def test_a_valid_pairing_is_not_touched(self):
        self.assertEqual(self.run_at(4.9), renewal.KEPT)
        self.assertEqual(self.content(self.folder), self.before)
        self.assertEqual([p.name for p in self.root.iterdir()], ["pairing"])

    def test_renews_near_and_after_the_end(self):
        for days in (5.1, 30):
            with self.subTest(days=days):
                before = self.content(self.folder)
                count = len(self.kept())
                self.assertEqual(self.run_at(days), renewal.KEPT)
                after = self.content(self.folder)
                self.assertEqual(set(after), set(before))
                self.assertEqual(after["wifi.json"], b"wifi")
                self.assertNotEqual(after["ca.der"], before["ca.der"])
                self.assertEqual(len(self.kept()), count + 1)
                self.assertIn(before, [self.content(k) for k in self.kept()])

    def test_the_new_files_belong_together_and_name_the_final_folder(self):
        self.run_at(6)
        gateway, device, operator = (json.loads((self.folder / f"{n}.json").read_text()) for n in ("gateway", "device", "operator"))
        digest = lambda text: hashlib.sha256(text.encode()).hexdigest()
        self.assertEqual(gateway["deviceTokenSha256"], digest(device["deviceToken"]))
        self.assertEqual(gateway["operatorTokenSha256"], digest(operator["operatorToken"]))
        self.assertEqual(gateway["deviceId"], device["deviceId"])
        self.assertEqual((gateway["deviceAddress"], device["address"]), ("192.168.0.10",) * 2)
        self.assertEqual(gateway["certificatePfx"], str(self.folder / "gateway.pfx"))
        self.assertEqual(device["caDer"], str(self.folder / "ca.der"))

    def test_no_wifi_profile_changes_nothing(self):
        (self.folder / "wifi.json").unlink()
        before = self.content(self.folder)
        self.assertEqual(self.run_at(6), renewal.FAILED)
        self.assertEqual(self.run_at(8), renewal.EXPIRED)
        self.assertEqual(self.content(self.folder), before)
        self.assertFalse(self.kept())

    def test_a_failed_swap_puts_the_old_pairing_back(self):
        real = Path.rename
        def rename(path, target):
            if path.name.endswith("-new"): raise PermissionError("busy")
            return real(path, target)
        with mock.patch.object(Path, "rename", rename):
            self.assertEqual(self.run_at(6), renewal.FAILED)
        self.assertEqual(self.content(self.folder), self.before)
        self.assertFalse(self.kept())
        self.assertEqual(self.run_at(6), renewal.KEPT)  # leftovers do not block the next start

    def test_recovers_from_a_power_loss_between_the_renames(self):
        self.folder.rename(self.root / "pairing-replaced-20270101-000000")
        self.assertEqual(self.run_at(0), renewal.KEPT)
        self.assertEqual(self.content(self.folder), self.before)

    def test_a_missing_pairing_is_not_invented(self):
        other = self.root / "nothing"
        self.assertEqual(renewal.run(other, NOW, self.said.append), renewal.FAILED)
        self.assertFalse(other.exists())

    def test_output_has_no_secrets(self):
        self.run_at(6)
        gateway = json.loads((self.folder / "gateway.json").read_text())
        text = " ".join(self.said)
        for secret in (gateway["certificatePassword"], gateway["deviceTokenSha256"], str(self.root)): self.assertNotIn(secret, text)


if __name__ == "__main__": unittest.main()
