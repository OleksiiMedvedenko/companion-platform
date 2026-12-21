#pragma once

#include <atomic>

namespace koko::h3 {
// Nonblocking application-side coordination for synchronous shared-bus users.
// All participants must use the same gate; this does not own the hardware bus.
class SharedBusGate {
public:
    class Lease {
    public:
        explicit Lease(SharedBusGate& gate) noexcept
            : gate_(gate.flag_.test_and_set(std::memory_order_acquire) ? nullptr : &gate) {}
        ~Lease() {
            if (gate_) gate_->flag_.clear(std::memory_order_release);
        }
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        explicit operator bool() const noexcept { return gate_ != nullptr; }
    private:
        SharedBusGate* gate_;
    };

    SharedBusGate() = default;
    SharedBusGate(const SharedBusGate&) = delete;
    SharedBusGate& operator=(const SharedBusGate&) = delete;

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};
}
