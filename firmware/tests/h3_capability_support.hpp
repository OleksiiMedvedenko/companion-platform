#pragma once
// Shared by the h3_capability_*_test.cpp files. Fakes only, no device access.
#define KOKO_EXPRESSION_PREVIEW 1
#define KOKO_EXPRESSION_LONG 1
#define KOKO_DEVICE_CAPABILITIES 1
#include "../h3-stable/CapabilityPump.hpp"
#include "../h3-stable/MediaSession.hpp"
#include "h3_capability_fixtures.hpp"
#include <cassert>
#include <optional>
#include <string>
#include <vector>

namespace support {
using namespace koko::h3;
using koko::device::DevicePipe;
using koko::device::WireOutput;
using koko::device::parseUuid;
using koko::device::uuidText;
using koko::studio::Expression;
static_assert(std::string_view(koko::device::wireRevision) == fixture::revision, "Update DeviceWire.hpp and regenerate the fixtures");

inline std::string num(std::uint64_t value) {
    std::string out;
    do { out.insert(out.begin(), static_cast<char>('0' + value % 10)); value /= 10; } while (value);
    return out;
}
inline Uuid uuid(unsigned n) {
    Uuid id{0xaa};
    id[14] = static_cast<std::uint8_t>(n >> 8); id[15] = static_cast<std::uint8_t>(n);
    return id;
}
inline std::string text(const Uuid& id) { return std::string(uuidText(id).data()); }
inline constexpr Uuid device{1}, boot{2}, correlation{3};

inline std::string_view after(std::string_view json, std::string_view key) {
    const auto at = json.find(key);
    return at == std::string_view::npos ? std::string_view{} : json.substr(at + key.size());
}
inline std::string_view word(std::string_view json, std::string_view key) {
    const auto rest = after(json, key);
    return rest.substr(0, rest.find('"'));
}
inline std::uint32_t integer(std::string_view json, std::string_view key) {
    std::uint32_t value = 0;
    for (const char c : after(json, key)) { if (c < '0' || c > '9') break; value = value * 10 + static_cast<std::uint32_t>(c - '0'); }
    return value;
}
// Same short names as brief() in scripts/verify-h3-contract.py.
inline std::string brief(std::string_view json) {
    const auto type = word(json, "\"type\":\"device.");
    if (type == "ack" && json.find("\"controlSeq\"") != std::string_view::npos) return "control";
    if (type == "fault") {
        std::string out = "fault:";
        for (const char c : after(json, "\"faults\":{")) {
            if (c == '}') break;
            if (c != '"') out += c == ':' ? '=' : c;
        }
        return out;
    }
    if (type != "ack" && type != "capabilityAck" && type != "capabilityEnd") return std::string(type);
    std::string out = type == "ack" ? "display:" : type == "capabilityEnd" ? "end:" : "";
    out += word(json, "\"result\":\"");
    const auto reason = word(json, "\"reason\":\"");
    if (!reason.empty()) { out += ':'; out += reason; }
    return out;
}

// Builds gateway frames of one session with correct counters.
struct Gateway {
    Uuid session{};
    std::uint32_t seq = 0, revision = 0, anchor = 1, remaining = 2000;
    std::uint64_t generation = 0;

