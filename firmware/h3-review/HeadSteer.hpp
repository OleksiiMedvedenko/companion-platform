#pragma once
#include <cmath>
#include "HeadMotion.hpp"

// Turns a held joystick into positions. No servo, power or bus access here.
namespace koko::h3 {
class HeadSteer {
public:
    static constexpr int fastest = 300;                // tenths of a degree per second
    static constexpr double accel = 1000;              // tenths of a degree per second squared, PROVISIONAL
    static constexpr std::uint32_t holdMs = 500;       // an order is worth this long: a lost PC cannot keep the head moving
    static constexpr std::uint32_t mostStepMs = 100;
    explicit HeadSteer(HeadLimits limits = idleLimits, int speed = fastest) : limits_(limits), speed_(speed) {}

    void start(std::uint32_t now, HeadPose from) noexcept {
        // An order from before the servos woke up stays, with its own age.
        axes_[0] = {static_cast<double>(from.yaw), 0, axes_[0].wanted};
        axes_[1] = {static_cast<double>(from.pitch), 0, axes_[1].wanted};
        last_ = now;
    }
    // Percent of the full speed, -100 to 100 on each axis.
    void order(std::uint32_t now, int yaw, int pitch) noexcept {
        axes_[0].wanted = percent(yaw);
        axes_[1].wanted = percent(pitch);
        ordered_ = now;
    }
    HeadPose step(std::uint32_t now) noexcept {
        auto elapsed = now - last_;
        last_ = now;
        if (elapsed > mostStepMs) elapsed = mostStepMs;
        if (now - ordered_ >= holdMs) axes_[0].wanted = axes_[1].wanted = 0;
        axes_[0].step(elapsed / 1000.0, speed_, -limits_.yaw, limits_.yaw);
        axes_[1].step(elapsed / 1000.0, speed_, limits_.pitchLow, limits_.pitchHigh);
        return {axes_[0].place(), axes_[1].place()};
    }
    bool resting() const noexcept { return !axes_[0].speed && !axes_[1].speed && !axes_[0].wanted && !axes_[1].wanted; }

private:
    struct Axis {
        double at = 0, speed = 0, wanted = 0;
        int place() const noexcept { return static_cast<int>(at < 0 ? at - 0.5 : at + 0.5); }
        void step(double seconds, int most, int low, int high) noexcept {
            double goal = wanted * most;
            // Slows down before the end of the range. From outside it may only come back.
            const double room = goal > 0 ? high - at : at - low;
            const double cap = room > 0 ? std::sqrt(1.6 * accel * room) : 0;
            if (goal > cap) goal = cap;
            if (goal < -cap) goal = -cap;
            const double change = accel * seconds;
            speed = goal > speed + change ? speed + change : goal < speed - change ? speed - change : goal;
            const double next = at + speed * seconds;
            if (speed > 0 && next > high) { at = at > high ? at : high; speed = 0; }
            else if (speed < 0 && next < low) { at = at < low ? at : low; speed = 0; }
            else at = next;
        }
    };
    static constexpr double percent(int value) { return (value < -100 ? -100 : value > 100 ? 100 : value) / 100.0; }
    HeadLimits limits_;
    int speed_;
    Axis axes_[2]{};
    std::uint32_t last_ = 0, ordered_ = 0;
};
}
