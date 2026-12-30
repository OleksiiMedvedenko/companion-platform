// Runs pump, camera worker and media session together over fakes. The camera
// fake calls back while an SDK call is "blocked", so the control thread is
// exercised at every point where a real driver could hold the worker.
#include "h3_capability_support.hpp"
#include <cstdio>
using namespace support;

enum class Phase { none, init, discard, acquire, deinit, chunk, partial, encode };
struct Bench;
struct FakeCamera {
    Bench& bench;
    unsigned inits = 0, acquired = 0, returned = 0, deinits = 0;
    bool initOk = true, deinitOk = true, frameOk = true, sizeOk = true;
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(koko::device::cameraFrameBytes, 0x5a);
    bool init();
    bool deinit();
    CameraFrame acquire();
    void release(void* token) { assert(token == this); ++returned; }
    std::size_t picture = 9000, encoded = 0;
    std::size_t encode(const CameraFrame&, std::uint8_t* to, std::size_t capacity);
};
struct FakeSocket {
    Bench& bench;
    bool openOk = true, answer = true, wrong = false, live = false, binary = false;
    unsigned opens = 0, chunks = 0, failAt = UINT32_MAX;
    std::uint32_t bytes = 0;
    unsigned pictures = 0, index = 0, of = 0; // of a live view
    std::string hello{}, incoming{};
    bool open() { ++opens; live = openOk; return openOk; }
    bool poll(void* context, bool (*text)(void*, std::string_view)) {
        if (!live || binary) return false;
        if (incoming.empty()) return true;
        const std::string message = incoming;
        incoming.clear();
        return text(context, message);
    }
    bool sendText(std::string_view message) {
        hello = message;
        if (answer) { incoming = hello; incoming.replace(incoming.find("media.hello"), 11, "media.welcome"); }
        if (wrong) incoming.replace(incoming.find("\"grantId\":\"") + 11, 1, "b");
        return true;
    }
    SendResult sendBinary(std::string_view message);
    void close() { live = false; incoming.clear(); }
};

struct Bench {
    DevicePipe pipe;
    CameraSlot slot;
    MediaLink link;
    std::vector<std::uint8_t> frame = std::vector<std::uint8_t>(koko::device::cameraFrameBytes);
    CapabilityPump pump{pipe, slot, link, frame.data(), frame.size()};
    SharedBusGate bus;
    FakeCamera camera{*this};
    CameraSession<FakeCamera> session{camera, bus};
    CameraWorker<CameraSession<FakeCamera>> worker{session, slot, frame.data(), frame.size()};
    FakeSocket socket{*this};
    MediaSession<FakeSocket> media{socket, link};
    Gateway host;
    std::uint64_t time = 0;
    std::uint32_t epoch = 0;
    unsigned sessions = 0, ids = 100;
    bool lit = false, litOk = true, workerRuns = true, memoryOk = true;
    unsigned litCalls = 0;
    Expression pose = Expression::neutral;
    std::string log;
    Phase trigger = Phase::none;
    unsigned skip = 0; // occurrences of trigger to let pass first
    void (*action)(Bench&) = nullptr;

