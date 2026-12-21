#include "../h3-review/HeadSample.hpp"
#include <cassert>

constexpr bool all_samples_valid() {
    for (unsigned raw = 0; raw < 256; ++raw) {
        const auto zones = koko::h3::decode_head_sample(static_cast<std::uint8_t>(raw));
        if (zones[0] > 3 || zones[1] > 3 || zones[2] > 3 ||
            static_cast<unsigned>(zones[0] | (zones[1] << 2) | (zones[2] << 4)) != (raw & 63)) return false;
    }
    return true;
}
static_assert(all_samples_valid());

int main() {
    using koko::h3::decode_head_sample;
    static_assert(decode_head_sample(0x39)[0] == 1);
    static_assert(decode_head_sample(0x39)[1] == 2);
    static_assert(decode_head_sample(0x39)[2] == 3);
    static_assert(koko::h3::valid_rgb565_size(320, 240, 153600));
    static_assert(!koko::h3::valid_rgb565_size(320, 240, 153599));
    static_assert(!koko::h3::valid_rgb565_size(321, 240, 154080));
    static_assert(!koko::h3::valid_rgb565_size(0, 1, 0));
    static_assert(!koko::h3::valid_rgb565_size(1, 1, 153601));
    for (unsigned raw = 0; raw < 256; ++raw) {
        const auto zones = decode_head_sample(static_cast<std::uint8_t>(raw));
        assert(zones[0] <= 3 && zones[1] <= 3 && zones[2] <= 3);
        assert(static_cast<unsigned>(zones[0] | (zones[1] << 2) | (zones[2] << 4)) == (raw & 63));
    }
}
