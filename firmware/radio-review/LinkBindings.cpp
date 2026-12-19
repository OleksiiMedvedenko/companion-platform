#include "device/DeviceWire.hpp"
#include "device/WebSocketFrames.hpp"

// Link roots, not entry points reachable from setup/loop or a serial command.
extern "C" bool koko_ws_link_probe(koko::device::ws::Receiver& receiver, std::string_view input,
                                   bool (*receive)(koko::device::ws::Kind,std::string_view)) {
    return receive && receiver.feed(input,receive);
}
extern "C" bool koko_ws_encode_probe(koko::device::ws::Kind kind,std::string_view text,
                                      const std::array<std::uint8_t,4>& mask,koko::device::ws::Frame& frame) {
    return koko::device::ws::encode(kind,text,mask,frame);
}
extern "C" bool koko_device_codec_link_probe(koko::device::GatewayDecoder& decoder,
                                             std::string_view text,koko::device::GatewayFrame& frame) {
    return decoder.read(text,frame);
}
