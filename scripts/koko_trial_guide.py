"""Follow an H3 trial over USB and tell the owner the next single step.
Reads the port only: no writes to the robot, no reset, no flash, no credentials.
"""
import re
import time

STATE = re.compile(r"H3 state=(\d+) ota=(\w+) net=(\w+) .*review=(\w+) uptime_ms=(\d+) ")
CAPS = re.compile(r"H3 caps .*review_armed=(\d) review_tap=(\d)")
SERVO = re.compile(r"H3 servo result=(\w+) moves=(\d+)")
PHOTO = re.compile(r"H3 photo frames=\d+ luma_first=\d+ luma_last=([1-9]\d*) ")
TRIAL_MS = 600000
STEPS = {
    "connect": "Wait. The robot is connecting to the PC.",
    "photo": "In Studio open 'Tests' and take ONE photo. Check the red dot on the robot.",
    "arm": "STEP 1 of 5: in Studio open 'Physical KoKo' and press 'Activate display'.",
    "tap": "STEP 2 of 5: hands off the head, then tap the robot's screen ONCE, briefly. The head turns slowly.",
    "servo": "Do not touch the head. It is moving.",
    "again": "STEP 3 of 5: get the mouse ready on STOP in Studio. Tap the robot's screen ONCE. While the head turns, press STOP.",
    "retry": "The protection ended the move. Tap the robot's screen ONCE more, hands off the head.",
    "stop": "STEP 4 of 5: press STOP in Studio.",
    "hold": "STEP 5 of 5: hold the robot's screen for 2 seconds, then release. No hurry.",
    "done": "DONE. Do not touch the robot, the cable or the power. Tell Claude: done.",
    "early": "STOPPED TOO EARLY: the screen was held before step 5. Touch nothing and tell Claude.",
    "accepted": "This robot is not in a trial. Nothing to do.",
}
FINAL = ("done", "early", "accepted")


class Guide:
    def __init__(self):
        self.state = self.left = None
        self.photo = False
        self.servo, self.moves = None, 0

    def feed(self, line):
        """Returns the current step at the end of a report, else None."""
        state = STATE.match(line)
        if state:
            self.state = state
        self.photo = self.photo or bool(PHOTO.match(line))
        servo = SERVO.match(line)
        if servo:
            self.servo, self.moves = servo[1], int(servo[2])
        caps = CAPS.match(line)
        if not caps or not self.state:
            return None
        state, self.state = self.state, None
        armed, tapped = caps[1] == "1", caps[2] == "1"
        self.left = max(0, TRIAL_MS - int(state[5])) // 1000
        if state[2] != "PENDING":
            return "accepted"
        if state[1] == "3":
            return "done" if state[4] == "READY" else "early"
        if state[4] == "HOLD_STOP" and (self.photo or self.moves):
            return "hold"
        if state[3] != "CONNECTED":
            return "connect"
        if not self.photo and self.servo is None:  # an image without head moves
            return "photo"
        if self.servo == "running":
            return "servo"
        if not armed:
            return "stop" if tapped else "arm"
        if self.servo is None:
            return "stop" if tapped else "tap"
        if not self.moves:
            return "tap"
        if self.servo == "done":
            return "again"
        return "retry" if self.moves < 3 else "stop"


def follow(dev, log, say=print, clock=time.monotonic, limit=660):
    guide, shown, early, end = Guide(), None, 0, clock() + limit
    while clock() < end:
        line = dev.readline(512).decode("ascii", errors="replace").strip()
        if not line:
            continue
        log.write(time.strftime("%H:%M:%S ") + line + "\n")
        log.flush()
        step = guide.feed(line)
        # READY needs the network to finish first, so give a stopped robot time.
        if step is None:
            continue
        early = early + 1 if step == "early" else 0
        if step == shown or (step == "early" and early < 8):
            continue
        shown = step
        say(STEPS[step] + ("" if step in FINAL else f"  ({guide.left // 60} min {guide.left % 60} s left)"))
        if step in FINAL:
            return step
    say("TIME IS OVER. Touch nothing and tell Claude.")
    return "timeout"
