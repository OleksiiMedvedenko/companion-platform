#ifndef KOKO_EXPRESSION_PREVIEW
#define KOKO_EXPRESSION_PREVIEW 1
#endif
#include "../device/DeviceClient.hpp"
#include "../KoKoH1/src/StudioAnimation.hpp"
#include <cassert>
#include <functional>
#include <iostream>
#include <string>

using namespace koko::device;
using koko::studio::Expression;
const std::string session = "93db54b9-8839-4051-977a-4a46ec649263";
const std::string device = "11111111-2222-4333-8444-555555555555";
const std::string boot = "aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee";

std::string envelope(std::string_view type, unsigned seq) {
    return "{\"v\":1,\"type\":\"" + std::string(type) + "\",\"sessionId\":\"" + session +
        "\",\"seq\":" + std::to_string(seq);
}
std::string welcome(std::string_view revision = wireRevision) {
    return envelope("gateway.welcome",1) + ",\"deviceId\":\""+device+"\",\"bootId\":\""+boot+
        "\",\"hostId\":\"99999999-8888-4777-8666-555555555555\",\"contractHash\":\""+std::string(revision)+"\"}";
}
std::string control(unsigned seq,unsigned revision,unsigned generation,bool arm) {
    return envelope("gateway.control",seq)+",\"controlRevision\":"+std::to_string(revision)+
        ",\"outputGeneration\":"+std::to_string(generation)+",\"armed\":"+(arm?"true":"false")+
        ",\"stopped\":"+(arm?"false":"true")+",\"muted\":true}";
}
std::string expression(std::string_view pose, unsigned seq=4) {
    return envelope("device.expression",seq)+R"(,"anchorSeq":2,"remainingMs":1890,"command":{"v":1,"id":"7971a6df-7014-42f4-9984-69657fb65e38","type":"device.expression","correlationId":"0672c2d4-44ae-47cc-870c-2c3cad78c499","issuedAt":"2026-12-19T12:00:00Z","ttlMs":2000,"outputGeneration":0,"pose":")"+std::string(pose)+"\"}}";
}
struct Screen {
    Expression pose = Expression::neutral;
    unsigned submitted=0;
    bool operator()(Expression next) {
        pose = next; ++submitted;
        koko::studio::Animation animation(0,99);
        animation.change(pose,0);
        unsigned dots=0;
        koko::studio::draw(animation.sampleFrame(360),[&](double x,double y,double radius,std::uint32_t) {
            assert(x>=0 && x<320 && y>=0 && y<240 && radius>0);
            ++dots;
        });
        return dots>0;
    }
};
void ready(DeviceClient& client,Screen& screen,WireOutput& out,bool arm=true) {
    Uuid d{},b{};assert(parseUuid(device,d)&&parseUuid(boot,b));
    assert(client.start(true,d,b,0,out) && out.text().find(wireRevision)!=std::string_view::npos);
    assert(client.receive(welcome(),10,std::ref(screen),out) && !out.size);
    assert(client.heartbeat(20,100,344656,8230096,out));
    assert(client.receive(envelope("gateway.heartbeat",2)+",\"anchorSeq\":2}",30,std::ref(screen),out));
    assert(client.receive(control(3,1,0,arm),40,std::ref(screen),out));
}
int main() {
    GatewayDecoder decoder;GatewayFrame frame; WireOutput out;
    assert(!decoder.read(welcome("0000000000000000000000000000000000000000000000000000000000000000"),frame));
    for (const auto& entry: expressionEntries) {
#if KOKO_EXPRESSION_PREVIEW
        assert(decoder.read(expression(entry.name),frame) && frame.pose==entry.pose);
        DeviceClient client;Screen screen;ready(client,screen,out);
        assert(client.receive(expression(entry.name),50,std::ref(screen),out) && !out.size && !screen.submitted);
        assert(client.poll([]{return 60u;},std::ref(screen),out) && screen.pose==entry.pose && screen.submitted==1);
        assert(out.text().find("\"result\":\"applied\"")!=std::string_view::npos);
        assert(out.text().find("7971a6df-7014-42f4-9984-69657fb65e38")!=std::string_view::npos);
        assert(out.text().find("0672c2d4-44ae-47cc-870c-2c3cad78c499")!=std::string_view::npos);
        assert(client.receive(expression(entry.name,5),65,std::ref(screen),out) && out.text().find("duplicate")!=std::string_view::npos);
        assert(client.receive(control(6,2,1,false),70,std::ref(screen),out) && screen.pose==Expression::neutral);
        assert(client.poll([]{return 80u;},std::ref(screen),out) && screen.pose==Expression::neutral);
#else
        assert(!decoder.read(expression(entry.name),frame));
#endif
    }
    assert(!decoder.read(expression("invalid"),frame));
    assert(!decoder.read(expression("Happy"),frame));
    assert(!decoder.read(expression("servo"),frame));
    auto malformed=expression("happy");
    malformed.insert(malformed.size()-1,",\"unknown\":true");
    assert(!decoder.read(malformed,frame));
    malformed=expression("happy");
    malformed.replace(malformed.find("\"ttlMs\":2000"),12,"\"ttlMs\":3000");
    assert(!decoder.read(malformed,frame));
    DisplayWindow window;window.authorize(0,true);
    assert(!window.offer(100,50,1890,0,static_cast<Expression>(255)));
#if KOKO_EXPRESSION_PREVIEW
    {
        DeviceClient client;Screen screen;ready(client,screen,out,false);
        assert(client.receive(expression("angry"),50,std::ref(screen),out) && out.text().find("rejected")!=std::string_view::npos);
        assert(!screen.submitted);
    }
    {
        DeviceClient client;Screen screen;ready(client,screen,out);
        assert(client.receive(expression("sleepy"),50,std::ref(screen),out));
        assert(client.poll([]{return 1900u;},std::ref(screen),out) && out.text().find("expired")!=std::string_view::npos && !screen.submitted);
    }
    {
        DeviceClient client;Screen screen;ready(client,screen,out);
        assert(client.receive(expression("thinking"),50,std::ref(screen),out));
        assert(client.poll([]{return 60u;},std::ref(screen),out));
        assert(client.disconnect(std::ref(screen)) && screen.pose==Expression::neutral);
    }
    std::cout<<"PASS 12 expression poses: strict decode, render submission ACK/identity, duplicates, Stop, disarm, expiry, disconnect\n";
#else
    std::cout<<"PASS legacy decoder rejects all 12 extension expressions\n";
#endif
    return 0;
}
