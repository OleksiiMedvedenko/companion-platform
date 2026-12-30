#pragma once
#include "DeviceWire.hpp"

namespace koko::device {
// Codec for contracts/device/v2-capabilities. Every gateway frame is decoded
// strictly, including those for capabilities this image does not contain.
enum class Capability : std::uint8_t { headTouch, camera, motion, idleMotion, speaker, microphone };
inline constexpr std::size_t capabilityCount = 6;
inline constexpr std::array<const char*, capabilityCount> capabilityNames{
    "headTouch", "camera", "motion", "idleMotion", "speaker", "microphone"};
using CapabilitySet = std::uint8_t;
constexpr std::size_t slot(Capability value) { return static_cast<std::size_t>(value); }
constexpr CapabilitySet bit(Capability value) { return static_cast<CapabilitySet>(1u << slot(value)); }
constexpr bool contains(CapabilitySet set, Capability value) { return (set & bit(value)) != 0; }

enum class Refusal : std::uint8_t {
    none, unsupported, faulted, disarmed, staleGeneration, staleAnchor, muted, notCalibrated,
    disabled, mediaUnavailable, busy, notActive, notFaulted
};
inline constexpr std::array<const char*, 13> refusalNames{
    "", "unsupported", "faulted", "disarmed", "staleGeneration", "staleAnchor", "muted", "notCalibrated",
    "disabled", "mediaUnavailable", "busy", "notActive", "notFaulted"};

enum class EndReason : std::uint8_t {
    completed, stop, generation, muted, revoked, grantExpired,
    hardware, timeout, noFrame, invalidFrame, underrun, overflow, mediaLost
};
inline constexpr std::array<const char*, 13> endReasonNames{
    "", "stop", "generation", "muted", "revoked", "grantExpired",
    "hardware", "timeout", "noFrame", "invalidFrame", "underrun", "overflow", "mediaLost"};
constexpr const char* endResult(EndReason reason) {
    return reason == EndReason::completed ? "completed" : reason < EndReason::hardware ? "canceled" : "failed";
}

enum class FaultReason : std::uint8_t { none, initFailed, hardware, timeout, powerLimit };
inline constexpr std::array<const char*, 5> faultNames{"", "initFailed", "hardware", "timeout", "powerLimit"};
using FaultSet = std::array<FaultReason, capabilityCount>;

enum class HeadAction : std::uint8_t { none, nod, shake, left, right, center };
struct HeadOrder {
    HeadAction action = HeadAction::none;
    bool normal = false; // otherwise small
    constexpr bool gesture() const { return action == HeadAction::nod || action == HeadAction::shake; }
};

// What the robot shows and does, for the operator only.
enum class PoseSource : std::uint8_t { own, touch, hub };
enum class RestState : std::uint8_t { awake, resting, asleep };
enum class MoveState : std::uint8_t { none, look, pet, drowsy, nod, shake, turn, center, steer };
enum class Feeling : std::uint8_t { pleased, enough, annoyed, offended };
struct DeviceState {
    std::uint32_t sceneRevision = 0;
    studio::Expression pose = studio::Expression::neutral;
    PoseSource source = PoseSource::own;
    bool talking = false;
    RestState rest = RestState::awake;
    MoveState move = MoveState::none;
    Feeling feeling = Feeling::pleased;
    std::uint32_t pets = 0;
    bool operator==(const DeviceState& o) const {
        return sceneRevision == o.sceneRevision && pose == o.pose && source == o.source && talking == o.talking && rest == o.rest && move == o.move &&
            feeling == o.feeling && pets == o.pets;
    }
};
constexpr MoveState moveState(HeadAction action) {
    switch (action) {
    case HeadAction::nod: return MoveState::nod;
    case HeadAction::shake: return MoveState::shake;
    case HeadAction::left: case HeadAction::right: return MoveState::turn;
    case HeadAction::center: return MoveState::center;
    default: return MoveState::none;
    }
}

struct CapabilityRequest {
    enum class Type : std::uint8_t { grant, recover, motion, capture, play, listen, revoke, release } type{};
    Capability capability{};
    Uuid session{}, id{}, correlation{};
    Uuid reference{}; // grant ID, or the target of a release
    std::uint32_t seq = 0, anchor = 0, remaining = 0;
    std::uint32_t value = 0; // durationMs, totalBytes or maxMs
    std::uint64_t generation = 0;
    HeadOrder order{};
    bool view = false; // a capture that goes on as a live view
};

class CapabilityDecoder {
public:
    // other: well-formed JSON of a type that belongs to GatewayDecoder.
    enum class Result { invalid, other, request };
    Result read(std::string_view text, CapabilityRequest& out) {
        out = {};
        if (!json_.parse(text)) return Result::invalid;
        using Type = CapabilityRequest::Type;
        struct Entry { std::string_view name; Type type; Capability capability; };
        static constexpr std::array<Entry, 8> entries{{
            {"gateway.grant", Type::grant, Capability::camera},
            {"gateway.recover", Type::recover, Capability::camera},
            {"device.motion", Type::motion, Capability::motion},
            {"device.capture", Type::capture, Capability::camera},
            {"device.play", Type::play, Capability::speaker},
            {"device.listen", Type::listen, Capability::microphone},
            {"gateway.revoke", Type::revoke, Capability::camera},
            {"device.release", Type::release, Capability::microphone},
        }};
        for (const auto& entry : entries) {
            if (!match(0, "type", entry.name)) continue;
            out.type = entry.type;
            out.capability = entry.capability;
            const bool valid = fixed(0, "v", 1) && u32(0, "seq", 1, UINT32_MAX, out.seq) &&
                id(0, "sessionId", out.session) && (restrictive(out.type) ? relief(out) : command(entry.name, out));
            return valid ? Result::request : Result::invalid;
        }
        return Result::other;
    }
    static constexpr bool restrictive(CapabilityRequest::Type type) {
        return type == CapabilityRequest::Type::revoke || type == CapabilityRequest::Type::release;
    }
private:
    using Index = DeviceJson::Index;
    bool relief(CapabilityRequest& out) const {
        if (!id(0, "id", out.id) || !id(0, "correlationId", out.correlation)) return false;
        if (out.type == CapabilityRequest::Type::release) return json_.object(0, 7) && id(0, "targetId", out.reference);
        return json_.object(0, 8) && id(0, "grantId", out.reference) && capability(0, out.capability);
    }
    bool command(std::string_view name, CapabilityRequest& out) const {
        const auto c = json_.find(0, "command");
        std::array<char, DeviceJson::maxString + 1> issued{};
        std::size_t size = 0;
        if (!json_.object(0, 7) || !u32(0, "anchorSeq", 1, UINT32_MAX, out.anchor) ||
            !u32(0, "remainingMs", DisplayWindow::margin + 1, 2000, out.remaining) ||
            !fixed(c, "v", 1) || !match(c, "type", name) || !fixed(c, "ttlMs", 2000) ||
            !id(c, "id", out.id) || !id(c, "correlationId", out.correlation) ||
            !integer(c, "outputGeneration", 0, DisplayWindow::maxGeneration, out.generation) ||
            !json_.string(json_.find(c, "issuedAt"), issued, size) || !utcTimestamp({issued.data(), size})) return false;
        using Type = CapabilityRequest::Type;
        if (out.type == Type::grant) {
            if (!json_.object(c, 9) || !capability(c, out.capability)) return false;
            const bool longer = out.capability == Capability::headTouch || out.capability == Capability::speaker || out.capability == Capability::camera;
            const std::uint64_t limit = out.capability == Capability::idleMotion ? 3600000 : longer ? 300000 : 60000;
            return u32(c, "durationMs", 1000, limit, out.value);
        }
        if (out.type == Type::recover) return json_.object(c, 8) && capability(c, out.capability);
        if (!id(c, "grantId", out.reference)) return false;
        if (out.type == Type::capture) {
            out.view = match(c, "profile", "qvgaJpegView");
            return json_.object(c, 9) && (out.view || match(c, "profile", "qvgaRgb565"));
        }
        if (out.type == Type::motion) return motion(c, out.order);
        if (!json_.object(c, 10) || !match(c, "format", "pcm16le16kMono")) return false;
        if (out.type == Type::play) return u32(c, "totalBytes", 2, 960000, out.value) && out.value % 2 == 0;
        return u32(c, "maxMs", 500, 15000, out.value);
    }
    bool motion(Index c, HeadOrder& out) const {
        if (match(c, "action", "center")) { out.action = HeadAction::center; return json_.object(c, 9); }
        out.normal = match(c, "amount", "normal");
        if (!out.normal && !match(c, "amount", "small")) return false;
        out.action = match(c, "action", "nod") ? HeadAction::nod : match(c, "action", "shake") ? HeadAction::shake : HeadAction::none;
        if (out.gesture()) return json_.object(c, 10);
        out.action = match(c, "direction", "left") ? HeadAction::left : HeadAction::right;
        return match(c, "action", "turn") && json_.object(c, 11) &&
            (out.action == HeadAction::left || match(c, "direction", "right"));
    }
    bool capability(Index i, Capability& out) const {
        for (std::size_t n = 0; n < capabilityCount; ++n)
            if (match(i, "capability", capabilityNames[n])) { out = static_cast<Capability>(n); return true; }
        return false;
    }
    bool match(Index i, std::string_view key, std::string_view value) const { return json_.equals(json_.find(i, key), value); }
    bool integer(Index i, std::string_view key, std::uint64_t min, std::uint64_t max, std::uint64_t& out) const {
        return json_.number(json_.find(i, key), min, max, out);
    }
    bool fixed(Index i, std::string_view key, std::uint64_t value) const { std::uint64_t n = 0; return integer(i, key, value, value, n); }
    bool u32(Index i, std::string_view key, std::uint64_t min, std::uint64_t max, std::uint32_t& out) const {
        std::uint64_t n = 0;
        if (!integer(i, key, min, max, n)) return false;
        out = static_cast<std::uint32_t>(n); return true;
    }
    bool id(Index i, std::string_view key, Uuid& out) const {
        std::array<char, DeviceJson::maxString + 1> buffer{}; std::size_t size = 0;
        return json_.string(json_.find(i, key), buffer, size) && parseUuid({buffer.data(), size}, out);
    }
    DeviceJson json_;
};

inline bool capabilityHelloFrame(WireOutput& out, Uuid device, Uuid boot, CapabilitySet compiled) {
    out.clear();
    if (device == Uuid{} || boot == Uuid{} || compiled >= (1u << capabilityCount)) return false;
    std::array<char, 80> names{};
    std::size_t size = 0;
    for (std::size_t n = 0; n < capabilityCount; ++n) {
        if (!contains(compiled, static_cast<Capability>(n))) continue;
        const int wrote = std::snprintf(names.data() + size, names.size() - size, ",\"%s\"", capabilityNames[n]);
        if (wrote <= 0 || static_cast<std::size_t>(wrote) >= names.size() - size) return false;
        size += static_cast<std::size_t>(wrote);
    }
    return out.format("{\"v\":1,\"type\":\"device.hello\",\"seq\":1,\"deviceId\":\"%s\",\"bootId\":\"%s\",\"contractHash\":\"%s\",\"capabilities\":[\"lcd\",\"lcdTouch\"%s]}",
        uuidText(device).data(), uuidText(boot).data(), wireRevision, names.data());
}
// A reason belongs to a rejection and to nothing else.
inline bool capabilityAckFrame(WireOutput& out, Uuid session, std::uint32_t seq, Uuid command, Uuid correlation,
                               Capability capability, std::uint64_t generation, AckResult result, Refusal reason) {
    out.clear();
    if (!seq || session == Uuid{} || command == Uuid{} || correlation == Uuid{} || generation > DisplayWindow::maxGeneration ||
        (result == AckResult::rejected) != (reason != Refusal::none)) return false;
    const char* text = result == AckResult::applied ? "applied" : result == AckResult::expired ? "expired" :
        result == AckResult::duplicate ? "duplicate" : "rejected";
    const bool rejected = result == AckResult::rejected;
    return out.format("{\"v\":1,\"type\":\"device.capabilityAck\",\"sessionId\":\"%s\",\"seq\":%lu,\"commandId\":\"%s\",\"correlationId\":\"%s\",\"capability\":\"%s\",\"outputGeneration\":%llu,\"result\":\"%s\"%s%s%s}",
        uuidText(session).data(), static_cast<unsigned long>(seq), uuidText(command).data(), uuidText(correlation).data(),
        capabilityNames[slot(capability)], static_cast<unsigned long long>(generation), text,
        rejected ? ",\"reason\":\"" : "", refusalNames[static_cast<std::size_t>(reason)], rejected ? "\"" : "");
}
inline bool capabilityEndFrame(WireOutput& out, Uuid session, std::uint32_t seq, Uuid command, Uuid correlation,
                               Capability capability, std::uint64_t generation, EndReason reason, std::uint32_t mediaBytes) {
    out.clear();
    if (!seq || session == Uuid{} || command == Uuid{} || correlation == Uuid{} || generation > DisplayWindow::maxGeneration ||
        capability == Capability::headTouch || mediaBytes > 960000) return false;
    const bool completed = reason == EndReason::completed;
    return out.format("{\"v\":1,\"type\":\"device.capabilityEnd\",\"sessionId\":\"%s\",\"seq\":%lu,\"commandId\":\"%s\",\"correlationId\":\"%s\",\"capability\":\"%s\",\"outputGeneration\":%llu,\"result\":\"%s\"%s%s%s,\"mediaBytes\":%lu}",
        uuidText(session).data(), static_cast<unsigned long>(seq), uuidText(command).data(), uuidText(correlation).data(),
        capabilityNames[slot(capability)], static_cast<unsigned long long>(generation), endResult(reason),
        completed ? "" : ",\"reason\":\"", endReasonNames[static_cast<std::size_t>(reason)], completed ? "" : "\"",
        static_cast<unsigned long>(mediaBytes));
}
inline bool faultFrame(WireOutput& out, Uuid session, std::uint32_t seq, const FaultSet& faults, std::uint64_t uptime) {
    out.clear();
    if (!seq || session == Uuid{} || uptime > DisplayWindow::maxGeneration) return false;
    std::array<char, 160> list{};
    std::size_t size = 0;
    for (std::size_t n = 0; n < capabilityCount; ++n) {
        if (faults[n] == FaultReason::none) continue;
        const int wrote = std::snprintf(list.data() + size, list.size() - size, "%s\"%s\":\"%s\"", size ? "," : "",
            capabilityNames[n], faultNames[static_cast<std::size_t>(faults[n])]);
        if (wrote <= 0 || static_cast<std::size_t>(wrote) >= list.size() - size) return false;
        size += static_cast<std::size_t>(wrote);
    }
    return size && out.format("{\"v\":1,\"type\":\"device.fault\",\"sessionId\":\"%s\",\"seq\":%lu,\"faults\":{%s},\"uptimeMs\":%llu}",
        uuidText(session).data(), static_cast<unsigned long>(seq), list.data(), static_cast<unsigned long long>(uptime));
}
inline bool stateFrame(WireOutput& out, Uuid session, std::uint32_t seq, const DeviceState& state, std::uint64_t uptime) {
    constexpr const char* sources[]{"own", "touch", "hub"};
    constexpr const char* rests[]{"awake", "resting", "asleep"};
    constexpr const char* moves[]{"none", "look", "pet", "drowsy", "nod", "shake", "turn", "center", "steer"};
    constexpr const char* feelings[]{"pleased", "enough", "annoyed", "offended"};
    out.clear();
    if (!seq || session == Uuid{} || uptime > DisplayWindow::maxGeneration) return false;
    for (const auto& entry : expressionEntries) {
        if (entry.pose != state.pose) continue;
        return out.format("{\"v\":1,\"type\":\"device.state\",\"sessionId\":\"%s\",\"seq\":%lu,\"sceneRevision\":%lu,\"pose\":\"%s\",\"source\":\"%s\",\"talking\":%s,\"rest\":\"%s\",\"move\":\"%s\",\"feeling\":\"%s\",\"pets\":%lu,\"uptimeMs\":%llu}",
            uuidText(session).data(), static_cast<unsigned long>(seq), static_cast<unsigned long>(state.sceneRevision), std::string_view(entry.name).data(),
            sources[static_cast<std::size_t>(state.source)], state.talking ? "true" : "false", rests[static_cast<std::size_t>(state.rest)],
            moves[static_cast<std::size_t>(state.move)], feelings[static_cast<std::size_t>(state.feeling)], static_cast<unsigned long>(state.pets), static_cast<unsigned long long>(uptime));
    }
    return false;
}
inline bool headTouchFrame(WireOutput& out, Uuid session, std::uint32_t seq, Uuid event, Uuid grant,
                           std::uint32_t zone, std::uint32_t heldMs, std::uint64_t uptime) {
    out.clear();
    if (!seq || session == Uuid{} || event == Uuid{} || grant == Uuid{} || zone < 1 || zone > 3 || heldMs > 10000 ||
        uptime > DisplayWindow::maxGeneration) return false;
    return out.format("{\"v\":1,\"type\":\"device.headTouch\",\"sessionId\":\"%s\",\"seq\":%lu,\"eventId\":\"%s\",\"grantId\":\"%s\",\"zone\":%lu,\"heldMs\":%lu,\"uptimeMs\":%llu}",
        uuidText(session).data(), static_cast<unsigned long>(seq), uuidText(event).data(), uuidText(grant).data(),
        static_cast<unsigned long>(zone), static_cast<unsigned long>(heldMs), static_cast<unsigned long long>(uptime));
}
}
