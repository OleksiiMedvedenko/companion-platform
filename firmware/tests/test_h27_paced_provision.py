"""Fake bounded USB receiver; tests the PC pacing policy, not hardware."""
import importlib.util
import json
import subprocess
import tempfile
from unittest.mock import patch
from pathlib import Path
import unittest

SPEC = importlib.util.spec_from_file_location("provision", Path(__file__).resolve().parents[2] / "scripts/provision-h2-trial.py")
P = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(P)


class UsbReceiver:
    def __init__(self):
        self.now = 0.0
        self.next_drain = 0.04
        self.queue = bytearray()
        self.received = bytearray()

    def write(self, data):
        # Model a sender that reports success even if a bounded receiver drops bytes.
        self.queue.extend(data[:256-len(self.queue)])
        return len(data)

    def sleep(self, seconds):
        self.now += seconds
        while self.next_drain <= self.now:
            self.received.extend(self.queue[:128])
            del self.queue[:128]
            self.next_drain += 0.04

    def time(self):
        return self.now


class PacingTest(unittest.TestCase):
    def test_paced_preserves_frame_in_bounded_queue(self):
        sample = P.packet("11111111-1111-4111-8111-111111111111",
                          "22222222-2222-4222-8222-222222222222",
                          "192.168.1.45", "a" * 64, "test-net", "test-pass",
                          b"\x01" * 450, 1797600000000)
        baseline = UsbReceiver()
        baseline.write(sample)
        baseline.sleep(0.5)
        self.assertNotEqual(baseline.received, sample)
        paced = UsbReceiver()
        P.send_paced(paced, sample, paced.time, paced.sleep)
        paced.sleep(0.5)
        self.assertEqual(paced.received, sample)

    def test_deadline_and_short_write_fail_closed(self):
        slow = UsbReceiver()
        with self.assertRaisesRegex(RuntimeError, "budget"):
            P.send_paced(slow, b"x"*600, slow.time, lambda _: slow.sleep(0.5))

        class Short(UsbReceiver):
            def write(self, data):
                return len(data)-1

        short = Short()
        with self.assertRaisesRegex(RuntimeError, "Incomplete"):
            P.send_paced(short, b"x"*20, short.time, short.sleep)


class QuietGapTest(unittest.TestCase):
    def test_waits_for_the_end_of_a_report_but_not_forever(self):
        class Reports:
            def __init__(self, lines):
                self.lines, self.now = list(lines), 0.0
            def readline(self, _):
                self.now += 0.15
                return self.lines.pop(0) if self.lines else b""
        robot = Reports([b"", b"H3 state=1 ota=VALID\r\n", b"H3 rail boot RAIL off\r\n", b"H3 rail display RAIL off\r\n", b"later"])
        self.assertTrue(P.wait_for_quiet(robot, "H3", lambda: robot.now))
        self.assertEqual(robot.lines, [b"later"])
        silent = Reports([])
        self.assertFalse(P.wait_for_quiet(silent, "H3", lambda: silent.now))
        self.assertLess(silent.now, 6)


class WifiProfileTest(unittest.TestCase):
    def test_profile_loaded_without_credentials_in_args(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp); path = home / "KoKoBackup" / "wifi.json"
            path.parent.mkdir(); path.write_text("mock encrypted profile")
            response = subprocess.CompletedProcess([], 0, json.dumps({"ssid":"test-net", "password":"test-pass"}), "")
            with patch.object(P.Path, "home", return_value=home), patch.object(P.subprocess,"run",return_value=response) as run:
                self.assertEqual(P.load_wifi_profile(path), ("test-net", "test-pass"))
                self.assertNotIn("test-pass", str(run.call_args))
                self.assertEqual(run.call_args.kwargs["input"], str(path.resolve())+"\n")
                self.assertTrue(run.call_args.kwargs["capture_output"])

    def test_profile_outside_private_backup_rejected_before_process(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp); path = home / "wifi.json"; path.write_text("test")
            with patch.object(P.Path,"home",return_value=home), patch.object(P.subprocess,"run") as run:
                with self.assertRaisesRegex(ValueError,"KoKoBackup"):
                    P.load_wifi_profile(path)
                run.assert_not_called()

    def test_invalid_unicode_passphrase_rejected_before_usb(self):
        with self.assertRaisesRegex(ValueError,"printable ASCII"):
            P.packet("11111111-1111-4111-8111-111111111111", "22222222-2222-4222-8222-222222222222",
                     "192.168.1.45", "a"*64, "test-net", "пароль123", b"\x01", 1797600000000)

    def test_dpapi_error_is_redacted(self):
        with tempfile.TemporaryDirectory() as tmp:
            home=Path(tmp); path=home/"KoKoBackup"/"wifi.json"; path.parent.mkdir(); path.write_text("test")
            response=subprocess.CompletedProcess([],1,"", "sensitive marker")
            with patch.object(P.Path,"home",return_value=home),patch.object(P.subprocess,"run",return_value=response):
                with self.assertRaisesRegex(ValueError,"Cannot read the private DPAPI") as error:
                    P.load_wifi_profile(path)
                self.assertNotIn("sensitive marker",str(error.exception))


if __name__ == "__main__":
    unittest.main()