    bool step(const Uuid* tap = nullptr, const HeadTap* head = nullptr) {
        return pump.step([this] { return time; }, [this](Expression e) { pose = e; return true; },
            [this](bool on) { ++litCalls; if (on && !litOk) return false; lit = on; return true; },
            device, boot, 1000, 1000, tap, head);
    }
    void inbound(const std::string& message) { const bool ok = pipe.receive(epoch, time, message); assert(ok); }
    // Network worker: takes everything and answers heartbeats.
    void drain() {
        DevicePipe::Outgoing message{};
        while (pipe.outgoing(message)) {
            if (message.epoch != epoch) continue;
            const auto name = brief(message.text());
            if (name == "heartbeat") {
                if (pipe.epoch() == epoch) inbound(host.echo(integer(message.text(), "\"seq\":")));
                continue;
            }
            if (!log.empty()) log += ' ';
            log += name;
        }
    }
    // Control thread and network only, as while the SDK blocks the worker.
    void control(unsigned passes = 6, unsigned ms = 5) {
        for (unsigned i = 0; i < passes; ++i) { time += ms; step(); drain(); }
    }
    void spin(unsigned passes = 60) {
        for (unsigned i = 0; i < passes; ++i) {
            time += 5; step(); drain(); media.step([this] { return time; });
            if (workerRuns) worker.run([this] { control(1); }, [this] { return static_cast<std::uint32_t>(time); }, [this] { return memoryOk; });
        }
    }
    void hit(Phase phase) {
        if (phase == trigger && action) {
            if (skip) --skip;
            else { const auto run = action; action = nullptr; run(*this); return; }
        }
        if (phase != Phase::chunk) control(3);
    }
    void on(Phase phase, void (*run)(Bench&), unsigned pass = 0) { trigger = phase; action = run; skip = pass; }
    std::string take() { std::string out = log; log.clear(); return out; }
    // One request with its direct results.
    std::string ask(const std::string& message) { log.clear(); inbound(message); control(4, 1); return take(); }
    void connect() {
        epoch = pipe.opened(); assert(epoch);
        step(); drain();
        const auto hello = take(); assert(hello == "hello");
        inbound(host.welcome(uuid(60000 + ++sessions)));
        control(3);
    }
    void arm() { const auto result = ask(host.control(true)); assert(result == "control"); }
    unsigned grant(Capability capability = Capability::camera) {
        const auto result = ask(host.grant(capability, ++ids));
        assert(result == "applied");
        return ids;
    }
    unsigned ready() {
        connect(); arm();
        const auto id = grant();
        spin(4);
        assert(media.connected() && socket.live);
        return id;
    }
    void view(unsigned grantId) { inbound(host.view(++ids, grantId)); }
    void capture(unsigned grantId) { inbound(host.capture(++ids, grantId)); }
    bool wiped() const { for (const auto byte : frame) if (byte) return false; return true; }
    void clean() { assert(!lit && !pump.indicator() && wiped() && camera.acquired == camera.returned && camera.inits == camera.deinits); }
    // A whole snapshot must still work afterwards.
    void again() {
        const auto id = grant();
        spin(4);
        const auto before = socket.bytes;
        capture(id);
        spin();
        const auto result = take();
        assert(result == "applied end:completed" && socket.bytes - before == koko::device::cameraFrameBytes);
        clean();
    }
};

inline bool FakeCamera::init() { assert(bench.lit); ++inits; bench.hit(Phase::init); return initOk; }
inline bool FakeCamera::deinit() { ++deinits; bench.hit(Phase::deinit); return deinitOk; }
// One frame takes 100 ms here, so this many are thrown away before the photo.
constexpr unsigned settleFrames = provisionalSettleMs / 100;
static_assert(settleFrames > provisionalStaleFrames && settleFrames < provisionalSettleFrames);
inline CameraFrame FakeCamera::acquire() {
    bench.control(17);
    bench.hit(acquired % (settleFrames + 1) < settleFrames ? Phase::discard : Phase::acquire);
    if (!frameOk) return {};
    ++acquired;
    return {this, pixels.data(), sizeOk ? pixels.size() : 100, 320, 240, true};
}
inline SendResult FakeSocket::sendBinary(std::string_view message) {
    assert(live && message.size() > 24);
    if (message[1] == 4) { // every picture whole and from one frame, the index never starts again
        const auto byte = [&](std::size_t at) { return static_cast<std::uint8_t>(message[at]); };
        const unsigned at = byte(4) << 24 | byte(5) << 16 | byte(6) << 8 | byte(7);
        assert(at == index++);
        const auto body = message.substr(24);
        if (!of) of = byte(24);
        for (const char c : body) assert(static_cast<std::uint8_t>(c) == of);
        if (message[2] == 1) { ++pictures; of = 0; }
        else assert(body.size() == koko::device::cameraPayloadBytes);
        bytes += static_cast<std::uint32_t>(body.size());
        bench.hit(Phase::chunk);
        return SendResult::sent;
    }
    assert(message[24] == 0x5a);
    if (chunks == failAt) return SendResult::failed;
    if (bench.trigger == Phase::partial && bench.action) { bench.hit(Phase::partial); return SendResult::pending; }
    ++chunks; bytes += static_cast<std::uint32_t>(message.size() - 24);
    bench.hit(Phase::chunk);
    return SendResult::sent;
}

inline std::size_t FakeCamera::encode(const CameraFrame& frame, std::uint8_t* to, std::size_t capacity) {
    assert(frame.data == pixels.data());
    bench.hit(Phase::encode);
    if (!picture || picture > capacity) return 0;
    std::fill_n(to, picture, static_cast<std::uint8_t>(1 + encoded++ % 250));
    return picture;
}

