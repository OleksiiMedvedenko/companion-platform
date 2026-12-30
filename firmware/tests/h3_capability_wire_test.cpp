// Codec checks against contracts/device/v2-capabilities frames.json and cases.json.
#include "h3_capability_support.hpp"
#include <cstdio>
using namespace support;
using namespace koko::device;
using Read = CapabilityDecoder::Result;
using Type = CapabilityRequest::Type;

inline std::string frame(std::string_view name) {
    for (const auto& f : fixture::frames) if (f.name == name) return f.json;
    assert(false); return {};
}
inline Uuid parse(std::string_view value) { Uuid id{}; const bool ok = parseUuid(value, id); assert(ok); return id; }
inline Uuid field(std::string_view json, std::string_view key) { return parse(word(json, "\"" + std::string(key) + "\":\"")); }

inline int gateway() {
    CapabilityDecoder decoder;
    CapabilityRequest r;
    const auto grantId = parse("2f0d3a52-6d0b-4a5e-9a39-0b8d5d1f7c01");
    struct Expected { std::string_view name; Type type; Capability capability; std::uint32_t value; bool held; };
    constexpr std::array<Expected, 12> expected{{
        {"grant", Type::grant, Capability::camera, 60000, false}, {"recover", Type::recover, Capability::motion, 0, false},
        {"nod", Type::motion, Capability::motion, 0, true},
        {"shake", Type::motion, Capability::motion, 0, true}, {"turn", Type::motion, Capability::motion, 0, true},
        {"center", Type::motion, Capability::motion, 0, true}, {"capture", Type::capture, Capability::camera, 0, true},
        {"view", Type::capture, Capability::camera, 0, true},
        {"play", Type::play, Capability::speaker, 64000, true}, {"listen", Type::listen, Capability::microphone, 5000, true},
        {"revoke", Type::revoke, Capability::camera, 0, true}, {"release", Type::release, Capability::microphone, 0, true}}};
    for (const auto& e : expected) {
        const auto json = frame(e.name);
        assert(decoder.read(json, r) == Read::request);
        assert(r.type == e.type && r.capability == e.capability && r.value == e.value && r.seq == 4 && r.generation == 0);
        assert(r.view == (e.name == "view"));
        assert(r.reference == (e.held ? grantId : Uuid{}));
        assert(r.session == field(json, "sessionId") && r.id == field(json, "id") && r.correlation == field(json, "correlationId"));
        if (!CapabilityDecoder::restrictive(e.type)) assert(r.anchor == 2 && r.remaining == 2000);
        // Every shorter prefix is refused, and so is anything after the end.
        for (std::size_t n = 0; n < json.size(); n += 7) assert(decoder.read(std::string_view(json).substr(0, n), r) == Read::invalid);
        assert(decoder.read(std::string_view(json).substr(0, json.size() - 1), r) == Read::invalid);
        assert(decoder.read(json + "}", r) == Read::invalid && decoder.read(" " + json + " \r\n", r) == Read::request);
    }
    const auto order = [&](std::string_view name) { const bool ok = decoder.read(frame(name), r) == Read::request; assert(ok); return r.order; };
    assert(order("nod").action == HeadAction::nod && order("shake").action == HeadAction::shake && order("center").action == HeadAction::center);
    assert(order("shake").gesture() && !order("turn").gesture() && (r.order.action == HeadAction::left || r.order.action == HeadAction::right));
    { // The scene is a snapshot, so it belongs to the other decoder.
        GatewayDecoder other; GatewayFrame seen;
        assert(decoder.read(frame("scene"), r) == Read::other && other.read(frame("scene"), seen) && seen.type == GatewayFrame::Type::scene);
        assert(seen.scene.talking && seen.scene.pose == koko::studio::Expression::happy && seen.scene.holdMs == 4000 && seen.scene.look.color == 6543871 && !seen.scene.look.soft);
        assert(other.read(frame("sceneQuiet"), seen) && !seen.scene.talking && seen.scene.look.soft && seen.scene.revision == 2);
        assert(seen.scene.mood == 50 && seen.scene.stickYaw == 100 && seen.scene.stickPitch == -35);
    }
    // Frames of the older revisions belong to GatewayDecoder.
    Gateway host; host.session = uuid(7);
    assert(decoder.read(frame("control"), r) == Read::other && decoder.read(host.welcome(uuid(8)), r) == Read::other);
    assert(decoder.read(host.echo(2), r) == Read::other && decoder.read(host.reaction(5), r) == Read::other);
    return expected.size();
}

