"""Verify the DRAFT capability contract offline; optional developer jsonschema 4.26.0.

The device and grant models are executable notes for review. They perform no I/O
and are not firmware or Host implementations.
"""
from copy import deepcopy
import hashlib
import importlib
import json
from pathlib import Path
import sys
import uuid

try:
    from jsonschema import Draft202012Validator, FormatChecker
    from jsonschema.exceptions import ValidationError
    from referencing import Registry, Resource
except ImportError:
    Draft202012Validator = None

ROOT = Path(__file__).resolve().parents[1]
DEVICE = ROOT / "contracts/device"
DRAFT = DEVICE / "v2-capabilities"
ORDER = ["headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"]
MOVES = {"motion", "idleMotion"}
MEDIA = {"camera": 1, "speaker": 2, "microphone": 3}
MUTED = {"motion", "idleMotion", "speaker", "microphone"}
COMMAND = {"device.motion": "motion", "device.capture": "camera", "device.play": "speaker", "device.listen": "microphone"}
GESTURES = {"nod", "shake"}
FROM_GATEWAY = {"scene", "sceneQuiet", "grant", "recover", "nod", "shake", "turn", "center", "capture", "view", "play", "listen", "revoke", "release", "control",
                "mediaWelcome"}
MARGIN, LEASE, LEDGER, WINDOW = 10, 6000, 256, 2000
TOUCH_GAP = 2000
BYTES_PER_MS, PREBUFFER, BUFFER, UNDERRUN = 32, 16000, 32000, 500
GUARDS = ["gestureEnds", "sequence", "session", "lease", "duplicate", "advertised", "faulted", "armed", "generation", "anchor", "ttl",
          "muted", "grant", "grantExpiry", "calibrated", "media", "busy", "draining", "revokeOnStop", "revokeOnGeneration",
          "revokeOnMute", "revokeOnDisconnect", "revokeOnFault", "revokeOnMediaLoss", "grantDeadline", "drainAcrossSessions",
          "pendingFault", "shortClip", "underrun", "overflow", "ledger", "touchLedger", "touchRate"]
STREAM_GUARDS = ["known", "ended", "discardBound", "bothEnds", "byteCount"]


def load(name):
    return json.loads((DRAFT / name).read_text(encoding="utf-8"))


def label(name):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"companion-fixture:{name}"))


class Closed(Exception):
    pass


