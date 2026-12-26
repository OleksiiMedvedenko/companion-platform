#pragma once
#include "DeviceWire.hpp"
#include <atomic>
#include <cstring>
#include <limits>

namespace koko::device {
// Bounded single-producer/single-consumer ring. Producer publishes only after
// copying; consumer releases a slot only after copying. No concurrent reset.
template<std::size_t Bytes,std::uint32_t Count> class FrameRing {
    static_assert(Count>0 && (Count&(Count-1))==0);
public:
    struct Message {
        std::uint32_t epoch=0;
        std::uint64_t stamp=0;
        std::array<char,Bytes> bytes{};
        std::size_t size=0;
        std::string_view text() const {return {bytes.data(),size};}
    };
    bool push(std::uint32_t epoch,std::uint64_t stamp,std::string_view text) {
        const auto write=write_.load(std::memory_order_relaxed);
        if (!epoch || text.empty() || text.size()>Bytes ||
            write-read_.load(std::memory_order_acquire)>=Count) return false;
        auto& m=messages_[write&(Count-1)];
        m.epoch=epoch; m.stamp=stamp; m.size=text.size();
        std::memcpy(m.bytes.data(),text.data(),text.size());
        write_.store(write+1,std::memory_order_release);
        return true;
    }
    bool pending() const { return read_.load(std::memory_order_relaxed)!=write_.load(std::memory_order_acquire); }
    // Producer view: every published message was taken by the consumer.
    bool drained() const { return write_.load(std::memory_order_relaxed)==read_.load(std::memory_order_acquire); }
    bool pop(Message& out) {
        const auto read=read_.load(std::memory_order_relaxed);
        if (read==write_.load(std::memory_order_acquire)) return false;
        const auto& m=messages_[read&(Count-1)];
        out.epoch=m.epoch;out.stamp=m.stamp;out.size=m.size;
        std::memcpy(out.bytes.data(),m.bytes.data(),m.size);
        read_.store(read+1,std::memory_order_release);
        return true;
    }
private:
    std::array<Message,Count> messages_{};
    std::atomic<std::uint32_t> write_{0},read_{0};
};
class DevicePipe {
public:
    static constexpr unsigned slots=4;
    static constexpr std::uint64_t maxQueueAge=250; // conservative target budget, not measured
    using Incoming=FrameRing<4096,slots>::Message;
    using Outgoing=FrameRing<512,slots>::Message;
    // Network worker alone allocates epochs, after TLS+HTTP authentication.
    std::uint32_t opened() {
        if(epoch()!=0||next_==std::numeric_limits<std::uint32_t>::max())return 0;
        const auto n=++next_;
        active_.store(n,std::memory_order_release);
        return n;
    }
    std::uint32_t epoch() const {return active_.load(std::memory_order_acquire);}
    void close(std::uint32_t value) {
        if(value)active_.compare_exchange_strong(value,0,std::memory_order_acq_rel);
    }
    bool receive(std::uint32_t e,std::uint64_t at,std::string_view s) {
        if(e!=epoch()||!incoming_.push(e,at,s)){close(e);return false;}
        return true;
    }
    bool enqueue(std::uint32_t e,std::uint64_t at,const WireOutput& out) {
        if(!out.size)return e!=0&&e==epoch();
        if(e!=epoch()||!outgoing_.push(e,at,out.text())){close(e);return false;}
        return true;
    }
    bool incomingPending() const {return incoming_.pending();}
    bool outgoingEmpty() const {return outgoing_.drained();}
    bool incoming(Incoming& msg){return incoming_.pop(msg);}
    bool outgoing(Outgoing& msg){return outgoing_.pop(msg);}
    static bool fresh(std::uint64_t now,std::uint64_t stamp){return now>=stamp&&now-stamp<maxQueueAge;}
private:
    FrameRing<4096,slots> incoming_;
    FrameRing<512,slots> outgoing_;
    std::atomic<std::uint32_t> active_{0};
    std::uint32_t next_=0; // network owner only
};
}