// Stop while the SDK or the socket is busy: ACK first, no wait, no more media.
inline void stopNow(Bench& b) {
    b.log.clear();
    const auto waited = b.time;
    const auto stops = b.camera.deinits;
    const auto pending = !b.pump.client().core().applied();
    b.inbound(b.host.stop());
    b.step(); b.drain();
    assert(b.log.substr(0, 7) == "control" && b.time == waited && b.camera.deinits == stops);
    b.control(2, 1);
    const auto result = b.take();
    assert(result == (pending ? "control rejected:disarmed" : "control end:canceled:stop"));
    assert(b.lit == b.pump.indicator());
}
inline int stops() {
    struct Case { Phase phase; unsigned skip; bool running; };
    constexpr std::array<Case, 8> cases{{{Phase::init, 0, true}, {Phase::discard, 0, true}, {Phase::discard, settleFrames - 1, true},
        {Phase::acquire, 0, true}, {Phase::deinit, 0, true}, {Phase::chunk, 0, false}, {Phase::chunk, 20, false}, {Phase::partial, 0, false}}};
    for (const auto& c : cases) {
        Bench b;
        const auto grant = b.ready();
        b.on(c.phase, [](Bench& x) {
            const bool camera = x.trigger != Phase::chunk && x.trigger != Phase::partial;
            assert(x.lit == camera);
            stopNow(x);
            assert(x.lit == camera); // still running, so still shown
        }, c.skip);
        b.capture(grant);
        for (unsigned i = 0; i < 60 && b.action; ++i) b.spin(1);
        assert(!b.action);
        const auto sent = b.socket.bytes;
        assert(c.running || c.phase == Phase::partial ? sent == 0 : sent == (c.skip + 1) * koko::device::cameraPayloadBytes);
        b.spin(6);
        const auto rest = b.take();
        assert(b.socket.bytes == sent && !b.socket.live && rest.empty());
        // The worker takes no further frame after the one it was blocked in.
        assert(b.camera.acquired == (c.phase == Phase::init ? 0 : c.phase == Phase::discard ? c.skip + 1 : settleFrames + 1));
        b.clean();
        b.arm();
        b.again();
    }
    // In the same batch as the capture: the camera is never touched.
    Bench b;
    b.capture(b.ready());
    b.inbound(b.host.stop());
    b.spin(6);
    const auto result = b.take();
    assert(result == "control rejected:disarmed" && b.camera.inits == 0 && !b.lit && b.litCalls == 0);
    // After completion Stop has nothing left to end.
    b.arm(); b.again();
    const auto last = b.ask(b.host.stop());
    assert(last == "control");
    return static_cast<int>(cases.size()) + 2;
}

inline void dropNow(Bench& b) {
    b.pipe.close(b.epoch);
    b.control(2);
    assert(b.lit && b.pump.indicator());
    b.log.clear();
    b.connect(); b.arm();
    const auto grant = b.ask(b.host.grant(Capability::camera, ++b.ids));
    assert(b.lit && grant == "rejected:busy");
    const auto old = b.ask(b.host.capture(++b.ids, 101));
    assert(old == "rejected:disabled");
}
inline void haltNow(Bench& b) {
    const bool ok = b.pump.halt(b.time, [](Expression) { return true; });
    assert(ok && b.pipe.epoch() == 0);
    b.control(3);
    assert(b.lit && b.pump.indicator());
    b.log.clear();
}
inline void revokeNow(Bench& b) {
    const auto result = b.ask(b.host.revoke(Capability::camera, ++b.ids, 101));
    assert(result == "applied end:canceled:revoked" && b.lit);
}
inline void rearmNow(Bench& b) { // still armed, new output generation
    ++b.host.generation;
    const auto result = b.ask(b.host.control(true));
    assert(result == "control end:canceled:generation" && b.lit && !b.pump.client().core().granted(Capability::camera));
}
inline void muteNow(Bench& b) { const auto result = b.ask(b.host.control(true, true)); assert(result == "control"); }
inline void stallNow(Bench& b) { // long enough for the End bound, then for the drain bound
    b.control(provisionalCaptureMs / 100 + 3, 100);
    const auto ended = b.take();
    assert(ended == "end:failed:timeout" && b.lit);
    b.control(provisionalDrainMs / 100 + 3, 100);
    const auto fault = b.take();
    assert(fault == "fault:camera=timeout" && b.lit);
}
inline int interruptions() {
    { // Disconnect during a blocked read, reconnect while still draining.
        Bench b; const auto grant = b.ready();
        b.on(Phase::acquire, dropNow);
        b.capture(grant);
        b.spin();
        const auto rest = b.take();
        assert(!b.action && rest.empty() && b.socket.bytes == 0);
        b.clean(); b.again();
    }
    { // Local hold-to-stop, no network afterwards.
        Bench b; const auto grant = b.ready();
        b.on(Phase::discard, haltNow);
        b.capture(grant);
        b.spin();
        assert(!b.action && b.socket.bytes == 0 && !b.socket.live && b.log.empty());
        b.clean();
    }
    {
        Bench b; const auto grant = b.ready();
        assert(grant == 101);
        b.on(Phase::acquire, revokeNow);
        b.capture(grant);
        b.spin();
        const auto rest = b.take();
        assert(!b.action && rest.empty() && b.socket.bytes == 0);
        b.clean(); b.again();
    }
    {
        Bench b; const auto grant = b.ready();
        b.on(Phase::acquire, rearmNow);
        b.capture(grant);
        b.spin();
        const auto rest = b.take();
        assert(!b.action && rest.empty() && b.socket.bytes == 0);
        b.clean(); b.again();
    }
    { // Mute does not concern the camera. The grant survives for the next snapshot.
        Bench b; const auto grant = b.ready();
        b.on(Phase::acquire, muteNow);
        b.capture(grant);
        b.spin();
        const auto first = b.take();
        assert(!b.action && first == "end:completed" && b.socket.bytes == koko::device::cameraFrameBytes);
        b.capture(grant);
        b.spin();
        const auto second = b.take();
        assert(second == "applied end:completed" && b.socket.opens == 1);
        b.clean();
    }
    { // A driver that hangs far beyond every bound, then returns.
        Bench b; const auto grant = b.ready();
        b.on(Phase::acquire, [](Bench& x) { const auto applied = x.take(); assert(applied == "applied"); stallNow(x); });
        b.capture(grant);
        b.spin();
        const auto rest = b.take();
        assert(!b.action && rest.empty() && b.socket.bytes == 0);
        b.clean();
        const auto refused = b.ask(b.host.grant(Capability::camera, ++b.ids));
        assert(refused == "rejected:faulted");
        const auto recovered = b.ask(b.host.recover(Capability::camera, ++b.ids));
        assert(recovered == "applied");
        b.again();
    }
    return 6;
}

