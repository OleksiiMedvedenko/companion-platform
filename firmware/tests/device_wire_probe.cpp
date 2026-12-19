#include "../device/DeviceClient.hpp"
#include "../KoKoH1/src/StudioAnimation.hpp"
#include <iostream>
#include <sstream>
#include <string>
using namespace koko::device;
using koko::studio::Expression;
int main() {
    DeviceClient client;
    GatewayDecoder decoder;
    bool shown = false;
    auto submit = [&](Expression pose) {
        koko::studio::Animation animation(0, 99);
        animation.change(pose, 0);
        unsigned dots = 0;
        koko::studio::draw(animation.sampleFrame(360), [&](double, double, double, std::uint32_t) { ++dots; });
        shown = pose != Expression::neutral;
        return dots > 0;
    };
    std::string line;
    while (std::getline(std::cin,line)) {
        std::istringstream input(line); std::string action; std::uint64_t now = 0;
        input >> action >> now; WireOutput out; bool ok = false;
        if (action == "decode" || action == "receive") {
            std::string json; std::getline(input,json);
            if (action == "decode") { GatewayFrame frame; ok = decoder.read(json,frame); }
            else ok = client.receive(json,now,submit,out);
        } else if (action == "start") {
            std::string deviceText, bootText; input >> deviceText >> bootText;
            Uuid device{}, boot{}; ok = parseUuid(deviceText,device) && parseUuid(bootText,boot) && client.start(true,device,boot,now,out);
        } else if (action == "heartbeat") {
            std::uint64_t uptime = 0; std::uint32_t heap = 0, psram = 0; input >> uptime >> heap >> psram;
            ok = client.heartbeat(now,uptime,heap,psram,out);
        } else if (action == "touch") {
            std::string text; std::uint64_t uptime = 0; input >> text >> uptime;
            Uuid event{}; ok = parseUuid(text,event) && client.touch(now,event,uptime,out);
        } else if (action == "render") ok = client.poll([&]{return now;},submit,out);
        else if (action == "visible") { std::cout << (shown ? "1" : "0") << std::endl; continue; }
        else if (action == "close") ok = client.disconnect(submit);
        else return 2;
        if (!ok) std::cout << "REJECT";
        else if (out.size) std::cout << out.text();
        else std::cout << "OK";
        std::cout << std::endl;
    }
}
