#pragma once
#include <array>
#include <cstdint>

// Plans head moves only. No servo, power or bus access here.
namespace koko::h3 {
// Tenths of a degree from the servo zero, as in the vendor code.
struct HeadPose {
    int yaw = 0, pitch = 0;
    constexpr bool operator==(const HeadPose& other) const { return yaw == other.yaw && pitch == other.pitch; }
};

// PROVISIONAL, far inside the vendor range. Not approved for the unit.
struct HeadLimits {
    int yaw = 150, pitchLow = 50, pitchHigh = 250;
    int speed = 200; // peak, tenths of a degree per second
    constexpr HeadPose clamp(HeadPose pose) const {
        const auto within = [](int value, int low, int high) { return value < low ? low : value > high ? high : value; };
        return {within(pose.yaw, -yaw, yaw), within(pose.pitch, pitchLow, pitchHigh)};
    }
    constexpr bool contains(HeadPose pose) const { return clamp(pose) == pose; }
    constexpr HeadPose center() const { return {0, (pitchLow + pitchHigh) / 2}; }
};

// One smooth move from rest to rest. Time is a wrapping millisecond counter.
class HeadMove {
public:
    constexpr explicit HeadMove(HeadLimits limits = {}) : limits_(limits) {}
    // Refuses to start from an unexpected position instead of jumping into range.
    // speed 0 is the speed of the limits.
    constexpr bool start(std::uint32_t now, HeadPose from, HeadPose to, int speed = 0) {
        if (moving_ || !limits_.contains(from)) return false;
        from_ = from; to_ = limits_.clamp(to); begin_ = now;
        const auto size = [](int value) { return value < 0 ? -value : value; };
        const int yaw = size(to_.yaw - from.yaw), pitch = size(to_.pitch - from.pitch);
        const int distance = yaw > pitch ? yaw : pitch;
        // The curve peaks at 1.875 times the average speed.
        const auto needed = static_cast<std::uint32_t>(distance * 1875 / (speed > 0 ? speed : limits_.speed) + 1);
        duration_ = needed < 400 ? 400 : needed;
        moving_ = distance > 0;
        return moving_;
    }
    constexpr HeadPose at(std::uint32_t now) {
        if (!moving_) return to_;
        const auto elapsed = now - begin_;
        if (elapsed >= duration_) { moving_ = false; return to_; }
        const double t = static_cast<double>(elapsed) / duration_;
        const double part = t * t * t * (10 + t * (6 * t - 15));
        return {from_.yaw + round((to_.yaw - from_.yaw) * part), from_.pitch + round((to_.pitch - from_.pitch) * part)};
    }
    // Ends the move where it is. Nothing continues it later.
    constexpr HeadPose stop(std::uint32_t now) { to_ = at(now); moving_ = false; return to_; }
    constexpr bool moving() const { return moving_; }
    constexpr std::uint32_t duration() const { return duration_; }
private:
    static constexpr int round(double value) { return static_cast<int>(value < 0 ? value - 0.5 : value + 0.5); }
    HeadLimits limits_;
    HeadPose from_{}, to_{};
    std::uint32_t begin_ = 0, duration_ = 0;
    bool moving_ = false;
};

// One powered session: up to four moves from rest to rest, one after another.
struct HeadPath {
    std::array<HeadPose, 6> legs{};
    int count = 1, speed = 0;
    bool relative = false;  // the legs count from where the head is
    bool keepPitch = false; // only yaw moves
    bool gentle = false;    // a hand is on the head: any resistance ends it without a fault
    bool wait = false;      // power on now, move when told
    int shakeMs = 0;        // after the last leg: a rough shake, for anger
    int buzz = 0;           // during the legs: a fine vibration of so many tenths each way
    int buzzMs = 0;         // it lasts at least this long, also without any leg to go
    bool bow = false;       // the legs go down: without room below it rises first
    bool steer = false;     // no legs: the joystick leads until it rests
};
constexpr HeadPath path_to(HeadPose target, int speed) {
    HeadPath path;
    path.legs[0] = target; path.speed = speed;
    return path;
}

// The range of the looks around, wider than that of the named moves.
inline constexpr HeadLimits idleLimits{550, 50, 500, 350};
// The shorter the move the slower, and never quite the same. Peak, tenths of a degree per second.
constexpr int idle_speed(HeadPose from, HeadPose to, double random) {
    const auto size = [](int value) { return value < 0 ? -value : value; };
    const int yaw = size(to.yaw - from.yaw), pitch = size(to.pitch - from.pitch);
    const int distance = yaw > pitch ? yaw : pitch;
    const double part = distance < 400 ? distance / 400.0 : 1;
    return static_cast<int>(120 + 130 * part + random * (80 + 20 * part));
}

// Looks at irregular times, so the robot seems alive, like its blinking.
// Any reason to keep still restarts the wait: no move is saved up.
class IdleHead {
public:
    static constexpr std::uint32_t waitMin = 6000, waitMax = 20000;
    static constexpr HeadPose home{0, 150};
    constexpr explicit IdleHead(HeadLimits limits = idleLimits) : limits_(limits) {}
    // random() returns 0 up to but not including 1. True when target was set.
    template<class Random>
    constexpr bool step(std::uint32_t now, bool allowed, bool moving, HeadPose current, Random random, HeadPose& target) {
        if (!allowed || moving || !waiting_) {
            waiting_ = allowed && !moving;
            since_ = now;
            wait_ = waitMin + static_cast<std::uint32_t>(random() * (waitMax - waitMin));
            return false;
        }
        if (now - since_ < wait_) return false;
        waiting_ = false;
        const auto spread = [&](int size) { return static_cast<int>((random() * 2 - 1) * size); };
        const auto shift = [&](int least, int most) { // never so small that it only makes noise
            const double part = random() * 2 - 1;
            return static_cast<int>(part * (most - least)) + (part < 0 ? -least : least);
        };
        const double kind = random();
        if (kind < .3) target = {current.yaw + shift(60, 160), current.pitch + spread(80)}; // a short one
        else if (kind < .8) { // a look anywhere, as often down as up
            const double tilt = random() * 2 - 1;
            const int room = tilt < 0 ? home.pitch - limits_.pitchLow : limits_.pitchHigh - home.pitch;
            target = {spread(limits_.yaw), home.pitch + static_cast<int>(tilt * room)};
        } else target = home;
        target = limits_.clamp(target);
        return !(target == current);
    }
private:
    HeadLimits limits_;
    std::uint32_t since_ = 0, wait_ = 0;
    bool waiting_ = false;
};
}