inline int failures() {
    { // Failed deinit: latched until reboot, across sessions.
        Bench b; const auto grant = b.ready();
        b.camera.deinitOk = false;
        b.capture(grant);
        b.spin();
        const auto result = b.take();
        assert(result == "applied end:failed:hardware fault:camera=hardware" && b.socket.bytes == 0);
        assert(b.lit && b.pump.indicator() && b.wiped());
        const auto recover = b.ask(b.host.recover(Capability::camera, ++b.ids));
        assert(recover == "rejected:busy");
        b.pipe.close(b.epoch); b.control(2); b.log.clear();
        b.connect();
        const auto report = b.take();
        assert(report == "fault:camera=hardware");
        b.arm();
        const auto refused = b.ask(b.host.grant(Capability::camera, ++b.ids));
        assert(refused == "rejected:faulted" && b.lit && b.camera.inits == 1);
    }
    { // A failed init proves nothing about the sensor.
        Bench b; const auto grant = b.ready();
        b.camera.initOk = false;
        b.capture(grant);
        b.spin();
        const auto result = b.take();
        assert(result == "rejected:faulted fault:camera=initFailed" && b.lit && b.camera.deinits == 0);
        const auto recover = b.ask(b.host.recover(Capability::camera, ++b.ids));
        assert(recover == "rejected:busy");
    }
    { // Welcome and capture arrive between two control passes. Stop in the same batch still wins.
        for (const bool stop : {false, true}) {
            Bench b;
            b.connect(); b.arm();
            const auto id = b.grant();
            while (!b.link.requested()) b.control(1);
            assert(!b.media.active());
            while (!b.media.connected()) { b.media.step([&b] { return b.time; }); assert(b.media.active()); }
            b.take(); b.capture(id);
            if (stop) b.inbound(b.host.stop());
            b.spin();
            const auto result = b.take();
            assert(result == (stop ? "control rejected:disarmed" : "applied end:completed"));
            assert(b.camera.inits == (stop ? 0u : 1u));
            b.clean();
        }
    }
    { // No memory for the driver: refused before init, nothing latched, works later.
        Bench b;
        const auto id = b.ready();
        b.memoryOk = false;
        b.take(); b.capture(id); b.spin();
        const auto result = b.take();
        assert(result == "rejected:busy" && b.camera.inits == 0);
        assert(b.pump.client().core().faults()[1] == FaultReason::none);
        b.clean();
        b.memoryOk = true;
        b.capture(id); b.spin();
        const auto later = b.take();
        assert(later == "applied end:completed");
        b.clean();
    }
    { // No frame and a malformed frame fail one capture only.
        Bench b; const auto grant = b.ready();
        b.camera.frameOk = false;
        b.capture(grant);
        b.spin();
        const auto none = b.take();
        assert(none == "applied end:failed:noFrame");
        b.clean();
        b.camera.frameOk = true; b.camera.sizeOk = false;
        b.camera.acquired = b.camera.returned = 0;
        b.capture(grant);
        b.spin();
        const auto invalid = b.take();
        assert(invalid == "applied end:failed:invalidFrame");
        b.camera.sizeOk = true;
        b.clean(); b.again();
    }
    { // The indicator cannot be drawn: the camera must not start.
        Bench b; const auto grant = b.ready();
        b.litOk = false;
        const auto result = b.ask(b.host.capture(++b.ids, grant));
        assert(result == "rejected:faulted fault:camera=hardware");
        b.spin(6);
        assert(b.camera.inits == 0 && !b.pump.indicator() && b.litCalls == 2);
        b.litOk = true;
        const auto recover = b.ask(b.host.recover(Capability::camera, ++b.ids));
        assert(recover == "applied");
        b.again();
    }
    { // Busy bus: the worker waits, the control thread keeps going.
        Bench b; const auto grant = b.ready();
        b.workerRuns = false;
        b.capture(grant);
        b.control(3);
        {
            SharedBusGate::Lease touch(b.bus);
            assert(touch);
            unsigned waits = 0;
            b.worker.run([&] { if (++waits == 5) stopNow(b); else b.control(1); }, [&] { return static_cast<std::uint32_t>(b.time); });
            assert(waits == 5 && b.camera.inits == 0);
        }
        b.workerRuns = true;
        b.spin(4);
        b.clean();
    }
    { // No PSRAM buffer.
        DevicePipe pipe; CameraSlot slot; MediaLink link;
        CapabilityPump pump(pipe, slot, link, nullptr, 0);
        assert(pump.client().core().faults()[1] == FaultReason::initFailed);
    }
    return 6;
}

