#pragma once
#include <cstdint>

namespace koko::radio {
// The historical trial is four attempts. Stable mode retries with bounded work
// and bounded backoff until explicit Stop or the trusted clock expires.
class RetrySchedule {
public:
    explicit RetrySchedule(bool continuous):continuous_(continuous){}
    bool available() const {return continuous_||attempts_<4;}
    std::uint32_t delayMs() const {return delay_;}
    bool next() {
        if(!available())return false;
        if(attempts_!=UINT32_MAX)++attempts_;
        return true;
    }
    void finished(bool healthy) {
        if(continuous_&&healthy){delay_=1000;return;}
        delay_=delay_==0?1000:delay_<8000?delay_*2:8000;
    }
    std::uint32_t attempts() const {return attempts_;}
private:
    bool continuous_;
    std::uint32_t attempts_=0,delay_=0;
};
}
