#pragma once
#include <array>
#include <cstdio>
#include <string_view>

namespace koko::device::ws {
inline bool tokenValid(std::string_view token) {
    if (token.size()!=64) return false;
    for (char c:token) if (!((c>='0'&&c<='9')||(c>='a'&&c<='f'))) return false;
    return true;
}
inline bool asciiEqual(std::string_view a,std::string_view b) {
    if (a.size()!=b.size()) return false;
    for (std::size_t i=0;i<a.size();++i) {
        const auto lower=[](char c){ return c>='A'&&c<='Z'?c+32:c; };
        if (lower(a[i])!=lower(b[i])) return false;
    }
    return true;
}
inline std::string_view trim(std::string_view s) {
    while (!s.empty()&&(s.front()==' '||s.front()=='\t')) s.remove_prefix(1);
    while (!s.empty()&&(s.back()==' '||s.back()=='\t')) s.remove_suffix(1);
    return s;
}
inline bool containsToken(std::string_view list,std::string_view name) {
    while (!list.empty()) {
        auto end=list.find(',');
        if (asciiEqual(trim(list.substr(0,end)),name)) return true;
        if (end==std::string_view::npos) break;
        list.remove_prefix(end+1);
    }
    return false;
}
inline bool base64Shape(std::string_view key,std::size_t size,unsigned padding) {
    if (key.size()!=size) return false;
    for (std::size_t i=0;i<size;++i) {
        char c=key[i];
        if (i>=size-padding) {if (c!='=') return false;}
        else if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='+'||c=='/')) return false;
    }
    return true;
}
template<std::size_t N> bool upgradeRequest(std::array<char,N>& out,unsigned port,
                                            std::string_view token,std::string_view key,std::size_t& size) {
    size=0;
    if (!port||port>65535||!tokenValid(token)||!base64Shape(key,24,2)) return false;
    const auto n=std::snprintf(out.data(),out.size(),
        "GET /device/v1/ws HTTP/1.1\r\nHost: koko-gateway.local:%u\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %.*s\r\nAuthorization: Bearer %.*s\r\n\r\n",
        port,24,key.data(),64,token.data());
    if(n<=0||static_cast<std::size_t>(n)>=out.size()) return false;
    size=static_cast<std::size_t>(n); return true;
}
inline bool verifyUpgrade(std::string_view headers,std::string_view accept) {
    if (headers.size()>4096||!base64Shape(accept,28,1)||headers.size()<4||
        headers.substr(headers.size()-4)!="\r\n\r\n") return false;
    auto e=headers.find("\r\n");
    auto status=headers.substr(0,e);
    if (e==std::string_view::npos||status.size()<12||status.substr(0,12)!="HTTP/1.1 101"||
        (status.size()>12&&status[12]!=' ')) return false;
    headers.remove_prefix(e+2);
    bool upgrade=false,connection=false,accepted=false;
    while (headers!="\r\n") {
        e=headers.find("\r\n");
        if(e==std::string_view::npos||e==0) return false;
        auto line=headers.substr(0,e); headers.remove_prefix(e+2);
        auto colon=line.find(':');
        if(colon==std::string_view::npos||colon==0) return false;
        auto name=line.substr(0,colon); auto value=trim(line.substr(colon+1));
        for(char c:name) if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-')) return false;
        for(unsigned char c:value) if(c<32||c>=127) return false;
        if(asciiEqual(name,"Upgrade")) {if(upgrade||!asciiEqual(value,"websocket")) return false; upgrade=true;}
        else if(asciiEqual(name,"Connection")) {if(connection||!containsToken(value,"upgrade")) return false; connection=true;}
        else if(asciiEqual(name,"Sec-WebSocket-Accept")) {if(accepted||value!=accept) return false; accepted=true;}
        else if(asciiEqual(name,"Sec-WebSocket-Extensions")||asciiEqual(name,"Sec-WebSocket-Protocol")||
                asciiEqual(name,"Content-Length")||asciiEqual(name,"Transfer-Encoding")) return false;
    }
    return upgrade&&connection&&accepted;
}
inline bool privateV4(const std::array<unsigned char,4>& ip) {
    return ip[0]==10||(ip[0]==172&&ip[1]>=16&&ip[1]<=31)||(ip[0]==192&&ip[1]==168);
}
// H3 media connection. Appended last and unused by H2, so its objects stay identical.
template<std::size_t N> bool mediaUpgradeRequest(std::array<char,N>& out,unsigned port,
                                                 std::string_view token,std::string_view key,std::size_t& size) {
    size=0;
    if (!port||port>65535||!tokenValid(token)||!base64Shape(key,24,2)) return false;
    const auto n=std::snprintf(out.data(),out.size(),
        "GET /device/v1/media HTTP/1.1\r\nHost: koko-gateway.local:%u\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %.*s\r\nAuthorization: Bearer %.*s\r\n\r\n",
        port,24,key.data(),64,token.data());
    if(n<=0||static_cast<std::size_t>(n)>=out.size()) return false;
    size=static_cast<std::size_t>(n); return true;
}
}
