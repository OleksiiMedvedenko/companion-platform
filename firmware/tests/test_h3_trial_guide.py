"""The owner's step-by-step guide, fed with report lines in the firmware's own format."""
import io
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import companion_trial_guide as G


def report(state, net, review, armed=0, tap=0, ota="PENDING", uptime=60000, luma=90, servo=None, moves=0, lively=0, rest=None, leans=0, hub=None):
    return [f"H3 state={state} ota={ota} net={net} error=0 guard_denies=0 review={review} uptime_ms={uptime} heap=1 psram=1",
            *([f"H3 servo result={servo} moves={moves} lively={lively}" + (f" rest={rest} leans={leans}" if rest is not None else "")] if servo else []),
            *([f"H3 hub color={hub[0]} talks={hub[1]} named={hub[2]:02x}"] if hub else []),
            f"H3 caps head=0 camera=0 head_local=1 review_armed={armed} review_tap={tap}",
            f"H3 photo frames=20 luma_first=30 luma_last={luma} settle_ms=1500"]


class Port:
    def __init__(self, reports):
        self.lines = [line for r in reports for line in r]
        self.now = 0.0
    def readline(self, _):
        self.now += 0.1
        return (self.lines.pop(0) + "\r\n").encode() if self.lines else b""


def run(reports, repeat=2):
    port, said, log = Port([r for r in reports for _ in range(repeat)]), [], io.StringIO()
    result = G.follow(port, log, said.append, lambda: port.now)
    return result, said, log.getvalue()


class GuideTest(unittest.TestCase):
    def names(self, said):
        return [next(k for k, v in G.STEPS.items() if s.startswith(v)) for s in said if not s.startswith("TIME")]

    def test_happy_path_with_a_reconnect_before_the_hold(self):
        result, said, log = run([report(2, "CONNECTING", "WAIT"), report(2, "CONNECTED", "WAIT"), report(2, "CONNECTED", "WAIT", 1),
                                 report(2, "CONNECTED", "WAIT", 1, 1), report(2, "CONNECTED", "HOLD_STOP", 0, 1),
                                 report(2, "RETRY", "HOLD_STOP"), report(2, "CONNECTED", "HOLD_STOP"),
                                 report(3, "STOPPED", "WAIT"), report(3, "STOPPED", "READY")])
        self.assertEqual(result, "done")
        self.assertEqual(self.names(said), ["connect", "arm", "tap", "stop", "hold", "done"])
        self.assertIn("review=READY", log)

    def test_a_missing_photo_is_asked_for_before_the_hold(self):
        _, said, _ = run([report(2, "CONNECTED", "WAIT", luma=0), report(2, "CONNECTED", "HOLD_STOP", luma=0),
                          report(2, "CONNECTED", "HOLD_STOP"), report(3, "STOPPED", "READY")])
        self.assertEqual(self.names(said), ["photo", "hold", "done"])

    def test_looking_around_is_watched_then_touched_then_stopped(self):
        on = lambda servo, moves, lively=1, tap=1, luma=0, rest=0, uptime=60000, leans=0: report(2, "CONNECTED", "WAIT", 1, tap, servo=servo, moves=moves, lively=lively, luma=luma, rest=rest, uptime=uptime, leans=leans)
        start = [report(2, "TLS", "WAIT", servo="idle", luma=0), report(2, "CONNECTED", "WAIT", servo="idle", luma=0), on("idle", 0, 0, 0)]
        end = [report(2, "CONNECTED", "HOLD_STOP", 0, 1, servo="done", moves=9), report(3, "STOPPED", "READY", servo="done", moves=9)]
        _, said, _ = run([*start, on("idle", 0), on("running", 1), on("stopped", 3), on("done", 5), on("done", 7, rest=1), on("done", 8, rest=2),
                          on("done", 9, leans=1), on("done", 10, leans=1), on("done", 11, leans=2),
                          on("stopped", 12, leans=2), on("done", 13, luma=90, leans=2), *end])
        self.assertEqual(self.names(said), ["connect", "arm", "tap", "watch", "sleep", "wake", "pet", "stroke", "snap", "stop", "hold", "done"])
        # No sleep in time: go on without it.
        _, said, _ = run([*start, on("done", 5), on("done", 9, uptime=361000)])
        self.assertEqual(self.names(said), ["connect", "arm", "tap", "sleep", "pet"])
        _, said, _ = run([*start, on("idle", 0, 0), on("done", 2), on("stall", 3, 0)])
        self.assertEqual(self.names(said), ["connect", "arm", "tap", "lively", "watch", "fault"])

    def test_the_hub_steps_come_after_petting_and_only_with_time_left(self):
        on = lambda moves, leans=0, hub=("63d9ff", 0, 0), **more: report(2, "CONNECTED", "WAIT", 1, 1, servo="done", moves=moves, lively=1, luma=0, rest=0, leans=leans, hub=hub, **more)
        start = [report(2, "TLS", "WAIT", servo="idle", luma=0), on(5, uptime=361000), on(6, 1)]
        _, said, _ = run([*start, on(7, 1, ("ff9ac6", 0, 0)), on(8, 1, ("63d9ff", 1, 0)), on(13, 1, ("63d9ff", 1, 0x1e)), on(14, 1, ("63d9ff", 1, 0x3e))])
        self.assertEqual(self.names(said), ["connect", "pet", "dress", "talk", "gestures", "stroke"])
        _, said, _ = run([*start, on(7, 1, uptime=455000)])
        self.assertEqual(self.names(said), ["connect", "pet", "dress", "stroke"])

    def test_lost_tap_is_asked_for_again(self):
        _, said, _ = run([report(2, "TLS", "WAIT"), report(2, "CONNECTED", "WAIT", 1, 1), report(2, "RETRY", "WAIT"), report(2, "CONNECTED", "WAIT")])
        self.assertEqual(self.names(said), ["connect", "stop", "connect", "arm"])

    def test_early_hold_and_accepted_robot_end_the_guide(self):
        self.assertEqual(run([report(3, "STOPPED", "WAIT")], repeat=10)[0], "early")
        self.assertEqual(run([report(0, "IDLE", "WAIT", ota="VALID")])[0], "accepted")
        self.assertEqual(run([])[0], "timeout")

    def test_formats_match_the_firmware(self):
        main = (ROOT / "firmware/h3-stable/StableMain.cpp").read_text(encoding="utf-8")
        self.assertIn('" state=%u ota=%s net=%s error=%d guard_denies=%u review=%s uptime_ms=%llu heap=', main)
        self.assertIn("review_armed=%u review_tap=%u\\n", main)
        self.assertIn('" servo result=%s moves=%u lively=%u rest=%u leans=%u', main)
        self.assertIn('" hub color=%06lx talks=%u named=%02x', main)
        self.assertLess(main.index(" hub color="), main.index("review_tap=%u"))
        self.assertLess(main.index(" servo result="), main.index("review_tap=%u"))
        self.assertIn('" photo frames=%u luma_first=%u luma_last=%u settle_ms=%u', main)
        self.assertLess(main.index("setTxTimeoutMs(0)"), main.index("Serial.begin("))
        self.assertEqual(G.TRIAL_MS, int(re.search(r"pendingLimitMs=(\d+)", (ROOT / "firmware/h2-stable/StableLifecycle.hpp")
                                                   .read_text(encoding="utf-8"))[1]))


if __name__ == "__main__":
    unittest.main()
