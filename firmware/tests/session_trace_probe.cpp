// Test adapter only: text commands from a schema-validating loopback harness.
// This is not a JSON codec, device serial interface or firmware transport.
#include "../device/SessionWindow.hpp"
#include "../KoKoH1/src/StudioAnimation.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace koko::device;
using koko::studio::Expression;
Uuid readId(std::istream& in) {
    std::string text; in >> text;
    if (text.size() != 36) throw std::runtime_error("UUID length");
    Uuid id{}; std::size_t offset = 0;
    for (std::size_t i = 0; i < id.size(); ++i) {
        if (offset == 8 || offset == 13 || offset == 18 || offset == 23) ++offset;
        id[i] = static_cast<std::uint8_t>(std::stoul(text.substr(offset, 2), nullptr, 16));
        offset += 2;
    }
    return id;
}
int main() {
    SessionWindow gate;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line); std::string action; std::uint64_t now = 0;
        in >> action >> now;
        if (action == "start") {
            auto device = readId(in), boot = readId(in);
            std::cout << gate.start(true, device, boot, now);
        } else if (action == "welcome") {
            auto session = readId(in), device = readId(in), boot = readId(in), host = readId(in);
            std::uint32_t seq = 0; in >> seq;
            std::cout << gate.welcome(session, device, boot, host, seq, now);
        } else if (action == "heartbeat") std::cout << gate.heartbeat(now);
        else if (action == "echo") {
            auto session = readId(in); std::uint32_t seq = 0, anchor = 0; in >> seq >> anchor;
            std::cout << gate.echo(session, seq, anchor, now);
        } else if (action == "control") {
            auto session = readId(in); std::uint32_t seq = 0; ControlSnapshot control{};
            in >> seq >> control.revision >> control.generation >> control.armed >> control.stopped >> control.muted;
            std::cout << gate.control(session, seq, control, now);
        } else if (action == "send") std::cout << gate.outbound(now);
        else if (action == "reaction") {
            auto session = readId(in); std::uint32_t seq = 0; in >> seq;
            auto command = readId(in), corr = readId(in);
            std::uint32_t anchor = 0, remaining = 0; std::uint64_t gen = 0; unsigned pose = 0;
            in >> anchor >> remaining >> gen >> pose;
            std::cout << static_cast<unsigned>(gate.reaction(session, seq, command, corr, anchor, remaining, gen,
                static_cast<Expression>(pose), now));
        } else if (action == "frame") {
            Expression pose = Expression::neutral; unsigned dots = 0;
            if (gate.beginFrame(now, pose)) {
                koko::studio::Animation animation(0, 99);
                animation.change(pose, 0);
                koko::studio::draw(animation.sampleFrame(360), [&](double, double, double, std::uint32_t) { ++dots; });
            }
            std::cout << dots;
        } else if (action == "visible") std::cout << gate.visible(now);
        else if (action == "close") { gate.close(); std::cout << gate.visible(now); }
        else return 2;
        if (in.fail()) return 3;
        std::cout << std::endl;
    }
}
