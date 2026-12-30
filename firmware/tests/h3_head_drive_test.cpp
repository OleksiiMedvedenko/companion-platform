// The protected head move against a fake head with faults. Proves the rules, not the hardware.
#include "../h3-review/HeadDrive.hpp"
#include "../h3-stable/HubMove.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <functional>
using namespace koko::h3;

struct Head final : HeadIo {
    struct Axis { double raw; int goal = -1; bool torque = false, blocked = false, silent = false; double stick = 0; int load = 50, celsius = 30, decivolts = 60, error = 0; };
    Axis axis[2]{{460 + 3.2}, {620 + 48}}; // about 1 and 15 degrees
    bool powered = false, open = false, stuck = false, broken = false;
    int busy = 0, powerOns = 0, highest = 0;
    std::uint32_t offAt = 0, onAt = 0, now = 0;
    std::uint32_t wake = 840; // as measured in 4.7a
    bool deaf(const Axis& a) const { return !powered || a.silent || now - onAt < wake; }
    static int at(Servo servo) { return servo == Servo::yaw ? 0 : 1; }
    PowerResult power(bool on) noexcept override {
        if (busy > 0) { --busy; return PowerResult::busy; }
        if (on && broken) return PowerResult::failed;
        if (!on && stuck) return PowerResult::failed;
        if (on) { ++powerOns; onAt = now; }
        else if (powered) offAt = now;
        powered = on;
        if (!on) for (auto& a : axis) { a.torque = false; a.goal = -1; }
        return PowerResult::ok;
    }
    void line(bool on) noexcept override { assert(on == powered || stuck); open = on; }
    bool limp(Servo servo) noexcept override { return torque(servo, false); }
    bool hold(Servo servo) noexcept override { return torque(servo, true); }
    bool torque(Servo servo, bool on) noexcept {
        auto& a = axis[at(servo)];
        if (!open || deaf(a)) return false;
        if (on && !a.torque) assert(a.goal >= 0 && a.goal - a.raw < 1.1 && a.raw - a.goal < 1.1); // never a jump
        a.torque = on;
        return true;
    }
    bool goal(Servo servo, int raw, std::uint16_t) noexcept override {
        auto& a = axis[at(servo)];
        assert(servo_raw(servo, servo == Servo::yaw ? -700 : -20) <= raw && raw <= servo_raw(servo, servo == Servo::yaw ? 700 : 600));
        if (deaf(a)) return false;
        a.goal = raw;
        return true;
    }
    bool ask(Servo servo, ServoFeedback& out) noexcept override {
        const auto& a = axis[at(servo)];
        if (deaf(a)) return false;
        if (now - onAt < wake + 60) { out = {}; return true; } // zeros at first, as seen in 4.7b
        out = {static_cast<int>(a.raw), a.load, 0, static_cast<std::uint8_t>(a.decivolts), static_cast<std::uint8_t>(a.celsius), static_cast<std::uint8_t>(a.error), false};
        return true;
    }
    void pass() { for (auto& a : axis) if (powered && a.torque && !a.blocked && a.goal >= 0 && std::abs(a.goal - a.raw) > a.stick) a.raw += (a.goal - a.raw) * .7; }
    bool force() const { return powered && (axis[0].torque || axis[1].torque); }
};

struct Bench {
    explicit Bench(HeadLimits limits = {}) : control(head, dog, limits) {}
    Head head; HeadWatchdog dog; HeadDrive control;
    std::uint32_t now = UINT32_MAX - 300; // the counter wraps during the move
    void step(bool allowed = true) {
        head.now = now += 20;
        head.pass();
        control.step(now, allowed);
        dog.serve(now, head);
    }
    // Runs until idle and returns the time it took.
    std::uint32_t run(const std::function<void(std::uint32_t)>& change = {}) {
        const auto begin = now;
        while (control.busy()) {
            if (change) change(now - begin);
            step();
            assert(now - begin < 5000); // the contract bound of one move
        }
        assert(!head.powered);
        return now - begin;
    }
    bool begin(HeadPose target) { return control.begin(now, target); }
};

