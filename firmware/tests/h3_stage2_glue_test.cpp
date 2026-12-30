// Loop order of h3-stable/StableMain.cpp with the camera blocked in the SDK:
// remote Stop, local hold and the offline drain of the indicator.
#include "h3_capability_support.hpp"
#include "../h2-stable/StableLifecycle.hpp"
#include "../KoKoH1/src/FaceState.hpp"
#include "../h3-stable/LocalInputs.hpp"
#include <cstdio>
#include <functional>
using namespace support;
using koko::stable::Lifecycle;

struct Robot;
struct FakeLcd {
    bool pressed = false;
    bool begin() { return true; }
    bool touch() { return pressed; }
    bool present() { return true; }
};
struct FakeCamera {
    Robot& robot;
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(koko::device::cameraFrameBytes, 7);
    unsigned inits = 0, frames = 0, deinits = 0;
    std::function<void()> duringInit{}, duringDeinit{};
    bool init();
    bool deinit();
    CameraFrame acquire();
    void release(void*) {}
    std::size_t encode(const CameraFrame&, std::uint8_t* to, std::size_t) { *to = 0xff; return 1; }
};
struct Robot {
    DevicePipe pipe; CameraSlot slot; MediaLink link; SharedBusGate gate;
    std::vector<std::uint8_t> frame = std::vector<std::uint8_t>(koko::device::cameraFrameBytes);
    CapabilityPump pump{pipe, slot, link, frame.data(), frame.size()};
    FakeCamera camera{*this};
    CameraSession<FakeCamera> session{camera, gate};
    CameraWorker<CameraSession<FakeCamera>> worker{session, slot, frame.data(), frame.size()};
    FakeLcd lcd; DisplayAccess<FakeLcd> screen{lcd, gate}; LcdSample sample;
    koko::FaceState face{0};
    Lifecycle life;
    Gateway host;
    std::uint64_t time = 0;
    std::uint32_t epoch = 0;
    bool lit = false, linkUp = true;
    std::string log;
    const Uuid* tap = nullptr;

    bool show(Expression) { return true; }
    void pass() {
        time += 5;
        const bool raw = sample.read(screen);
        face.update(static_cast<std::uint32_t>(time), raw);
        if (life.sample(time, raw, face.stablePressed()) == Lifecycle::Action::localStop)
            pump.halt(time, [this](Expression e) { return show(e); });
        pump.step([this] { return time; }, [this](Expression e) { return show(e); }, [this](bool on) { lit = on; return true; },
                  device, boot, 1000, 1000, tap);
        assert(lit == pump.indicator());
        DevicePipe::Outgoing message{};
        while (pipe.outgoing(message)) {
            if (message.epoch != pipe.epoch()) continue;
            const auto name = brief(message.text());
            if (name == "heartbeat") { pipe.receive(epoch, time, host.echo(integer(message.text(), "\"seq\":"))); continue; }
            log += (log.empty() ? "" : " ") + name;
        }
        // The media task, reduced to an accepted connection.
        if (link.requested() && !link.opened()) link.markOpened(link.wanted());
        if (link.revoked(link.wanted())) link.markClosed(link.wanted());
    }
    void passes(unsigned count) { while (count--) pass(); }
    std::string ask(const std::string& message) {
        log.clear();
        const bool ok = pipe.receive(epoch, time, message); assert(ok);
        passes(4);
        return log;
    }
    Robot() {
        life.begin(false, 0);
        lcd.pressed = false; passes(20); lcd.pressed = true; passes(410); lcd.pressed = false; passes(20);
        assert(life.provisioned(time));
        passes(20);
        epoch = pipe.opened(); passes(4);
        ask(host.welcome(uuid(9000))); assert(!pump.quiet());
        ask(host.control(true)); assert(!pump.quiet());
        const auto grant = ask(host.grant(Capability::camera, 1)); assert(grant == "applied");
    }
    void capture() { log.clear(); const bool ok = pipe.receive(epoch, time, host.capture(2, 1)); assert(ok); passes(2); assert(lit); worker.run([this] { pass(); }, [this] { return static_cast<std::uint32_t>(time); }); }
};
CameraFrame FakeCamera::acquire() { ++frames; robot.time += 50; return {this, pixels.data(), pixels.size(), 320, 240, true}; }
bool FakeCamera::init() { ++inits; SharedBusGate::Lease other(robot.gate); assert(!other); if (duringInit) duringInit(); return true; }
bool FakeCamera::deinit() { ++deinits; SharedBusGate::Lease other(robot.gate); assert(!other); if (duringDeinit) duringDeinit(); return true; }

