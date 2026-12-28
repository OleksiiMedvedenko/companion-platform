// Joystick steering on the PC: range, speed, smooth start and end, release and a lost PC.
#include "../h3-review/HeadSteer.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace koko::h3;

int main() {
    constexpr int step = 20, fastest = 300 * step / 1000 + 1;
    std::uint32_t now = UINT32_MAX - 900; // across the counter wrap
    { // Held to the side: smooth, not too fast, stops at the end of the range.
        HeadSteer steer;
        steer.start(now, {0, 150});
        HeadPose last{0, 150};
        int first = 0;
        for (int i = 0; i < 200; ++i) {
            now += step;
            steer.order(now, 100, 0);
            const auto pose = steer.step(now);
            if (!i) first = pose.yaw;
            assert(pose.yaw >= last.yaw && pose.yaw - last.yaw <= fastest && pose.pitch == 150 && idleLimits.contains(pose));
            last = pose;
        }
        assert(first <= 1 && last.yaw >= idleLimits.yaw - 1);
    }
    { // Released: it ends within a third of a second and stays there.
        HeadSteer steer;
        steer.start(now, {0, 150});
        for (int i = 0; i < 25; ++i) { now += step; steer.order(now, -100, 50); (void)steer.step(now); }
        assert(!steer.resting());
        steer.order(now, 0, 0);
        const auto released = steer.step(now);
        for (int i = 0; i < 17; ++i) { now += step; (void)steer.step(now); }
        assert(steer.resting());
        const auto rest = steer.step(now + step);
        assert(released.yaw - rest.yaw >= 0 && released.yaw - rest.yaw <= 50 && steer.step(now + 5000) == rest);
    }
    { // The PC goes silent: the last order ends by itself.
        HeadSteer steer;
        steer.start(now, {0, 150});
        steer.order(now, 100, 0);
        int moved = 0;
        for (int i = 0; i < 100; ++i) { now += step; moved = steer.step(now).yaw; }
        assert(steer.resting() && moved > 50 && moved < 200);
    }
    { // Turned by hand beyond the range: never further, but back.
        HeadSteer steer;
        steer.start(now, {650, 550});
        for (int i = 0; i < 20; ++i) { now += step; steer.order(now, 100, 100); assert((steer.step(now) == HeadPose{650, 550})); }
        for (int i = 0; i < 50; ++i) { now += step; steer.order(now, -100, -100); (void)steer.step(now); }
        assert(idleLimits.contains(steer.step(now)));
    }
    { // A gap in the task does not become a jump, and values outside the scale count as full.
        HeadSteer steer;
        steer.start(now, {0, 150});
        steer.order(now, 9000, -9000);
        assert(steer.step(now + 400).yaw <= 30);
    }
    std::mt19937 engine(7);
    std::uniform_int_distribution<int> any(-100, 100);
    HeadSteer steer;
    steer.start(now, {0, 150});
    HeadPose last{0, 150};
    for (int i = 0; i < 100000; ++i) { // A restless hand.
        now += step;
        if (i % 13 == 0) steer.order(now, any(engine), any(engine));
        const auto pose = steer.step(now);
        assert(idleLimits.contains(pose) && std::abs(pose.yaw - last.yaw) <= fastest && std::abs(pose.pitch - last.pitch) <= fastest);
        last = pose;
    }
    std::puts("PASS head steering");
}