inline int mutations() {
    CapabilityDecoder decoder; CapabilityRequest r;
    GatewayDecoder older; GatewayFrame gateway;
    MediaWelcome welcome;
    const auto hello = frame("mediaHello");
    const MediaBinding binding{field(hello, "sessionId"), field(hello, "deviceId"), field(hello, "bootId"), field(hello, "grantId")};
    assert(welcome.matches(frame("mediaWelcome"), binding) && !welcome.matches(hello, binding));
    assert(older.read(frame("control"), gateway) && gateway.control.armed);
    int count = 0;
    for (const auto& m : fixture::mutations) {
        const std::string_view name = fixture::frames[m.frame].name;
        std::string json = fixture::frames[m.frame].json;
        json = json.substr(0, m.at) + m.insert + json.substr(m.at + m.remove);
        if (name == "mediaWelcome") assert(!welcome.matches(json, binding));
        else if (name == "control" || name == "scene" || name == "sceneQuiet") assert(decoder.read(json, r) == Read::other && !older.read(json, gateway));
        else assert(decoder.read(json, r) == Read::invalid);
        ++count;
    }
    // Draft hash of old fixtures.
    auto draft = frame("mediaWelcome");
    draft.replace(draft.find(fixture::revision), 64, std::string(64, '0'));
    assert(!welcome.matches(draft, binding));
    return count;
}

// Not a fuzzer, but every result must be a clean refusal or a valid request.
inline int malformed(unsigned rounds) {
    CapabilityDecoder decoder; CapabilityRequest r;
    const auto bad = [&](const std::string& json) { return decoder.read(json, r) == Read::invalid; };
    assert(bad("") && bad("null") && bad("[]") && bad("{}x") && bad("\"gateway.grant\""));
    assert(decoder.read("{}", r) == Read::other);
    const auto grant = frame("grant");
    const auto inserted = [&](std::string_view extra) { auto json = grant; json.insert(1, extra); return json; };
    assert(bad(inserted("\"v\":1,")) && bad(inserted("\"\\u0076\":1,")) && bad(inserted("\"x\":[],")) && bad(inserted("\"x\":-1,")));
    assert(bad(inserted("\"x\":null,")) && bad(inserted("\"x\":1.0,")) && bad(inserted("\"x\":1e3,")) && bad(inserted("\"x\":\"\xc3\xa9\",")));
    assert(bad(inserted("\"x\":\"" + std::string(81, 'a') + "\",")) && bad(inserted("\"x\":01,")));
    std::string deep, many = "{";
    for (int i = 0; i < 13; ++i) deep += "{\"a\":";
    for (int i = 0; i < 33; ++i) many += (i ? ",\"k" : "\"k") + num(static_cast<unsigned>(i)) + "\":1";
    assert(bad(deep) && bad(many + "}") && bad(grant + std::string(4096, ' ')));
    auto escaped = grant;
    escaped.replace(escaped.find("camera"), 6, "\\u0063amera");
    assert(decoder.read(escaped, r) == Read::request && r.capability == Capability::camera);

    std::uint32_t state = 1;
    const auto random = [&](std::uint32_t limit) { state = state * 1664525u + 1013904223u; return (state >> 8) % limit; };
    int accepted = 0;
    for (unsigned i = 0; i < rounds; ++i) {
        std::string json = frame(i % 3 == 0 ? "grant" : i % 3 == 1 ? "turn" : "revoke");
        for (unsigned n = 1 + random(3); n; --n) {
            const auto at = random(static_cast<std::uint32_t>(json.size()));
            constexpr std::string_view alphabet = "\"\\{}[]:,0123456789abcdef\x01\x7f\x80 u";
            if (random(4) == 0) json.erase(at, 1 + random(8));
            else json[at] = alphabet[random(alphabet.size())];
        }
        if (decoder.read(json, r) != Read::request) continue;
        ++accepted;
        assert(r.session != Uuid{} && r.id != Uuid{} && r.correlation != Uuid{} && r.seq);
        assert(r.type != Type::grant || (r.value >= 1000 && r.value <= 300000 && r.remaining > 10 && r.remaining <= 2000));
    }
    return accepted;
}