inline int mediaCases() {
    { // Grant expiry mid-transfer.
        Bench b; b.connect(); b.arm();
        const auto granted = b.ask(b.host.grant(Capability::camera, 1, 2500));
        assert(granted == "applied");
        b.spin(4);
        b.on(Phase::chunk, [](Bench& x) { x.control(10, 100); }, 3);
        b.inbound(b.host.capture(2, 1));
        b.spin();
        const auto result = b.take();
        assert(!b.action && result == "applied end:canceled:grantExpired" && b.socket.chunks == 4 && !b.socket.live);
        b.clean();
    }
    { // Loss mid-transfer ends the grant, not the session.
        Bench b; const auto grant = b.ready();
        b.socket.failAt = 5;
        b.capture(grant);
        b.spin();
        const auto result = b.take();
        assert(result == "applied end:failed:mediaLost" && b.pipe.epoch() == b.epoch);
        const auto refused = b.ask(b.host.capture(++b.ids, grant));
        assert(refused == "rejected:disabled" && b.socket.opens == 1);
        b.socket.failAt = UINT32_MAX;
        b.clean(); b.again();
    }
    { // A Host that never answers, then one that echoes another grant.
        Bench b; b.socket.answer = false;
        b.connect(); b.arm();
        const auto grant = b.grant();
        while (b.socket.opens == 0) b.spin(1);
        const auto began = b.time;
        while (b.socket.live) b.spin(1);
        assert(b.time - began == 2000 && b.pump.client().core().granted(Capability::camera));
        const auto refused = b.ask(b.host.capture(++b.ids, grant));
        assert(refused == "rejected:mediaUnavailable");
        b.socket.answer = b.socket.wrong = true;
        b.spin(230);
        assert(b.socket.opens >= 2 && !b.media.connected());
        b.socket.wrong = false;
        b.spin(230);
        assert(b.media.connected() && b.socket.hello.find(text(uuid(grant))) != std::string::npos);
        // Nothing may follow the welcome. A second text closes.
        b.socket.incoming = b.socket.hello;
        b.spin(2);
        assert(!b.media.connected() && !b.pump.client().core().granted(Capability::camera));
    }
    { // No media grant, no connection. Binary from the Host closes.
        Bench b; b.connect(); b.arm(); b.grant(Capability::headTouch);
        b.spin(6);
        assert(b.socket.opens == 0);
        b.grant(); b.spin(4);
        assert(b.socket.live);
        b.socket.binary = true;
        b.spin(2);
        assert(!b.socket.live && b.socket.opens == 1);
    }
    return 4;
}

