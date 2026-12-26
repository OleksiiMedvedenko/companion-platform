// WebSocket layer of the media connection, and a TLS context that cannot be
// allocated: captures are refused, the control session goes on.
#include "h3_capability_support.hpp"
#include "../device/WebSocketUpgrade.hpp"
#include "../h3-stable/MediaSocket.hpp"
#include <cstdio>
using namespace support;

struct FakeTls {
    bool openOk = true, live = false, dead = false;
    unsigned opens = 0, closes = 0, accept = UINT32_MAX; // bytes taken before "would block"
    std::string input, output;
    const char* retry = nullptr;
    std::uint64_t time = 0;
    bool open() { ++opens; live = openOk; return openOk; }
    void close() { live = false; ++closes; }
    int read(char* data, std::size_t size) {
        if (dead) return -1;
        const auto n = std::min(size, input.size());
        std::memcpy(data, input.data(), n); input.erase(0, n);
        return static_cast<int>(n);
    }
    int write(const char* data, std::size_t size) {
        if (dead) return -1;
        assert(!retry || retry == data); // mbedTLS wants the same bytes again
        const auto n = std::min<std::size_t>(size, accept);
        accept -= accept == UINT32_MAX ? 0 : static_cast<unsigned>(n);
        output.append(data, n);
        retry = n ? nullptr : data;
        return static_cast<int>(n);
    }
    bool random(std::array<std::uint8_t, 4>& mask) { mask = {1, 2, 3, 4}; return true; }
    std::uint64_t now() { return time; }
    void yield() { ++time; if (time == 100) accept = UINT32_MAX; }
};
std::string frame(unsigned char opcode, const std::string& data) {
    return std::string{static_cast<char>(0x80 | opcode), static_cast<char>(data.size())} + data;
}
bool collect(void* context, std::string_view text) { static_cast<std::string*>(context)->append(text); return true; }

void framing() {
    FakeTls tls;
    MediaSocket<FakeTls> socket(tls);
    std::string text;
    const std::string chunk(4096, 'x');
    assert(!socket.poll(&text, collect) && !socket.sendText("a") && socket.sendBinary(chunk) == SendResult::failed);
    assert(socket.open());
    tls.input = frame(1, "hello") + frame(9, "p");
    assert(socket.poll(&text, collect) && text == "hello" && tls.output.size() == 7 && tls.output[0] == static_cast<char>(0x8a));
    tls.output.clear();
    assert(socket.sendBinary(chunk) == SendResult::sent && tls.output.size() == 4104 && tls.output[0] == static_cast<char>(0x82));
    // Would block in the middle of a chunk, then a ping: the chunk is finished first.
    tls.output.clear(); tls.accept = 100;
    assert(socket.sendBinary(chunk) == SendResult::pending && tls.output.size() == 100);
    assert(socket.sendBinary(chunk) == SendResult::pending && tls.output.size() == 100);
    tls.input = frame(9, "p");
    assert(socket.poll(&text, collect) && tls.output.size() == 4104 + 7 && tls.output[4104] == static_cast<char>(0x8a));
    assert(socket.sendBinary(chunk) == SendResult::sent && tls.output.size() == 4104 + 7); // not sent twice
    // A write that never continues is bounded.
    tls.time = 1000; tls.accept = 0;
    assert(!socket.sendText("late") && tls.time <= 1000 + MediaSocket<FakeTls>::writeMs && !tls.live);
    // Binary, close and a dead stream end the connection.
    for (const auto opcode : {2, 8}) {
        tls.accept = UINT32_MAX; tls.retry = nullptr;
        assert(socket.open());
        tls.input = frame(static_cast<unsigned char>(opcode), "");
        assert(!socket.poll(&text, collect) && !tls.live && !socket.poll(&text, collect));
    }
    assert(socket.open());
    tls.dead = true;
    assert(socket.sendBinary(chunk) == SendResult::failed && !tls.live);
}

