#pragma once

#include <cstddef>
#include <cstdint>

// Inert: format constants, arithmetic and a byte buffer. Nothing here can play or record.
namespace koko::h3 {
inline constexpr char audio_format_name[] = "pcm16le16kMono";
inline constexpr std::uint32_t audio_sample_rate = 16000;
inline constexpr std::uint32_t audio_channels = 1;
inline constexpr std::uint32_t audio_sample_bytes = 2;
inline constexpr std::uint32_t audio_bytes_per_ms = audio_sample_rate * audio_channels * audio_sample_bytes / 1000;

inline constexpr std::uint32_t audio_chunk_ms = 40;
inline constexpr std::uint32_t audio_chunk_bytes = audio_chunk_ms * audio_bytes_per_ms;

inline constexpr std::uint32_t speaker_max_ms = 30000;
inline constexpr std::uint32_t speaker_max_bytes = speaker_max_ms * audio_bytes_per_ms;
inline constexpr std::uint32_t speaker_prefill_bytes = 16000;
inline constexpr std::uint32_t speaker_buffer_bytes = 1000 * audio_bytes_per_ms;
inline constexpr std::uint32_t speaker_max_underrun_ms = 500;

inline constexpr std::uint32_t microphone_min_ms = 500;
inline constexpr std::uint32_t microphone_max_ms = 15000;
inline constexpr std::uint32_t microphone_max_bytes = microphone_max_ms * audio_bytes_per_ms;

constexpr bool valid_audio_chunk(std::size_t bytes) {
    return bytes > 0 && bytes <= audio_chunk_bytes && bytes % audio_sample_bytes == 0;
}

constexpr bool valid_speaker_total(std::uint32_t bytes) {
    return bytes > 0 && bytes <= speaker_max_bytes && bytes % audio_sample_bytes == 0;
}

constexpr bool valid_microphone_duration(std::uint32_t ms) {
    return ms >= microphone_min_ms && ms <= microphone_max_ms;
}

// Zero for a duration outside the contract.
constexpr std::uint32_t microphone_bytes(std::uint32_t ms) {
    return valid_microphone_duration(ms) ? ms * audio_bytes_per_ms : 0;
}

// Buffered bytes needed before playback may start. Zero for an invalid total.
constexpr std::uint32_t speaker_start_bytes(std::uint32_t total) {
    if (!valid_speaker_total(total)) return 0;
    return total < speaker_prefill_bytes ? total : speaker_prefill_bytes;
}

// Rounded up, so a deadline never cuts the last samples.
constexpr std::uint32_t audio_duration_ms(std::uint32_t bytes) {
    return bytes / audio_bytes_per_ms + (bytes % audio_bytes_per_ms ? 1 : 0);
}

constexpr std::int16_t decode_pcm16le(std::uint8_t low, std::uint8_t high) {
    const std::int32_t value = low | (high << 8);
    return static_cast<std::int16_t>(value < 0x8000 ? value : value - 0x10000);
}

// Bounded ring over caller-owned storage, at most one second. Whole samples only.
// Not synchronized: one owner, or the caller serializes access.
class PcmRing {
public:
    // Unusable storage gives a ring of capacity zero that accepts nothing.
    constexpr PcmRing(std::uint8_t* storage, std::size_t bytes)
        : storage_(storage),
          capacity_(storage && bytes % audio_sample_bytes == 0 && bytes <= speaker_buffer_bytes ? bytes : 0) {}
    PcmRing(const PcmRing&) = delete;
    PcmRing& operator=(const PcmRing&) = delete;

    // All or nothing. False means overflow or an invalid chunk; the content is unchanged.
    constexpr bool write(const std::uint8_t* data, std::size_t bytes) {
        if (!data || !valid_audio_chunk(bytes) || bytes > capacity_ - size_) return false;
        std::size_t tail = head_ + size_;
        if (tail >= capacity_) tail -= capacity_;
        for (std::size_t i = 0; i < bytes; ++i) {
            storage_[tail] = data[i];
            if (++tail == capacity_) tail = 0;
        }
        size_ += bytes;
        return true;
    }

    // Returns the bytes copied, always whole samples.
    constexpr std::size_t read(std::uint8_t* output, std::size_t bytes) {
        if (!output) return 0;
        if (bytes > size_) bytes = size_;
        bytes -= bytes % audio_sample_bytes;
        for (std::size_t i = 0; i < bytes; ++i) {
            output[i] = storage_[head_];
            if (++head_ == capacity_) head_ = 0;
        }
        size_ -= bytes;
        return bytes;
    }

    // Overwrites all storage, for Stop and for finished microphone data.
    constexpr void wipe() {
        for (std::size_t i = 0; i < capacity_; ++i) storage_[i] = 0;
        head_ = 0;
        size_ = 0;
    }

    constexpr std::size_t size() const { return size_; }
    constexpr std::size_t capacity() const { return capacity_; }
    constexpr std::size_t free_bytes() const { return capacity_ - size_; }

private:
    std::uint8_t* storage_;
    std::size_t capacity_, head_ = 0, size_ = 0;
};
}
