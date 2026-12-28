// Boot rail verdicts and the lockout, over fakes.
#include "h3_capability_support.hpp"
#include "../h2-stable/StableLifecycle.hpp"
#include "../h3-stable/BootRail.hpp"
#include <cstdio>
using namespace support;

enum class Pin { off, on, silent, unstable };
struct FakeRail final : RailReadBus {
    Pin pin;
    unsigned reads = 0;
    explicit FakeRail(Pin value) : pin(value) {}
    bool read_register(std::uint8_t address, std::uint8_t reg, std::uint8_t& value) noexcept override {
        ++reads;
        if (pin == Pin::silent) return false;
        if (address == rail_aw9523_address) { value = reg; return true; }
        const bool high = pin == Pin::on || (pin == Pin::unstable && reads > 15);
        value = reg == 0x02 ? 5 : reg == 0x03 ? 1 : (reg == 0x05 || reg == 0x07) ? high : 0;
        return true;
    }
};
RailReport read(Pin pin, std::uint32_t& spent) {
    SharedBusGate gate;
    FakeRail bus(pin);
    std::uint32_t time = 0;
    const auto report = readRail(gate, bus, [&] { return time; }, [&] { time += 10; });
    spent = time;
    return report;
}

struct Robot {
    DevicePipe pipe;
    CameraSlot slot;
    MediaLink link;
    std::vector<std::uint8_t> frame = std::vector<std::uint8_t>(koko::device::cameraFrameBytes);
    CapabilityPump pump{pipe, slot, link, frame.data(), frame.size()};
    Gateway host;
    std::uint64_t time = 0;
    std::uint32_t epoch = 0;
    unsigned lit = 0;
    Expression pose = Expression::neutral;
    std::string run(unsigned passes = 4) {
        std::string out;
        for (unsigned i = 0; i < passes; ++i) {
            time += 5;
            pump.step([this] { return time; }, [this](Expression e) { pose = e; return true; },
                      [this](bool on) { lit += on; return true; }, device, boot, 1000, 1000);
            DevicePipe::Outgoing message{};
            while (pipe.outgoing(message)) {
                const auto name = brief(message.text());
                if (name == "heartbeat") { pipe.receive(epoch, time, host.echo(integer(message.text(), "\"seq\":"))); continue; }
                out += (out.empty() ? "" : " ") + name;
            }
        }
        return out;
    }
    std::string ask(const std::string& message) { const bool ok = pipe.receive(epoch, time, message); assert(ok); return run(); }
};

int main() {
    constexpr std::array<Pin, 4> pins{Pin::off, Pin::on, Pin::silent, Pin::unstable};
    unsigned allowed = 0;
    for (const auto before : pins) for (const auto after : pins) for (const bool released : {false, true}) {
        std::uint32_t first = 0, second = 0;
        const BootRail rail{read(before, first), read(after, second), false, released};
        assert(first <= 1500 && second <= 1500);
        assert(rail.allowed() == (before == Pin::off && after == Pin::off && released));
        // Found on after a restart in a move: fine once it is switched off and reads off.
        const BootRail cut{rail.before, rail.after, true, released};
        assert(cut.allowed() == ((before == Pin::off || before == Pin::on) && after == Pin::off && released));
        allowed += rail.allowed();
        assert((before == Pin::silent) == (rail.before.attempts == rail_max_attempts));
    }
    assert(allowed == 1);
    assert(!BootRail{}.allowed()); // nothing was read

    Robot robot;
    assert(robot.pump.lockOut(0) && robot.pump.lockedOut());
    robot.epoch = robot.pipe.opened();
    auto result = robot.run();
    assert(result == "hello");
    result = robot.ask(robot.host.welcome(uuid(9000)));
    assert(result == "fault:headTouch=hardware,camera=hardware,motion=hardware,idleMotion=hardware");
    result = robot.ask(robot.host.control(true));
    assert(result == "control");
    unsigned id = 10;
    for (const auto capability : {Capability::headTouch, Capability::camera, Capability::idleMotion}) {
        result = robot.ask(robot.host.grant(capability, ++id)); assert(result == "rejected:faulted");
        result = robot.ask(robot.host.recover(capability, ++id)); assert(result == "rejected:busy");
        result = robot.ask(robot.host.grant(capability, ++id)); assert(result == "rejected:faulted");
        assert(!robot.pump.client().core().granted(capability));
    }
    result = robot.ask(robot.host.capture(++id, 11)); assert(result == "rejected:faulted");
    assert(robot.lit == 0 && !robot.pump.indicator() && robot.slot.idle() && !robot.link.requested());
    // Still a display robot: expressions, remote Stop and local hold work.
    result = robot.ask(robot.host.reaction(++id)); assert(result == "display:applied" && robot.pose == Expression::happy);
    result = robot.ask(robot.host.stop()); assert(result == "control" && robot.pose == Expression::neutral);
    koko::stable::Lifecycle life;
    using Action = koko::stable::Lifecycle::Action;
    life.begin(false, 0);
    life.sample(10, false, false); life.sample(20, true, true); life.sample(2100, true, true);
    assert(life.sample(2200, false, false) == Action::openWindow && life.provisioned(2300));
    life.sample(2400, true, true);
    assert(life.sample(4400, true, true) == Action::localStop);
    std::puts("boot rail: 32 verdict cases, lockout");
}
