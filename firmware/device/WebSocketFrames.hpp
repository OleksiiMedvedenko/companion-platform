#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace koko::device::ws {
constexpr std::size_t maxMessage = 4096;
enum class Kind : std::uint8_t { text=1, close=8, ping=9, pong=10 };

inline bool utf8(std::string_view s) {
    std::size_t pos = 0;
    while (pos < s.size()) {
        const auto first = static_cast<std::uint8_t>(s[pos++]);
        if (first < 0x80) continue;
        unsigned n = 0;
        std::uint32_t value = 0, minimum = 0;
        if (first >= 0xc2 && first <= 0xdf) { n=1; value=first&31; minimum=0x80; }
        else if (first >= 0xe0 && first <= 0xef) { n=2; value=first&15; minimum=0x800; }
        else if (first >= 0xf0 && first <= 0xf4) { n=3; value=first&7; minimum=0x10000; }
        else return false;
        if (n > s.size()-pos) return false;
        while (n--) {
            const auto next = static_cast<std::uint8_t>(s[pos++]);
            if ((next&0xc0) != 0x80) return false;
            value = (value<<6)|(next&63);
        }
        if (value < minimum || value > 0x10ffff || (value>=0xd800 && value<=0xdfff)) return false;
    }
    return true;
}
inline bool validClose(std::string_view s) {
    if (s.empty()) return true;
    if (s.size()==1) return false;
    const auto code = (static_cast<unsigned>(static_cast<std::uint8_t>(s[0]))<<8) |
        static_cast<std::uint8_t>(s[1]);
    return ((code>=1000 && code<=1014 && code!=1004 && code!=1005 && code!=1006) ||
            (code>=3000 && code<=4999)) && utf8(s.substr(2));
}

// Server-to-client unmasked frame decoder. Strict text/control subset; binary,
// extensions and over-limit aggregate messages close the session. Callback
// consumes the view synchronously; false terminates the connection.
class Receiver {
public:
    template<class Receive> bool feed(std::string_view bytes, Receive receive) {
        for (const char ch : bytes) {
            if (closed_) return false;
            const auto byte = static_cast<std::uint8_t>(ch);
            if (state_==State::first) {
                final_ = (byte&0x80)!=0;
                opcode_ = byte&15;
                if ((byte&0x70) || (opcode_!=0 && opcode_!=1 && opcode_!=8 && opcode_!=9 && opcode_!=10) ||
                    (opcode_>=8 && !final_) || (opcode_==0 && !fragmented_) ||
                    (opcode_==1 && fragmented_)) return fail();
                state_=State::second;
            } else if (state_==State::second) {
                if (byte&0x80) return fail();
                length_ = byte&127;
                if ((opcode_>=8 && length_>125) || length_==127) return fail();
                if (length_==126) { length_=0; state_=State::lengthHigh; }
                else if (!begin(receive)) return false;
            } else if (state_==State::lengthHigh) {
                length_=static_cast<std::size_t>(byte)<<8;
                state_=State::lengthLow;
            } else if (state_==State::lengthLow) {
                length_|=byte;
                if (length_<126 || !begin(receive)) return fail();
            } else {
                if (opcode_>=8) control_[count_]=ch;
                else message_[size_++]=ch;
                if (++count_==length_ && !finish(receive)) return false;
            }
        }
        return !closed_;
    }
private:
    enum class State { first, second, lengthHigh, lengthLow, payload };
    bool fail() { closed_=true; return false; }
    template<class Receive> bool begin(Receive& receive) {
        if (opcode_<8 && length_>maxMessage-size_) return fail();
        count_=0; state_=State::payload;
        return length_!=0 || finish(receive);
    }
    template<class Receive> bool finish(Receive& receive) {
        state_=State::first;
        if (opcode_>=8) {
            const std::string_view data(control_.data(),length_);
            if (opcode_==8 && !validClose(data)) return fail();
            if (!receive(static_cast<Kind>(opcode_),data) || opcode_==8) return fail();
        } else {
            fragmented_=!final_;
            if (final_) {
                const std::string_view data(message_.data(),size_);
                if (!utf8(data) || !receive(Kind::text,data)) return fail();
                size_=0;
            }
        }
        return true;
    }
    std::array<char,maxMessage> message_{};
    std::array<char,125> control_{};
    State state_=State::first;
    std::size_t size_=0, length_=0, count_=0;
    std::uint8_t opcode_=0;
    bool final_=false, fragmented_=false, closed_=false;
};

struct Frame {
    std::array<char,maxMessage+8> bytes{};
    std::size_t size=0;
};
// Caller must generate a fresh unpredictable 4-byte mask for every frame from
// the platform CSPRNG. No compression or client fragmentation.
inline bool encode(Kind kind, std::string_view data, const std::array<std::uint8_t,4>& mask, Frame& frame) {
    frame.size=0;
    if (kind!=Kind::text && kind!=Kind::close && kind!=Kind::ping && kind!=Kind::pong) return false;
    if (data.size()>maxMessage || (kind!=Kind::text && data.size()>125) ||
        (kind==Kind::text && !utf8(data)) || (kind==Kind::close && !validClose(data))) return false;
    frame.bytes[0]=static_cast<char>(0x80|static_cast<std::uint8_t>(kind));
    std::size_t pos=2;
    if (data.size()<126) frame.bytes[1]=static_cast<char>(0x80|data.size());
    else {
        frame.bytes[1]=static_cast<char>(0xfe);
        frame.bytes[pos++]=static_cast<char>(data.size()>>8);
        frame.bytes[pos++]=static_cast<char>(data.size()&255);
    }
    for (auto v:mask) frame.bytes[pos++]=static_cast<char>(v);
    for (std::size_t i=0;i<data.size();++i)
        frame.bytes[pos++]=static_cast<char>(static_cast<std::uint8_t>(data[i])^mask[i%4]);
    frame.size=pos;
    return true;
}
}