int main() {
    { // The trial steps count once and survive a reconnect, but never without the tap.
        const auto reconnect = [](Robot& r, unsigned session) {
            r.pipe.close(r.epoch); r.passes(4);
            r.epoch = r.pipe.opened(); r.passes(4);
            r.ask(r.host.welcome(uuid(session)));
        };
        Robot r;
        assert(r.pump.armed() && !r.pump.tapSeen());
        r.ask(r.host.reaction(50)); r.ask(r.host.stop());
        assert(!r.pump.armed() && !r.pump.reviewPassed()); // no tap
        reconnect(r, 9001); assert(!r.pump.reviewPassed());
        r.ask(r.host.control(true)); r.ask(r.host.reaction(51));
        const Uuid tap = uuid(4242); r.tap = &tap; r.pass(); r.tap = nullptr; r.passes(4);
        assert(r.pump.tapSeen() && !r.pump.reviewPassed()); // no Stop
        r.ask(r.host.stop()); assert(r.pump.reviewPassed());
        reconnect(r, 9002); assert(!r.pump.reviewReady() && r.pump.reviewPassed());
    }
    { // Local touch reactions: silent after a remote Stop, back once the PC is gone.
        Robot r;
        r.ask(r.host.stop()); assert(r.pump.quiet());
        r.passes(200); assert(r.pump.quiet());
        r.pipe.close(r.epoch); r.passes(4); assert(!r.pump.quiet());
    }
    { // No photo while motor power is on: it asks the move to end and starts right after it.
        Robot r;
        r.pump.holdCamera(true);
        const auto held = r.ask(r.host.capture(2, 1)); assert(held.empty() && r.lit && r.pump.indicator() && r.slot.idle());
        r.pump.holdCamera(false);
        r.pass(); assert(!r.slot.idle());
    }
    { // Motor power that stays on: the photo expires without the camera.
        Robot r;
        r.pump.holdCamera(true);
        r.ask(r.host.capture(2, 1));
        r.passes(450); assert(r.log == "expired" && !r.lit && r.slot.idle());
    }
    { // The permission to look around ends on Mute, Stop, a lost PC, a lost network and a fault.
        const auto given = [](Robot& r, unsigned id) { const auto log = r.ask(r.host.grant(Capability::idleMotion, id)); assert(log == "applied" && r.pump.idleMotionGranted()); };
        Robot r;
        assert(!r.pump.idleMotionGranted());
        given(r, 2); r.ask(r.host.control(true, true)); assert(!r.pump.idleMotionGranted());
        auto log = r.ask(r.host.grant(Capability::idleMotion, 3)); assert(log == "rejected:muted");
        r.ask(r.host.control(true)); assert(!r.pump.idleMotionGranted()); // does not come back by itself
        given(r, 4); r.ask(r.host.stop()); assert(!r.pump.idleMotionGranted());
        r.ask(r.host.control(true)); given(r, 5);
        r.pipe.close(r.epoch); r.passes(2); assert(!r.pump.idleMotionGranted());
        r.epoch = r.pipe.opened(); r.passes(4); r.ask(r.host.welcome(uuid(9003))); r.ask(r.host.control(true)); given(r, 6);
        r.log.clear();
        const bool ok = r.pump.reportFault(Capability::idleMotion, fault_reason(HeadFault::stall), r.time); r.passes(4);
        assert(ok && r.log == "fault:idleMotion=hardware" && !r.pump.idleMotionGranted());
        log = r.ask(r.host.grant(Capability::idleMotion, 7)); assert(log == "rejected:faulted");
        log = r.ask(r.host.recover(Capability::idleMotion, 8)); assert(log == "applied");
        given(r, 9);
    }
    { // Remote Stop during init: ACK in the next pass, indicator until the camera is off.
        Robot r;
        r.camera.duringInit = [&r] {
            const bool ok = r.pipe.receive(r.epoch, r.time, r.host.stop()); assert(ok);
            const auto before = r.time;
            r.pass(); assert(r.log == "control" && r.time - before == 5);
            r.passes(60); assert(r.log == "control rejected:disarmed" && r.lit);
        };
        r.capture();
        r.passes(2);
        assert(!r.lit && r.camera.frames == 0 && r.camera.deinits == 1 && r.pipe.epoch() == r.epoch);
    }
    { // Local hold that began before the init and is completed after it.
        Robot r;
        r.lcd.pressed = true; r.passes(100);
        r.camera.duringInit = [&r] { r.passes(70); assert(r.lit && r.pipe.epoch() == r.epoch); };
        r.capture();
        assert(r.life.state() == Lifecycle::State::running);
        r.passes(300);
        assert(r.life.state() == Lifecycle::State::stopped && r.pipe.epoch() == 0 && !r.lit);
    }
    { // Hold completes inside the init. No network any more, the drain still ends.
        Robot r;
        r.lcd.pressed = true; r.passes(300);
        r.camera.duringInit = [&r] {
            r.passes(150);
            assert(r.life.state() == Lifecycle::State::stopped && r.pipe.epoch() == 0 && r.lit);
            assert(!r.pump.client().core().granted(Capability::camera));
        };
        r.camera.duringDeinit = [&r] { r.passes(20); assert(r.lit); };
        r.capture();
        r.passes(2);
        assert(!r.lit && !r.pump.indicator() && r.camera.frames == 0 && r.camera.deinits == 1 && r.link.idle());
        for (const auto byte : r.frame) assert(byte == 0);
    }
    std::puts("stage 2 glue");
}
