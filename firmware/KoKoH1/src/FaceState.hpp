#pragma once

#include <cstdint>

namespace koko {

struct FaceFrame {
    bool happy = false;
    bool blinking = false;

    bool operator==(const FaceFrame& other) const {
        return happy == other.happy && blinking == other.blinking;
    }
};

class FaceState {
public:
    static constexpr std::uint32_t debounceMs = 30;
    static constexpr std::uint32_t happyMs = 1500;
    static constexpr std::uint32_t cooldownMs = 2000;
    static constexpr std::uint32_t blinkIntervalMs = 4000;
    static constexpr std::uint32_t blinkMs = 160;

    explicit FaceState(std::uint32_t now)
        : rawSince_(now), blinkSince_(now), happySince_(now) {}

    // Returns true once per admitted press. The input is LCD contact, not a head zone.
    bool update(std::uint32_t now, bool pressed) {
        if (pressed != raw_) {
            raw_ = pressed;
            rawSince_ = now;
        }
        if (happy_ && elapsed(now, happySince_) >= happyMs) {
            happy_ = false;
        }
        if (cooling_ && elapsed(now, happySince_) >= cooldownMs) {
            cooling_ = false;
        }
        if (blinking_) {
            if (elapsed(now, blinkSince_) >= blinkMs) {
                blinking_ = false;
                blinkSince_ = now;
            }
        } else if (elapsed(now, blinkSince_) >= blinkIntervalMs) {
            blinking_ = true;
            blinkSince_ = now;
        }
        if (stable_ != raw_ && elapsed(now, rawSince_) >= debounceMs) {
            stable_ = raw_;
            if (stable_ && !cooling_) {
                happy_ = true;
                cooling_ = true;
                happySince_ = now;
                return true;
            }
        }
        return false;
    }

    bool stablePressed() const { return stable_; }

    FaceFrame frame() const { return {happy_, blinking_}; }

private:
    static std::uint32_t elapsed(std::uint32_t now, std::uint32_t since) {
        return now - since;
    }

    std::uint32_t rawSince_;
    std::uint32_t blinkSince_;
    std::uint32_t happySince_;
    bool raw_ = false;
    bool stable_ = false;
    bool happy_ = false;
    bool cooling_ = false;
    bool blinking_ = false;
};

} // namespace koko
