import runpy
from pathlib import Path
import unittest

here = Path(__file__).resolve().parent
Observation = runpy.run_path(here / "check-h1-live.py")["Observation"]
choose = runpy.run_path(here / "start-voice-studio.py")["choose"]


def status(ms):
    return f"H1.2-RC ota=VALID check=PASS uptime_ms={ms} heap_free=344656 psram_free=8230096".encode()


class LocalChecks(unittest.TestCase):
    def test_taps(self):
        monitor = Observation()
        for ms in range(5000, 25001, 5000):
            self.assertEqual(monitor.observe(status(ms)), ms == 25000)
            monitor.observe(b"touch lcd admitted")

    def test_incomplete(self):
        monitor = Observation()
        for ms in range(5000, 50001, 5000):
            self.assertFalse(monitor.observe(status(ms)))

    def test_only_fresh_physical_input_counts(self):
        monitor = Observation()
        self.assertTrue(monitor.diagnosis().startswith("NO_STATUS"))
        monitor.observe(b"touch lcd admitted")
        for ms in range(5000, 50001, 5000):
            monitor.observe(status(ms))
            monitor.observe(b"sensor.head_touch")
        self.assertEqual(monitor.touches, 0)
        self.assertTrue(monitor.diagnosis().startswith("NO_LCD_EVENTS"))
        monitor.observe(b"touch lcd admitted")
        self.assertTrue(monitor.diagnosis().startswith("PARTIAL"))

    def test_wait_is_not_pass(self):
        monitor = Observation()
        for ms in range(5000, 30000, 5000):
            self.assertFalse(monitor.observe(status(ms).replace(b"PASS", b"WAIT")))
            monitor.observe(b"touch lcd admitted")
        self.assertTrue(monitor.diagnosis().startswith("WAIT"))
        self.assertTrue(monitor.observe(status(30000)))

    def test_reject(self):
        for bad in [status(10), status(45000), status(15000).replace(b"VALID", b"PENDING"),
                    status(15000).replace(b"PASS", b"BLOCKED"), status(15000).replace(b"8230096", b"0")]:
            monitor = Observation()
            monitor.observe(status(10000))
            with self.assertRaises(ValueError):
                monitor.observe(bad)

    def test_allowlist(self):
        self.assertEqual(choose({"models": [{"name": "qwen3:4b"}]}), "qwen3:4b")
        with self.assertRaises(ValueError):
            choose({"models": [{"name": "other"}]})


if __name__ == "__main__":
    unittest.main()
