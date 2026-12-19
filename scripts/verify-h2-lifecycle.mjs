// Test model only. No transport, wall clock, device control or application reducer.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const fixture = new URL("../contracts/device/v1/display.example.json", import.meta.url);
const [message, ack] = JSON.parse(readFileSync(fixture, "utf8"));

class DisplayModel {
    session = null;
    stopped = true;
    muted = true;
    armed = false;
    generation = 0;
    seq = 0;
    lease = 0;
    pending = null;
    visible = null;

    disconnect() {
        this.session = this.visible = this.pending = null;
        this.armed = false;
        this.muted = this.stopped = true;
    }

    welcome(session, authenticated, now) {
        this.disconnect();
        if (!authenticated) return;
        this.session = session;
        this.seq = 1;
        this.generation = 0;
        this.lease = now + 6000;
    }

    tick(now) {
        if (now >= this.lease) this.disconnect();
        if (this.visible && now >= this.visible.deadline) this.visible = null;
    }

    admit(session, seq, now) {
        this.tick(now);
        if (!this.session || session !== this.session || seq <= this.seq) return false;
        if (seq !== this.seq + 1 || seq > 0xffffffff) {
            this.disconnect();
            return false;
        }
        this.seq = seq;
        return true;
    }

    control(session, seq, action, generation, now) {
        if (!this.admit(session, seq, now)) return;
        if (generation < this.generation || !["stop", "arm", "mute", "unmute"].includes(action)) {
            this.disconnect();
            return;
        }
        if (generation !== this.generation || action === "stop") {
            this.pending = this.visible = null;
        }
        this.generation = generation;
        if (action === "stop") {
            this.stopped = true;
            this.armed = false;
        }
        if (action === "arm") {
            this.stopped = false;
            this.armed = true;
        }
        if (action === "mute" || action === "unmute") this.muted = action === "mute";
    }

    receive(frame, now, deadline) {
        if (!this.admit(frame.sessionId, frame.seq, now)) return false;
        if (!this.armed || this.stopped || this.pending || !Number.isFinite(deadline) ||
            deadline <= now || deadline - now > frame.command.ttlMs ||
            frame.command.outputGeneration !== this.generation) return false;
        this.pending = { command: frame.command, deadline };
        return true;
    }

    render(now) {
        this.tick(now);
        const item = this.pending;
        this.pending = null;
        if (!item || !this.armed || this.stopped || item.command.outputGeneration !== this.generation) return null;
        if (now >= item.deadline) return "expired";
        this.visible = item;
        return "applied";
    }
}

function trial() {
    const model = new DisplayModel();
    model.welcome(message.sessionId, true, 0);
    model.control(message.sessionId, 2, "arm", 0, 0);
    return model;
}

test("untrusted welcome and disarmed sessions cannot display", () => {
    for (const trusted of [false, true]) {
        const model = new DisplayModel();
        model.welcome(message.sessionId, trusted, 0);
        assert.equal(model.receive({ ...message, seq: 2 }, 10, 2000), false);
    }
});
test("receipt is not an applied ACK, and original TTL wins", () => {
    const model = trial();
    assert.ok(model.receive(message, 1850, 2000));
    assert.equal(model.visible, null);
    assert.equal(model.render(2000), "expired");
    assert.equal(model.visible, null);
    for (const deadline of [NaN, Infinity, 1999, 4001]) {
        assert.equal(trial().receive(message, 2000, deadline), false);
    }
});
test("Stop preempts pending and visible output, old generation remains invalid", () => {
    for (const rendered of [true, false]) {
        const model = trial();
        model.receive(message, 10, 2000);
        if (rendered) assert.equal(model.render(20), ack.result);
        model.control(message.sessionId, 4, "stop", 1, 30);
        assert.equal(model.visible, null);
        model.control(message.sessionId, 2, "arm", 0, 40);
        assert.equal(model.armed, false);
        model.control(message.sessionId, 5, "arm", 2, 50);
        assert.equal(model.render(60), null);
        assert.equal(model.receive({ ...message, seq: 6 }, 70, 2000), false);
    }
});
test("Mute preserves display, Stop and rearm do not unmute", () => {
    const model = trial();
    model.receive(message, 1, 2000);
    model.control(message.sessionId, 4, "mute", 0, 2);
    assert.equal(model.render(3), "applied");
    model.control(message.sessionId, 5, "stop", 1, 4);
    model.control(message.sessionId, 6, "arm", 2, 5);
    assert.ok(model.muted);
});
test("session loss, new host and delayed frames cannot replay", () => {
    const model = trial();
    model.receive(message, 10, 2000);
    model.tick(6000);
    assert.equal(model.session, null);
    model.welcome("other", true, 6010);
    model.control("other", 2, "arm", 0, 6020);
    assert.equal(model.render(6030), null);
    assert.equal(model.receive(message, 6040, 7000), false);
    assert.equal(model.session, "other");
});
test("bounded work and ordered delivery", () => {
    const model = trial();
    assert.ok(model.receive(message, 10, 2000));
    assert.equal(model.receive(message, 11, 2000), false);
    assert.equal(model.receive({ ...message, seq: 4 }, 12, 2000), false);
    assert.equal(model.receive({ ...message, seq: 6 }, 13, 2000), false);
    assert.equal(model.session, null);
    assert.equal(model.pending, null);
});
