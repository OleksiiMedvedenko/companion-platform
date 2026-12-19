#pragma once
#include <cstdint>

namespace koko::device {
struct Calendar {
    int year, month, day, hour, minute, second;
};
inline bool leap(int y) { return y%4==0 && (y%100!=0 || y%400==0); }
inline bool epochMs(Calendar c, std::uint64_t& ms) {
    constexpr int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if (c.year<1970 || c.year>9999 || c.month<1 || c.month>12 ||
        c.day<1 || c.day>lengths[c.month-1]+(c.month==2 && leap(c.year)) ||
        c.hour<0 || c.hour>23 || c.minute<0 || c.minute>59 || c.second<0 || c.second>59)
        return false;
    const auto leapsBefore=[](int y){return (y-1)/4-(y-1)/100+(y-1)/400;};
    std::uint64_t days=365ULL*(c.year-1970)+leapsBefore(c.year)-leapsBefore(1970);
    for (int m=1;m<c.month;++m) days+=lengths[m-1]+(m==2 && leap(c.year));
    days+=c.day-1;
    ms=(((days*24+c.hour)*60+c.minute)*60+c.second)*1000;
    return true;
}

// Provisioned via a trusted local channel in a future step, never from an
// unauthenticated network peer. A boot-local interval, not persistent RTC time.
// 8-hour freshness and 1000 ppm drift allowance are proposed, not hardware evidence.
struct CertificateClock {
    std::uint64_t lowerUtcMs=0, upperUtcMs=0, monotonicAtProvision=0;
    bool trusted=false;
    bool bounds(std::uint64_t now,std::uint64_t& low,std::uint64_t& high) const {
        constexpr std::uint64_t earliest=1735689600000ULL; // 2025-01-01
        constexpr std::uint64_t latest=253402300799000ULL; // 9999-12-31
        if (!trusted || lowerUtcMs<earliest || upperUtcMs>latest || lowerUtcMs>upperUtcMs ||
            upperUtcMs-lowerUtcMs>5000 || now<monotonicAtProvision ||
            now-monotonicAtProvision>8ULL*60*60*1000) return false;
        const auto elapsed=now-monotonicAtProvision;
        const auto margin=(elapsed+999)/1000+1;
        low=lowerUtcMs+elapsed-margin;
        high=upperUtcMs+elapsed+margin;
        return high<=latest;
    }
};
enum class CertTime { valid, unknown, future, expired };
inline CertTime certTime(const CertificateClock& clock,std::uint64_t now,Calendar from,Calendar to) {
    std::uint64_t low,high,a,b;
    if (!clock.bounds(now,low,high) || !epochMs(from,a) || !epochMs(to,b) || a>=b)
        return CertTime::unknown;
    if (low<a) return CertTime::future;
    if (high>b) return CertTime::expired;
    return CertTime::valid;
}
}
