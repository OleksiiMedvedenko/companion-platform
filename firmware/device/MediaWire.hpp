#pragma once
#include <cstring>
#include "DeviceWire.hpp"

namespace koko::device {
// Codec for the second connection of contracts/device/v2-capabilities.
struct MediaBinding { Uuid session{}, device{}, boot{}, grant{}; };

inline bool mediaHelloFrame(WireOutput& out, const MediaBinding& b) {
    out.clear();
    if (b.session == Uuid{} || b.device == Uuid{} || b.boot == Uuid{} || b.grant == Uuid{}) return false;
    return out.format("{\"v\":1,\"type\":\"media.hello\",\"seq\":1,\"sessionId\":\"%s\",\"deviceId\":\"%s\",\"bootId\":\"%s\",\"grantId\":\"%s\",\"contractHash\":\"%s\"}",
        uuidText(b.session).data(), uuidText(b.device).data(), uuidText(b.boot).data(), uuidText(b.grant).data(), wireRevision);
}

// True only for the exact echo of this binding.
class MediaWelcome {
public:
    bool matches(std::string_view text, const MediaBinding& b) {
        return json_.parse(text) && json_.object(0, 8) && one("v") && one("seq") &&
            json_.equals(json_.find(0, "type"), "media.welcome") && id("sessionId", b.session) && id("deviceId", b.device) &&
            id("bootId", b.boot) && id("grantId", b.grant) && json_.equals(json_.find(0, "contractHash"), wireRevision);
    }
private:
    bool one(std::string_view key) const { std::uint64_t n = 0; return json_.number(json_.find(0, key), 1, 1, n); }
    bool id(std::string_view key, const Uuid& expected) const {
        std::array<char, DeviceJson::maxString + 1> buffer{}; std::size_t size = 0; Uuid value{};
        return json_.string(json_.find(0, key), buffer, size) && parseUuid({buffer.data(), size}, value) && value == expected;
    }
    DeviceJson json_;
};

enum class MediaKind : std::uint8_t { camera = 1, speaker = 2, microphone = 3, view = 4 };
inline constexpr std::size_t mediaHeaderBytes = 24, mediaMessageBytes = 4096;
inline constexpr std::size_t cameraPayloadBytes = mediaMessageBytes - mediaHeaderBytes;
inline constexpr std::uint32_t cameraFrameBytes = 320 * 240 * 2;
inline constexpr std::uint32_t viewPictureBytes = 65536; // the largest JPEG picture of a live view
constexpr std::uint32_t cameraChunks(std::uint32_t size) { return (size + cameraPayloadBytes - 1) / cameraPayloadBytes; }
static_assert(cameraPayloadBytes == 4072 && cameraFrameBytes == 153600);

constexpr std::array<std::uint8_t, mediaHeaderBytes> mediaHeader(MediaKind kind, bool final, std::uint32_t index, const Uuid& command) {
    std::array<std::uint8_t, mediaHeaderBytes> h{};
    h[0] = 1;
    h[1] = static_cast<std::uint8_t>(kind);
    h[2] = final ? 1 : 0;
    for (std::size_t i = 0; i < 4; ++i) h[4 + i] = static_cast<std::uint8_t>(index >> (24 - 8 * i));
    for (std::size_t i = 0; i < command.size(); ++i) h[8 + i] = command[i];
    return h;
}
constexpr bool mediaHeaderCheck() {
    constexpr Uuid id{0x79, 0x71, 0xa6, 0xdf, 0x70, 0x14, 0x42, 0xf4, 0x99, 0x84, 0x69, 0x65, 0x7f, 0xb6, 0x5e, 0x38};
    constexpr auto h = mediaHeader(MediaKind::camera, true, 0x01020325, id);
    return h[0] == 1 && h[1] == 1 && h[2] == 1 && h[3] == 0 && h[4] == 1 && h[5] == 2 && h[6] == 3 && h[7] == 0x25 &&
        h[8] == 0x79 && h[23] == 0x38;
}
static_assert(mediaHeaderCheck());

// Splits one snapshot or one picture of a live view into binary messages. A message stays unchanged until
// advance(), so a nonblocking socket can be offered the same bytes again.
class ChunkPump {
public:
    void begin(const Uuid& command, const std::uint8_t* data, std::uint32_t size, MediaKind kind = MediaKind::camera, std::uint32_t index = 0) {
        command_ = command; data_ = data; size_ = data ? size : 0;
        kind_ = kind; index_ = index;
        sent_ = 0; length_ = 0;
    }
    bool done() const { return sent_ == size_; }
    std::uint32_t sent() const { return sent_; }
    std::string_view message() {
        if (done()) return {};
        if (!length_) {
            const auto left = static_cast<std::size_t>(size_ - sent_);
            length_ = left < cameraPayloadBytes ? left : cameraPayloadBytes;
            const auto header = mediaHeader(kind_, length_ == left, index_, command_);
            std::memcpy(buffer_.data(), header.data(), header.size());
            std::memcpy(buffer_.data() + header.size(), data_ + sent_, length_);
        }
        return {buffer_.data(), mediaHeaderBytes + length_};
    }
    // Leaves no picture data behind.
    void clear() { buffer_.fill(0); data_ = nullptr; size_ = sent_ = index_ = 0; length_ = 0; }
    void advance() { sent_ += static_cast<std::uint32_t>(length_); length_ = 0; ++index_; }
private:
    std::array<char, mediaMessageBytes> buffer_{};
    Uuid command_{};
    const std::uint8_t* data_ = nullptr;
    MediaKind kind_ = MediaKind::camera;
    std::uint32_t size_ = 0, sent_ = 0, index_ = 0;
    std::size_t length_ = 0;
};

struct MediaFrame { std::array<char, mediaMessageBytes + 8> bytes{}; std::size_t size = 0; };
// Masked final client frame, opcode 2. Same mask rule as ws::encode. That
// encoder stays text-only so the control connection cannot emit binary.
inline bool encodeBinary(std::string_view data, const std::array<std::uint8_t, 4>& mask, MediaFrame& frame) {
    frame.size = 0;
    if (data.size() <= mediaHeaderBytes || data.size() > mediaMessageBytes) return false;
    std::size_t pos = 2;
    frame.bytes[0] = static_cast<char>(0x82);
    if (data.size() < 126) frame.bytes[1] = static_cast<char>(0x80 | data.size());
    else {
        frame.bytes[1] = static_cast<char>(0xfe);
        frame.bytes[pos++] = static_cast<char>(data.size() >> 8);
        frame.bytes[pos++] = static_cast<char>(data.size() & 255);
    }
    for (const auto value : mask) frame.bytes[pos++] = static_cast<char>(value);
    for (std::size_t i = 0; i < data.size(); ++i)
        frame.bytes[pos++] = static_cast<char>(static_cast<std::uint8_t>(data[i]) ^ mask[i % 4]);
    frame.size = pos;
    return true;
}
}
