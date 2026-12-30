// Hearts never come without a nod: hand, feelings, face and head together, wired as in StableMain.
#include "../h3-review/HeadDrive.hpp"
#include "../h3-stable/LocalReaction.hpp"
#include "../h3-stable/Petting.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace koko::h3;
using Pose = koko::studio::Expression;

struct Neck final : HeadIo {
    double yaw = 0, pitch = 200; // tenths of a degree
    int goals[2]{}, load = 50;
    bool powered = false, torque[2]{};
    std::uint32_t now = 0, onAt = 0;
    static int at(Servo servo) { return servo == Servo::yaw ? 0 : 1; }
    bool deaf() const { return !powered || now - onAt < 840; }
    PowerResult power(bool on) noexcept override {
        if (on && !powered) onAt = now;
        powered = on;
        if (!on) torque[0] = torque[1] = false;
        return PowerResult::ok;
    }
    void line(bool) noexcept override {}
    bool limp(Servo servo) noexcept override { return deaf() ? false : (torque[at(servo)] = false, true); }
    bool hold(Servo servo) noexcept override { return deaf() ? false : (torque[at(servo)] = true); }
    bool goal(Servo servo, int raw, std::uint16_t) noexcept override { return deaf() ? false : (goals[at(servo)] = servo_tenths(servo, raw), true); }
    bool ask(Servo servo, ServoFeedback& out) noexcept override {
        if (deaf()) return false;
        out = {servo_raw(servo, static_cast<int>(servo == Servo::yaw ? yaw : pitch)), load, 0, 50, 30, 0, false};
        return true;
    }
    void pass() {
        if (torque[0]) yaw += (goals[0] - yaw) * .7;
        if (torque[1]) pitch += (goals[1] - pitch) * .7;
    }
};

struct Robot {
    std::uint32_t seed;
    Neck neck; HeadWatchdog dog; HeadDrive drive{neck, dog, HeadLimits{700, -20, 600, 350}};
    Petting petting; PetTaste taste; LocalReaction reaction; TurnAway turnAway;
    std::uint64_t now = 100000;
    bool answering = false, waiting = false, alive = true, cut = false, reached = false;
    int mood = 60, leans = 0;
    Pose face = Pose::neutral;
    struct Sample { std::uint64_t at; double pitch; };
    std::vector<Sample> track;
    struct Stroke { std::uint64_t at; Pose face; bool during, fond; }; // during: the head still answers the one before
    std::vector<Stroke> strokes;
    bool before = false;
    double lowest = 9999;
    explicit Robot(std::uint32_t s, double pitch) : seed(s) { neck.pitch = pitch; }
    double random() { seed = seed * 1664525 + 1013904223; return seed / 4294967296.0; }
    void start(const HeadPath& path) { if (drive.begin(static_cast<std::uint32_t>(now), path)) waiting = path.wait; }
    void step(bool touch, bool stroke) {
        const auto chance = [this] { return random(); };
        now += 5;
        if (now % 20 == 0) {
            neck.now = static_cast<std::uint32_t>(now); neck.pass();
            if (!waiting) drive.go();
            drive.step(neck.now, alive && !cut); cut = false; dog.serve(neck.now, neck);
            if (!drive.busy()) waiting = false;
            assert(drive.fault() == HeadFault::none);
            track.push_back({now, neck.pitch});
        }
        taste.step(now, touch, stroke, mood, chance);
        if (answering && !drive.busy()) { answering = false; if (!drive.completed()) petting.missed(); }
        if (const auto to = turnAway.step(now, taste.turned(now), !drive.busy(), {static_cast<int>(neck.yaw), static_cast<int>(neck.pitch)}, chance)) {
            auto path = path_to(*to, 300);
            path.gentle = true;
            start(path);
        }
        reached = taste.turned(now) && (reached || std::abs(neck.yaw) >= 400);
        const bool leaves = turnAway.pending();
        cut = cut || (leaves && waiting);
        const auto answer = petting.step(now, touch, stroke, alive, alive && !leaves && (!drive.busy() || waiting));
        if (answer == Petting::Answer::lift) ++leans;
        if (answer == Petting::Answer::lift && waiting) { waiting = false; answering = true; }
        else if (answer != Petting::Answer::none) {
            auto path = taste.path(chance);
            path.wait = answer == Petting::Answer::wake;
            if (path.count) { start(path); answering = !path.wait; }
        }
        LocalReaction::Input in;
        in.allowed = true; in.head = touch; in.stroke = stroke; in.greet = taste.greet(); in.fond = taste.fond();
        reaction.step(now, in, [&](Pose pose) { face = pose; });
        if (drive.busy() && taste.reply() == PetReply::shy) lowest = std::min(lowest, neck.pitch);
        if (stroke && !before) strokes.push_back({now, face, answering, taste.reply() <= PetReply::joy});
        before = stroke;
    }
    // The finger needs a moment before it counts as a stroke.
    void pet(unsigned ms, unsigned pause, int load = 50) {
        const unsigned lead = ms > 300 ? 150 : ms / 2;
        neck.load = load;
        for (unsigned i = 0; i < ms; i += 5) step(true, i >= lead);
        neck.load = 50;
        for (unsigned i = 0; i < pause; i += 5) step(false, false);
    }
    // Every stroke with hearts: the head goes at least five degrees up or down, and comes back some.
    int silent() const {
        int bad = 0;
        for (const auto& stroke : strokes) {
            if (!stroke.fond) continue;
            double low = 9999, high = -9999;
            for (const auto& s : track) if (s.at + (stroke.during ? 1500 : 0) >= stroke.at && s.at <= stroke.at + 9000) { if (s.pitch < low) low = s.pitch; if (s.pitch > high) high = s.pitch; }
            bad += high - low < 50;
        }
        return bad;
    }
};

