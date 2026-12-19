#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace koko::device {
// Bounded parser for the gateway direction of device/v1. That direction has
// only objects, ASCII strings, nonnegative decimal integers and booleans.
// Escape spellings of ASCII strings are normalized before duplicate checks.
class DeviceJson {
public:
    static constexpr std::size_t maxBytes = 4096, maxTokens = 64, maxString = 80;
    static constexpr std::uint16_t missing = UINT16_MAX;
    enum class Kind { object, string, number, boolean };
    using Index = std::uint16_t;
    bool parse(std::string_view text) {
        text_ = text; pos_ = count_ = 0;
        if (text.empty() || text.size() > maxBytes || !value(0)) return false;
        space();
        return pos_ == text.size() && tokens_[0].kind == Kind::object;
    }
    bool object(Index index, std::size_t members) const {
        return valid(index, Kind::object) && tokens_[index].members == members;
    }
    Index find(Index objectIndex, std::string_view key) const {
        if (!valid(objectIndex, Kind::object)) return missing;
        for (Index i = objectIndex + 1; i < tokens_[objectIndex].next; i = tokens_[i + 1].next) {
            if (equals(i, key)) return i + 1;
        }
        return missing;
    }
    bool string(Index index, std::array<char, maxString + 1>& output, std::size_t& size) const {
        return valid(index, Kind::string) && decode(raw(index), output, size);
    }
    bool equals(Index index, std::string_view expected) const {
        std::array<char, maxString + 1> buffer{}; std::size_t size = 0;
        return string(index, buffer, size) && std::string_view(buffer.data(), size) == expected;
    }
    bool number(Index index, std::uint64_t min, std::uint64_t max, std::uint64_t& output) const {
        if (!valid(index, Kind::number)) return false;
        std::uint64_t result = 0;
        for (char c : raw(index)) {
            auto digit = static_cast<unsigned>(c - '0');
            if (digit > max || result > (max - digit) / 10) return false;
            result = result * 10 + digit;
        }
        if (result < min) return false;
        output = result; return true;
    }
    bool boolean(Index index, bool& result) const {
        if (!valid(index, Kind::boolean)) return false;
        result = raw(index) == "true"; return true;
    }
    static int hex(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }
private:
    struct Token { Kind kind; Index start, end, next, members; };
    std::array<Token, maxTokens> tokens_{};
    std::string_view text_;
    std::size_t pos_ = 0;
    Index count_ = 0;
    bool valid(Index index, Kind kind) const { return index < count_ && tokens_[index].kind == kind; }
    std::string_view raw(Index i) const { return text_.substr(tokens_[i].start, tokens_[i].end - tokens_[i].start); }
    void space() { while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\r' || text_[pos_] == '\n')) ++pos_; }
    bool take(char c) { space(); if (pos_ == text_.size() || text_[pos_] != c) return false; ++pos_; return true; }
    Index add(Kind kind) {
        if (count_ == maxTokens) return missing;
        Index index = count_++;
        tokens_[index] = {kind, static_cast<Index>(pos_), 0, 0, 0}; return index;
    }
    void finish(Index index) { tokens_[index].end = static_cast<Index>(pos_); tokens_[index].next = count_; }
    static bool decode(std::string_view raw, std::array<char, maxString + 1>& output, std::size_t& size) {
        size = 0;
        for (std::size_t i = 0; i < raw.size(); ++i) {
            unsigned code = static_cast<unsigned char>(raw[i]);
            if (code == '\\') {
                if (++i == raw.size()) return false;
                const char escape = raw[i];
                if (escape == '"' || escape == '\\' || escape == '/') code = static_cast<unsigned char>(escape);
                else if (escape == 'u') {
                    if (raw.size() - i < 5) return false;
                    code = 0;
                    for (int j = 0; j < 4; ++j) { const int digit = hex(raw[++i]); if (digit < 0) return false; code = code * 16 + digit; }
                } else return false; // no legal gateway field contains control characters
            }
            if (code < 0x20 || code > 0x7e || size == maxString) return false;
            output[size++] = static_cast<char>(code);
        }
        output[size] = '\0'; return true;
    }
    bool quoted() {
        if (!take('"')) return false;
        auto index = add(Kind::string); if (index == missing) return false;
        while (pos_ < text_.size()) {
            if (text_[pos_] == '"') {
                finish(index); ++pos_;
                std::array<char, maxString + 1> decoded{}; std::size_t size = 0;
                return decode(raw(index), decoded, size);
            }
            if (text_[pos_++] == '\\') { if (pos_ == text_.size()) return false; ++pos_; }
        }
        return false;
    }
    bool value(unsigned depth) {
        space(); if (pos_ == text_.size() || depth >= 12) return false;
        char c = text_[pos_];
        if (c == '"') return quoted();
        if (c == '{') {
            auto index = add(Kind::object); if (index == missing) return false;
            ++pos_; if (take('}')) { finish(index); return true; }
            do {
                const Index key = count_;
                if (!quoted()) return false;
                std::array<char, maxString + 1> decoded{}; std::size_t size = 0;
                if (!string(key, decoded, size)) return false;
                for (Index old = index + 1; old < key; old = tokens_[old + 1].next)
                    if (equals(old, std::string_view(decoded.data(), size))) return false;
                if (!take(':') || !value(depth + 1)) return false;
                ++tokens_[index].members;
                if (take('}')) { finish(index); return true; }
            } while (take(','));
            return false;
        }
        if (c >= '0' && c <= '9') {
            auto index = add(Kind::number); if (index == missing) return false;
            ++pos_;
            if (c != '0') while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            finish(index); return true;
        }
        const std::string_view word = c == 't' ? "true" : c == 'f' ? "false" : "";
        if (word.empty() || text_.substr(pos_, word.size()) != word) return false;
        auto index = add(Kind::boolean); if (index == missing) return false;
        pos_ += word.size(); finish(index); return true;
    }
};
}
