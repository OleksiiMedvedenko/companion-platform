#include "../h3-review/AudioFormat.hpp"
#include <cassert>
#include <string_view>
#include <type_traits>

using namespace koko::h3;

// Literal contract values, so a changed constant fails here.
static_assert(std::string_view(audio_format_name) == "pcm16le16kMono");
static_assert(audio_sample_rate == 16000 && audio_bytes_per_ms == 32 && audio_chunk_bytes == 1280);
static_assert(speaker_max_bytes == 960000 && speaker_buffer_bytes == 32000 && speaker_prefill_bytes == 16000);
static_assert(microphone_max_bytes == 480000 && speaker_max_underrun_ms == 500);
static_assert(valid_audio_chunk(2) && valid_audio_chunk(640) && valid_audio_chunk(1280));
static_assert(!valid_audio_chunk(0) && !valid_audio_chunk(641) && !valid_audio_chunk(1282));
static_assert(valid_speaker_total(2) && valid_speaker_total(960000));
static_assert(!valid_speaker_total(0) && !valid_speaker_total(3) && !valid_speaker_total(960002));
static_assert(microphone_bytes(500) == 16000 && microphone_bytes(15000) == 480000);
static_assert(microphone_bytes(499) == 0 && microphone_bytes(15001) == 0 && microphone_bytes(0xFFFFFFFFu) == 0);
static_assert(speaker_start_bytes(640) == 640 && speaker_start_bytes(16000) == 16000);
static_assert(speaker_start_bytes(960000) == 16000 && speaker_start_bytes(3) == 0);
static_assert(audio_duration_ms(0) == 0 && audio_duration_ms(2) == 1 && audio_duration_ms(960000) == 30000);
static_assert(audio_duration_ms(0xFFFFFFFFu) == 134217728u);
static_assert(decode_pcm16le(0x00, 0x00) == 0 && decode_pcm16le(0xFF, 0x7F) == 32767);
static_assert(decode_pcm16le(0x00, 0x80) == -32768 && decode_pcm16le(0xFF, 0xFF) == -1);
static_assert(decode_pcm16le(0x34, 0x12) == 0x1234);
static_assert(!std::is_copy_constructible_v<PcmRing>);

constexpr bool ring_wraps_and_stays_bounded() {
    std::uint8_t storage[10]{};
    PcmRing ring(storage, 8); // two guard bytes
    storage[8] = storage[9] = 0xAA;
    std::uint8_t next_in = 1, next_out = 1;
    for (int round = 0; round < 200; ++round) {
        std::uint8_t block[6]{};
        for (auto& value : block) value = next_in++;
        if (!ring.write(block, 6) || ring.size() != 6 || ring.free_bytes() != 2) return false;
        const std::uint8_t extra[4] = {0xEE, 0xEE, 0xEE, 0xEE};
        if (ring.write(extra, 4) || ring.size() != 6) return false; // overflow changes nothing
        std::uint8_t output[8]{};
        if (ring.read(output, 3) != 2 || ring.read(output + 2, 8) != 4 || ring.size() != 0) return false;
        for (int i = 0; i < 6; ++i)
            if (output[i] != next_out++) return false;
        if (ring.read(output, 8) != 0) return false;
    }
    return storage[8] == 0xAA && storage[9] == 0xAA;
}
static_assert(ring_wraps_and_stays_bounded());

constexpr bool ring_rejects_bad_input_and_wipes() {
    std::uint8_t storage[8]{};
    const std::uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    PcmRing ring(storage, 8);
    if (ring.write(nullptr, 2) || ring.write(data, 0) || ring.write(data, 3) || ring.read(nullptr, 2) != 0) return false;
    if (!ring.write(data, 8) || ring.free_bytes() != 0 || ring.write(data, 2)) return false;
    std::uint8_t output[2]{};
    if (ring.read(output, 2) != 2 || ring.read(output, 1) != 0) return false;
    ring.wipe();
    for (const auto value : storage)
        if (value != 0) return false;
    if (ring.size() != 0 || !ring.write(data, 8)) return false;
    PcmRing missing(nullptr, 8), odd(storage, 7), empty(storage, 0);
    return missing.capacity() == 0 && odd.capacity() == 0 && empty.capacity() == 0 && !missing.write(data, 2) &&
           !odd.write(data, 2) && !empty.write(data, 2) && missing.read(output, 2) == 0;
}
static_assert(ring_rejects_bad_input_and_wipes());

constexpr bool ring_holds_exactly_one_second() {
    std::uint8_t storage[speaker_buffer_bytes + 2]{};
    const std::uint8_t chunk[audio_chunk_bytes]{};
    PcmRing ring(storage, speaker_buffer_bytes);
    for (int i = 0; i < 25; ++i)
        if (!ring.write(chunk, sizeof(chunk))) return false;
    return !ring.write(chunk, 2) && PcmRing(storage, speaker_buffer_bytes + 2).capacity() == 0;
}
static_assert(ring_holds_exactly_one_second());

int main() {
    assert(ring_wraps_and_stays_bounded());
    assert(ring_rejects_bad_input_and_wipes());
    assert(ring_holds_exactly_one_second());
}
