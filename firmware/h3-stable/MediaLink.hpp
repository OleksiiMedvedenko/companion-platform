#pragma once
#include <atomic>
#include "../device/MediaWire.hpp"

namespace koko::h3 {
// Handoff between the control thread and the media task. Numbers only grow. A
// new connection or transfer is requested only after the last one was finished,
// so the plain fields never have two users.
class MediaLink {
public:
    struct Job {
        device::Uuid command{}; const std::uint8_t* data = nullptr; std::uint32_t size = 0;
        device::MediaKind kind = device::MediaKind::camera; std::uint32_t index = 0; // of its first chunk
    };

    // Control thread.
    bool idle() const { return closed_.load(std::memory_order_acquire) == issued_; }
    bool requested() const { return issued_ != ended_; }
    void open(const device::MediaBinding& binding) {
        if (!idle()) return;
        binding_ = binding;
        wanted_.store(++issued_, std::memory_order_release);
    }
    void close() {
        ended_ = issued_;
        revoked_.store(issued_, std::memory_order_seq_cst);
    }
    bool opened() const { return requested() && opened_.load(std::memory_order_acquire) == issued_; }
    bool lost() const { return requested() && idle(); }
    bool transferIdle() const { return finished_.load(std::memory_order_acquire) >> 1 == jobs_; }
    bool transferSent() const { return finished_.load(std::memory_order_acquire) == (jobs_ << 1 | 1); }
    void send(const Job& job) {
        if (!transferIdle()) return;
        job_ = job;
        sent_.store(0, std::memory_order_relaxed);
        job_wanted_.store(++jobs_, std::memory_order_release);
    }
    void cancel() { job_cancelled_.store(jobs_, std::memory_order_seq_cst); }
    std::uint32_t sentBytes() const { return sent_.load(std::memory_order_relaxed); }

    // Media task.
    std::uint32_t wanted() const { return wanted_.load(std::memory_order_acquire); }
    bool revoked(std::uint32_t connection) const { return revoked_.load(std::memory_order_seq_cst) == connection; }
    const device::MediaBinding& binding() const { return binding_; }
    void markOpened(std::uint32_t connection) { opened_.store(connection, std::memory_order_release); }
    void markClosed(std::uint32_t connection) { closed_.store(connection, std::memory_order_release); }
    std::uint32_t jobWanted() const { return job_wanted_.load(std::memory_order_acquire); }
    bool jobCancelled(std::uint32_t job) const { return job_cancelled_.load(std::memory_order_seq_cst) == job; }
    const Job& job() const { return job_; }
    void progress(std::uint32_t bytes) { sent_.store(bytes, std::memory_order_relaxed); }
    void markFinished(std::uint32_t job, bool complete) { finished_.store(job << 1 | (complete ? 1u : 0u), std::memory_order_release); }
private:
    std::atomic<std::uint32_t> wanted_{0}, revoked_{0}, opened_{0}, closed_{0};
    std::atomic<std::uint32_t> job_wanted_{0}, job_cancelled_{0}, finished_{0}, sent_{0};
    device::MediaBinding binding_{};
    Job job_{};
    std::uint32_t issued_ = 0, ended_ = 0, jobs_ = 0; // control thread
};
}