inline int views() {
    // The worker is inside the camera all the time, so the network runs in its waits and SDK calls.
    const auto run = [](Bench& b, unsigned waits) {
        unsigned done = 0;
        b.worker.run([&] {
            b.control(1); b.media.step([&b] { return b.time; });
            if (++done == waits && b.action) { const auto end = b.action; b.action = nullptr; end(b); }
            assert(done < waits + 900);
        }, [&b] { return static_cast<std::uint32_t>(b.time); });
        b.spin(8);
    };
    struct End { void (*how)(Bench&); std::string_view log; };
    const End ends[] = {
        {[](Bench& b) { b.inbound(b.host.revoke(Capability::camera, ++b.ids, 101)); }, "applied applied end:canceled:revoked"},
        {[](Bench& b) { b.inbound(b.host.stop()); }, "applied control end:canceled:stop"},
        {[](Bench& b) { b.socket.live = false; }, "applied end:failed:mediaLost"},
        {[](Bench& b) { b.camera.frameOk = false; }, "applied end:failed:noFrame"},
        {[](Bench& b) { b.camera.picture = 0; }, "applied end:failed:invalidFrame"},
        {[](Bench& b) { b.camera.picture = koko::device::viewPictureBytes + 1; }, "applied end:failed:invalidFrame"},
        {[](Bench& b) { b.pipe.close(b.epoch); }, "applied"}};
    for (const auto& end : ends) {
        Bench b; const auto grant = b.ready();
        assert(!b.pump.shooting());
        b.view(grant); b.control(2);
        assert(b.lit && b.pump.shooting() && !b.pump.client().core().viewing()); // the head stops for the start
        b.action = end.how;
        run(b, 900);
        const auto result = b.take();
        if (result != end.log) std::printf("view: \"%s\", expected \"%s\"\n", result.c_str(), std::string(end.log).c_str()), std::fflush(stdout);
        assert(result == end.log);
        assert(b.socket.pictures >= 10 && b.socket.bytes >= b.socket.pictures * 9000 && b.camera.acquired > b.socket.pictures);
        b.clean();
        assert(!b.pump.client().core().viewing());
    }
    { // The head may move in between, a photo is busy, and the photo works afterwards.
        Bench b; const auto grant = b.ready();
        b.view(grant); b.control(2);
        b.action = [](Bench& x) {
            assert(x.lit && !x.pump.shooting() && x.pump.client().core().viewing());
            x.log.clear();
            const auto refused = x.ask(x.host.capture(++x.ids, 101));
            assert(refused == "rejected:busy" && x.pump.client().core().viewing());
            x.inbound(x.host.revoke(Capability::camera, ++x.ids, 101)); x.control(1);
            assert(x.lit && !x.pump.shooting() && x.pump.client().core().viewing()); // until the camera is off
        };
        run(b, 300);
        b.clean(); b.take();
        b.again();
    }
    { // The grant ends the view, not the time of a photo.
        Bench b; b.connect(); b.arm();
        const auto granted = b.ask(b.host.grant(Capability::camera, 1, 300000));
        assert(granted == "applied");
        b.spin(4);
        b.view(1); b.control(2);
        b.action = [](Bench& x) {
            while (x.time < 298500) x.control(1, 100);
            const auto open = x.take();
            assert(open == "applied");
        };
        run(b, 100);
        const auto result = b.take();
        assert(result == "end:canceled:grantExpired");
        b.clean();
    }
    return 9;
}

