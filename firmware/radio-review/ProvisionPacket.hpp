#pragma once
#include "NetworkWorker.hpp"
#include "RadioStation.hpp"
#include "device/WebSocketUpgrade.hpp"
#include <cstring>

namespace koko::radio {
// USB-only, owner physically grants a one-shot window. CRC detects corruption;
// it is not authentication. Never accept this packet from Wi-Fi or a socket.
inline void wipeBytes(void* data,std::size_t n) {
    auto* p=static_cast<volatile unsigned char*>(data);
    while(n--)*p++=0;
}
inline std::uint32_t packetCrc(const unsigned char* bytes,std::size_t size) {
    std::uint32_t crc=0xffffffff;
    for(std::size_t i=0;i<size;++i){
        crc^=bytes[i];
        for(unsigned j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    return ~crc;
}
inline std::uint64_t readLE(const unsigned char* bytes,unsigned n) {
    std::uint64_t value=0;
    for(unsigned i=0;i<n;++i)value|=static_cast<std::uint64_t>(bytes[i])<<(8*i);
    return value;
}
class ProvisionPacket {
public:
    enum class Result { waiting, accepted, rejected };
    static constexpr std::size_t fixed=114, maxPayload=fixed+32+63+2048, maxPacket=maxPayload+10;
    void reset(){wipeBytes(bytes_.data(),bytes_.size());used_=total_=0;started_=0;}
    bool expired(std::uint64_t now) const {return used_&&(now<started_||now-started_>=2000);}
    Result feed(unsigned char c,std::uint64_t now,Provision& output){
        if(expired(now)||used_>=bytes_.size())return reject(output);
        if(!used_)started_=now;
        bytes_[used_++]=c;
        if(used_<=4&&c!=static_cast<unsigned char>("K27P"[used_-1]))return reject(output);
        if(used_==6){
            const auto payload=readLE(bytes_.data()+4,2);
            if(payload<fixed||payload>maxPayload)return reject(output);
            total_=static_cast<std::size_t>(payload)+10;
        }
        if(!total_||used_<total_)return Result::waiting;
        if(used_!=total_||packetCrc(bytes_.data(),used_-4)!=readLE(bytes_.data()+used_-4,4))
            return reject(output);
        // Fixed payload offsets shared with scripts/provision-h2-trial.py.
        const auto* p=bytes_.data()+6;
        Provision candidate{};
        std::memcpy(candidate.deviceId.data(),p,16);
        std::memcpy(candidate.bootId.data(),p+16,16);
        std::memcpy(candidate.ip.data(),p+32,4);
        candidate.port=static_cast<unsigned>(readLE(p+36,2));
        const auto utc=readLE(p+38,8);
        candidate.ssidSize=p[46];candidate.passSize=p[47];candidate.caSize=readLE(p+48,2);
        std::memcpy(candidate.token.data(),p+50,64);
        const auto size=total_-10;
        bool ok=candidate.deviceId!=device::Uuid{}&&candidate.bootId!=device::Uuid{}&&
            device::ws::privateV4(candidate.ip)&&candidate.port==5081&&
            candidate.ssidSize>0&&candidate.ssidSize<=candidate.ssid.size()&&
            candidate.passSize<=candidate.pass.size()&&candidate.caSize>0&&candidate.caSize<=candidate.ca.size()&&
            fixed+candidate.ssidSize+candidate.passSize+candidate.caSize==size&&
            device::ws::tokenValid({candidate.token.data(),candidate.token.size()})&&
            utc>=1735689601000ULL&&utc<=253402300796000ULL;
        if(ok){
            std::memcpy(candidate.ssid.data(),p+fixed,candidate.ssidSize);
            std::memcpy(candidate.pass.data(),p+fixed+candidate.ssidSize,candidate.passSize);
            std::memcpy(candidate.ca.data(),p+fixed+candidate.ssidSize+candidate.passSize,candidate.caSize);
            // Owner PC trusted wall clock, time sampled immediately before USB
            // write. Interval covers +/-1s clock uncertainty + 2s USB budget.
            candidate.clock={utc-1000,utc+3000,now,true};
            std::uint64_t low,high;
            ok=validCredentials(candidate.ssid.data(),candidate.ssidSize,candidate.pass.data(),candidate.passSize)&&
                candidate.clock.bounds(now,low,high);
        }
        if(ok)output=candidate;
        wipeBytes(&candidate,sizeof candidate);reset();
        if(!ok){wipeBytes(&output,sizeof output);return Result::rejected;}
        return Result::accepted;
    }
private:
    Result reject(Provision& out){reset();wipeBytes(&out,sizeof out);return Result::rejected;}
    std::array<unsigned char,maxPacket> bytes_{};
    std::size_t used_=0,total_=0;
    std::uint64_t started_=0;
};
}
