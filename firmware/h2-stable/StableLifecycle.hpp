#pragma once
#include <cstdint>

namespace koko::stable {
// Single render-thread owner. No radio, serial or flash calls in this policy.
class Lifecycle {
public:
    enum class State { locked, window, running, stopped };
    enum class Action { none, offlineTap, networkTap, openWindow, localStop, faultStop };
    static constexpr std::uint64_t pendingLimitMs=600000, windowLimitMs=30000;
    static constexpr std::uint64_t holdMs=2000, maxHoldMs=8000, maxTapMs=750;

    void begin(bool pending,std::uint64_t now) {
        pending_=pending; began_=last_=now; state_=State::locked;
        released_=press_=false;
    }
    State state() const { return state_; }
    bool pending() const { return pending_; }
    bool withinTrial(std::uint64_t now) const {
        return now>=began_&&(!pending_||now-began_<pendingLimitMs);
    }
    bool provisioned(std::uint64_t now) {
        if(state_!=State::window||now<last_||!withinTrial(now)||now-windowAt_>=windowLimitMs)return false;
        state_=State::running;return true;
    }
    Action fail() {
        if(state_==State::stopped)return Action::none;
        state_=State::stopped;press_=released_=false;return Action::faultStop;
    }
    Action sample(std::uint64_t now,bool raw,bool stable) {
        if(state_==State::stopped)return Action::none;
        if(now<last_||!withinTrial(now))return fail();
        last_=now;
        if(state_==State::window&&now-windowAt_>=windowLimitMs)return fail();
        // Ignore a finger held at boot. Start only after a fully idle sample.
        if(!released_){if(!raw&&!stable)released_=true;return Action::none;}
        if(raw&&stable&&!press_){press_=true;pressedAt_=now;}
        if(!press_)return Action::none;
        const auto elapsed=now-pressedAt_;
        // Stop is immediate on a sustained press, not delayed until release.
        if(raw&&stable&&elapsed>=holdMs&&state_!=State::locked){
            state_=State::stopped;press_=released_=false;return Action::localStop;
        }
        if(raw||stable)return Action::none;
        press_=false;
        if(state_!=State::locked&&elapsed>=holdMs){
            state_=State::stopped;released_=false;return Action::localStop;
        }
        if(state_==State::locked&&elapsed>=holdMs&&elapsed<=maxHoldMs){
            state_=State::window;windowAt_=now;return Action::openWindow;
        }
        if(elapsed>0&&elapsed<=maxTapMs){
            if(state_==State::locked)return Action::offlineTap;
            if(state_==State::running)return Action::networkTap;
        }
        return Action::none;
    }
private:
    State state_=State::stopped;
    bool pending_=false,released_=false,press_=false;
    std::uint64_t began_=0,last_=0,pressedAt_=0,windowAt_=0;
};
}
