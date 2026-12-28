#pragma once
#include <cstdint>
#include "../KoKoH1/src/StudioPoses.hpp"

namespace koko::h3 {
// Immediate face reaction to a touch, without the PC: a smile when the touch
// starts, hearts or another fond face when the finger strokes across the head. A resting
// finger keeps the smile. Display only. The Host always wins.
class LocalReaction {
public:
    static constexpr std::uint64_t lingerMs = 1500;
    struct Input {
        bool allowed = false;  // not stopped here or by the Host, not pairing
        bool hostBusy = false; // the Host shows its own expression now
        bool lcd = false, head = false, stroke = false;
        studio::Expression greet = studio::Expression::happy, fond = studio::Expression::affection; // see PetTaste
    };

    // Call after the session step on every pass. show(pose) draws a new pose.
    template<class Show>
    void step(std::uint64_t now, const Input& in, Show show) {
        using studio::Expression;
        if (!in.allowed) {
            if (active_) show(Expression::neutral);
            active_ = false;
            waitRelease_ = in.lcd || in.head;
            return;
        }
        if (in.hostBusy) { active_ = false; return; }
        if (!in.lcd && !in.head) waitRelease_ = false;
        const bool touched = (in.lcd || in.head) && !waitRelease_;
        if (touched) {
            if (!active_) stroked_ = false;
            const bool fresh = in.head && in.stroke && !stroked_;
            stroked_ = stroked_ || fresh;
            const auto pose = fresh ? in.fond : stroked_ ? pose_ : in.head ? in.greet : Expression::happy;
            until_ = now + lingerMs;
            if (!active_ || pose != pose_) { active_ = true; pose_ = pose; show(pose); }
        } else if (active_ && now >= until_) {
            active_ = false;
            show(Expression::neutral);
        }
    }
    // End of the current reaction for the closing fade, or 0.
    std::uint64_t until() const { return active_ ? until_ : 0; }
private:
    bool active_ = false, waitRelease_ = false, stroked_ = false;
    studio::Expression pose_ = studio::Expression::neutral;
    std::uint64_t until_ = 0;
};
}
