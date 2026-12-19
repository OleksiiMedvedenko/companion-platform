#include "../device/WebSocketFrames.hpp"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace koko::device::ws;
std::string server(unsigned first, std::string_view data) {
    std::string frame(1, static_cast<char>(first));
    if (data.size() < 126) frame += static_cast<char>(data.size());
    else {
        frame += static_cast<char>(126);
        frame += static_cast<char>(data.size()>>8);
        frame += static_cast<char>(data.size()&255);
    }
    frame += data;
    return frame;
}
int main() {
    Receiver r;
    std::vector<std::pair<Kind,std::string>> seen;
    auto receive=[&](Kind kind,std::string_view value){seen.emplace_back(kind,value); return true;};
    const auto packet=server(1,"{") + server(0x89,"ping") + server(0x80,"}");
    for (auto c:packet) assert(r.feed(std::string_view(&c,1),receive));
    assert(seen.size()==2 && seen[0].first==Kind::ping && seen[0].second=="ping" &&
        seen[1].first==Kind::text && seen[1].second=="{}");
    assert(r.feed(server(0x81,std::string(4096,'a')),receive));
    assert(seen.back().second.size()==4096);
    assert(r.feed(server(0x81,"\xd0\x9a\xd0\xbe\xd0\xba\xd0\xbe"),receive));
    auto reject=[&](std::string frame){Receiver a; assert(!a.feed(frame,receive)); assert(!a.feed("x",receive));};
    reject(server(0x82,"binary"));
    reject(server(0xc1,"extension"));
    reject(server(0x80,"orphan"));
    reject(server(1,"a")+server(0x81,"b"));
    reject(server(1,std::string(4096,'a'))+server(0x80,"b"));
    reject(server(0x81,std::string(4097,'a')));
    reject(server(0x09,"fragmented ping"));
    reject(server(0x89,std::string(126,'a')));
    reject(std::string("\x81\x80",2));
    reject(std::string("\x81\x7e\x00\x01",4)+"x");
    reject(std::string("\x81\x7f",2));
    reject(server(0x81,"\xc0\xaf"));
    reject(server(0x81,"\xed\xa0\x80"));
    reject(server(0x88,"x"));
    reject(server(0x88,std::string("\x03\xed",2)));
    Receiver closed;
    assert(!closed.feed(server(0x88,std::string("\x03\xe8",2)),receive));
    assert(seen.back().first==Kind::close);
    Frame out;
    assert(encode(Kind::text,"Hello",{0x37,0xfa,0x21,0x3d},out));
    assert(std::string(out.bytes.data(),out.size)==std::string("\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58",11));
    assert(encode(Kind::text,std::string(4096,'x'),{1,2,3,4},out) && out.size==4104);
    assert(!encode(Kind::ping,std::string(126,'x'),{1,2,3,4},out) && out.size==0);
    assert(!encode(Kind::text,"\xff",{1,2,3,4},out));
    std::cout << "PASS bounded WebSocket framing: fragmentation, controls, masking, UTF-8, malformed/oversize close\n";
}
