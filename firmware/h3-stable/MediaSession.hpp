#pragma once
#include "MediaLink.hpp"

namespace koko::h3 {
enum class SendResult { sent, pending, failed };

// Media task side of the second connection. The Socket binding is written with
// the target integration. It needs, all called from this one task only:
//   bool open();   TLS, bearer token and upgrade on /device/v1/media. May block
//                  with a fixed bound, like koko_wss_open.
//   bool poll(void* context, bool (*text)(void*, std::string_view));
//                  Nonblocking read, like koko_wss_poll. Answers ping itself.
//                  Returns false on close, error, a binary message or false
//                  from the callback. The callback must not re-enter the socket.
//   bool sendText(std::string_view);
//   SendResult sendBinary(std::string_view);
//                  Nonblocking. pending: call again with the same bytes, part
//                  of them may already be written.
//   void close();  Drops the connection at once, unsent bytes included.
template<class Socket>
class MediaSession {
public:
    static constexpr std::uint64_t welcomeMs = 2000;
    MediaSession(Socket& socket, MediaLink& link) : socket_(socket), link_(link) {}
    MediaSession(const MediaSession&) = delete;
    MediaSession& operator=(const MediaSession&) = delete;

    // One pass. At most one chunk per call, with a cancel check right before it.
    // Returns true when an immediate next pass is useful.
    template<class Clock>
    bool step(Clock clock) {
        if (stage_ == Stage::closed) return connect(clock);
        if (link_.revoked(connection_)) return shut();
        if (stage_ == Stage::hello && clock() - since_ >= welcomeMs) return shut();
        if (!socket_.poll(this, &MediaSession::receive)) return shut();
        return stage_ == Stage::open && transfer();
    }
    bool connected() const { return stage_ == Stage::open; }
    bool active() const { return stage_ != Stage::closed; } // poll fast, also for the welcome

private:
    enum class Stage { closed, hello, open };

    template<class Clock>
    bool connect(Clock clock) {
        // A transfer never outlives or changes its connection.
        if (link_.jobWanted() != job_) { job_ = link_.jobWanted(); link_.markFinished(job_, false); }
        const auto wanted = link_.wanted();
        if (wanted == connection_) return false;
        connection_ = wanted;
        if (link_.revoked(wanted)) { link_.markClosed(wanted); return true; }
        binding_ = link_.binding();
        if (!socket_.open() || link_.revoked(wanted) || !device::mediaHelloFrame(hello_, binding_) ||
            !socket_.sendText(hello_.text())) return shut();
        since_ = clock();
        stage_ = Stage::hello;
        return true;
    }
    static bool receive(void* self, std::string_view text) { return static_cast<MediaSession*>(self)->accept(text); }
    // The welcome is the only message this image expects from the Host.
    bool accept(std::string_view text) {
        if (stage_ != Stage::hello || !welcome_.matches(text, binding_)) return false;
        stage_ = Stage::open;
        link_.markOpened(connection_);
        return true;
    }
    bool transfer() {
        if (!sending_) {
            if (link_.jobWanted() == job_) return false;
            job_ = link_.jobWanted();
            const auto& job = link_.job();
            chunks_.begin(job.command, job.data, job.size, job.kind, job.index);
            sending_ = true; partial_ = false;
        }
        const auto message = chunks_.message();
        if (link_.revoked(connection_)) return shut();
        if (link_.jobCancelled(job_)) {
            // A partly written chunk cannot be withdrawn, only cut off.
            if (partial_) return shut();
            finish(false);
            return true;
        }
        if (message.empty()) { finish(false); return true; }
        switch (socket_.sendBinary(message)) {
        case SendResult::sent: break;
        case SendResult::pending: partial_ = true; return false;
        case SendResult::failed: return shut();
        }
        partial_ = false;
        chunks_.advance();
        link_.progress(chunks_.sent());
        if (chunks_.done()) finish(true);
        return true;
    }
    void finish(bool complete) { sending_ = false; chunks_.clear(); link_.markFinished(job_, complete); }
    bool shut() {
        socket_.close();
        stage_ = Stage::closed;
        if (sending_) finish(false);
        link_.markClosed(connection_);
        return true;
    }

    Socket& socket_;
    MediaLink& link_;
    device::MediaBinding binding_{};
    device::MediaWelcome welcome_;
    device::WireOutput hello_{};
    device::ChunkPump chunks_;
    std::uint64_t since_ = 0;
    std::uint32_t connection_ = 0, job_ = 0;
    Stage stage_ = Stage::closed;
    bool sending_ = false, partial_ = false;
};
}
