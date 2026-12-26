#pragma once
#include <new>
#include "../device/WebSocketFrames.hpp"
#include "MediaSession.hpp"

namespace koko::h3 {
// PROVISIONAL, set from target measurements. A TLS context takes two 16 KB
// buffers from internal RAM plus the handshake. The reserve is for Wi-Fi and
// for the control connection, which must survive a failed media connection.
inline constexpr std::size_t mediaTlsBuffer = 16384 + 1024;
inline constexpr std::size_t mediaTlsNeed = 2 * mediaTlsBuffer + 16 * 1024;
inline constexpr std::size_t mediaHeapReserve = 24 * 1024;
constexpr bool mediaHeapReady(std::size_t free, std::size_t largest) {
    return free >= mediaTlsNeed + mediaHeapReserve && largest >= mediaTlsBuffer;
}

// WebSocket framing of the media connection, one task only. The Transport is an
// upgraded TLS stream:
//   bool open(); void close();
//   int read(char*, size_t), write(const char*, size_t);  0 would block, <0 ended.
//        After 0 write() is called again with the same bytes.
//   bool random(std::array<std::uint8_t, 4>&); std::uint64_t now(); void yield();
template<class Transport>
class MediaSocket {
public:
    static constexpr std::uint64_t writeMs = 500;
    explicit MediaSocket(Transport& transport) : transport_(transport) {}
    MediaSocket(const MediaSocket&) = delete;
    MediaSocket& operator=(const MediaSocket&) = delete;

    bool open() {
        close();
        open_ = transport_.open();
        if (!open_) transport_.close();
        return open_;
    }
    void close() {
        transport_.close();
        open_ = flushed_ = false;
        wipe();
        // Reset in place: assigning a fresh Receiver would put 4 KB on the stack.
        receiver_.~Receiver();
        new (&receiver_) device::ws::Receiver();
    }
    bool poll(void* context, bool (*text)(void*, std::string_view)) {
        using device::ws::Kind;
        if (!open_) return false;
        const int size = transport_.read(input_.data(), input_.size());
        if (size == 0) return true;
        const bool ok = size > 0 && receiver_.feed({input_.data(), static_cast<std::size_t>(size)}, [&](Kind kind, std::string_view data) {
            if (kind == Kind::text) return text(context, data);
            if (kind == Kind::ping) return send(Kind::pong, data);
            if (kind == Kind::close) { send(Kind::close, data); return false; }
            return true;
        });
        if (!ok) close();
        return ok;
    }
    bool sendText(std::string_view data) {
        const bool ok = open_ && send(device::ws::Kind::text, data);
        if (!ok) close();
        return ok;
    }
    SendResult sendBinary(std::string_view data) {
        if (!open_) return SendResult::failed;
        if (flushed_) { flushed_ = false; return SendResult::sent; }
        if (!binary_.size) {
            std::array<std::uint8_t, 4> mask{};
            if (!transport_.random(mask) || !device::encodeBinary(data, mask, binary_)) { close(); return SendResult::failed; }
        }
        const int size = transport_.write(binary_.bytes.data() + offset_, binary_.size - offset_);
        if (size < 0) { close(); return SendResult::failed; }
        offset_ += static_cast<std::size_t>(size);
        if (offset_ < binary_.size) return SendResult::pending;
        wipe();
        return SendResult::sent;
    }

private:
    // The mask is in the frame, so a masked chunk is still a readable picture.
    void wipe() { binary_.bytes.fill(0); binary_.size = offset_ = 0; }
    bool writeAll(const char* data, std::size_t size) {
        const auto end = transport_.now() + writeMs;
        while (size) {
            if (transport_.now() >= end) return false;
            const int wrote = transport_.write(data, size);
            if (wrote < 0) return false;
            if (!wrote) { transport_.yield(); continue; }
            data += wrote; size -= static_cast<std::size_t>(wrote);
        }
        return true;
    }
    bool send(device::ws::Kind kind, std::string_view data) {
        // Another frame must not start inside a partly written chunk.
        if (binary_.size) {
            if (!writeAll(binary_.bytes.data() + offset_, binary_.size - offset_)) return false;
            wipe(); flushed_ = true;
        }
        std::array<std::uint8_t, 4> mask{};
        return transport_.random(mask) && device::ws::encode(kind, data, mask, frame_) && writeAll(frame_.bytes.data(), frame_.size);
    }
    Transport& transport_;
    device::ws::Receiver receiver_{};
    device::ws::Frame frame_{};
    device::MediaFrame binary_{};
    std::array<char, 1024> input_{};
    std::size_t offset_ = 0;
    bool open_ = false, flushed_ = false;
};
}
