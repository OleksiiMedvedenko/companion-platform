#pragma once
#include "../device/CapabilityWire.hpp"

namespace koko::h3 {
// One queued device frame. The sequence number is assigned when it moves to the
// send ring, so entries stay typed until then.
struct Outgoing {
    enum class Kind : std::uint8_t { ack, end, fault, headTouch, lcdTouch, state } kind{};
    device::Capability capability{};
    device::AckResult result{};
    device::Refusal refusal{};
    device::EndReason end{};
    std::uint32_t zone = 0, value = 0;      // value: media bytes or held time
    device::Uuid id{}, correlation{};       // correlation: grant ID for a head touch
    std::uint64_t number = 0;               // generation, or uptime of a touch
};

class CapabilityOutbox {
public:
    static constexpr std::size_t capacity = 17;
    bool push(const Outgoing& item) {
        if (size_ == capacity) return false;
        items_[(head_ + size_++) % capacity] = item;
        return true;
    }
    // One combined fault frame is enough: it is encoded with the latest set. It
    // moves to the back so that it still follows the End it explains.
    bool pushFault() { return pushLatest(Outgoing::Kind::fault); }
    bool pushState() { return pushLatest(Outgoing::Kind::state); }
    bool pushLatest(Outgoing::Kind kind) {
        std::size_t kept = 0;
        for (std::size_t i = 0; i < size_; ++i) {
            const Outgoing item = items_[(head_ + i) % capacity];
            if (item.kind != kind) items_[(head_ + kept++) % capacity] = item;
        }
        size_ = kept;
        Outgoing latest;
        latest.kind = kind;
        return push(latest);
    }
    bool touchWaiting() const {
        for (std::size_t i = 0; i < size_; ++i) {
            const auto kind = items_[(head_ + i) % capacity].kind;
            if (kind == Outgoing::Kind::headTouch || kind == Outgoing::Kind::lcdTouch) return true;
        }
        return false;
    }
    bool pop(Outgoing& item) {
        if (!size_) return false;
        item = items_[head_];
        head_ = (head_ + 1) % capacity; --size_;
        return true;
    }
    std::size_t size() const { return size_; }
    void clear() { head_ = size_ = 0; }
private:
    std::array<Outgoing, capacity> items_{};
    std::size_t head_ = 0, size_ = 0;
};

inline bool encode(device::WireOutput& out, const device::Uuid& session, std::uint32_t seq, const Outgoing& item,
                   const device::FaultSet& faults, const device::DeviceState& state, std::uint64_t uptime) {
    switch (item.kind) {
    case Outgoing::Kind::ack:
        return device::capabilityAckFrame(out, session, seq, item.id, item.correlation, item.capability, item.number, item.result, item.refusal);
    case Outgoing::Kind::end:
        return device::capabilityEndFrame(out, session, seq, item.id, item.correlation, item.capability, item.number, item.end, item.value);
    case Outgoing::Kind::fault: return device::faultFrame(out, session, seq, faults, uptime);
    case Outgoing::Kind::headTouch:
        return device::headTouchFrame(out, session, seq, item.id, item.correlation, item.zone, item.value, item.number);
    case Outgoing::Kind::state: return device::stateFrame(out, session, seq, state, uptime);
    case Outgoing::Kind::lcdTouch: return device::touchFrame(out, session, seq, item.id, item.number);
    }
    return false;
}
}
