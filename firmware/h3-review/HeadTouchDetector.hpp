#pragma once

#include "HeadSample.hpp"
#include <array>
#include <cstdint>

namespace koko::h3 {
// PROVISIONAL until measured on the unit. Threshold and poll period follow the vendor code.
// Zone 1 is the lowest sensor channel. The pinned vendor sources disagree on the physical
// direction: BSP documents the highest channel as the front of the head.
inline constexpr std::array<std::uint8_t, 3> head_channel_zone{1, 2, 3};
inline constexpr std::uint8_t head_touch_threshold = 1;
inline constexpr std::uint8_t head_press_samples = 2;
inline constexpr std::uint8_t head_release_samples = 2;
inline constexpr std::uint8_t head_move_samples = 2;
inline constexpr std::uint32_t head_max_sample_gap_ms = 500;

// Fixed by WIRE.md.
inline constexpr std::uint32_t head_stuck_ms = 10000;
inline constexpr std::uint32_t head_event_interval_ms = 2000;

struct HeadTouchEvent {
    std::uint8_t zone = 0;
    std::uint16_t held_ms = 0;
};

// Pure state machine. Time is a wrapping millisecond counter.
class HeadTouchDetector {
public:
    // Returns true when event was filled. A touch over several zones reports the strongest one.
    constexpr bool sample(std::uint32_t now, std::uint8_t raw, HeadTouchEvent& event) {
        if (limited_ && now - last_event_ >= head_event_interval_ms) limited_ = false;
        if (sampled_ && now - last_sample_ > head_max_sample_gap_ms) {
            // The finger may have moved unseen, so an open touch has no trustworthy duration.
            if (state_ == State::touching) {
                state_ = State::blocked;
                ++interrupted_;
            }
            streak_ = 0;
        }
        sampled_ = true;
        last_sample_ = now;

        const auto levels = decode_head_sample(raw);
        bool active = false;
        for (const auto level : levels) active = active || level >= head_touch_threshold;

        if (state_ == State::blocked) {
            streak_ = active ? 0 : static_cast<std::uint8_t>(streak_ + 1);
            if (streak_ >= head_release_samples) {
                state_ = State::idle;
                streak_ = 0;
            }
            return false;
        }
        if (state_ == State::idle) {
            if (!active) {
                streak_ = 0;
                return false;
            }
            if (streak_ == 0) {
                started_ = now;
                weights_ = {};
                anchor_ = none;
                away_ = 0;
                moved_ = false;
            }
            accumulate(levels);
            if (++streak_ >= head_press_samples) {
                state_ = State::touching;
                streak_ = 0;
            }
            return false;
        }
        if (active) {
            streak_ = 0;
            accumulate(levels);
            if (now - started_ < head_stuck_ms) return false;
            state_ = State::blocked;
            return emit(now, head_stuck_ms, event);
        }
        if (streak_ == 0) released_ = now;
        if (++streak_ < head_release_samples) return false;
        state_ = State::idle;
        streak_ = 0;
        return emit(now, released_ - started_, event);
    }

    // Call when touch reporting becomes enabled. The rate limit is kept on purpose.
    constexpr void ignore_current_touch() {
        state_ = State::blocked;
        streak_ = 0;
    }

    // A touch that is still going on. Moving between zones does not end it.
    constexpr bool touching() const { return state_ == State::touching; }
    // The finger left the zone where this touch began. A finger resting on two
    // zones does not count, because the first zone still feels it.
    constexpr bool moved() const { return touching() && moved_; }

    constexpr std::uint32_t dropped() const { return dropped_; }
    constexpr std::uint32_t interrupted() const { return interrupted_; }

private:
    enum class State : std::uint8_t { blocked, idle, touching };

    constexpr void accumulate(const std::array<std::uint8_t, 3>& levels) {
        std::size_t strongest = 0;
        bool tie = false;
        for (std::size_t i = 0; i < levels.size(); ++i) {
            weights_[i] += levels[i];
            if (i == 0) continue;
            if (levels[i] > levels[strongest]) { strongest = i; tie = false; }
            else if (levels[i] == levels[strongest]) tie = true;
        }
        if (anchor_ == none) {
            if (!tie) anchor_ = static_cast<std::uint8_t>(strongest);
            return;
        }
        away_ = levels[anchor_] == 0 ? static_cast<std::uint8_t>(away_ + 1) : 0;
        if (away_ >= head_move_samples) { moved_ = true; away_ = head_move_samples; }
    }

    constexpr bool emit(std::uint32_t now, std::uint32_t held, HeadTouchEvent& event) {
        if (limited_) {
            ++dropped_;
            return false;
        }
        std::size_t strongest = 0;
        for (std::size_t i = 1; i < weights_.size(); ++i)
            if (weights_[i] > weights_[strongest]) strongest = i;
        event.zone = head_channel_zone[strongest];
        event.held_ms = static_cast<std::uint16_t>(held < head_stuck_ms ? held : head_stuck_ms);
        limited_ = true;
        last_event_ = now;
        return true;
    }

    // Blocked at start, so a touch already present is never reported.
    State state_ = State::blocked;
    std::uint8_t streak_ = 0;
    bool sampled_ = false;
    bool limited_ = false;
    static constexpr std::uint8_t none = 0xff;
    std::uint8_t anchor_ = none, away_ = 0;
    bool moved_ = false;
    std::array<std::uint32_t, 3> weights_{};
    std::uint32_t started_ = 0, released_ = 0, last_sample_ = 0, last_event_ = 0;
    std::uint32_t dropped_ = 0, interrupted_ = 0;
};
}
