"""Follow an H3 trial over USB and tell the owner the next single step.
Reads the port only: no writes to the robot, no reset, no flash, no credentials.
"""
import re
import time

STATE = re.compile(r"H3 state=(\d+) ota=(\w+) net=(\w+) .*review=(\w+) uptime_ms=(\d+) ")
CAPS = re.compile(r"H3 caps .*review_armed=(\d) review_tap=(\d)")
SERVO = re.compile(r"H3 servo result=(\w+) moves=(\d+) lively=(\d)(?: rest=(\d))?(?: leans=(\d+))?")
HUB = re.compile(r"H3 hub color=([0-9a-f]{6}) talks=(\d+) named=([0-9a-f]{2})")
PHOTO = re.compile(r"H3 photo frames=\d+ luma_first=\d+ luma_last=([1-9]\d*) ")
TRIAL_MS = 600000
STEPS = {
    "connect": "Wait. The robot is connecting to the PC.",
    "photo": "In Studio open 'Moves and camera' and take ONE photo. Check the red dot on the robot.",
    "arm": "STEP 1 of 13: in Studio open 'Companion' and press 'Arm display'.",
    "tap": "STEP 2 of 13: tap the robot's screen ONCE, briefly.",
    "watch": "STEP 3 of 13: hands off the head and watch. Companion looks around by itself every 6 to 20 seconds. This takes about 90 seconds.",
    "sleep": "STEP 4 of 13: still hands off. Companion gets drowsy: the eyes close slowly, the head nods a little. Then it falls asleep. This takes about 90 seconds.",
    "wake": "STEP 5 of 13: Companion sleeps. Stroke the top of the head gently for about 4 seconds: hearts, and the head lifts a little into the hand. Then take the hand away.",
    "pet": "STEP 6 of 13: Companion is awake. Wait until the head rests, then stroke it gently for about 4 seconds: hearts, and the head lifts into the hand. Then take the hand away.",
    "dress": "STEP 7 of 13: in Studio open 'Character and look' and choose ANOTHER face color. The robot must change it within a second.",
    "talk": "STEP 8 of 13: in Studio open 'Conversation', turn on the voice and 'Show these faces on the robot', and send: Hi, how are you? The mouth must move with the voice.",
    "gestures": "STEP 9 of 13: in Studio open 'Checks' and press 'Check movement'. Facing the robot, it first turns to YOUR right, then to your left, nods yes, shakes no, looks ahead.",
    "stroke": "STEP 10 of 13: wait until the head MOVES, then put a finger on the top of the head WITHOUT stroking. It must stop at once. Try again until this step changes.",
    "snap": "STEP 11 of 13: take ONE photo in Studio 'Moves and camera'.",
    "lively": "Looking around is off. In Studio open 'Moves and camera' and turn on 'Lively mode'.",
    "fault": "The protection locked the motors. Press STOP in Studio.",
    "stop": "STEP 12 of 13: press STOP in Studio.",
    "hold": "STEP 13 of 13: hold the robot's screen for 2 seconds, then release. No hurry.",
    "done": "DONE. Do not touch the robot, the cable or the power. Tell Claude: done.",
    "early": "STOPPED TOO EARLY: the screen was held before the last step. Touch nothing and tell Claude.",
    "accepted": "This robot is not in a trial. Nothing to do.",
}
GESTURES = 0x3e  # nod, shake, left, right, center
FINAL = ("done", "early", "accepted")


class Guide:
    def __init__(self):
        self.state = self.left = None
        self.photo = False
        self.servo, self.moves, self.lively, self.touched = None, 0, False, False
        self.rest, self.slept, self.woke = None, False, None
        self.leans = self.leaned = None
        self.hub = self.color = None
        self.dressed = False

    def feed(self, line):
        """Returns the current step at the end of a report, else None."""
        state = STATE.match(line)
        if state:
            self.state = state
        self.photo = self.photo or bool(PHOTO.match(line))
        servo = SERVO.match(line)
        if servo:
            self.servo, self.moves, self.lively = servo[1], int(servo[2]), servo[3] == "1"
            self.rest = servo[4]
            self.leans = None if servo[5] is None else int(servo[5])
        hub = HUB.match(line)
        if hub:
            self.hub = (hub[1], int(hub[2]), int(hub[3], 16))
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
        if not self.photo and self.servo is None:  # an image that never moves the head
            return "photo"
        if not armed:
            return "stop" if tapped else "arm"
        if self.servo is None:
            return "stop" if tapped else "tap"
        if not tapped:
            return "tap"
        if self.servo not in ("idle", "running", "done", "stopped", "dropped", "range", "memory") and not self.lively:
            return "fault"
        self.slept = self.slept or self.rest == "2"
        if self.moves < 5 and not self.slept:
            return "watch" if self.lively else "lively"
        if self.woke is None:
            if self.rest == "2":
                return "wake"
            # A disturbed Companion does not fall asleep, and the time is limited.
            if self.rest is not None and not self.slept and self.left > 240:
                return "sleep"
            self.woke = self.moves
            self.leaned = self.leans
        # After six more moves go on, the time is limited.
        if self.leaned is not None:
            if self.leans == self.leaned and self.moves < self.woke + 6:
                return "pet"
            self.leaned, self.woke = None, self.moves
        # Older images have no hub line. Late in the trial the old protections matter more.
        if self.hub and self.left > 150:
            color, talks, named = self.hub
            self.color = self.color or color
            self.dressed = self.dressed or color != self.color
            missing = "dress" if not self.dressed else "talk" if not talks else "gestures" if named & GESTURES != GESTURES else None
            if missing:
                self.woke = self.moves
                return missing
            self.hub = None
            self.woke = self.moves
        # The hand itself switches the motors on again, and without a stroke that ends as "dropped".
        # After ten more moves go on without the touch.
        self.touched = self.touched or (self.servo in ("stopped", "dropped") and self.moves > self.woke) or self.moves >= self.woke + 10
        if not self.touched:
            return "stroke"
        return "stop" if self.photo else "snap"


def follow(dev, log, say=print, clock=time.monotonic, limit=660, tell=lambda step, left: None):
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
        tell(step, None if step in FINAL else guide.left)
        say(STEPS[step] + ("" if step in FINAL else f"  ({guide.left // 60} min {guide.left % 60} s left)"))
        if step in FINAL:
            return step
    tell("timeout", None)
    say("TIME IS OVER. Touch nothing and tell Claude.")
    return "timeout"
