#include "../device/WebSocketUpgrade.hpp"
#include <cassert>
#include <iostream>
#include <string>
using namespace koko::device::ws;
int main(){
    std::array<char,512> request{};
    std::size_t n=0;
    const std::string token(64,'a');
    const std::string key="dGhlIHNhbXBsZSBub25jZQ==";
    const std::string accept="s3pPLMBiTxaQ9kYGzzhZRbK+xOo=";
    assert(upgradeRequest(request,5081,token,key,n));
    std::string header(request.data(),n);
    assert(header.find("GET /device/v1/ws HTTP/1.1\r\n")==0);
    assert(header.find("Authorization: Bearer "+token+"\r\n")!=std::string::npos);
    assert(!upgradeRequest(request,5081,"bad\r\n",key,n));
    assert(!upgradeRequest(request,0,token,key,n));
    std::string prefix="HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: keep-alive, Upgrade\r\nSec-WebSocket-Accept: ";
    auto good=prefix+accept+"\r\n\r\n";
    assert(verifyUpgrade(good,accept));
    assert(!verifyUpgrade("HTTP/1.1 401 Unauthorized\r\n\r\n",accept));
    assert(!verifyUpgrade(prefix+std::string(27,'a')+"=\r\n\r\n",accept));
    assert(!verifyUpgrade(prefix+accept+"\r\nSec-WebSocket-Accept: "+accept+"\r\n\r\n",accept));
    assert(!verifyUpgrade(prefix+accept+"\r\nSec-WebSocket-Extensions: permessage-deflate\r\n\r\n",accept));
    assert(!verifyUpgrade(prefix+accept+"\r\nSec-WebSocket-Protocol: unexpected\r\n\r\n",accept));
    assert(!verifyUpgrade(prefix+accept+"\r\nContent-Length: 1\r\n\r\n",accept));
    assert(!verifyUpgrade(good+"x",accept));
    assert(!verifyUpgrade(std::string(4097,'x'),accept));
    assert(privateV4({192,168,1,1})&&privateV4({10,0,0,1})&&privateV4({172,31,1,1}));
    assert(!privateV4({8,8,8,8})&&!privateV4({127,0,0,1})&&!privateV4({172,32,1,1}));
    std::cout<<"PASS HTTP upgrade request, bearer, strict 101/accept and private address policy\n";
}
