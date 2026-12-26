#pragma once
#include "../h3-review/DisplayAccess.hpp"
#include "../h3-review/HeadTouch.hpp"

namespace koko::h3 {
// The LCD cannot be read while camera start or stop owns the bus. The last
// sample then stays valid, so a hold is neither lost nor taken as a release.
class LcdSample {
public:
    template<class Access>
    bool read(Access& access) {
        bool pressed = false;
        if (access.touch(pressed) == DisplayResult::ok) last_ = pressed;
        return last_;
    }
private:
    bool last_ = false;
};

// Runs the head sensor only under an applied headTouch grant. Every new grant
// sets the sensor up again, which also covers a fault cleared by the operator.
class HeadControl {
public:
    enum class Result { none, touched, setupFailed, readFailed };
    HeadControl(SharedBusGate& gate, HeadTouchBus& bus) : sensor_(gate, bus) {}

    Result step(std::uint32_t now, bool granted, HeadTouchEvent& event) {
        if (!granted) { active_ = false; return Result::none; }
        if (!active_) { active_ = true; ready_ = false; sensor_.recover(); }
        if (!ready_) {
            const auto status = sensor_.setup(now);
            if (status == HeadTouchStatus::faulted) { active_ = false; return Result::setupFailed; }
            ready_ = status == HeadTouchStatus::ok;
            return Result::none;
        }
        const auto status = sensor_.poll(now, event);
        if (status == HeadTouchStatus::faulted) { active_ = false; return Result::readFailed; }
        return status == HeadTouchStatus::touched ? Result::touched : Result::none;
    }
private:
    HeadTouch sensor_;
    bool active_ = false, ready_ = false;
};
}