inline int outbound() {
    WireOutput out;
    const auto same = [&](std::string_view name) { return out.text() == frame(name); };
    const auto s = parse("93db54b9-8839-4051-977a-4a46ec649263"), c = parse("7971a6df-7014-42f4-9984-69657fb65e38"),
        k = parse("0672c2d4-44ae-47cc-870c-2c3cad78c499"), g = parse("2f0d3a52-6d0b-4a5e-9a39-0b8d5d1f7c01");
    const auto hello = frame("hello");
    const auto d = field(hello, "deviceId"), b = field(hello, "bootId");
    assert(capabilityHelloFrame(out, d, b, 0x3f) && same("hello") && capabilityHelloFrame(out, d, b, 0) && same("helloInert"));
    assert(capabilityHelloFrame(out, d, b, compiledCapabilities));
    assert(out.text().find("[\"lcd\",\"lcdTouch\",\"headTouch\",\"camera\",\"motion\",\"idleMotion\"]") != std::string_view::npos);
    assert(!capabilityHelloFrame(out, d, b, 0x40) && !capabilityHelloFrame(out, Uuid{}, b, 0) && !out.size);

    assert(capabilityAckFrame(out, s, 4, c, k, Capability::camera, 0, AckResult::applied, Refusal::none) && same("ackApplied"));
    assert(capabilityAckFrame(out, s, 4, c, k, Capability::camera, 0, AckResult::rejected, Refusal::disabled) && same("ackRejected"));
    assert(!capabilityAckFrame(out, s, 4, c, k, Capability::camera, 0, AckResult::applied, Refusal::busy) && !out.size);
    assert(!capabilityAckFrame(out, s, 4, c, k, Capability::camera, 0, AckResult::rejected, Refusal::none));
    assert(capabilityEndFrame(out, s, 4, c, k, Capability::camera, 0, EndReason::completed, 153600) && same("endCompleted"));
    assert(capabilityEndFrame(out, s, 4, c, k, Capability::motion, 0, EndReason::stop, 0) && same("endCanceled"));
    assert(capabilityEndFrame(out, s, 4, c, k, Capability::speaker, 0, EndReason::underrun, 32000) && same("endFailed"));
    assert(!capabilityEndFrame(out, s, 4, c, k, Capability::headTouch, 0, EndReason::completed, 0));
    assert(!capabilityEndFrame(out, s, 4, c, k, Capability::camera, 0, EndReason::hardware, 960001));
    FaultSet faults{};
    assert(!faultFrame(out, s, 4, faults, 120));
    faults[1] = FaultReason::initFailed; faults[2] = FaultReason::hardware;
    assert(faultFrame(out, s, 4, faults, 120) && same("fault"));
    // Longest possible frames still fit one 512-byte send slot.
    for (auto& f : faults) f = FaultReason::initFailed;
    constexpr auto most = DisplayWindow::maxGeneration;
    assert(faultFrame(out, s, UINT32_MAX, faults, most));
    assert(capabilityAckFrame(out, s, UINT32_MAX, c, k, Capability::microphone, most, AckResult::rejected, Refusal::mediaUnavailable));
    assert(capabilityEndFrame(out, s, UINT32_MAX, c, k, Capability::microphone, most, EndReason::grantExpired, 960000));
    const DeviceState state{1, koko::studio::Expression::happy, PoseSource::hub, true, RestState::awake, MoveState::nod, Feeling::enough, 3};
    assert(stateFrame(out, s, 4, state, 120) && same("state") && !stateFrame(out, Uuid{}, 4, state, 120) && !stateFrame(out, s, 4, state, most + 1));
    assert(headTouchFrame(out, s, 4, c, g, 2, 180, 120) && same("headTouch"));
    assert(!headTouchFrame(out, s, 4, c, g, 0, 180, 120) && !headTouchFrame(out, s, 4, c, g, 4, 180, 120));
    assert(!headTouchFrame(out, s, 4, c, g, 1, 10001, 120) && !headTouchFrame(out, s, 4, c, Uuid{}, 1, 1, 120));
    assert(mediaHelloFrame(out, {s, d, b, g}) && same("mediaHello") && !mediaHelloFrame(out, {s, d, b, Uuid{}}));
    return 1;
}

