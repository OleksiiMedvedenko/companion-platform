#pragma once
#include "device/DevicePipe.hpp"
#include "device/CertificateTime.hpp"

namespace koko::radio {
struct Provision {
    device::Uuid deviceId{}, bootId{};
    std::array<unsigned char,4> ip{};
    unsigned port=5081;
    std::array<char,32> ssid{};
    std::array<char,63> pass{};
    std::array<char,64> token{};
    std::array<unsigned char,2048> ca{};
    std::size_t ssidSize=0,passSize=0,caSize=0;
    device::CertificateClock clock{};
};
}
extern "C" bool koko_network_worker_start(const koko::radio::Provision*);
extern "C" bool koko_network_worker_start_stable(const koko::radio::Provision*);
extern "C" void koko_network_worker_stop();
extern "C" bool koko_network_worker_quiesced();
extern "C" koko::device::DevicePipe* koko_network_pipe();
