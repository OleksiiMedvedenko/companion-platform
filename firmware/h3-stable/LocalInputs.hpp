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

// Runs the head sensor for local reactions and for the headTouch grant. Only a
// touch that began and ended under a grant is reported. A failed sensor stays
// off until the next grant, which also covers a fault cleared by the operator.
class HeadControl {
public:
    enum class Result { none, touched, setupFailed, readFailed };
    HeadControl(SharedBusGate& gate, HeadTouchBus& bus) : sensor_(gate, bus) {}

    Result step(std::uint32_t now, bool local, bool granted, HeadTouchEvent& event) {
        if (granted && !granted_) failed_ = false;
        granted_ = granted;
        if (!granted) reportable_ = false;
        if ((!local && !granted) || failed_) { active_ = false; return Result::none; }
        if (!active_) { active_ = true; ready_ = touching_ = false; sensor_.recover(); }
        if (!ready_) {
            const auto status = sensor_.setup(now);
            if (status == HeadTouchStatus::faulted) return fail(Result::setupFailed);
            ready_ = status == HeadTouchStatus::ok;
            return Result::none;
        }
        const auto status = sensor_.poll(now, event);
        if (status == HeadTouchStatus::faulted) return fail(Result::readFailed);
        if (sensor_.touching() && !touching_) reportable_ = granted;
        touching_ = sensor_.touching();
        return status == HeadTouchStatus::touched && reportable_ ? Result::touched : Result::none;
    }
    bool touching() const { return active_ && touching_; }
    std::uint32_t touchedMs(std::uint32_t now) const { return touching() ? now - sensor_.touch_started() : 0; }
    bool failed() const { return failed_; }
private:
    // Without a grant there is no one to tell: local reactions just end.
    Result fail(Result result) {
        failed_ = true; active_ = touching_ = false;
        return granted_ ? result : Result::none;
    }
    HeadTouch sensor_;
    bool active_ = false, ready_ = false, granted_ = false, failed_ = false, touching_ = false, reportable_ = false;
};
}