class Device:
    """Deterministic device-side model. Every time is the local monotonic clock."""

    def __init__(self, advertised, calibrated=True, without=None):
        self.advertised, self.calibrated, self.without = advertised, calibrated, without
        self.faults, self.grants, self.sessions = {}, {}, 0
        self.camera_on, self.touched = False, None
        self.connect(0)

    def on(self, guard):
        return guard != self.without

    def connect(self, now):
        self.sessions += 1
        self.session, self.open = label(f"session{self.sessions}"), True
        self.incoming, self.outgoing, self.revision, self.generation = 1, 1, 0, 0
        self.armed, self.muted, self.anchor, self.sent = False, True, None, now
        self.ids, self.touches, self.ops, self.media, self.media_seq = set(), 0, {}, False, 0
        self.reported = False
        if self.on("revokeOnDisconnect"):
            self.grants = {}
        if not self.on("drainAcrossSessions"):
            self.camera_on = False

    @property
    def indicator(self):
        return self.camera_on or "microphone" in self.ops

    def frame(self, kind, **fields):
        self.outgoing += 1
        return {"v": 1, "type": kind, "sessionId": self.session, "seq": self.outgoing, **fields}

    def ack(self, request, capability, result, reason=None):
        extra = {"reason": reason} if reason else {}
        return self.frame("device.capabilityAck", commandId=request["id"], correlationId=request["correlationId"],
                          capability=capability, outputGeneration=request.get("outputGeneration", self.generation),
                          result=result, **extra)

    def end(self, capability, result, reason=None, count=0):
        op = self.ops.pop(capability)
        extra = {"reason": reason} if reason else {}
        return self.frame("device.capabilityEnd", commandId=op["id"], correlationId=op["correlationId"],
                          capability=capability, outputGeneration=op["outputGeneration"], result=result,
                          mediaBytes=count, **extra)

    def drop(self, capability, reason, pending):
        """Revoke one grant and finish its operation. A start that never happened gets its only ACK."""
        grant = self.grants.pop(capability, None)
        if not MEDIA.keys() & self.grants.keys():
            self.media = False
        if capability == "idleMotion" and grant and self.ops.get("motion", {}).get("grantId") == grant["id"] and self.on("gestureEnds"):
            capability = "motion"
        if capability not in self.ops:
            return []
        if self.ops[capability]["pending"]:
            return [self.ack(self.ops.pop(capability), capability, "rejected", pending)]
        return [self.end(capability, "failed" if reason == "mediaLost" else "canceled", reason)]

    def tick(self, now):
        if not self.open:
            raise Closed
        if self.on("lease") and now - self.sent >= LEASE:
            self.close()
        out = []
        for capability in ORDER:
            grant, op = self.grants.get(capability), self.ops.get(capability)
            if op and op["pending"] and now >= op["deadline"]:
                out.append(self.ack(self.ops.pop(capability), capability, "expired"))
            elif op and capability == "speaker" and not op["pending"]:
                out += self.playback(op, now)
            elif op and op.get("limit") is not None and now >= op["limit"]:
                out.append(self.end(capability, "completed"))
            if grant and now >= grant["expires"] and self.on("grantExpiry"):
                out += self.drop(capability, "grantExpired", "disabled")
        return out

    def close(self):
        self.open, self.ops = False, {}
        raise Closed

    def playback(self, op, now):
        """After the final chunk an empty buffer is completion, never underrun."""
        if op["received"] == op["total"]:
            return [self.end("speaker", "completed", count=op["total"])] if now >= op["empty"] else []
        if self.on("underrun") and op["gap"] + max(0, now - op["empty"]) >= UNDERRUN:
            return [self.end("speaker", "failed", "underrun", op["received"])]
        return []

    def audio(self, count, now):
        op = self.ops.get("speaker")
        if not op:
            return []
        op["received"] += count
        if op["pending"]:
            if op["received"] < (min(PREBUFFER, op["total"]) if self.on("shortClip") else PREBUFFER):
                return []
            op.update(pending=False, gap=0, empty=now + op["received"] // BYTES_PER_MS)
            return [self.ack(op, "speaker", "applied")]
        op["gap"] += max(0, now - op["empty"])
        op["empty"] = max(now, op["empty"]) + count // BYTES_PER_MS
        if self.on("overflow") and (op["empty"] - now) * BYTES_PER_MS > BUFFER:
            return [self.end("speaker", "failed", "overflow", op["received"])]
        return []

    def fault_frame(self, now):
        faults = {name: self.faults[name] for name in ORDER if name in self.faults}
        return self.frame("device.fault", faults=faults, uptimeMs=now)

    def count_touch(self):
        """LCD and head touches share one ledger; the Host closes on touch 257."""
        self.touches += 1
        if self.touches > LEDGER and self.on("touchLedger"):
            self.close()
        return label(f"touch{self.sessions}.{self.touches}")

    def heartbeat(self, now):
        out = self.tick(now)
        self.outgoing += 1
        self.anchor, self.sent = self.outgoing, now
        self.incoming += 1
        if not self.reported:
            self.reported = True
            out += [self.fault_frame(now)] if self.faults else []
        return out

    def control(self, value):
        if value["controlRevision"] != self.revision + 1 or value["outputGeneration"] < self.generation or \
                self.anchor is None:
            self.close()
        changed = value["outputGeneration"] != self.generation
        self.revision, self.generation = value["controlRevision"], value["outputGeneration"]
        self.armed, self.muted = value["armed"], value["muted"]
        out = [self.frame("device.ack", controlSeq=value["seq"], controlRevision=self.revision,
                          outputGeneration=self.generation, result="applied")]
        for capability in ORDER:
            if not self.armed and self.on("revokeOnStop"):
                out += self.drop(capability, "stop", "disarmed")
            elif self.armed and changed and self.on("revokeOnGeneration"):
                out += self.drop(capability, "generation", "staleGeneration")
            elif self.armed and self.muted and capability in MUTED and self.on("revokeOnMute"):
                out += self.drop(capability, "muted", "muted")
        return out

    def receive(self, frame, now):
        out = self.tick(now)
        if self.on("session") and frame["sessionId"] != self.session or \
                self.on("sequence") and frame["seq"] != self.incoming + 1:
            self.close()
        self.incoming += 1
        kind = frame["type"]
        if kind == "gateway.control":
            return out + self.control(frame)
        restrictive = kind in ("gateway.revoke", "device.release")
        request = frame if restrictive else frame["command"]
        capability = request.get("capability") or COMMAND.get(kind, "microphone")
        if self.on("duplicate") and request["id"] in self.ids:
            return out + [self.ack(request, capability, "duplicate")]
        if len(self.ids) == LEDGER and self.on("ledger"):
            self.close()
        self.ids.add(request["id"])
        if restrictive:
            return out + self.restrict(kind, request, capability)
        reason = self.refuse(kind, frame, capability, now)
        if reason:
            result = "expired" if reason == "expired" else "rejected"
            return out + [self.ack(request, capability, result, None if result == "expired" else reason)]
        return out + self.apply(kind, frame, capability, now)

    def restrict(self, kind, request, capability):
        if capability not in self.advertised and self.on("advertised"):
            return [self.ack(request, capability, "rejected", "unsupported")]
        if kind == "gateway.revoke":
            grant = self.grants.get(capability)
            out = [self.ack(request, capability, "applied")]
            return out + (self.drop(capability, "revoked", "disabled") if grant and grant["id"] == request["grantId"] else [])
        op = self.ops.get("microphone")
        if not op or op["id"] != request["targetId"]:
            return [self.ack(request, capability, "rejected", "notActive")]
        return [self.ack(request, capability, "applied"), self.end("microphone", "completed", count=640)]

    def refuse(self, kind, frame, capability, now):
        command, recover = frame["command"], kind == "gateway.recover"
        grant = self.grants.get(capability)
        idle = self.grants.get("idleMotion")
        if kind == "device.motion" and command["action"] in GESTURES and idle and idle["id"] == command["grantId"]:
            grant = idle
        occupied = capability in self.ops or (capability in MEDIA and kind in COMMAND and MEDIA.keys() & self.ops.keys())
        checks = [
            ("advertised", capability not in self.advertised, "unsupported"),
            ("faulted", capability in self.faults and not recover, "faulted"),
            ("armed", not self.armed and not recover, "disarmed"),
            ("generation", command["outputGeneration"] != self.generation, "staleGeneration"),
            ("anchor", frame["anchorSeq"] != self.anchor, "staleAnchor"),
            ("ttl", now >= self.sent + frame["remainingMs"] - MARGIN, "expired"),
            ("grantDeadline", kind == "gateway.grant" and now >= self.grant_deadline(frame), "expired"),
            ("muted", self.muted and capability in MUTED and not recover, "muted"),
            ("calibrated", capability in MOVES and not self.calibrated and not recover, "notCalibrated"),
            ("grant", kind in COMMAND and (not grant or grant["id"] != command["grantId"]), "disabled"),
            ("media", kind in COMMAND and capability in MEDIA and not self.media, "mediaUnavailable"),
            ("busy", occupied and not recover, "busy"),
            ("recover", recover and capability not in self.faults, "notFaulted"),
            ("draining", capability == "camera" and self.camera_on and "camera" not in self.ops, "busy"),
        ]
        return next((reason for guard, failed, reason in checks if failed and self.on(guard)), None)

    def grant_deadline(self, frame):
        return self.sent + frame["command"]["durationMs"] - (2000 - frame["remainingMs"]) - MARGIN

    def apply(self, kind, frame, capability, now):
        command = frame["command"]
        if kind == "gateway.recover":
            del self.faults[capability]
            return [self.ack(command, capability, "applied")]
        if kind == "gateway.grant":
            self.grants[capability] = {"id": command["id"], "expires": self.grant_deadline(frame)}
            return [self.ack(command, capability, "applied")]
        op = {key: command[key] for key in ("id", "correlationId", "outputGeneration", "grantId")}
        op.update(pending=kind in ("device.play", "device.capture"), deadline=self.sent + frame["remainingMs"] - MARGIN)
        if kind == "device.listen":
            op["limit"] = now + command["maxMs"]
        self.ops[capability] = op
        if kind == "device.capture":
            self.camera_on = True
            return []
        if kind == "device.play":
            op.update(total=command["totalBytes"], received=0)
            self.media_seq += 1
            return [{"v": 1, "type": "media.ready", "sessionId": self.session, "seq": self.media_seq, "commandId": op["id"]}]
        return [self.ack(command, capability, "applied")]

    def local(self, event, now, capability=None, count=0):
        if event == "cameraStopped":
            self.camera_on = False
            return self.tick(now) if self.open else []
        if event == "connect":
            self.connect(now)
            return []
        if event == "reboot":
            self.faults, self.grants, self.camera_on = {}, {}, False
        if event in ("disconnect", "reboot"):
            self.close()
        if event == "heartbeat":
            return self.heartbeat(now)
        out = self.tick(now)
        if event == "mediaOpen":
            if not MEDIA.keys() & self.grants.keys():
                raise ValueError("Media connection without a media grant")
            self.media, self.media_seq = True, 1
        elif event == "mediaLost":
            self.media = False
            for name in MEDIA:
                if self.on("revokeOnMediaLoss"):
                    out += self.drop(name, "mediaLost", "mediaUnavailable")
        elif event == "cameraReady":
            op = self.ops.get("camera")
            if op and op["pending"]:
                op["pending"] = False
                out.append(self.ack(op, "camera", "applied"))
        elif event == "audio":
            out += self.audio(count, now)
        elif event in ("moveDone", "mediaDone"):
            name = capability or "motion"
            expect(name != "camera" or not self.camera_on, "capture completed while the camera runs")
            out.append(self.end(name, "completed", count=153600 if name == "camera" else 0))
        elif event == "fault":
            if capability in self.ops:
                if self.ops[capability]["pending"] and self.on("pendingFault"):
                    out.append(self.ack(self.ops.pop(capability), capability, "rejected", "faulted"))
                else:
                    out.append(self.end(capability, "failed", "hardware"))
            if self.on("revokeOnFault"):
                self.grants.pop(capability, None)
            self.faults[capability] = "hardware"
            out.append(self.fault_frame(now))
        elif event == "touch":
            grant = self.grants.get("headTouch")
            recent = self.touched is not None and now - self.touched < TOUCH_GAP and self.on("touchRate")
            if grant and not recent:
                self.touched = now
                out.append(self.frame("device.headTouch", eventId=self.count_touch(), grantId=grant["id"], zone=2,
                                      heldMs=180, uptimeMs=now))
        elif event == "lcdTouch":
            out.append(self.frame("device.touch", eventId=self.count_touch(), surface="lcd", gesture="tap", uptimeMs=now))
        elif event != "tick":
            raise ValueError(f"Unknown local event {event}")
        return out


def brief(frame):
    kind = frame["type"]
    if kind == "device.ack":
        return "control"
    if kind == "media.ready":
        return f"ready:{frame['seq']}"
    if kind in ("device.touch", "device.headTouch"):
        return kind.split(".")[1]
    if kind == "device.fault":
        return "fault:" + ",".join(f"{name}={reason}" for name, reason in frame["faults"].items())
    prefix = "end:" if kind == "device.capabilityEnd" else ""
    return prefix + ":".join(filter(None, [frame.get("result"), frame.get("reason")]))


def assign(frame, path, value):
    *parents, key = path.split(".")
    for parent in parents:
        frame = frame[parent]
    if value == {"$remove": True}:
        del frame[key]
    else:
        frame[key] = value


def run(scenario, frames, check, without=None):
    """Return the first mismatch or None."""
    device = Device(scenario.get("capabilities", ORDER), scenario.get("calibrated", True), without)
    generation = revision = 0
    steps = [dict(step, at=step["at"] + n) for step in scenario["steps"] for n in range(step.get("repeat", 1))]
    for number, step in enumerate(steps, 1):
        try:
            if "local" in step:
                if step["local"] == "connect":
                    revision = 0
                out = device.local(step["local"], step["at"], step.get("capability"), step.get("bytes", 0))
            else:
                send = step["send"]
                control = send in ("arm", "stop", "mute")
                frame = deepcopy(frames["control" if control else send])
                body = frame.get("command", frame)
                frame.update(sessionId=device.session, seq=device.incoming + 1)
                if control:
                    generation = step.get("generation", generation + (send == "stop"))
                    revision += 1
                    frame.update(controlRevision=revision, outputGeneration=generation, armed=send != "stop",
                                 stopped=send == "stop", muted=send != "arm")
                else:
                    body.update(id=label(step.get("id", f"{scenario['name']}.{number}")), correlationId=label("correlation"))
                    for source, target in (("grant", "grantId"), ("target", "targetId")):
                        if source in step:
                            body[target] = label(step[source])
                    if "capability" in step:
                        body["capability"] = step["capability"]
                    if "duration" in step:
                        body["durationMs"] = step["duration"]
                    if "command" in frame:
                        frame["anchorSeq"], body["outputGeneration"] = device.anchor or 1, generation
                for path, value in step.get("set", {}).items():
                    assign(frame, path, value)
                check(frame)
                out = device.receive(frame, step["at"])
            for frame in out:
                check(frame)
            actual = [brief(frame) for frame in out]
        except Closed:
            actual = ["closed"]
        if step.get("indicator", device.indicator) != device.indicator:
            return f"{scenario['name']} step {number}: indicator {device.indicator}"
        if actual != step["expect"]:
            return f"{scenario['name']} step {number}: expected {step['expect']}, got {actual}"
    return None


class HostGate:
    """Design model of Host duties. It is not evidence about the Host."""

    def __init__(self, session, advertised):
        self.session, self.advertised, self.armed, self.open = session, advertised, False, True
        self.pending, self.active, self.uncertain, self.revoking, self.running = {}, {}, {}, {}, {}
        self.sent, self.stop_requested = 0, False

    def request(self, origin, session, capability, now=0):
        if origin != "operator" or not self.open or session != self.session or not self.armed or \
                capability not in self.advertised or capability in self.pending or capability in self.uncertain:
            return None
        self.sent += 1
        self.pending[capability] = (label(f"host{self.sent}"), now)
        return self.pending[capability][0]

    def ack(self, session, capability, command, result):
        if session != self.session or self.pending.get(capability, (None,))[0] != command:
            return False
        del self.pending[capability]
        if result == "applied":
            self.active[capability] = command
        return True

    def revoke(self, capability, now):
        self.revoking[capability] = now

    def revoke_ack(self, capability):
        if self.revoking.pop(capability, None) is not None:
            self.uncertain.pop(capability, None)
            self.active.pop(capability, None)

    def started(self, command, now, longest):
        self.running[command] = now + longest + WINDOW

    def ended(self, command):
        self.running.pop(command, None)

    def tick(self, now):
        for capability, (command, at) in list(self.pending.items()):
            if now - at >= WINDOW:
                del self.pending[capability]
                self.uncertain[capability] = command
                self.revoke(capability, now)
        if any(now - at >= WINDOW for at in self.revoking.values()):
            self.open = self.armed = False
        if any(now >= deadline for deadline in self.running.values()):
            self.stop()

    def stop(self):
        self.stop_requested, self.armed = True, False
        self.pending.clear()
        self.active.clear()
        self.running.clear()


def verify_host_gate():
    gate = HostGate("s1", ORDER[:2])
    expect(gate.request("operator", "s1", "camera") is None, "grant while disarmed")
    gate.armed = True
    for origin in ("touch", "headTouch", "model", "startup", "reconnect", "ack", "simulator"):
        expect(gate.request(origin, "s1", "camera") is None, f"grant from {origin}")
    expect(gate.request("operator", "s0", "camera") is None, "grant for another session")
    expect(gate.request("operator", "s1", "motion") is None, "grant for unadvertised capability")
    first = gate.request("operator", "s1", "camera")
    expect(first and gate.request("operator", "s1", "camera") is None, "second grant while pending")
    gate.tick(1999)
    expect("camera" in gate.pending, "early timeout")
    gate.tick(2000)
    expect(not gate.ack("s1", "camera", first, "applied") and not gate.active, "late ACK")
    gate.tick(3999)
    expect(gate.open and gate.request("operator", "s1", "camera") is None and gate.sent == 1, "resend while uncertain")
    gate.revoke_ack("camera")
    second = gate.request("operator", "s1", "camera", 3999)
    expect(second != first and gate.ack("s1", "camera", second, "applied"), "fresh grant after revoke ACK")
    gate.started("c1", 4000, 5000)
    gate.ended("c1")
    gate.started("c2", 4000, 5000)
    gate.tick(10999)
    expect(not gate.stop_requested, "early End timeout")
    gate.tick(11000)
    expect(gate.stop_requested and gate.request("operator", "s1", "camera") is None, "missing End")
    gate = HostGate("s1", ORDER)
    gate.revoke("camera", 0)
    gate.tick(2000)
    expect(not gate.open, "missing revoke ACK")


class Streams:
    """Receiver of one media connection. The same rules hold on device and Host."""

    def __init__(self, without=None):
        self.streams, self.without = {}, without

    def on(self, guard):
        return guard != self.without

    def open(self, name, capability, total):
        self.streams[name] = {"capability": capability, "total": total, "index": 0, "received": 0,
                              "final": False, "ended": None, "due": None, "count": None}

    def chunk(self, name, index, length, final, now):
        stream = self.streams.get(name)
        if not stream:
            return "close" if self.on("known") else "discard"
        ended = stream["ended"]
        if stream["final"] or ended is not None and self.on("discardBound") and now - ended >= WINDOW:
            return "close"
        header = bytes([1, MEDIA[stream["capability"]], final, 0]) + index.to_bytes(4, "big") + uuid.UUID(label(name)).bytes
        result = media_chunk(header, length, stream["capability"], stream["index"], stream["received"], stream["total"],
                             label(name))
        if result == "error":
            return "close"
        stream.update(index=index + 1, received=stream["received"] + length, final=result == "final")
        if ended is not None and self.on("ended"):
            return "discard"
        return self.settle(stream) if result == "final" and stream["count"] is not None else result

    def settle(self, stream):
        return "done" if stream["count"] == stream["received"] or not self.on("byteCount") else "failed"

    def completed(self, name, count, now):
        stream = self.streams[name]
        stream.update(count=count, due=now + WINDOW)
        return self.settle(stream) if stream["final"] or not self.on("bothEnds") else "waiting"

    def run(self, steps):
        for at, action, name, *rest in steps:
            if action == "open":
                self.open(name, *rest)
            elif action == "end":
                self.streams[name]["ended"] = at
            else:
                *rest, wanted = rest
                if action == "chunk":
                    actual = self.chunk(name, *rest, at)
                elif action == "completed":
                    actual = self.completed(name, *rest, at)
                else:
                    actual = "failed" if at >= self.streams[name]["due"] else "waiting"
                if actual != wanted:
                    return f"{action} at {at}: expected {wanted}, got {actual}"
        return None


class Sender:
    """Four-slot DevicePipe send ring behind a bounded capability outbox."""
    SLOTS, OUTBOX = 4, 16

    def __init__(self, gated=True):
        self.ring, self.outbox, self.gated = [], [], gated

    def step(self, direct=(), queued=()):
        self.ring += direct
        self.outbox += queued
        while self.outbox and (not self.ring or not self.gated):
            self.ring.append(self.outbox.pop(0))
        return len(self.ring) <= self.SLOTS and len(self.outbox) <= self.OUTBOX


def verify_sender():
    # Host limit: one unanswered request and one revoke/release per capability.
    most = [f"ack{n}" for n in range(12)] + ["end1", "end2", "fault", "touch"]
    for gated in (True, False):
        sender = Sender(gated)
        # One capability frame is already in the ring when the worker stalls.
        fits = sender.step(queued=["touch"]) and sender.step(["displayAck"], most[:-1])
        fits = fits and sender.step(["controlAck", "heartbeat"])
        expect(fits == gated, "send ring reservation")
        if gated:
            order = []
            while sender.ring or sender.outbox:
                order.append(sender.ring.pop(0))
                expect(sender.step(), "send ring drain")
            expect(order[1:4] == ["displayAck", "controlAck", "heartbeat"] and order[4:] == most[:-1], "send order")
    expect(not Sender(False).step(["controlAck", "heartbeat"], ["end1", "end2", "fault"]), "Stop burst without outbox")
    expect(not Sender(False).step(queued=["fault"] * 5), "one fault frame per capability")


def hello_ordered(capabilities):
    optional = capabilities[2:]
    return capabilities[:2] == ["lcd", "lcdTouch"] and optional == [name for name in ORDER if name in optional]


def media_bound(frame, wanted):
    return all(frame[key] == wanted[key] for key in ("sessionId", "deviceId", "bootId", "grantId", "contractHash"))


def expect(condition, message):
    if not condition:
        raise ValueError(f"Model failure: {message}")


def media_chunk(header, length, capability, index, received, total, command):
    """Return ok, final or error for one binary message."""
    if len(header) != 24 or header[0] != 1 or header[1] != MEDIA[capability] or header[2] > 1 or header[3]:
        return "error"
    limit = 4072 if capability == "camera" else 1280
    if not 0 < length <= limit or length % 2 or int.from_bytes(header[4:8], "big") != index or \
            header[8:] != uuid.UUID(command).bytes or received + length > total:
        return "error"
    final, full = header[2] == 1, received + length == total
    if capability == "microphone":
        return "error" if full and not final else "final" if final else "ok"
    return "error" if final != full else "final" if final else "ok"


def gateway_shape(value, counter):
    """Bounds of firmware DeviceJson: no arrays, short ASCII strings and few tokens."""
    counter[0] += 1
    if isinstance(value, dict):
        for key, child in value.items():
            gateway_shape(key, counter)
            gateway_shape(child, counter)
    elif isinstance(value, str):
        expect(value.isascii() and len(value) <= 80, "gateway string bound")
    else:
        expect(isinstance(value, int) and value >= 0, "gateway value kind")
    return counter[0]


def validators():
    paths = [DRAFT / "message.schema.json", DRAFT / "media.schema.json", DEVICE / "v1/message.schema.json",
             DEVICE / "v1/display.schema.json", DEVICE / "v1-expressions-long/expression.schema.json",
             ROOT / "contracts/v1/reaction-command.schema.json"]
    schemas = []
    for path in paths:
        schema = json.loads(path.read_text(encoding="utf-8"))
        schema["$id"] = path.resolve().as_uri()
        Draft202012Validator.check_schema(schema)
        schemas.append(schema)
    registry = Registry().with_resources((s["$id"], Resource.from_contents(s)) for s in schemas)
    return [Draft202012Validator(s, registry=registry, format_checker=FormatChecker()) for s in schemas[:2]]


def verify_schemas(frames, cases):
    control, media = validators()
    strict = importlib.import_module("verify-h2-session").strict_json

    def check(frame):
        raw = json.dumps(frame, separators=(",", ":"))
        strict(raw, media if frame["type"].startswith("media.") else control)
        if frame["type"].startswith(("device.capabilityAck", "device.capabilityEnd", "device.fault", "device.headTouch", "device.state")):
            expect(len(raw) <= 512, "firmware send slot")

    for name, frame in frames.items():
        check(frame)
        raw = json.dumps(frame, separators=(",", ":"))
        if name in FROM_GATEWAY:
            expect(gateway_shape(frame, [0]) <= 64, "gateway token bound")
        else:
            expect(len(raw) <= 512, f"firmware send slot: {name}")
    long = importlib.import_module("verify-h2-session").load("session.example.json")
    for frame in long[1:]:
        check(frame)
    for name, path, value in cases["invalid"]:
        frame = deepcopy(frames[name])
        assign(frame, path, value)
        try:
            check(frame)
        except ValidationError:
            continue
        raise ValueError(f"Accepted invalid: {name}/{path}={value}")
    return check


def candidate_revision(write):
    entries = [f"{hashlib.sha256((DRAFT / name).read_bytes()).hexdigest()}  {name}"
               for name in ("BASE.sha256", "message.schema.json", "media.schema.json", "WIRE.md")]
    revision = hashlib.sha256(("\n".join(entries) + "\n").encode("ascii")).hexdigest()
    path, text = DRAFT / "REVISION.sha256", "\n".join([revision, *entries]) + "\n"
    if write:
        path.write_text(text, encoding="ascii", newline="\n")
    elif path.read_text(encoding="ascii") != text:
        raise ValueError("Candidate revision drift, review and rerun with --write-revision")
    return revision


def main():
    revision = candidate_revision("--write-revision" in sys.argv[1:])
    base = (DEVICE / "v1-expressions-long/REVISION.sha256").read_text(encoding="ascii").splitlines()[0]
    if (DRAFT / "BASE.sha256").read_text(encoding="ascii").strip() != base:
        raise ValueError("Base revision drift")
    frames, cases, scenarios = load("frames.json"), load("cases.json"), load("scenarios.json")
    for name in ("hello", "helloInert", "helloStage2"):
        expect(hello_ordered(frames[name]["capabilities"]), "canonical capability order")
    check = verify_schemas(frames, cases) if Draft202012Validator else lambda frame: None

    for scenario in scenarios:
        problem = run(scenario, frames, check)
        if problem:
            raise ValueError(problem)
    for guard in GUARDS:
        if not any(run(scenario, frames, lambda frame: None, guard) for scenario in scenarios):
            raise ValueError(f"No scenario detects a missing rule: {guard}")
    command = frames["capture"]["command"]["id"]
    for name, header, length, capability, index, received, total, expected in cases["media"]:
        if media_chunk(bytes.fromhex(header), length, capability, index, received, total, command) != expected:
            raise ValueError(f"Media case: {name}")
    for capabilities in cases["helloOrder"]:
        check(dict(frames["hello"], capabilities=capabilities))
        expect(not hello_ordered(capabilities), f"hello order {capabilities}")
    expect(media_bound(frames["mediaWelcome"], frames["mediaHello"]), "media binding")
    for name, field, value in cases["mediaBinding"]:
        frame = dict(frames[name], **{field: value})
        check(frame)
        expect(not media_bound(frame, frames["mediaHello"]), f"media binding {name}/{field}")
    for name, steps in cases["streams"].items():
        problem = Streams().run(steps)
        expect(not problem, f"{name}: {problem}")
    for guard in STREAM_GUARDS:
        expect(any(Streams(guard).run(steps) for steps in cases["streams"].values()), f"unchecked stream rule {guard}")
    verify_sender()
    verify_host_gate()
    print(f"PASS draft model: {len(scenarios)} scenarios, {len(GUARDS) + len(STREAM_GUARDS)} removed-rule checks, "
          f"{len(cases['media'])} media headers, {len(cases['streams'])} media streams, "
          f"{len(cases['helloOrder'])} hello orders, {len(cases['mediaBinding'])} media bindings, send ring")
    print("PASS design model of Host duties (not Host evidence)")
    if not Draft202012Validator:
        print("NOT RUN: schema checks need jsonschema 4.26.0")
        return 2
    print(f"PASS draft schemas: {len(frames)} valid frames, {len(cases['invalid'])} invalid mutations, "
          f"base {base[:12]}, candidate {revision[:12]} (not frozen)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
