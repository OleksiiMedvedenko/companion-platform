// Cross-compiler ABI check only. No Arduino entry point, radio, GPIO, USB or flash.
// This object is not a firmware image and cannot be deployed.
#include "../device/DeviceClient.hpp"
namespace {
koko::device::DeviceClient client;
koko::device::WireOutput output;
}
extern "C" bool koko_h23_decode(std::string_view text, std::uint64_t now) {
    return client.receive(text, now, [](koko::studio::Expression){return true;}, output);
}
extern "C" bool koko_h23_poll(std::uint64_t now) {
    return client.poll([now]{return now;}, [](koko::studio::Expression){return true;}, output);
}
extern "C" bool koko_h23_start(koko::device::Uuid device, koko::device::Uuid boot) {
    return client.start(true,device,boot,0,output);
}