inline int media() {
    const auto c = parse("7971a6df-7014-42f4-9984-69657fb65e38");
    std::vector<std::uint8_t> picture(cameraFrameBytes);
    for (std::size_t i = 0; i < picture.size(); i += 101) picture[i] = static_cast<std::uint8_t>(i % 251 + 1);
    ChunkPump pump;
    pump.begin(c, picture.data(), cameraFrameBytes);
    std::uint32_t index = 0;
    unsigned matched = 0;
    for (; !pump.done(); ++index) {
        const auto before = pump.sent();
        const auto message = pump.message();
        assert(message.data() == pump.message().data() && message.size() <= 4096 && message.size() % 2 == 0);
        const auto length = static_cast<std::uint32_t>(message.size() - 24);
        for (std::size_t i = 0; i < length; i += 509) assert(static_cast<std::uint8_t>(message[24 + i]) == picture[before + i]);
        for (const auto& m : fixture::media) {
            if (m.index != index) continue;
            constexpr std::string_view digits = "0123456789abcdef";
            for (std::size_t i = 0; i < 24; ++i) {
                const auto byte = static_cast<std::uint8_t>(message[i]);
                assert(m.header[2 * i] == digits[byte >> 4] && m.header[2 * i + 1] == digits[byte & 15]);
            }
            assert(m.length == length && m.received == before && m.total == cameraFrameBytes && m.last == (before + length == cameraFrameBytes));
            ++matched;
        }
        pump.advance();
        assert(pump.sent() == before + length);
    }
    assert(index == 38 && matched == 2 && pump.sent() == cameraFrameBytes && pump.message().empty());
    pump.begin(c, nullptr, 100);
    assert(pump.done());

    MediaFrame framed;
    const std::array<std::uint8_t, 4> mask{0x37, 0xfa, 0x21, 0x3d};
    const std::string small(26, 'x'), large(4096, 'y');
    assert(encodeBinary(small, mask, framed) && framed.size == 32 && static_cast<std::uint8_t>(framed.bytes[0]) == 0x82);
    assert(static_cast<std::uint8_t>(framed.bytes[1]) == (0x80 | 26) && framed.bytes[6] == static_cast<char>('x' ^ 0x37));
    assert(encodeBinary(large, mask, framed) && framed.size == 4104 && static_cast<std::uint8_t>(framed.bytes[1]) == 0xfe);
    assert(framed.bytes[2] == 0x10 && framed.bytes[3] == 0 && framed.bytes[4103] == static_cast<char>('y' ^ 0x3d));
    assert(!encodeBinary(large + "y", mask, framed) && !encodeBinary(std::string(24, 'x'), mask, framed) && !framed.size);
    return static_cast<int>(index);
}

#ifndef KOKO_CONSTANT_EVALUATION
int main() {
    const int requests = gateway(), refused = mutations(), accepted = malformed(20000);
    const int chunks = outbound() ? media() : 0;
    std::printf("PASS capability codec: %d requests, %d refused mutations, 20000 damaged frames (%d still valid), %d chunks\n",
                requests, refused, accepted, chunks);
}
#endif
