#include "../device/DevicePump.hpp"
#include <cassert>
#include <iostream>
#include <functional>
#include <string>
using namespace koko::device;
using koko::studio::Expression;
const std::string session = "93db54b9-8839-4051-977a-4a46ec649263";
const std::string device = "11111111-2222-4333-8444-555555555555";
const std::string boot = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";
std::string envelope(std::string type, unsigned seq) {
    return "{\"v\":1,\"type\":\"" + type + "\",\"sessionId\":\"" + session + "\",\"seq\":" + std::to_string(seq);
}
std::string welcome() { return envelope("gateway.welcome",1) + ",\"deviceId\":\""+device+"\",\"bootId\":\""+boot+"\",\"hostId\":\"99999999-8888-4777-8666-555555555555\",\"contractHash\":\""+wireRevision+"\"}"; }
std::string control(unsigned seq,unsigned revision,unsigned generation,bool arm) {
    return envelope("gateway.control",seq)+",\"controlRevision\":"+std::to_string(revision)+",\"outputGeneration\":"+std::to_string(generation)+",\"armed\":"+(arm?"true":"false")+",\"stopped\":"+(arm?"false":"true")+",\"muted\":true}";
}
std::string reaction(unsigned seq=4) {
    return envelope("device.reaction",seq)+R"(,"anchorSeq":2,"remainingMs":1890,"command":{"v":1,"id":"7971a6df-7014-42f4-9984-69657fb65e38","type":"device.reaction","correlationId":"0672c2d4-44ae-47cc-870c-2c3cad78c499","issuedAt":"2026-12-14T12:00:00Z","ttlMs":2000,"outputGeneration":0,"payload":{"emotion":"happy","animation":"greeting"}}})";
}
struct Screen {
    Expression pose = Expression::neutral;
    bool fail = false;
    bool operator()(Expression next) { pose = next; return !fail || next == Expression::neutral; }
};

struct Harness {
    DevicePipe pipe;
    DevicePump pump{pipe};
    Screen screen;
    Uuid d{},b{};
    std::uint64_t time=0;
    std::uint32_t epoch=0;
    Harness(){assert(parseUuid(device,d)&&parseUuid(boot,b));}
    bool step(const Uuid* tap=nullptr){return pump.step([&]{return time;},std::ref(screen),d,b,344656,8230096,tap);}
    void inbound(std::string_view text){assert(pipe.receive(epoch,time,text));}
    std::string outgoing(){
        DevicePipe::Outgoing m{};
        assert(pipe.outgoing(m)&&m.epoch==epoch);
        return std::string(m.text());
    }
    void start(){
        epoch=pipe.opened();assert(epoch&&step());
        assert(outgoing().find("device.hello")!=std::string::npos);
    }
    void ready(){
        start();time=10;inbound(welcome());assert(step());
        assert(outgoing().find("device.heartbeat")!=std::string::npos);
        time=20;inbound(envelope("gateway.heartbeat",2)+",\"anchorSeq\":2}");
        inbound(control(3,1,0,true));assert(step());
        assert(outgoing().find("applied")!=std::string::npos);
    }
};
int main(){
    {
        Harness h;h.ready();h.time=30;h.inbound(reaction());
        assert(h.step()&&h.screen.pose==Expression::happy); // greeting mapping
        assert(h.outgoing().find("applied")!=std::string::npos);
        // No incoming network frames; independent heartbeat and TTL clear.
        h.time=1010;assert(h.step());assert(h.outgoing().find("device.heartbeat")!=std::string::npos);
        h.time=1890;assert(h.step());assert(h.screen.pose==Expression::neutral);
        h.time=3010;assert(!h.step()&&h.pipe.epoch()==0);
    }
    {
        Harness h;h.ready();h.time=30;h.inbound(reaction());h.inbound(control(5,2,1,false));
        assert(h.step()&&h.screen.pose==Expression::neutral);
        assert(h.outgoing().find("controlRevision")!=std::string::npos);
    }
    {
        Harness h;h.ready();h.time=30;h.inbound(reaction());assert(h.step());
        h.outgoing();h.pipe.close(h.epoch);assert(h.step()&&h.screen.pose==Expression::neutral);
        // Stale epoch rejected and cannot close a new authenticated epoch.
        const auto old=h.epoch;h.time=100;h.start();
        assert(!h.pipe.receive(old,h.time,reaction())&&h.pipe.epoch()==h.epoch);
        h.inbound(welcome());assert(!h.step()); // repeated session ID rejected
    }
    {
        Harness h;h.ready();h.time=30;h.inbound(reaction());h.time=280;
        assert(!h.step()&&h.screen.pose==Expression::neutral);
    }
    {
        Harness h;h.ready();for(unsigned i=0;i<DevicePipe::slots;++i)h.inbound(reaction());
        assert(!h.pipe.receive(h.epoch,h.time,reaction())&&h.pipe.epoch()==0);
        assert(h.step()&&h.screen.pose==Expression::neutral);
    }
    {
        Harness h;h.ready();assert(!h.pump.reviewReady());
        h.time=30;h.inbound(reaction());assert(h.step());assert(h.outgoing().find("applied")!=std::string::npos);
        assert(!h.pump.reviewReady());
        Uuid tap=h.b;tap[15]^=1;h.time=35;assert(h.step(&tap));
        assert(h.outgoing().find("device.touch")!=std::string::npos);
        assert(!h.pump.reviewReady());
        h.time=40;h.inbound(control(5,2,1,false));assert(h.step());h.outgoing();
        assert(h.pump.reviewReady()&&h.screen.pose==Expression::neutral);
        h.pipe.close(h.epoch);assert(!h.pump.reviewReady());assert(h.step());
        assert(!h.pump.reviewReady());
    }
    {
        Harness h;h.ready();h.time=30;h.inbound(reaction());h.inbound(control(5,2,1,false));
        assert(h.step());assert(!h.pump.reviewReady()); // Stop canceled the pending display
    }
    std::cout<<"PASS bounded device pump: hello, heartbeat, applied ACK, TTL offline, batched Stop, stale epoch, queue age/overflow, fresh review evidence\n";
}
