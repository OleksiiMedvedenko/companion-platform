#pragma once
#include <cstdio>
#include "DeviceJson.hpp"
#include "SessionWindow.hpp"

namespace koko::device {
#if defined(KOKO_DEVICE_CAPABILITIES) && KOKO_DEVICE_CAPABILITIES
#if !defined(KOKO_EXPRESSION_LONG) || !KOKO_EXPRESSION_LONG
#error "The capability revision extends the long expression revision"
#endif
// Candidate from contracts/device/v2-capabilities/REVISION.sha256, not frozen.
inline constexpr char wireRevision[] = "29d07760ebea0abf3d644bfdad9e65b485d61fdd752b330054c7dfca197a45d5";
#elif defined(KOKO_EXPRESSION_LONG) && KOKO_EXPRESSION_LONG
inline constexpr char wireRevision[] = "c1acc4a552fc41d3cfe0048d74710f01ef07eaaa3594af8eb76e64153a5fc097";
#elif KOKO_EXPRESSION_PREVIEW
inline constexpr char wireRevision[] = "cf39e9aef47d6abdab571885a8b2126b1f20e37987de3bf91a8d1fca2bcea82f";
#else
inline constexpr char wireRevision[] = "8110565515802933e8861006a314b6aae7e779f6a713ebbd369563618fc3c4bd";
#endif
using UuidText = std::array<char, 37>;
inline bool parseUuid(std::string_view text, Uuid& id) {
    if (text.size() != 36) return false;
    Uuid result{}; std::size_t offset = 0;
    for (auto& byte : result) {
        if (offset == 8 || offset == 13 || offset == 18 || offset == 23) { if (text[offset++] != '-') return false; }
        const char a = text[offset++], b = text[offset++];
        if ((a >= 'A' && a <= 'F') || (b >= 'A' && b <= 'F')) return false;
        int high = DeviceJson::hex(a), low = DeviceJson::hex(b);
        if (high < 0 || low < 0) return false;
        byte = static_cast<std::uint8_t>(high * 16 + low);
    }
    if (result == Uuid{}) return false;
    id = result; return true;
}
inline UuidText uuidText(Uuid id) {
    constexpr char digits[] = "0123456789abcdef";
    UuidText result{}; std::size_t offset = 0;
    for (auto byte : id) {
        if (offset == 8 || offset == 13 || offset == 18 || offset == 23) result[offset++] = '-';
        result[offset++] = digits[byte >> 4]; result[offset++] = digits[byte & 15];
    }
    return result;
}
// Wire UTC is diagnostic, not used as a trusted firmware deadline. Validate the
// .NET UTC timestamp representation (date/time, optional 1..7 fractional digits).
inline bool utcTimestamp(std::string_view text) {
    if (text.size() < 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':') return false;
    auto number = [text](std::size_t at, std::size_t n) {
        int out = 0;
        for (std::size_t i = at; i < at + n; ++i) { if (text[i] < '0' || text[i] > '9') return -1; out = out * 10 + text[i] - '0'; }
        return out;
    };
    int year = number(0, 4), month = number(5, 2), day = number(8, 2), h = number(11, 2), m = number(14, 2), s = number(17, 2);
    if (year < 1 || month < 1 || month > 12 || day < 1 || h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59) return false;
    int days[] = {31, (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) ? 29 : 28,31,30,31,30,31,31,30,31,30,31};
    if (day > days[month - 1]) return false;
    std::size_t pos = 19;
    if (text[pos] == '.') {
        const auto start = ++pos;
        while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') ++pos;
        if (pos - start < 1 || pos - start > 7) return false;
    }
    return text.substr(pos) == "Z" || text.substr(pos) == "+00:00";
}
struct GatewayFrame {
    enum class Type { welcome, echo, control, reaction, scene } type{};
    Uuid session{}, device{}, boot{}, host{}, command{}, correlation{};
    std::uint32_t seq = 0, anchor = 0, remaining = 0;
    ControlSnapshot control{};
    SceneSnapshot scene{};
    bool longExpression = false;
    studio::Expression pose = studio::Expression::neutral;
    std::uint64_t generation = 0;
};
class GatewayDecoder {
public:
    bool read(std::string_view text, GatewayFrame& out) {
        out = {};
        if (!json_.parse(text) || !fixed(0, "v", 1) || !u32(0, "seq", out.seq) || !id(0, "sessionId", out.session)) return false;
        if (match(0, "type", "gateway.welcome")) {
            out.type = GatewayFrame::Type::welcome;
            return json_.object(0, 8) && out.seq == 1 && id(0, "deviceId", out.device) && id(0, "bootId", out.boot) &&
                id(0, "hostId", out.host) && match(0, "contractHash", wireRevision);
        }
        if (match(0, "type", "gateway.heartbeat")) {
            out.type = GatewayFrame::Type::echo;
            return json_.object(0, 5) && u32(0, "anchorSeq", out.anchor);
        }
        if (match(0, "type", "gateway.control")) {
            out.type = GatewayFrame::Type::control;
            return json_.object(0, 9) && u32(0, "controlRevision", out.control.revision) &&
                integer(0, "outputGeneration", 0, DisplayWindow::maxGeneration, out.control.generation) &&
                boolean(0, "armed", out.control.armed) && boolean(0, "stopped", out.control.stopped) &&
                boolean(0, "muted", out.control.muted) && out.control.armed != out.control.stopped;
        }
#if defined(KOKO_DEVICE_CAPABILITIES) && KOKO_DEVICE_CAPABILITIES
        if (match(0, "type", "gateway.scene")) {
            out.type = GatewayFrame::Type::scene;
            auto& s = out.scene;
            std::uint64_t color = 0, hold = 0, mood = 0, yaw = 0, pitch = 0;
            if (!json_.object(0, 14) || !u32(0, "sceneRevision", s.revision) ||
                !integer(0, "outputGeneration", 0, DisplayWindow::maxGeneration, s.generation) ||
                !integer(0, "color", 0, 0xffffff, color) || !integer(0, "holdMs", 0, 5000, hold) ||
                !boolean(0, "talking", s.talking) || !pose(0, s.pose) || !integer(0, "mood", 0, 100, mood) ||
                !integer(0, "stickYaw", 0, 200, yaw) || !integer(0, "stickPitch", 0, 200, pitch)) return false;
            s.mood = static_cast<int>(mood);
            s.stickYaw = static_cast<int>(yaw) - 100;
            s.stickPitch = static_cast<int>(pitch) - 100;
            s.look = {static_cast<std::uint32_t>(color), match(0, "style", "soft")};
            s.holdMs = static_cast<std::uint32_t>(hold);
            return (s.look.soft || match(0, "style", "pixel")) &&
                (s.talking ? hold >= 500 : hold == 0 && s.pose == studio::Expression::neutral);
        }
#endif
        const bool expression = match(0, "type", "device.expression");
        if (!match(0, "type", "device.reaction") && !(KOKO_EXPRESSION_PREVIEW && expression)) return false;
        out.type = GatewayFrame::Type::reaction;
        #if defined(KOKO_EXPRESSION_LONG) && KOKO_EXPRESSION_LONG
        out.longExpression = expression;
#endif
        const auto ttl = out.longExpression ? 5000u : 2000u;
        const auto command = json_.find(0, "command");
        const auto payload = json_.find(command, "payload");
        if (!json_.object(0, 7) || !u32(0, "anchorSeq", out.anchor) || !u32(0, "remainingMs", out.remaining) ||
            out.remaining <= ttl - 2000 + DisplayWindow::margin || out.remaining > ttl || !json_.object(command, 8) ||
            !fixed(command, "v", 1) || !match(command, "type", expression ? "device.expression" : "device.reaction") || !fixed(command, "ttlMs", ttl) ||
            !id(command, "id", out.command) || !id(command, "correlationId", out.correlation) ||
            !integer(command, "outputGeneration", 0, DisplayWindow::maxGeneration, out.generation)) return false;
        std::array<char, DeviceJson::maxString + 1> buffer{}; std::size_t size = 0;
        if (!json_.string(json_.find(command, "issuedAt"), buffer, size) || !utcTimestamp({buffer.data(), size})) return false;
#if KOKO_EXPRESSION_PREVIEW
        if (expression) return pose(command, out.pose);
#endif
        if (!json_.object(payload, 2)) return false;
        if (match(payload, "emotion", "happy") && match(payload, "animation", "blush")) out.pose = studio::Expression::affection;
        else if (match(payload, "emotion", "happy") && match(payload, "animation", "greeting")) out.pose = studio::Expression::happy;
        else if (match(payload, "emotion", "neutral") && match(payload, "animation", "lookAround")) out.pose = studio::Expression::curious;
        else return false;
        return true;
    }
private:
    DeviceJson json_;
    using Index = DeviceJson::Index;
#if KOKO_EXPRESSION_PREVIEW
    bool pose(Index i, studio::Expression& out) const {
        for (const auto& entry : expressionEntries)
            if (match(i, "pose", entry.name)) { out = entry.pose; return true; }
        return false;
    }
#endif
    bool match(Index i, std::string_view key, std::string_view val) const { return json_.equals(json_.find(i, key), val); }
    bool integer(Index i, std::string_view key, std::uint64_t min, std::uint64_t max, std::uint64_t& n) const { return json_.number(json_.find(i, key), min, max, n); }
    bool fixed(Index i, std::string_view key, std::uint64_t value) const { std::uint64_t n; return integer(i, key, value, value, n); }
    bool u32(Index i, std::string_view key, std::uint32_t& result) const {
        std::uint64_t n; if (!integer(i, key, 1, UINT32_MAX, n)) return false; result = static_cast<std::uint32_t>(n); return true;
    }
    bool boolean(Index i, std::string_view key, bool& val) const { return json_.boolean(json_.find(i,key), val); }
    bool id(Index i, std::string_view key, Uuid& result) const {
        std::array<char, DeviceJson::maxString + 1> buffer{}; std::size_t size = 0;
        return json_.string(json_.find(i,key), buffer, size) && parseUuid({buffer.data(),size}, result);
    }
};

struct WireOutput {
    std::array<char, 512> bytes{};
    std::size_t size = 0;
    std::string_view text() const { return {bytes.data(),size}; }
    void clear() { size = 0; }
    template<class... Args> bool format(const char* fmt, Args... args) {
        const int n = std::snprintf(bytes.data(), bytes.size(), fmt, args...);
        if (n <= 0 || static_cast<std::size_t>(n) >= bytes.size()) { clear(); return false; }
        size = static_cast<std::size_t>(n); return true;
    }
};
inline bool helloFrame(WireOutput& out, Uuid device, Uuid boot) {
    if (device == Uuid{} || boot == Uuid{}) return false;
    return out.format("{\"v\":1,\"type\":\"device.hello\",\"seq\":1,\"deviceId\":\"%s\",\"bootId\":\"%s\",\"contractHash\":\"%s\",\"capabilities\":[\"lcd\",\"lcdTouch\"]}", uuidText(device).data(), uuidText(boot).data(), wireRevision);
}
inline bool heartbeatFrame(WireOutput& out, Uuid session, std::uint32_t seq, std::uint64_t uptime, std::uint32_t heap, std::uint32_t psram) {
    if (!seq || session == Uuid{} || uptime > DisplayWindow::maxGeneration || heap > 16777216 || psram > 8388608) return false;
    return out.format("{\"v\":1,\"type\":\"device.heartbeat\",\"sessionId\":\"%s\",\"seq\":%lu,\"uptimeMs\":%llu,\"freeHeap\":%lu,\"freePsram\":%lu}", uuidText(session).data(), static_cast<unsigned long>(seq), static_cast<unsigned long long>(uptime), static_cast<unsigned long>(heap), static_cast<unsigned long>(psram));
}
inline bool touchFrame(WireOutput& out, Uuid session, std::uint32_t seq, Uuid event, std::uint64_t uptime) {
    if (!seq || session == Uuid{} || event == Uuid{} || uptime > DisplayWindow::maxGeneration) return false;
    return out.format("{\"v\":1,\"type\":\"device.touch\",\"sessionId\":\"%s\",\"seq\":%lu,\"eventId\":\"%s\",\"uptimeMs\":%llu,\"surface\":\"lcd\",\"gesture\":\"tap\"}", uuidText(session).data(), static_cast<unsigned long>(seq), uuidText(event).data(), static_cast<unsigned long long>(uptime));
}
inline bool controlAck(WireOutput& out, std::uint32_t seq, const GatewayFrame& frame) {
    if (!seq || frame.session == Uuid{} || frame.type != GatewayFrame::Type::control) return false;
    return out.format("{\"v\":1,\"type\":\"device.ack\",\"sessionId\":\"%s\",\"seq\":%lu,\"controlSeq\":%lu,\"controlRevision\":%lu,\"outputGeneration\":%llu,\"result\":\"applied\"}", uuidText(frame.session).data(), static_cast<unsigned long>(seq), static_cast<unsigned long>(frame.seq), static_cast<unsigned long>(frame.control.revision), static_cast<unsigned long long>(frame.control.generation));
}
enum class AckResult { applied, expired, duplicate, rejected };
inline bool displayAck(WireOutput& out, std::uint32_t seq, const GatewayFrame& frame, AckResult result) {
    if (!seq || frame.session == Uuid{} || frame.type != GatewayFrame::Type::reaction) return false;
    const char* text = result == AckResult::applied ? "applied" : result == AckResult::expired ? "expired" : result == AckResult::duplicate ? "duplicate" : "rejected";
    return out.format("{\"v\":1,\"type\":\"device.ack\",\"sessionId\":\"%s\",\"seq\":%lu,\"commandId\":\"%s\",\"correlationId\":\"%s\",\"outputGeneration\":%llu,\"result\":\"%s\"}", uuidText(frame.session).data(), static_cast<unsigned long>(seq), uuidText(frame.command).data(), uuidText(frame.correlation).data(), static_cast<unsigned long long>(frame.generation), text);
}
}
