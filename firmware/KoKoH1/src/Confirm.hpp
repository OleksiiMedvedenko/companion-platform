#pragma once
#include <cstdint>
namespace koko::h1 {
// Fresh hold after review, followed by debounced release. Ignore a held boot.
class Consent {
    enum class Phase { idle, armed, holding, release, done };
    Phase phase = Phase::idle;
    std::uint32_t start = 0;
public:
    bool poll(std::uint32_t now, bool healthy, bool raw, bool stable) {
        if (phase == Phase::done) return false;
        if (!healthy) { phase = Phase::idle; return false; }
        switch (phase) {
        case Phase::idle:
            if (!raw && !stable) phase = Phase::armed;
            break;
        case Phase::armed:
            if (raw && stable) { start = now; phase = Phase::holding; }
            break;
        case Phase::holding:
            if (!raw || !stable || now-start > 8000) phase = Phase::idle;
            else if (now-start >= 3000) phase = Phase::release;
            break;
        case Phase::release:
            if (now-start > 8000) phase = Phase::idle;
            else if (!raw && !stable) { phase = Phase::done; return true; }
            break;
        case Phase::done: break;
        }
        return false;
    }
};
bool confirmOnce();
}