inline int queue() {
    { // Contract worst case with a stalled network worker.
        Bench b; b.ready(); b.grant(Capability::headTouch);
        b.workerRuns = false;
        b.capture(101); b.control(3);
        const bool taken = b.slot.take() != 0; assert(taken);
        b.slot.mark(CameraSlot::started); b.control(3);
        const auto applied = b.take();
        assert(applied == "applied");
        // One capability frame is in the ring, everything else has to wait.
        b.inbound(b.host.revoke(Capability::motion, ++b.ids, 1)); b.step();
        for (unsigned n = 0; n < 5; ++n) {
            const auto capability = static_cast<Capability>(n);
            b.inbound(b.host.recover(capability, ++b.ids));
            b.inbound(b.host.revoke(capability, ++b.ids, 1));
            const bool ok = b.step(); assert(ok);
        }
        const bool reported = b.pump.reportFault(Capability::camera, FaultReason::hardware, b.time); assert(reported);
        const HeadTap touch{uuid(++b.ids), 1, 50};
        const Uuid tap = uuid(++b.ids);
        const bool touched = b.step(nullptr, &touch), tapped = b.step(&tap); // the tap is dropped
        assert(touched && tapped);
        b.inbound(b.host.stop());
        const bool stopped = b.step();
        assert(stopped && b.pipe.epoch() == b.epoch);
        b.log.clear();
        b.control(20, 1);
        std::string expected = "applied control";
        for (unsigned n = 0; n < 5; ++n) expected += n < 4 ? " rejected:notFaulted applied" : " rejected:unsupported rejected:unsupported";
        const auto order = b.take();
        assert(order == expected + " end:failed:hardware fault:camera=hardware headTouch");
    }
    { // A named move: waits for the head, is applied once, ends once, and Stop comes first.
        Bench b; b.ready(); b.grant(Capability::motion); b.take();
        const unsigned grant = b.ids;
        const auto send = [&](std::string_view action) { b.inbound(b.host.motion(action, ++b.ids, grant)); const bool ok = b.step(); assert(ok); };
        send("shake"); b.control(3);
        assert(b.pump.moveWaiting() && !b.pump.moveActive() && b.pump.order().action == koko::device::HeadAction::shake && b.take().empty());
        assert(b.pump.moveStarted(b.time)); b.control(3);
        assert(!b.pump.moveWaiting() && b.pump.moveActive() && b.take() == "applied");
        send("nod"); b.control(3); assert(b.take() == "rejected:busy");
        assert(b.pump.moveEnded(EndReason::completed) && b.pump.moveEnded(EndReason::completed)); b.control(3);
        assert(!b.pump.moveActive() && b.take() == "end:completed");
        send("turn"); assert(b.pump.moveStarted(b.time)); b.control(3); b.take();
        b.inbound(b.host.stop()); b.control(3);
        assert(!b.pump.moveActive() && b.take() == "control end:canceled:stop");
    }
    { // The head cannot start in time: one answer, no move later. A defect ends a move for both kinds.
        Bench b; b.ready(); b.grant(Capability::motion); b.take();
        const unsigned grant = b.ids++;
        b.inbound(b.host.motion("nod", b.ids, grant)); b.control(500);
        assert(!b.pump.moveWaiting() && b.take() == "expired");
    }
    { // The scene: the look stays, talking ends by itself, by Stop and with the session.
        Bench b; b.ready();
        const auto send = [&](const std::string& message) { b.inbound(message); const bool ok = b.step(); assert(ok); };
        send(b.host.scene(true, "curious", 1000, 0xff9966, true));
        assert(b.pump.look().color == 0xff9966 && b.pump.look().soft && b.pump.talking(b.time) && b.pump.talkPose() == Expression::curious);
        assert(b.pump.talking(b.time + 900) && !b.pump.talking(b.time + 1001));
        send(b.host.scene(false)); assert(!b.pump.talking(b.time) && b.pump.look().color == 0x63d9ff);
        send(b.host.scene(true, "happy")); send(b.host.control(true, true)); assert(b.pump.talking(b.time)); // muted, not stopped
        send(b.host.stop()); assert(!b.pump.talking(b.time));
        send(b.host.scene(true, "happy", 4000, 0x112233)); assert(!b.pump.talking(b.time) && b.pump.look().color == 0x112233);
        b.inbound(b.host.scene(false)); b.host.scenes++; b.inbound(b.host.scene(false)); // a gap closes
        assert(!b.step() && b.pipe.epoch() == 0 && b.pump.look().color == 0x63d9ff);
    }
    { // The joystick needs the motion permission and a repeated order. Stop and a lost PC end it.
        Bench b; b.ready();
        const auto send = [&](const std::string& message) { b.inbound(message); const bool ok = b.step(); assert(ok); };
        b.host.stickYaw = 160; b.host.stickPitch = 0; b.host.mood = 12;
        send(b.host.scene(false)); assert(!b.pump.steering(b.time) && b.pump.mood() == 12);
        b.grant(Capability::motion); b.take();
        send(b.host.scene(false)); assert(b.pump.steering(b.time) && b.pump.stickYaw() == 60 && b.pump.stickPitch() == -100);
        assert(b.pump.steering(b.time + 499) && !b.pump.steering(b.time + 500) && b.take().empty());
        b.host.stickYaw = b.host.stickPitch = 100;
        send(b.host.scene(false)); assert(!b.pump.steering(b.time));
        b.host.stickYaw = 0;
        send(b.host.scene(false)); assert(b.pump.steering(b.time));
        send(b.host.stop()); assert(!b.pump.steering(b.time) && !b.pump.steerable());
        send(b.host.scene(false)); assert(!b.pump.steering(b.time));
    }
    { // The state goes out after the first echo, on changes, not faster than twice a second.
        Bench b; b.ready(); b.take();
        koko::device::DeviceState state;
        const auto tell = [&] { const bool ok = b.pump.report(state, b.time); assert(ok); };
        tell(); b.control(3); assert(b.take() == "state");
        for (int i = 0; i < 200; ++i) { tell(); b.control(1); }
        assert(b.take().empty());
        state.rest = koko::device::RestState::asleep; tell(); b.control(3); assert(b.take() == "state");
        state.rest = koko::device::RestState::awake; tell(); b.control(3); assert(b.take().empty());
        for (int i = 0; i < 120; ++i) { tell(); b.control(1); }
        assert(b.take() == "state");
    }
    { // 17 entries may wait. The next one closes the session.
        Bench b; b.connect(); b.arm();
        b.inbound(b.host.release(++b.ids, 1)); b.step();
        for (unsigned n = 0; n < 17; ++n) { b.inbound(b.host.release(++b.ids, 1)); const bool ok = b.step(); assert(ok); }
        b.inbound(b.host.release(++b.ids, 1));
        const bool ok = b.step();
        assert(!ok && b.pipe.epoch() == 0);
    }
    { // One ledger for display commands and requests.
        Bench b; b.connect(); b.arm();
        auto result = b.ask(b.host.reaction(1));
        assert(result == "display:applied" && b.pose == Expression::happy);
        result = b.ask(b.host.grant(Capability::headTouch, 1)); assert(result == "duplicate");
        result = b.ask(b.host.grant(Capability::headTouch, 2)); assert(result == "applied");
        result = b.ask(b.host.reaction(2)); assert(result == "display:duplicate");
        for (unsigned id = 3; id <= 256; ++id) { result = b.ask(b.host.release(id, 1)); assert(result == "rejected:unsupported"); }
        b.inbound(b.host.reaction(257));
        const bool ok = b.step();
        assert(!ok && b.pipe.epoch() == 0 && b.pose == Expression::neutral);
    }
    { // A malformed capability frame closes, like any other.
        Bench b; b.connect(); b.arm();
        auto message = b.host.grant(Capability::camera, 1);
        message.insert(message.size() - 2, ",\"source\":\"touch\"");
        b.inbound(message);
        const bool ok = b.step();
        assert(!ok && b.pipe.epoch() == 0);
    }
    return 4;
}

