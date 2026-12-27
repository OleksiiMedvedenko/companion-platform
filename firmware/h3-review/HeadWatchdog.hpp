#pragma once
#include "MotorPower.hpp"
#include "ServoWire.hpp"
#include <atomic>

namespace koko::h3 {
// Bounded calls without retries. Any missing or bad answer is false or "failed".
class MotorSwitch {
public:
    virtual PowerResult power(bool on) noexcept = 0; // also called by the watchdog task
protected:
    ~MotorSwitch() = default;
};
// Enough to read the servos. Nothing here can move them.
class HeadReadIo : public MotorSwitch {
public:
    virtual void line(bool open) noexcept = 0; // the serial pins stay released while power is off
    virtual bool limp(Servo servo) noexcept = 0;
    virtual bool ask(Servo servo, ServoFeedback& out) noexcept = 0;
protected:
    ~HeadReadIo() = default;
};

// Served by another task, so that a stuck motion task cannot leave the motors on.
// Once tripped it keeps switching off until the motion task confirms power off.
class HeadWatchdog {
public:
    static constexpr std::uint32_t limit = 250;
    void start(std::uint32_t now) noexcept { beat_ = now; active_ = true; }
    void beat(std::uint32_t now) noexcept { beat_ = now; }
    void finish() noexcept { active_ = false; }
    bool tripped() const noexcept { return tripped_; }
    // Only for a recover request, while nothing runs.
    bool clear() noexcept { if (active_) return false; tripped_ = false; return true; }
    void serve(std::uint32_t now, MotorSwitch& motors) noexcept {
        if (!active_) return;
        // Read the beat first: a newer beat than now must not look like a huge gap.
        const auto gap = static_cast<std::int32_t>(now - beat_.load());
        if (gap > static_cast<std::int32_t>(limit)) tripped_ = true;
        if (tripped_) (void)motors.power(false);
    }
private:
    std::atomic<std::uint32_t> beat_{0};
    std::atomic<bool> active_{false}, tripped_{false};
};
}
