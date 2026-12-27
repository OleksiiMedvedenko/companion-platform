// Head move planning on the PC: limits, speed, Stop and irregular idle looks.
#include "../h3-review/HeadMotion.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
using namespace koko::h3;

int main() {
    constexpr HeadLimits limits;
    const auto center = limits.center();
    { // Every move stays in range and under the speed limit, also across the counter wrap.
        HeadMove move;
        std::uint32_t now = UINT32_MAX - 700;
        assert(move.start(now, center, {9000, -9000}) && !move.start(now, center, center));
        auto last = center;
        while (move.moving()) {
            now += 20;
            const auto pose = move.at(now);
            assert(limits.contains(pose) && std::abs(pose.yaw - last.yaw) <= limits.speed * 20 / 1000 + 1);
            assert(pose.yaw >= last.yaw && pose.pitch <= last.pitch);
            last = pose;
        }
        assert((last == HeadPose{limits.yaw, limits.pitchLow}));
    }
    { // Stop freezes the position for good.
        HeadMove move;
        assert(move.start(0, center, {150, 150}));
        const auto held = move.stop(500);
        assert(held.yaw > 0 && held.yaw < 150 && !move.moving() && move.at(5000) == held);
    }
    { // An unexpected position is refused, no move is needed for the same place.
        HeadMove move;
        assert(!move.start(0, {700, 150}, center) && !move.start(0, {0, 400}, center) && !move.start(0, center, center));
    }
    std::mt19937 engine(7);
    const auto random = [&] { return std::uniform_real_distribution<double>(0, 1)(engine); };
    { // An hour of idle life.
        IdleHead idle; HeadMove move;
        auto pose = center;
        std::uint32_t now = 0, ended = 0;
        std::set<std::uint32_t> waits;
        unsigned moves = 0, centered = 0;
        auto low = center, high = center;
        for (; now < 3600000; now += 20) {
            HeadPose target;
            const bool was = move.moving();
            if (was) pose = move.at(now);
            if (was && !move.moving()) ended = now;
            assert(limits.contains(pose));
            if (!idle.step(now, true, move.moving(), pose, random, target)) continue;
            assert(limits.contains(target) && now - ended >= IdleHead::waitMin); // longer when a look changes nothing
            waits.insert(now - ended);
            centered += target == center;
            low = {std::min(low.yaw, target.yaw), std::min(low.pitch, target.pitch)};
            high = {std::max(high.yaw, target.yaw), std::max(high.pitch, target.pitch)};
            assert(move.start(now, pose, target));
            ++moves;
        }
        assert(moves > 180 && moves < 600 && waits.size() > moves / 2 && centered > moves / 10);
        assert(low.yaw < -120 && high.yaw > 120 && low.pitch < 70 && high.pitch > 230); // looks all four ways
    }
    { // While it must keep still nothing starts, and afterwards it waits again.
        IdleHead idle; HeadPose target;
        std::uint32_t now = 0;
        for (; now < 600000; now += 20) assert(!idle.step(now, false, false, center, random, target));
        for (const auto from = now; now - from < IdleHead::waitMin; now += 20) assert(!idle.step(now, true, false, center, random, target));
    }
    std::puts("head motion");
}
