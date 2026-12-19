#pragma once
#include <cstdint>

namespace koko::h1 {
// Diagnostic only. No flash authority, persistent state or OTA calls.
class BootCheck {
public:
    enum class State { blocked, observing, readyForReview };

    void begin(bool otaChecksPassed, bool guardReached, bool psramAvailable) {
        if (started_) return;
        started_ = true;
        if (otaChecksPassed && guardReached && psramAvailable)
            state_ = State::observing;
    }

    // Sample every loop. Require an initial idle input and a debounced release.
    void touch(bool admitted, bool raw, bool stable) {
        if (state_ != State::observing) return;
        if (!raw && !stable) {
            armed_ = true;
            if (sawPress_) released_ = true;
        }
        if (armed_ && admitted && raw && stable) sawPress_ = true;
    }

    // Called after pushSprite returns. This cannot verify physical pixels.
    State observe(std::uint64_t ms, bool resourcesOk) {
        if (state_ == State::blocked) return state_;
        if (!resourcesOk || ms < last_ || ms - last_ > 1000) {
            state_ = State::blocked;
            return state_;
        }
        last_ = ms;
        if (frames_ < 50) ++frames_;
        if (ms >= 10000 && frames_ >= 50 && released_)
            state_ = State::readyForReview;
        return state_;
    }
private:
    State state_ = State::blocked;
    std::uint64_t last_ = 0;
    unsigned frames_ = 0;
    bool started_ = false, armed_ = false, sawPress_ = false, released_ = false;
};
}
