// Replays contracts/device/v2-capabilities/scenarios.json against the device
// core. The test plays camera worker and media task by hand.
#include "h3_capability_support.hpp"
#include <cstdio>
using namespace support;
using fixture::Op;

struct Rig {
    CameraSlot slot;
    MediaLink link;
    std::vector<std::uint8_t> frame = std::vector<std::uint8_t>(koko::device::cameraFrameBytes);
    CapabilityClient client{slot, link, frame.data(), frame.size()};
    WireOutput out;
    Expression pose = Expression::neutral;
    bool lit = false;
    std::string log;

    void note(std::string_view json) {
        if (!log.empty()) log += ' ';
        log += brief(json);
    }
    bool submit(Expression next) { pose = next; return true; }
    // A media task that obeys at once, but never invents progress.
    void settle() {
        if (link.jobCancelled(link.jobWanted()) && !link.transferIdle()) link.markFinished(link.jobWanted(), false);
        if (link.wanted() && link.revoked(link.wanted())) link.markClosed(link.wanted());
    }
    bool drain(std::uint64_t now) {
        for (unsigned quiet = 0; quiet < 3;) {
            if (!client.service(now, [this](bool on) { lit = on; return true; })) return false;
            settle();
            if (client.core().moveWaiting() && !client.moveStarted(now)) return false; // a head that obeys at once
            Outgoing item;
            const auto next = client.next(now, out, item);
            if (next == CapabilityClient::Next::failed) return false;
            if (next == CapabilityClient::Next::none) ++quiet;
            else { quiet = 0; note(out.text()); }
        }
        return true;
    }
    bool receive(const std::string& message, std::uint64_t now) {
        if (!client.receive(message, now, [this](Expression e) { return submit(e); }, out)) return false;
        if (out.size) note(out.text());
        return drain(now);
    }
    void disconnect(std::uint64_t now) { const bool ok = client.disconnect(now, [this](Expression e) { return submit(e); }); assert(ok); }
};

struct Replay {
    std::optional<Rig> rig;
    Gateway host;
    unsigned sessions = 0;
    bool open = false;
    unsigned events = 0;

    bool connect(std::uint64_t now) {
        host = {};
        if (!rig->client.start(true, device, boot, now, rig->out) || rig->out.text().find("\"headTouch\",\"camera\",\"motion\",\"idleMotion\"]") == std::string_view::npos) return false;
        return rig->receive(host.welcome(uuid(60000 + ++sessions)), now);
    }
    bool heartbeat(std::uint64_t now) {
        if (!rig->client.display().heartbeat(now, now, 1000, 1000, rig->out)) return false;
        return rig->receive(host.echo(integer(rig->out.text(), "\"seq\":")), now);
    }
    std::string message(const fixture::Step& s, unsigned n) {
        const auto capability = static_cast<Capability>(s.cap);
        const unsigned id = s.id + n;
        switch (s.op) {
        case Op::arm: return host.control(true);
        case Op::mute: return host.control(true, true);
        case Op::stop: return host.control(false, true);
        case Op::grant: return host.grant(capability, id, s.value);
        case Op::recover: return host.recover(capability, id);
        case Op::nod: return host.motion("nod", id, s.ref);
        case Op::shake: return host.motion("shake", id, s.ref);
        case Op::turn: return host.motion("turn", id, s.ref);
        case Op::center: return host.motion("center", id, s.ref);
        case Op::capture: return host.capture(id, s.ref);
        case Op::view: return host.view(id, s.ref);
        case Op::play: return host.play(id, s.ref, s.value);
        case Op::listen: return host.listen(id, s.ref, s.value);
        case Op::revoke: return host.revoke(capability, id, s.ref);
        case Op::release: return host.release(id, s.ref);
        default: assert(false); return {};
        }
    }
    // false: the session closed.
    bool act(const fixture::Step& s, unsigned n, std::uint64_t now) {
        auto& client = rig->client;
        switch (s.op) {
        case Op::connect: open = connect(now); return open;
        case Op::heartbeat: return heartbeat(now);
        case Op::disconnect: rig->disconnect(now); return false;
        case Op::reboot: rig.emplace(); return false;
        case Op::tick: return true;
        case Op::touch: return client.headTouch(uuid(50000 + ++events), 2, 180, now);
        case Op::lcdTouch: return client.lcdTouch(uuid(50000 + ++events), now);
        case Op::mediaOpen: assert(rig->link.requested()); rig->link.markOpened(rig->link.wanted()); return true;
        case Op::mediaLost: rig->link.markClosed(rig->link.wanted()); return true;
        case Op::mediaDone:
            assert(!rig->link.transferIdle() && rig->link.job().size == koko::device::cameraFrameBytes);
            rig->link.progress(rig->link.job().size); rig->link.markFinished(rig->link.jobWanted(), true); return true;
        case Op::cameraReady: { const bool taken = rig->slot.take() != 0; assert(taken); rig->slot.mark(CameraSlot::started); return true; }
        case Op::cameraStopped: rig->slot.mark(CameraSlot::stopped | CameraSlot::frame); return true;
        case Op::moveDone: assert(client.core().moving()); return client.moveEnded(EndReason::completed);
        case Op::fault: return client.reportFault(static_cast<Capability>(s.cap), FaultReason::hardware, now);
        default: break;
        }
        const auto before = host;
        if (s.seq) host.seq = s.seq - 1;
        if (s.anchor) host.anchor = s.anchor;
        if (s.foreign) host.session = uuid(1);
        host.remaining = s.remaining;
        host.generation = s.generation;
        const auto built = message(s, n);
        host.session = before.session; host.anchor = before.anchor;
        return rig->receive(built, now);
    }
    void run(const fixture::Scenario& scenario) {
        rig.emplace();
        open = connect(0);
        assert(open && rig->log.empty());
        for (unsigned i = scenario.first; i < scenario.first + scenario.count; ++i) {
            const auto& s = fixture::steps[i];
            for (unsigned n = 0; n < s.repeat; ++n) {
                const std::uint64_t now = s.at + n;
                rig->log.clear();
                bool alive = true;
                if (open) {
                    alive = rig->client.poll([now] { return now; }, [this](Expression e) { return rig->submit(e); }, rig->out) && rig->drain(now);
                }
                alive = alive && act(s, n, now) && (!open || rig->drain(now));
                if (!alive) {
                    if (open) rig->disconnect(now);
                    open = false;
                    rig->log = "closed";
                }
                rig->client.service(now, [this](bool on) { rig->lit = on; return true; });
                if (rig->log != s.expect) std::printf("%s at %u: got \"%s\", expected \"%s\"\n", scenario.name, static_cast<unsigned>(s.at), rig->log.c_str(), s.expect), std::fflush(stdout);
                assert(rig->log == s.expect);
                assert(rig->lit == s.indicator && rig->client.core().indicator() == s.indicator);
            }
        }
    }
};

inline int run(unsigned first, unsigned last) {
    for (unsigned i = first; i < last; ++i) { Replay replay; replay.run(fixture::scenarios[i]); }
    return static_cast<int>(last - first);
}
inline constexpr unsigned scenarioCount = sizeof(fixture::scenarios) / sizeof(fixture::scenarios[0]);
#ifndef KOKO_CONSTANT_EVALUATION
int main() {
    const int passed = run(0, scenarioCount);
    std::printf("PASS %d contract scenarios on the stage 2 device core\n", passed);
}
#endif
