#include "../device/CertificateTime.hpp"
#include <cassert>
#include <iostream>

using namespace koko::device;
int main() {
    std::uint64_t ms=0,low=0,high=0;
    assert(epochMs({1970,1,1,0,0,0},ms) && ms==0);
    assert(epochMs({2025,1,1,0,0,0},ms) && ms==1735689600000ULL);
    assert(epochMs({2000,2,29,0,0,0},ms) && ms==951782400000ULL);
    assert(!epochMs({2100,2,29,0,0,0},ms));
    assert(!epochMs({2026,1,1,24,0,0},ms));
    Calendar from{2026,1,1,0,0,0},to{2027,1,1,0,0,0};
    assert(epochMs(from,ms));
    CertificateClock c{ms+1000,ms+2000,5,true};
    assert(certTime(c,5,from,to)==CertTime::valid);
    assert(certTime(c,4,from,to)==CertTime::unknown);
    assert(certTime(c,5+8ULL*60*60*1000+1,from,to)==CertTime::unknown);
    assert(c.bounds(1005,low,high) && low==ms+1998 && high==ms+3002);
    c.trusted=false;
    assert(certTime(c,5,from,to)==CertTime::unknown);
    c.trusted=true; c.lowerUtcMs=ms; c.upperUtcMs=ms+1;
    assert(certTime(c,5,from,to)==CertTime::future); // margin crosses notBefore
    assert(epochMs(to,ms));
    c.lowerUtcMs=ms-100; c.upperUtcMs=ms;
    assert(certTime(c,5,from,to)==CertTime::expired); // margin crosses notAfter
    c.lowerUtcMs=ms-6000;
    assert(certTime(c,5,from,to)==CertTime::unknown);
    std::cout << "PASS explicit conservative certificate date policy (trusted-time provisioning still required)\n";
}
