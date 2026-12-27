#pragma once
#include "../KoKoH1/src/OtaReview.hpp"

namespace koko::h3 {
// H3 runs only from OTA0 with sequence 3. OTA1 keeps the accepted H2.13 with
// sequence 2, so a failed trial starts H2.13 and not the factory firmware.
inline h1::Review classifySlots(const h1::Record& candidate, const h1::Record& fallback,
                                unsigned sdkCandidate, unsigned sdkFallback, bool rollback) {
    // CRC constants for LE sequences 3 and 2, checked independently with Python.
    if (!rollback || candidate.sequence != 3 || candidate.crc != 0xed4a5011 || sdkCandidate != candidate.state ||
        fallback.sequence != 2 || fallback.crc != 0x55f63774 || fallback.state != 2 || sdkFallback != 2)
        return h1::Review::blocked;
    for (auto v : candidate.label) if (v != 0xff) return h1::Review::blocked;
    for (auto v : fallback.label) if (v != 0xff) return h1::Review::blocked;
    if (candidate.state == 1) return h1::Review::trial;
    if (candidate.state == 2) return h1::Review::alreadyValid;
    return h1::Review::blocked;
}
h1::Review inspectSlots(); // reads only
}