bool holds(const void* object, std::size_t size, const std::string& pattern) {
    return std::string_view(static_cast<const char*>(object), size).find(pattern) != std::string_view::npos;
}
// 'P' is masked with 1, 2, 3, 4, so search for both forms.
void wiping() {
    const std::string plain(8, 'P'), masked = "QRSTQRST";
    const std::string chunk(4096, 'P');
    FakeTls tls;
    MediaSocket<FakeTls> socket(tls);
    const auto clean = [&] { return !holds(&socket, sizeof socket, plain) && !holds(&socket, sizeof socket, masked); };
    assert(socket.open());
    assert(socket.sendBinary(chunk) == SendResult::sent && clean());
    tls.accept = 100;
    assert(socket.sendBinary(chunk) == SendResult::pending && holds(&socket, sizeof socket, masked));
    socket.close();
    assert(clean());

    const std::vector<std::uint8_t> picture(5000, 'P');
    koko::device::ChunkPump chunks;
    chunks.begin(uuid(1), picture.data(), 5000);
    assert(chunks.message().size() == 4096 && holds(&chunks, sizeof chunks, plain));
    chunks.clear();
    assert(!holds(&chunks, sizeof chunks, plain) && chunks.message().empty() && chunks.done());
}

void allocationFailure() {
    // Heap budget: exact limits.
    assert(mediaHeapReady(mediaTlsNeed + mediaHeapReserve, mediaTlsBuffer));
    assert(!mediaHeapReady(mediaTlsNeed + mediaHeapReserve - 1, mediaTlsBuffer));
    assert(!mediaHeapReady(1u << 20, mediaTlsBuffer - 1));

    DevicePipe pipe; CameraSlot slot; MediaLink link;
    std::vector<std::uint8_t> buffer(koko::device::cameraFrameBytes);
    CapabilityPump pump{pipe, slot, link, buffer.data(), buffer.size()};
    FakeTls tls; tls.openOk = false;
    MediaSocket<FakeTls> socket(tls);
    MediaSession<MediaSocket<FakeTls>> media(socket, link);
    Gateway host;
    std::uint64_t time = 0;
    unsigned lit = 0;
    const auto epoch = pipe.opened();
    const auto run = [&](unsigned passes) {
        std::string out;
        for (unsigned i = 0; i < passes; ++i) {
            time += 5;
            const bool ok = pump.step([&] { return time; }, [](Expression) { return true; }, [&](bool on) { lit += on; return true; }, device, boot, 1, 1);
            assert(ok);
            media.step([&] { return time; });
            DevicePipe::Outgoing message{};
            while (pipe.outgoing(message)) {
                const auto name = brief(message.text());
                if (name == "heartbeat") { pipe.receive(epoch, time, host.echo(integer(message.text(), "\"seq\":"))); continue; }
                out += (out.empty() ? "" : " ") + name;
            }
        }
        return out;
    };
    const auto ask = [&](const std::string& message) { const bool ok = pipe.receive(epoch, time, message); assert(ok); return run(4); };
    run(4); ask(host.welcome(uuid(9000))); ask(host.control(true));
    auto result = ask(host.grant(Capability::camera, 1)); assert(result == "applied");
    result = run(1000); // 5 s: about one attempt a second, nothing else happens
    assert(result.empty() && tls.opens >= 4 && tls.opens <= 6 && !tls.live);
    result = ask(host.capture(2, 1)); assert(result == "rejected:mediaUnavailable");
    assert(lit == 0 && slot.idle() && pipe.epoch() == epoch);
    result = ask(host.reaction(3)); assert(result == "display:applied");
    result = ask(host.stop()); assert(result == "control" && pipe.epoch() == epoch);
    const auto opens = tls.opens;
    run(600); assert(tls.opens == opens); // no grant, no attempts
}

int main() {
    std::array<char, 512> request{}; std::size_t size = 0;
    const std::string token(64, 'a'), key = "dGhlIHNhbXBsZSBub25jZQ==";
    assert(koko::device::ws::mediaUpgradeRequest(request, 5081, token, key, size));
    const std::string media(request.data(), size);
    assert(media.rfind("GET /device/v1/media HTTP/1.1\r\n", 0) == 0);
    assert(koko::device::ws::upgradeRequest(request, 5081, token, key, size));
    const std::string control(request.data(), size);
    assert(media.substr(media.find("\r\n")) == control.substr(control.find("\r\n"))); // only the path differs
    assert(!koko::device::ws::mediaUpgradeRequest(request, 5081, "bad", key, size) && size == 0);
    framing();
    wiping();
    allocationFailure();
    std::puts("media socket");
}
