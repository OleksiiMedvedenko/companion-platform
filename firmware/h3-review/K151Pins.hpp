#pragma once
#include <array>
#include <cstddef>

namespace koko::h3 {
// M5Stack StackChan board configuration at the pinned REF-003 revision.
inline constexpr std::array<int, 8> k151_camera_data{39, 40, 41, 42, 15, 16, 48, 47};
inline constexpr int k151_vsync = 46, k151_href = 38, k151_pclk = 45;
inline constexpr int k151_i2c_sda = 12, k151_i2c_scl = 11, k151_i2c_port = 1;
inline constexpr int k151_servo_tx = 6, k151_servo_rx = 7;
inline constexpr int k151_external_clock_hz = 20000000;
inline constexpr std::array<int, 11> k151_camera_pins{
    k151_camera_data[0], k151_camera_data[1], k151_camera_data[2], k151_camera_data[3],
    k151_camera_data[4], k151_camera_data[5], k151_camera_data[6], k151_camera_data[7],
    k151_vsync, k151_href, k151_pclk};
// Selected board peripherals; this is not an exhaustive electrical validation.
inline constexpr std::array<int, 14> k151_reserved_pins{12, 11, 3, 35, 36, 37, 21, 6, 7, 0, 13, 14, 33, 34};
template<std::size_t N, std::size_t M>
constexpr bool disjoint_pins(const std::array<int, N>& a, const std::array<int, M>& b) {
    for (int x : a) for (int y : b) if (x == y) return false;
    return true;
}
constexpr bool valid_shared_port(int port) { return port == k151_i2c_port; }
static_assert(disjoint_pins(k151_camera_pins, k151_reserved_pins));
}
