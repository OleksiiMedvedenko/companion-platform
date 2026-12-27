#pragma once
#include "ServoWire.hpp"

namespace koko::h3 {
// Extremes of one servo during one move, for the report.
struct ServoReading {
    int first = 0, last = 0, low = 0, high = 0;  // raw position
    int load = 0, current = 0;                   // largest size seen
    int decivoltsLow = 0, decivoltsHigh = 0, celsius = 0;
    std::uint8_t errors = 0;                     // every error bit seen
    unsigned good = 0, missing = 0;

    constexpr void add(const ServoFeedback& f) {
        const auto size = [](int value) { return value < 0 ? -value : value; };
        if (!good++) { first = low = high = f.raw; decivoltsLow = decivoltsHigh = f.decivolts; }
        last = f.raw;
        if (f.raw < low) low = f.raw;
        if (f.raw > high) high = f.raw;
        if (size(f.load) > load) load = size(f.load);
        if (size(f.current) > current) current = size(f.current);
        if (f.decivolts < decivoltsLow) decivoltsLow = f.decivolts;
        if (f.decivolts > decivoltsHigh) decivoltsHigh = f.decivolts;
        if (f.celsius > celsius) celsius = f.celsius;
        errors |= f.error;
    }
};
}
