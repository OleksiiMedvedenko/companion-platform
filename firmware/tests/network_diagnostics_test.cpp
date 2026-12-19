#include "../radio-review/NetworkDiagnostics.hpp"
#include <cassert>
#include <cstring>
#include <iostream>

int main() {
    using namespace koko::radio;
    Diagnostics trace;
    assert(trace.stage.load()==WssStage::idle);
    trace.associated.fetch_add(1);
    trace.gotIp.fetch_add(1);
    trace.disconnectReason.store(201);
    trace.disconnects.fetch_add(1);
    trace.report(WssStage::handshake,-0x2700,8);
    trace.stopCode.store(0);
    assert(trace.associated.load()==1 && trace.gotIp.load()==1);
    assert(trace.disconnectReason.load()==201 && trace.disconnects.load()==1);
    assert(trace.code.load()==-0x2700 && trace.verifyFlags.load()==8 && trace.stopCode.load()==0);
    assert(std::strcmp(stageName(trace.stage.load()),"TLS_HANDSHAKE")==0);
    trace.report(WssStage::upgradeResponse,401);
    assert(std::strcmp(stageName(trace.stage.load()),"WS_RESPONSE")==0);
    assert(trace.code.load()==401 && trace.verifyFlags.load()==0);
    trace.report(WssStage::open);
    assert(trace.code.load()==0 && trace.verifyFlags.load()==0);
    std::cout<<"PASS diagnostic codes and sticky counters (native only)\n";
}
