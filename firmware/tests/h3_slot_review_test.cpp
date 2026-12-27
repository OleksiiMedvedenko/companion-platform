#include "../h3-stable/SlotReview.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace koko;
using h1::Record;
using h1::Review;

int main() {
    Record h3{3, {}, 1, 0xed4a5011}, h213{2, {}, 2, 0x55f63774};
    std::memset(h3.label, 255, 20);
    std::memset(h213.label, 255, 20);
    assert(h3::classifySlots(h3, h213, 1, 2, true) == Review::trial);
    assert(h3::classifySlots(h3, h213, 1, 2, false) == Review::blocked);
    assert(h3::classifySlots(h3, h213, 2, 2, true) == Review::blocked);
    assert(h3::classifySlots(h3, h213, 1, 1, true) == Review::blocked);
    assert(h3::classifySlots(h213, h3, 2, 1, true) == Review::blocked);
    for (unsigned i = 0; i < 512; ++i) {
        Record x = h3, y = h213;
        auto* bytes = reinterpret_cast<unsigned char*>(i < 256 ? &x : &y);
        bytes[(i % 256) / 8] ^= static_cast<unsigned char>(1u << (i % 8));
        assert(h3::classifySlots(x, y, x.state, y.state, true) == Review::blocked);
    }
    for (const unsigned state : {0u, 3u, 4u, 0xffffffffu}) {
        Record x = h3;
        x.state = state;
        assert(h3::classifySlots(x, h213, state, 2, true) == Review::blocked);
    }
    h3.state = 2;
    assert(h3::classifySlots(h3, h213, 2, 2, true) == Review::alreadyValid);
    // The old layout, H3 over H2.13 beside factory firmware, must not start.
    Record factory{1, {}, 2, 0x4743989a}, old{2, {}, 1, 0x55f63774};
    std::memset(factory.label, 255, 20);
    std::memset(old.label, 255, 20);
    assert(h3::classifySlots(factory, old, 2, 1, true) == Review::blocked);
    // H2.13 stays blocked, before display init, until the first record is restored.
    Record aborted{3, {}, 4, 0xed4a5011};
    std::memset(aborted.label, 255, 20);
    assert(h1::classify(aborted, h213, 4, 2, true) == Review::blocked);
    assert(h1::classify(factory, h213, 2, 2, true) == Review::alreadyValid);
    std::puts("slot review");
}
