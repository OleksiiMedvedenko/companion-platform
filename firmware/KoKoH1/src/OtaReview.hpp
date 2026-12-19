#pragma once
#include <cstdint>

namespace koko::h1 {
// Only the reviewed two-slot sequence is supported. Never construct flash data.
struct Record {
    std::uint32_t sequence;
    std::uint8_t label[20];
    std::uint32_t state;
    std::uint32_t crc;
};
static_assert(sizeof(Record) == 32);
enum class Review { blocked, trial, alreadyValid };
Review inspectOta();
inline Review classify(const Record& factory, const Record& candidate,
                       unsigned sdkFactory, unsigned sdkCandidate, bool fallback) {
    // CRC constants for LE sequences 1 and 2, checked independently with Python.
    if (!fallback || factory.sequence != 1 || factory.crc != 0x4743989a ||
        factory.state != 2 || sdkFactory != 2 || candidate.sequence != 2 ||
        candidate.crc != 0x55f63774 || sdkCandidate != candidate.state)
        return Review::blocked;
    for (auto v : factory.label) if (v != 0xff) return Review::blocked;
    for (auto v : candidate.label) if (v != 0xff) return Review::blocked;
    if (candidate.state == 1) return Review::trial;
    if (candidate.state == 2) return Review::alreadyValid;
    return Review::blocked;
}
}
