#pragma once
#include <cstdint>
#include "ExpressionWire.hpp"

namespace koko::device {
// Candidate display gate, independent of IO. The caller must validate TLS, session,
// sequence, command identity and the echoed heartbeat anchor before calling it.
// now and anchor are the same device monotonic clock, in milliseconds.
class DisplayWindow {
public:
    static constexpr std::uint64_t maxAnchorAge = 2000;
    static constexpr std::uint64_t margin = 10; // provisional, validate on target
    static constexpr std::uint64_t maxGeneration = 9007199254740991ULL;

    void disconnect() {
        armed_ = false;
        pending_ = active_ = false;
    }

    void authorize(std::uint64_t generation, bool armed) {
        if (generation > maxGeneration || generation < generation_) { disconnect(); return; }
        if (generation != generation_ || !armed) pending_ = active_ = false;
        generation_ = generation;
        armed_ = armed;
    }

    void newSession() { disconnect(); generation_ = 0; clockSeen_ = false; }

    bool offer(std::uint64_t now, std::uint64_t anchor, std::uint32_t remaining,
               std::uint64_t generation, studio::Expression pose, bool longExpression = false) {
        expire(now);
        const auto ttl = longExpression ? 5000u : 2000u;
        if (!armed_ || pending_ || active_ || generation != generation_ ||
            remaining <= ttl - 2000 + margin || remaining > ttl || anchor > now ||
            now - anchor >= remaining - (ttl - 2000) - margin ||
            !allowedPose(pose)) return false;
        anchor_ = anchor;
        budget_ = remaining - margin;
        admitBudget_ = budget_ - (ttl - 2000);
        pose_ = pose;
        pending_ = true;
        return true;
    }

    // Invoked at frame submission, not packet receipt. Caller ACKs only after
    // successful submission; a failed submission or lost session clears output.
    bool beginFrame(std::uint64_t now, studio::Expression& pose) {
        expire(now);
        if (!armed_ || !pending_) return false;
        pending_ = false;
        active_ = true;
        pose = pose_;
        return true;
    }

    bool visible(std::uint64_t now) { expire(now); return active_; }
    std::uint64_t remaining(std::uint64_t now) {
        return visible(now) ? budget_ - (now - anchor_) : 0;
    }

private:
    void expire(std::uint64_t now) {
        if (clockSeen_ && now < lastNow_) {
            disconnect();
            return;
        }
        clockSeen_ = true;
        lastNow_ = now;
        if ((pending_ || active_) && (now < anchor_ || now - anchor_ >= (pending_ ? admitBudget_ : budget_))) {
            pending_ = active_ = false;
        }
    }
    bool armed_ = false, pending_ = false, active_ = false, clockSeen_ = false;
    std::uint64_t generation_ = 0, anchor_ = 0, budget_ = 0, admitBudget_ = 0, lastNow_ = 0;
    studio::Expression pose_ = studio::Expression::neutral;
};
}
