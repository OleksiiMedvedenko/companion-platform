#include "../device/DeviceClient.hpp"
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
void ready(DeviceClient& client, Screen& screen, WireOutput& out) {
    Uuid d{},b{}; assert(parseUuid(device,d) && parseUuid(boot,b));
    assert(client.start(true,d,b,0,out) && out.size);
    assert(client.receive(welcome(),10,std::ref(screen),out) && !out.size);
    assert(client.heartbeat(20,100,344656,8230096,out) && out.size);
    assert(client.receive(envelope("gateway.heartbeat",2)+",\"anchorSeq\":2}",30,std::ref(screen),out) && !out.size);
    assert(client.receive(control(3,1,0,true),40,std::ref(screen),out) && out.size);
}
int main() {
    WireOutput out;
    {
        DeviceClient client; Screen screen; ready(client,screen,out);
        assert(client.receive(reaction(),50,std::ref(screen),out) && !out.size && screen.pose == Expression::neutral);
        assert(client.poll([]{return 60u;},std::ref(screen),out) && out.text().find("applied") != std::string_view::npos && screen.pose == Expression::happy);
        assert(client.receive(reaction(5),61,std::ref(screen),out) && out.text().find("duplicate") != std::string_view::npos);
        assert(client.receive(control(6,2,1,false),62,std::ref(screen),out) && out.size && screen.pose == Expression::neutral);
    }
    {
        DeviceClient client; Screen screen; ready(client,screen,out);
        assert(client.receive(reaction(),50,std::ref(screen),out) && !out.size);
        assert(client.poll([]{return 1900u;},std::ref(screen),out) && out.text().find("expired") != std::string_view::npos && screen.pose == Expression::neutral);
    }
    {
        DeviceClient client; Screen screen; ready(client,screen,out);
        assert(client.receive(reaction(),50,std::ref(screen),out));
        screen.fail = true;
        assert(!client.poll([]{return 60u;},std::ref(screen),out) && !out.size && screen.pose == Expression::neutral);
    }
    {
        DeviceClient client; Screen screen; ready(client,screen,out);
        assert(client.receive(reaction(),50,std::ref(screen),out));
        unsigned tick = 0;
        assert(client.poll([&]{return ++tick == 1 ? 60u : 1900u;},std::ref(screen),out) && out.text().find("expired") != std::string_view::npos && screen.pose == Expression::neutral);
    }
    {
        DeviceClient client; Screen screen; ready(client,screen,out);
        assert(client.receive(reaction(),50,std::ref(screen),out));
        assert(client.poll([]{return 60u;},std::ref(screen),out));
        assert(!client.receive("{\"v\":1,\"v\":1}",70,std::ref(screen),out) && screen.pose == Expression::neutral);
    }
    std::cout << "PASS JSON device client: actual submit ACK, duplicate, Stop clear, deadline equality, failed draw, late draw, invalid wire neutral\n";
}
