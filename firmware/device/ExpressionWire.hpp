#pragma once
#include <array>
#include <string_view>
#include "DeviceProfile.hpp"
#include "../KoKoH1/src/StudioGeometry.hpp"

namespace koko::device {
struct ExpressionEntry {
    std::string_view name;
    studio::Expression pose;
};

inline constexpr std::array<ExpressionEntry,14> expressionEntries{{
    {"neutral", studio::Expression::neutral},
    {"happy", studio::Expression::happy},
    {"affection", studio::Expression::affection},
    {"sad", studio::Expression::sad},
    {"angry", studio::Expression::angry},
    {"sleepy", studio::Expression::sleepy},
    {"surprised", studio::Expression::surprised},
    {"curious", studio::Expression::curious},
    {"shy", studio::Expression::shy},
    {"wink", studio::Expression::wink},
    {"skeptical", studio::Expression::skeptical},
    {"thinking", studio::Expression::thinking},
    {"crying", studio::Expression::crying},
    {"offended", studio::Expression::offended},
}};

inline bool allowedPose(studio::Expression pose) {
#if KOKO_EXPRESSION_PREVIEW
    for (const auto& entry : expressionEntries)
        if (entry.pose == pose) return true;
    return false;
#else
    return pose == studio::Expression::affection || pose == studio::Expression::happy ||
           pose == studio::Expression::curious;
#endif
}
}