int main() {
    int hearts = 0, fond = 0, all = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed)
        for (const double pitch : {-10., 60., 200., 350., 480., 500., 560.})
            for (const unsigned pause : {500u, 1200u, 2000u, 3500u, 9000u})
                for (const unsigned hold : {120u, 600u, 2500u})
                    for (const int load : {50, 400}) { // free, or a hand that presses hard: the head never fights it, it nods when the hand is gone
                        if (load > 300 && pause < 3500) continue;
                        Robot robot(seed * 7919 + pause + hold, pitch);
                        robot.mood = static_cast<int>(seed * 37 % 101);
                        for (int i = 0; i < 6; ++i) robot.pet(hold, pause, load);
                        robot.pet(0, 14000);
                        if (const int bad = robot.silent()) {
                            std::printf("seed=%u pitch=%.0f pause=%u hold=%u load=%d: %d of %zu\n", seed, pitch, pause, hold, load, bad, robot.strokes.size());
                            return 1;
                        }
                        for (const auto& s : robot.strokes) { ++all; hearts += s.face == Pose::affection; fond += s.face == Pose::shy || s.face == Pose::wink || s.face == Pose::happy; }
                        assert(!robot.drive.busy() && robot.neck.pitch < 620 && robot.neck.pitch > -30);
                    }
    assert(hearts > 1000 && fond > 300);
    // Offended: it turns away each time, also when the petting never stops or the hand holds the head for a while.
    int turns = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed)
        for (const unsigned pause : {500u, 900u, 2500u})
            for (const unsigned hold : {200u, 900u, 2500u})
                for (const int load : {50, 400}) {
                    Robot robot(seed * 104729 + pause + hold, 200);
                    robot.mood = static_cast<int>(seed * 37 % 101);
                    const auto stroke = [&](int force) { robot.pet(hold, pause, force); };
                    for (int i = 0; i < 80 && !robot.taste.turned(robot.now); ++i) stroke(50);
                    assert(robot.taste.turned(robot.now));
                    for (int i = 0; load > 300 && i < 3; ++i) stroke(load);
                    const auto from = robot.now;
                    while (robot.taste.turned(robot.now) && !robot.reached) stroke(50);
                    assert(robot.now - from < 12000);
                    while (robot.taste.turned(robot.now)) { stroke(50); assert(!robot.taste.turned(robot.now) || std::abs(robot.neck.yaw) > 250); }
                    ++turns;
                }
    assert(turns == 1080);
    { // Not allowed to move: no answer, and none saved up for later.
        Robot robot(5, 200); robot.alive = false;
        robot.pet(600, 1000); robot.alive = true; robot.pet(0, 3000);
        assert(robot.leans == 0 && !robot.neck.powered);
    }
    std::printf("petted head: %d strokes, %d hearts, %d other fond\n", all, hearts, fond);
}