// A fault during a move: power off within the given time, latched, no new move until recover.
static void faulted(HeadFault expected, std::uint32_t within, const std::function<void(Head&)>& damage, const std::function<void(Head&)>& repair) {
    Bench b;
    std::uint32_t since = 0;
    assert(b.begin({150, 200}));
    b.run([&](std::uint32_t t) { if (t >= 1500 && !since) { since = b.now; damage(b.head); } });
    assert(b.control.fault() == expected && !b.control.completed() && b.head.offAt - since <= within);
    assert(!b.begin({0, 150}) && !b.control.busy());
    repair(b.head);
    assert(b.control.recover() && b.begin({0, 150}));
    b.run();
    assert(b.control.completed());
}

int main() {
    { // Moves one after another, power only during a move.
        Bench b;
        for (const HeadPose target : {HeadPose{150, 150}, {-150, 150}, {0, 250}, {9000, 9000}, {0, 150}}) {
            assert(b.begin(target) && !b.begin(target));
            b.run();
            const auto want = HeadLimits{}.clamp(target), got = b.control.pose();
            assert(b.control.completed() && std::abs(got.yaw - want.yaw) <= 20 && std::abs(got.pitch - want.pitch) <= 20);
        }
        assert(b.head.powerOns == 5);
        for (int i = 0; i < 50; ++i) b.step();
        assert(!b.head.powered && b.head.powerOns == 5);
    }
    // Stop, lost PC or a lost permission at any moment: no force after that same step, no fault, a new move works.
    for (int at = 0; at < 170; ++at) {
        Bench b;
        assert(b.begin({150, 200}));
        for (int i = 0; i < at; ++i) b.step();
        const bool was = b.control.busy();
        b.step(false);
        assert(!b.head.powered && !b.control.busy() && b.control.fault() == HeadFault::none && (!was || !b.control.completed()));
        for (int i = 0; i < 20; ++i) b.step();
        assert(!b.head.powered && b.begin({-100, 100}));
        b.run();
        assert(b.control.completed());
    }
    const auto axis = [](int i, auto change) { return [=](Head& h) { change(h.axis[i]); }; };
    for (int i = 0; i < 2; ++i) {
        faulted(HeadFault::heat, 20, axis(i, [](auto& a) { a.celsius = 55; }), axis(i, [](auto& a) { a.celsius = 40; }));
        faulted(HeadFault::servo, 20, axis(i, [](auto& a) { a.error = 0x20; }), axis(i, [](auto& a) { a.error = 0; }));
        faulted(HeadFault::voltage, 60, axis(i, [](auto& a) { a.decivolts = 40; }), axis(i, [](auto& a) { a.decivolts = 60; }));
        faulted(HeadFault::voltage, 60, axis(i, [](auto& a) { a.decivolts = 95; }), axis(i, [](auto& a) { a.decivolts = 60; }));
        faulted(HeadFault::load, 60, axis(i, [](auto& a) { a.load = -700; }), axis(i, [](auto& a) { a.load = 50; }));
        faulted(HeadFault::silent, 60, axis(i, [](auto& a) { a.silent = true; }), axis(i, [](auto& a) { a.silent = false; }));
    }
    // Blocked by a hand: stops after a few degrees of difference.
    faulted(HeadFault::stall, 500, axis(0, [](auto& a) { a.blocked = true; }), axis(0, [](auto& a) { a.blocked = false; }));
    // Pushed far outside the range by force.
    faulted(HeadFault::range, 20, axis(0, [](auto& a) { a.raw = 560; a.blocked = true; }), axis(0, [](auto& a) { a.raw = 460; a.blocked = false; }));
    { // Blocked just before the target, below the lag limit: a time limit ends it.
        Bench b;
        assert(b.begin({60, 150}));
        b.head.axis[0].blocked = true;
        const auto took = b.run();
        assert(b.control.fault() == HeadFault::stall && took < 2500);
    }
    { // One bad reading is noise.
        Bench b;
        assert(b.begin({150, 200}));
        b.run([&](std::uint32_t t) { b.head.axis[0].silent = t == 1500; b.head.axis[1].load = t == 1700 ? 900 : 50; });
        assert(b.control.completed());
    }
    // Bad state before the move: motors never get torque.
    const std::pair<HeadFault, std::function<void(Head&)>> before[] = {
        {HeadFault::range, [](Head& h) { h.axis[1].raw = 625; }}, {HeadFault::range, [](Head& h) { h.axis[0].raw = 540; }},
        {HeadFault::heat, [](Head& h) { h.axis[1].celsius = 50; }}, {HeadFault::voltage, [](Head& h) { h.axis[0].decivolts = 44; }},
        {HeadFault::servo, [](Head& h) { h.axis[0].error = 1; }}, {HeadFault::silent, [](Head& h) { h.axis[1].silent = true; }},
        {HeadFault::power, [](Head& h) { h.broken = true; }}};
    for (const auto& [fault, damage] : before) {
        Bench b; damage(b.head);
        assert(b.begin({0, 150}));
        while (b.control.busy()) { b.step(); assert(!b.head.force()); }
        assert(b.control.fault() == fault && !b.head.powered);
    }
    { // A bus in use by the camera drops the move without a fault.
        Bench b; b.head.busy = 1000;
        assert(b.begin({0, 150}));
        for (int i = 0; i < 26; ++i) b.step();
        assert(!b.control.busy() && b.control.fault() == HeadFault::none && !b.control.completed() && b.head.powerOns == 0);
    }
    { // Power that does not go off: torque is off at once, retried for ever, reported, no recover meanwhile.
        Bench b;
        assert(b.begin({150, 200}));
        for (int i = 0; i < 70; ++i) b.step();
        assert(b.head.force());
        b.head.stuck = true;
        b.step(false);
        assert(!b.head.force() && b.control.busy());
        for (int i = 0; i < 100; ++i) b.step(false);
        assert(b.control.fault() == HeadFault::powerStuck && b.control.busy() && !b.control.recover());
        b.head.stuck = false; b.step();
        assert(!b.head.powered && !b.control.busy() && b.control.fault() == HeadFault::powerStuck && b.control.recover());
    }
    { // The motion task hangs: the other task switches off alone, and a late return moves nothing.
        Bench b;
        assert(b.begin({150, 200}));
        for (int i = 0; i < 70; ++i) b.step();
        assert(b.head.force());
        const auto hung = b.now;
        while (b.head.powered) { b.head.now = b.now += 20; b.dog.serve(b.now, b.head); assert(b.now - hung <= 280); }
        const auto ons = b.head.powerOns;
        assert(b.dog.tripped() && !b.dog.clear());
        b.step();
        assert(b.control.fault() == HeadFault::late && !b.head.powered && !b.control.busy() && b.head.powerOns == ons && !b.begin({0, 150}));
        assert(b.control.recover() && !b.dog.tripped() && b.begin({0, 150}));
        b.run();
        assert(b.control.completed());
    }
    { // A shorter pause than the watchdog limit also ends the move, without a jump.
        Bench b;
        assert(b.begin({150, 200}));
        for (int i = 0; i < 70; ++i) b.step();
        b.now += 100; b.step();
        assert(b.control.fault() == HeadFault::late && !b.head.powered);
    }
    { // The speeds of the trial: about the planned time, close to the target, blocked by a hand at once.
        for (const auto& [speed, longest] : {std::pair{100, 6000u}, {200, 4000u}, {350, 3100u}}) {
            Head head; HeadWatchdog dog; HeadDrive drive{head, dog, {150, 50, 250, 200}};
            std::uint32_t now = 0;
            const auto move = [&](int yaw, double block) {
                const auto begun = now; const bool ok = drive.begin(now, {yaw, 0}, true, speed); assert(ok);
                std::uint32_t since = 0;
                while (drive.busy()) {
                    head.now = now += 20;
                    if (!since && std::abs(head.axis[0].raw - 460) < block && head.force()) { since = now; head.axis[0].blocked = true; }
                    head.pass(); drive.step(now, true);
                }
                return now - (since ? since : begun);
            };
            assert(move(100, 0) < longest && drive.completed());
            assert(move(-100, 0) < longest && drive.completed() && std::abs(drive.pose().yaw + 100) <= 6);
            assert(move(100, 10) < 900 && drive.fault() == HeadFault::stall && !head.powered);
        }
    }
    { // Friction that keeps the servo a little short is not a fault, but gets time to settle.
        Bench b; b.head.axis[0].stick = 3;
        assert(b.begin({-100, 150}));
        b.run();
        assert(b.control.completed() && std::abs(b.control.pose().yaw + 100) > 5);
    }
    { // Seen on the robot after 114 moves: 2.6 degrees short.
        Bench b; b.head.axis[0].stick = 9;
        assert(b.begin({-36, 150}));
        b.run();
        assert(b.control.completed() && std::abs(b.control.pose().yaw + 36) > 20);
    }
    { // Under a hand: from where the head is, and any resistance ends it without a fault.
        Bench b;
        const auto lift = [&] { b.head.axis[1].raw = 668; const bool ok = b.control.begin(b.now, {0, 70}, false, 120, true); assert(ok); };
        lift(); b.run();
        assert(b.control.completed() && std::abs(b.control.pose().pitch - 220) <= 10 && std::abs(b.control.pose().yaw - 10) <= 5);
        lift();
        const auto held = b.run([&](std::uint32_t) { b.head.axis[1].blocked = b.head.axis[1].torque; });
        assert(!b.control.completed() && b.control.fault() == HeadFault::none && held < 2600);
        b.head.axis[1].blocked = false;
        lift();
        const auto pushed = b.run([&](std::uint32_t) { b.head.axis[1].load = b.head.axis[1].torque ? -320 : 50; });
        assert(!b.control.completed() && b.control.fault() == HeadFault::none && pushed < 1500);
        b.head.axis[1].load = 50;
        lift();
        b.run([&](std::uint32_t t) { b.head.axis[1].celsius = t > 1200 ? 55 : 30; });
        assert(b.control.fault() == HeadFault::heat); // a real defect stays one
    }
    { // Yes and no: visible from every position, inside the five seconds of the contract, back where it began.
        using koko::device::HeadAction;
        for (const auto action : {HeadAction::nod, HeadAction::shake}) for (const bool normal : {false, true})
            for (const HeadPose from : {HeadPose{0, 150}, {550, 50}, {-550, 500}, {300, 90}}) {
            Head head; HeadWatchdog dog; HeadDrive drive{head, dog, {700, -20, 600, 350}};
            head.axis[0].raw = servo_raw(Servo::yaw, from.yaw); head.axis[1].raw = servo_raw(Servo::pitch, from.pitch);
            std::uint32_t now = 0;
            const bool ok = drive.begin(now, hub_path({action, normal})); assert(ok);
            int low = 9999, high = -9999, turns = 0, way = 0, before = 0;
            const int at = action == HeadAction::nod ? 1 : 0;
            while (drive.busy()) {
                head.now = now += 20; head.pass(); drive.step(now, true); dog.serve(now, head);
                const int seen = at ? servo_tenths(Servo::pitch, static_cast<int>(head.axis[1].raw)) : servo_tenths(Servo::yaw, static_cast<int>(head.axis[0].raw));
                if (low > high) before = seen;
                low = std::min(low, seen); high = std::max(high, seen);
                if (std::abs(seen - before) >= 20) { const int next = seen > before ? 1 : -1; turns += next != way; way = next; before = seen; }
            }
            const auto end = drive.pose();
            assert(drive.completed() && head.powerOns == 1 && now < 4900 && turns == 4);
            assert(std::abs(end.yaw - from.yaw) <= 10 && std::abs(end.pitch - from.pitch) <= 10);
            assert(high - low >= (at ? 55 : 110) && (!at || low >= 40));
        }
        Bench b; // Stop in the middle of a leg
        const bool ok = b.control.begin(b.now, hub_path({HeadAction::shake, true})); assert(ok);
        for (int i = 0; i < 110; ++i) b.step();
        assert(b.head.force()); b.step(false);
        assert(!b.head.powered && !b.control.busy() && !b.control.completed() && b.control.fault() == HeadFault::none);
        const auto left = hub_path({HeadAction::left, false}), right = hub_path({HeadAction::right, true}), center = hub_path({HeadAction::center, false});
        assert(left.legs[0].yaw == 150 * ownLeft && right.legs[0].yaw == -350 * ownLeft && left.keepPitch && center.legs[0] == IdleHead::home && !center.keepPitch);
    }
    { // Power comes with the hand, so the lift follows the stroke at once. Without a stroke nothing moves.
        Head head; HeadWatchdog dog; HeadDrive drive{head, dog, {700, -20, 600, 350}};
        std::uint32_t now = 0;
        HeadPath path; // up into the hand, a little down, up again
        path.legs = {{{0, 120}, {0, 70}, {0, 120}, {0, 0}}};
        path.count = 3; path.speed = 250; path.relative = path.gentle = path.wait = true;
        const auto step = [&] { head.now = now += 20; head.pass(); drive.step(now, true); dog.serve(now, head); };
        bool ok = drive.begin(now, path); assert(ok);
        while (now < 1600) { step(); assert(drive.busy() && !head.force()); }
        const double rest = head.axis[1].raw;
        drive.go(); const auto told = now;
        while (head.axis[1].raw - rest < 6) step(); // two degrees
        assert(now - told < 450);
        while (drive.busy()) step();
        assert(drive.completed() && std::abs(drive.pose().pitch - drive.from().pitch - 120) <= 10);
        ok = drive.begin(now, path); assert(ok);
        const auto begun = now;
        while (drive.busy()) { step(); assert(!head.force()); }
        assert(now - begun < 2700 && drive.fault() == HeadFault::none && !drive.completed() && !head.powered);
    }
    { // Three stalls in a row are a defect, a finished move starts the count again.
        StallPatience patience;
        const auto stall = [&] { return patience.judge(HeadFault::stall); };
        assert(stall() == HeadFault::none && stall() == HeadFault::none);
        patience.finished();
        assert(stall() == HeadFault::none && stall() == HeadFault::none && stall() == HeadFault::stall && stall() == HeadFault::none);
        for (const auto fault : {HeadFault::heat, HeadFault::load, HeadFault::voltage, HeadFault::silent, HeadFault::powerStuck}) assert(patience.judge(fault) == fault);
    }
    { // Only yaw moves, slowly enough to press Stop, and the report has the extremes.
        Head head; HeadWatchdog dog; HeadDrive drive{head, dog, {150, 50, 250, 50}};
        std::uint32_t now = 0;
        const auto pitch = head.axis[1].raw;
        for (const int yaw : {0, 100, 0}) {
            const auto begun = now; bool ok = drive.begin(now, {yaw, 0}, true); assert(ok);
            while (drive.busy()) { head.now = now += 20; head.pass(); drive.step(now, true); }
            assert(drive.completed() && std::abs(drive.pose().yaw - yaw) <= 20 && std::abs(head.axis[1].raw - pitch) < 1);
            assert(yaw == 0 || (now - begun > 4000 && now - begun < 5700));
            assert(drive.wokeMs() >= 1100 && drive.wokeMs() < 1180 && drive.lag() < 20 && drive.reading(Servo::yaw).good > 10 && drive.reading(Servo::yaw).decivoltsLow == 60);
        }
    }
    { // Looks by itself with the values of the image: the head comes back from any side, all looks end well.
        Head head; HeadWatchdog dog; HeadDrive drive{head, dog, {700, -20, 600, 350}};
        IdleHead idle;
        head.axis[0].raw = 460 + 208; head.axis[1].raw = 620; // turned 65 degrees and set straight by hand
        std::uint32_t now = 0, seed = 7, looks = 0, stops = 0;
        const auto random = [&] { seed = seed * 1664525 + 1013904223; return seed / 4294967296.0; };
        while (looks < 300) {
            head.now = now += 20; head.pass();
            const bool allowed = random() > .001; // a touch now and then
            HeadPose look;
            if (idle.step(now, allowed, drive.busy(), drive.pose(), random, look)) {
                assert(idleLimits.contains(look));
                const bool ok = drive.begin(now, look, false, idle_speed(drive.pose(), look, random())); assert(ok); ++looks;
            }
            const bool was = drive.busy();
            drive.step(now, allowed); dog.serve(now, head);
            stops += was && !allowed;
            assert(drive.fault() == HeadFault::none && (allowed || !head.powered));
        }
        assert(stops > 5 && std::abs(drive.pose().yaw) <= 570);
        // Turned further away than a look may start from: no torque, and it works again later.
        while (drive.busy()) { head.now = now += 20; head.pass(); drive.step(now, true); }
        head.axis[0].raw = 460 + 260;
        bool ok = drive.begin(now, HeadPose{0, 150}); assert(ok);
        while (drive.busy()) { head.now = now += 20; head.pass(); drive.step(now, true); assert(!head.force()); }
        assert(drive.fault() == HeadFault::range && drive.recover());
    }
    { // Zeros that do not end are a fault without any torque.
        Bench b; b.head.axis[0].decivolts = 0;
        assert(b.begin({0, 150}));
        while (b.control.busy()) { b.step(); assert(!b.head.force()); }
        assert(b.control.fault() == HeadFault::silent);
    }
    { // A short push is normal, a long one is not.
        Bench b;
        assert(b.begin({150, 200}));
        b.run([&](std::uint32_t t) { b.head.axis[0].load = t >= 1300 && t < 1500 ? 500 : 50; });
        assert(b.control.completed());
        assert(b.begin({-100, 200}));
        const auto took = b.run([&](std::uint32_t) { b.head.axis[0].load = b.head.axis[0].torque ? 500 : 50; });
        assert(b.control.fault() == HeadFault::load && took < 1700);
    }
    { // Servos that wake up too late are not waited for without end.
        Bench b; b.head.wake = 3000;
        assert(b.begin({0, 150}));
        assert(b.run() < 1700 && b.control.fault() == HeadFault::silent);
    }
    { // Anger: the head shakes for the given time, then lets go. A firm hand ends it.
        const HeadLimits start{700, -20, 600, 350};
        HeadPath path;
        path.legs[0] = {0, 70}; path.speed = 250; path.relative = path.gentle = true; path.shakeMs = 2000;
        for (const bool pressed : {false, true}) {
            Bench b(start);
            const bool ok = b.control.begin(b.now, path); assert(ok);
            int turns = 0, way = 0; double before = 0; std::uint32_t first = 0, last = 0;
            const auto begun = b.now;
            while (b.control.busy()) {
                b.step(); assert(b.now - begun < 5000);
                const double at = b.head.axis[1].raw;
                const int next = at > before + .5 ? 1 : at < before - .5 ? -1 : way;
                if (next != way && way) { ++turns; last = b.now; if (!first) first = b.now; }
                way = next; before = at;
                if (pressed && turns == 6) b.head.axis[1].load = -500;
            }
            assert(b.control.fault() == HeadFault::none && b.control.completed() == !pressed);
            if (pressed) assert(turns < 10);
            else assert(turns > 20 && last - first > 1500 && last - first < 2100 && std::abs(b.control.pose().pitch - b.control.from().pitch - 70) <= 30);
        }
    }
    { // The fine vibration runs during the legs, not after them, and also without a leg.
        const HeadLimits start{700, -20, 600, 350};
        for (const bool moves : {true, false}) {
            HeadPath path;
            path.legs = {{{0, 130}, {0, 30}}}; path.count = moves ? 2 : 1;
            if (!moves) path.legs[0] = {};
            path.speed = 280; path.relative = path.gentle = true; path.buzz = 14; path.buzzMs = 800;
            Bench b(start);
            const bool ok = b.control.begin(b.now, path); assert(ok);
            int turns = 0, before = -1, way = 0; double low = 9999, high = -9999;
            std::uint32_t begun = 0, last = 0;
            while (b.control.busy()) {
                b.step();
                const auto& pitch = b.head.axis[1];
                if (!pitch.torque) continue;
                if (!begun) begun = b.now;
                last = b.now;
                const int at = static_cast<int>(pitch.goal), next = before < 0 || at == before ? way : at > before ? 1 : -1;
                turns += way && next != way; way = next; before = at;
                low = std::min(low, pitch.raw); high = std::max(high, pitch.raw);
            }
            const double span = (high - low) * 300 / 1024 * 10;
            assert(b.control.fault() == HeadFault::none && b.control.completed() && turns >= 15);
            if (moves) assert(last - begun > 1000 && last - begun < 2600 && span > 90 && std::abs(b.control.pose().pitch - b.control.from().pitch - 30) <= 40);
            else assert(last - begun >= 780 && last - begun < 1100 && span < 45 && std::abs(b.control.pose().pitch - b.control.from().pitch) <= 25);
        }
    }
    { // Shy: the head goes down also when there is no room below; it rises first.
        const HeadLimits start{700, -20, 600, 350};
        HeadPath path;
        path.legs = {{{0, -60}, {0, 0}}}; path.count = 2; path.speed = 160; path.relative = path.gentle = path.bow = true;
        Bench b(start);
        assert(b.begin({0, 60})); (void)b.run();
        const bool ok = b.control.begin(b.now, path); assert(ok);
        int top = -999, after = 999;
        while (b.control.busy()) { b.step(); const int at = b.control.pose().pitch; if (at > top) { top = at; after = 999; } after = std::min(after, at); }
        assert(b.control.completed() && top >= 95 && after <= 65);
    }
    { // Joystick: moves while held, stays where it was let go, then power goes off by itself.
        HeadPath stick; stick.steer = true;
        const auto drive = [&](Bench& b, int yaw, int pitch, int ms) {
            for (int t = 0; t < ms; t += 20) { b.control.steer(b.now, yaw, pitch); b.step(); }
        };
        Bench b(HeadLimits{700, -20, 600, 350}); // as on the robot
        assert(b.control.begin(b.now, stick) && !b.begin({0, 150}));
        drive(b, 100, 0, 2500);
        const auto held = b.control.pose();
        assert(held.yaw > 250 && std::abs(held.pitch - 150) <= 10 && b.head.force());
        drive(b, 0, 0, 600);
        const auto rest = b.control.pose();
        drive(b, 0, 0, 1000);
        assert(std::abs(b.control.pose().yaw - rest.yaw) <= 4 && b.head.force());
        drive(b, -50, 100, 600); // a second push needs no new power
        assert(b.head.powerOns == 1 && b.control.pose().yaw < rest.yaw && b.control.pose().pitch > 180);
        assert(b.run() < 3300 && b.control.completed());
        // The end of the range is held without a fault.
        b.control.begin(b.now, stick);
        drive(b, 100, -100, 6000);
        assert(b.control.fault() == HeadFault::none && std::abs(b.control.pose().yaw - 550) <= 10 && std::abs(b.control.pose().pitch - 50) <= 10);
        b.step(false); // Stop
        assert(!b.head.powered && !b.control.busy() && b.control.fault() == HeadFault::none);
        b.control.steer(b.now, 100, 0); // a late order starts nothing
        for (int i = 0; i < 100; ++i) b.step();
        assert(b.head.powerOns == 2 && !b.head.powered);
        // The PC goes silent in the middle: rests, then power off.
        b.control.begin(b.now, stick);
        drive(b, -100, 0, 2000);
        assert(b.run() < 3500 && b.control.completed());
        // A hand holds the head, or a servo gets hot.
        b.control.begin(b.now, stick);
        drive(b, 100, 0, 1500);
        b.head.axis[0].blocked = true;
        drive(b, 100, 0, 600);
        assert(!b.head.powered && b.control.fault() == HeadFault::stall);
        b.head.axis[0].blocked = false;
        const bool again = b.control.recover() && b.control.begin(b.now, stick); assert(again);
        drive(b, -100, 0, 1500);
        b.head.axis[1].celsius = 55;
        drive(b, -100, 0, 40);
        assert(!b.head.powered && b.control.fault() == HeadFault::heat);
    }
    std::puts("head drive");
}