    std::string head(std::string_view type) {
        return "{\"v\":1,\"type\":\"" + std::string(type) + "\",\"sessionId\":\"" + text(session) + "\",\"seq\":" + num(++seq);
    }
    std::string welcome(const Uuid& next) {
        session = next; seq = revision = scenes = 0; generation = 0;
        return head("gateway.welcome") + ",\"deviceId\":\"" + text(device) + "\",\"bootId\":\"" + text(boot) + "\",\"hostId\":\"" +
            text(uuid(9)) + "\",\"contractHash\":\"" + koko::device::wireRevision + "\"}";
    }
    std::string echo(std::uint32_t heartbeat) {
        anchor = heartbeat;
        return head("gateway.heartbeat") + ",\"anchorSeq\":" + num(anchor) + "}";
    }
    std::string control(bool armed, bool muted = false) {
        return head("gateway.control") + ",\"controlRevision\":" + num(++revision) + ",\"outputGeneration\":" + num(generation) +
            ",\"armed\":" + (armed ? "true" : "false") + ",\"stopped\":" + (armed ? "false" : "true") + ",\"muted\":" + (muted ? "true}" : "false}");
    }
    std::string stop() { ++generation; return control(false, true); }
    std::string command(std::string_view type, unsigned id, std::string_view fields) {
        return head(type) + ",\"anchorSeq\":" + num(anchor) + ",\"remainingMs\":" + num(remaining) + ",\"command\":{\"v\":1,\"type\":\"" +
            std::string(type) + "\",\"id\":\"" + text(uuid(id)) + "\",\"correlationId\":\"" + text(correlation) +
            "\",\"issuedAt\":\"2026-12-26T12:00:00Z\",\"ttlMs\":2000,\"outputGeneration\":" + num(generation) + "," + std::string(fields) + "}}";
    }
    static std::string field(Capability capability) {
        return "\"capability\":\"" + std::string(koko::device::capabilityNames[koko::device::slot(capability)]) + "\"";
    }
    static std::string held(unsigned grant) { return "\"grantId\":\"" + text(uuid(grant)) + "\""; }
    std::string grant(Capability capability, unsigned id, std::uint32_t durationMs = 60000) {
        return command("gateway.grant", id, field(capability) + ",\"durationMs\":" + num(durationMs));
    }
    std::string recover(Capability capability, unsigned id) { return command("gateway.recover", id, field(capability)); }
    std::string capture(unsigned id, unsigned grant) { return command("device.capture", id, held(grant) + ",\"profile\":\"qvgaRgb565\""); }
    std::string view(unsigned id, unsigned grant) { return command("device.capture", id, held(grant) + ",\"profile\":\"qvgaJpegView\""); }
    std::string motion(std::string_view action, unsigned id, unsigned grant) {
        const std::string rest = action == "center" ? "" : action == "turn" ? ",\"direction\":\"left\",\"amount\":\"small\"" : ",\"amount\":\"small\"";
        return command("device.motion", id, held(grant) + ",\"action\":\"" + std::string(action) + "\"" + rest);
    }
    std::uint32_t scenes = 0;
    int stickYaw = 100, stickPitch = 100, mood = 50;
    std::string scene(bool talking, std::string_view pose = "neutral", std::uint32_t holdMs = 4000, std::uint32_t color = 0x63d9ff, bool soft = false) {
        return head("gateway.scene") + ",\"sceneRevision\":" + num(++scenes) + ",\"outputGeneration\":" + num(generation) + ",\"color\":" + num(color) +
            ",\"style\":\"" + (soft ? "soft" : "pixel") + "\",\"talking\":" + (talking ? "true" : "false") + ",\"pose\":\"" + std::string(talking ? pose : "neutral") +
            "\",\"holdMs\":" + num(talking ? holdMs : 0) +
            ",\"mood\":" + num(mood) + ",\"stickYaw\":" + num(stickYaw) + ",\"stickPitch\":" + num(stickPitch) + "}";
    }
    std::string play(unsigned id, unsigned grant, std::uint32_t bytes) {
        return command("device.play", id, held(grant) + ",\"format\":\"pcm16le16kMono\",\"totalBytes\":" + num(bytes));
    }
    std::string listen(unsigned id, unsigned grant, std::uint32_t maxMs) {
        return command("device.listen", id, held(grant) + ",\"format\":\"pcm16le16kMono\",\"maxMs\":" + num(maxMs));
    }
    std::string reaction(unsigned id) { return command("device.reaction", id, "\"payload\":{\"emotion\":\"happy\",\"animation\":\"greeting\"}"); }
    std::string relief(std::string_view type, unsigned id) {
        return head(type) + ",\"id\":\"" + text(uuid(id)) + "\",\"correlationId\":\"" + text(correlation) + "\"";
    }
    std::string revoke(Capability capability, unsigned id, unsigned grant) {
        return relief("gateway.revoke", id) + "," + field(capability) + "," + held(grant) + "}";
    }
    std::string release(unsigned id, unsigned target) { return relief("device.release", id) + ",\"targetId\":\"" + text(uuid(target)) + "\"}"; }
};
}