inline int touches() {
    Bench b; b.connect();
    unsigned event = 1000;
    const auto head = [&](std::uint32_t zone, std::uint32_t held) {
        const HeadTap touch{uuid(++event), zone, held};
        const bool ok = b.step(nullptr, &touch); assert(ok);
        b.drain(); b.control(2, 1);
        return b.take();
    };
    const auto tap = [&] {
        const Uuid id = uuid(++event);
        const bool ok = b.step(&id); assert(ok);
        b.drain(); b.control(2, 1);
        return b.take();
    };
    const auto until = [&](std::uint64_t at) {
        while (b.time + 100 < at) b.control(1, 100);
        b.control(1, static_cast<unsigned>(at - b.time));
        b.log.clear();
    };
    b.arm();
    std::string result = head(1, 10); assert(result.empty());
    result = tap(); assert(result == "touch"); // LCD needs no grant
    b.grant(Capability::headTouch);
    const auto first = b.time;
    result = head(3, 10000); assert(result == "headTouch");
    result = head(1, 10); assert(result.empty());
    result = tap(); assert(result == "touch");
    until(first + 1999);
    result = head(1, 10); assert(result.empty());
    result = head(0, 10) + head(4, 10) + head(1, 10001); assert(result.empty());
    const auto second = b.time;
    result = head(2, 0); assert(result == "headTouch");
    // The interval outlives a session. The grant does not.
    b.pipe.close(b.epoch); b.control(2); b.log.clear(); b.connect(); b.arm();
    b.grant(Capability::headTouch);
    result = head(1, 10); assert(result.empty());
    until(second + 2000);
    result = head(1, 10); assert(result == "headTouch");
    const bool ok = b.pump.reportFault(Capability::headTouch, FaultReason::hardware, b.time); assert(ok);
    b.control(3); result = b.take(); assert(result == "fault:headTouch=hardware");
    until(second + 4100);
    result = head(1, 10); assert(result.empty());
    result = b.ask(b.host.grant(Capability::headTouch, ++b.ids)); assert(result == "rejected:faulted");
    return 1;
}

// Refusal order without any session.
constexpr bool refusals() {
    RequestFacts f;
    f.command = true; f.advertised = false; f.faulted = true; f.armed = f.generation = f.anchor = f.granted = f.media = false;
    f.late = f.busy = f.draining = true;
    const auto is = [&](Refusal reason) { return decide(f) == Verdict{AckResult::rejected, reason}; };
    if (!is(Refusal::unsupported)) return false;
    f.advertised = true; if (!is(Refusal::faulted)) return false;
    f.faulted = false; if (!is(Refusal::disarmed)) return false;
    f.armed = true; if (!is(Refusal::staleGeneration)) return false;
    f.generation = true; if (!is(Refusal::staleAnchor)) return false;
    f.anchor = true; if (!(decide(f) == Verdict{AckResult::expired, Refusal::none})) return false;
    f.late = false; if (!is(Refusal::disabled)) return false;
    f.granted = true; if (!is(Refusal::mediaUnavailable)) return false;
    f.media = true; if (!is(Refusal::busy)) return false;
    f.busy = false; if (!is(Refusal::busy)) return false; // draining
    f.command = false; f.recover = true; if (!is(Refusal::notFaulted)) return false;
    f.faulted = true; f.armed = false; if (!is(Refusal::busy)) return false;
    f.draining = false;
    return decide(f) == Verdict{AckResult::applied, Refusal::none};
}
static_assert(refusals());

#ifndef KOKO_CONSTANT_EVALUATION
int main() {
    const int cases = stops() + interruptions() + failures() + mediaCases() + views() + queue() + touches();
    std::printf("PASS %d camera, Stop, disconnect, media, queue and touch cases\n", cases);
}
#endif
