#pragma once
#include <atomic>
#include <cstdint>

namespace koko::radio {
// Numeric/event-only telemetry. No SSID, BSSID, password, token, certificate,
// payload, or remote request is printed. Only the worker and event handlers write.
enum class WssStage : unsigned {
    idle, input, psa, ca, config, clock, setup, hostname, socket, nonblock,
    connect, connectTimeout, select, socketError, handshake, handshakeTimeout,
    verify, upgradeRandom, upgradeKey, upgradeHash, upgradeAccept, upgradeRequest,
    upgradeWrite, upgradeRead, upgradeTimeout, upgradeResponse, open,
    pollState, pollRead, frame, send
};
inline const char* stageName(WssStage stage) {
    switch (stage) {
    case WssStage::idle:return "IDLE";
    case WssStage::input:return "INPUT";
    case WssStage::psa:return "PSA";
    case WssStage::ca:return "CA";
    case WssStage::config:return "CONFIG";
    case WssStage::clock:return "CLOCK";
    case WssStage::setup:return "SETUP";
    case WssStage::hostname:return "HOSTNAME";
    case WssStage::socket:return "SOCKET";
    case WssStage::nonblock:return "NONBLOCK";
    case WssStage::connect:return "TCP_CONNECT";
    case WssStage::connectTimeout:return "TCP_TIMEOUT";
    case WssStage::select:return "TCP_SELECT";
    case WssStage::socketError:return "TCP_SO_ERROR";
    case WssStage::handshake:return "TLS_HANDSHAKE";
    case WssStage::handshakeTimeout:return "TLS_TIMEOUT";
    case WssStage::verify:return "TLS_VERIFY";
    case WssStage::upgradeRandom:return "WS_RANDOM";
    case WssStage::upgradeKey:return "WS_KEY";
    case WssStage::upgradeHash:return "WS_HASH";
    case WssStage::upgradeAccept:return "WS_ACCEPT";
    case WssStage::upgradeRequest:return "WS_REQUEST";
    case WssStage::upgradeWrite:return "WS_WRITE";
    case WssStage::upgradeRead:return "WS_READ";
    case WssStage::upgradeTimeout:return "WS_TIMEOUT";
    case WssStage::upgradeResponse:return "WS_RESPONSE";
    case WssStage::open:return "OPEN";
    case WssStage::pollState:return "POLL_STATE";
    case WssStage::pollRead:return "POLL_READ";
    case WssStage::frame:return "WS_FRAME";
    case WssStage::send:return "WS_SEND";
    }
    return "UNKNOWN";
}
struct Diagnostics {
    std::atomic<unsigned> associated{0}, gotIp{0}, disconnects{0}, disconnectReason{0};
    std::atomic<unsigned> attempts{0}, ipTimeouts{0}, wssFailures{0}, sessions{0};
    std::atomic<unsigned> tcpOk{0}, tlsOk{0}, wsOk{0};
    std::atomic<int> startCode{0}, reconnectCode{0}, stopCode{0};
    std::atomic<WssStage> stage{WssStage::idle};
    std::atomic<int> code{0};
    std::atomic<std::uint32_t> verifyFlags{0};
    void report(WssStage at,int value=0,std::uint32_t flags=0) {
        code.store(value,std::memory_order_relaxed);
        verifyFlags.store(flags,std::memory_order_relaxed);
        stage.store(at,std::memory_order_release);
    }
};
inline Diagnostics diagnostics;
}
