#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace koko::h3 {
inline constexpr std::uint8_t head_sensor_address = 0x68;
inline constexpr std::uint8_t head_output_register = 0x10;

// Si12T output register packs three two-bit intensities, low channel first.
constexpr std::array<std::uint8_t, 3> decode_head_sample(std::uint8_t raw) {
    return {static_cast<std::uint8_t>(raw & 3),
            static_cast<std::uint8_t>((raw >> 2) & 3),
            static_cast<std::uint8_t>((raw >> 4) & 3)};
}

constexpr bool valid_rgb565_size(std::size_t width, std::size_t height, std::size_t length) {
    if (width == 0 || width > 320 || height == 0 || height > 240) return false;
    return length >= width * height * 2 && length <= 320 * 240 * 2;
}
}
