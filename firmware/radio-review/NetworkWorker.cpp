#include "NetworkWorker.hpp"
#include "NetworkDiagnostics.hpp"
#include "RadioStation.hpp"
#include "device/WebSocketUpgrade.hpp"
#include <esp_err.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>

extern "C" esp_err_t koko_radio_start(const char*,std::size_t,const char*,std::size_t);
extern "C" esp_err_t koko_radio_stop();
extern "C" esp_err_t koko_radio_reconnect();
extern "C" bool koko_radio_has_ip();
extern "C" bool koko_wss_open(const std::array<unsigned char,4>&,unsigned,std::string_view,
    const unsigned char*,std::size_t,koko::device::CertificateClock);
extern "C" bool koko_wss_poll(bool (*)(std::string_view));
extern "C" bool koko_wss_send(std::string_view);
extern "C" void koko_wss_close();

namespace {
using namespace koko::device;
using koko::radio::diagnostics;
koko::radio::Provision config{};
DevicePipe devicePipe;
std::atomic<bool> stop{false};
enum class Phase { idle, wifi, address, tls, connected, retry, stopped };
std::atomic<Phase> phase{Phase::idle};
std::atomic<int> radioError{0};
bool spent=false; // render/provision owner only; never restart task in a boot
std::uint32_t epoch=0; // network worker only
std::uint64_t now(){return static_cast<std::uint64_t>(esp_timer_get_time())/1000;}
void wipe(void* p,std::size_t n){auto* b=static_cast<volatile unsigned char*>(p);while(n--) *b++=0;}
bool waitFor(unsigned ms,bool ip=false){
    const auto deadline=now()+ms;
    while(!stop.load(std::memory_order_acquire)&&now()<deadline){
        if(ip&&koko_radio_has_ip())return true;
        vTaskDelay(pdMS_TO_TICKS(20)?pdMS_TO_TICKS(20):1);
    }
    return !ip&&!stop.load(std::memory_order_acquire);
}
void closeSession(){
    devicePipe.close(epoch);epoch=0;koko_wss_close();
    DevicePipe::Outgoing old{};
    // Only the network task consumes this ring; discard previous epochs.
    while(devicePipe.outgoing(old)){}
}
bool receive(std::string_view text){return devicePipe.receive(epoch,now(),text);}
void session(){
    if(stop.load(std::memory_order_acquire)){closeSession();return;}
    epoch=devicePipe.opened();
    if(!epoch)return;
    diagnostics.sessions.fetch_add(1);
    phase.store(Phase::connected);
    DevicePipe::Outgoing msg{};
    while(!stop.load(std::memory_order_acquire)&&devicePipe.epoch()==epoch){
        // Keep reading Stop even when there is outbound work. All processing is
        // bounded; render thread independently expires the visible reaction.
        if(!koko_wss_poll(receive))break;
        if(devicePipe.epoch()!=epoch)break;
        if(devicePipe.outgoing(msg)&&msg.epoch==epoch){
            if(!DevicePipe::fresh(now(),msg.stamp)||!koko_wss_send(msg.text()))break;
        }
        vTaskDelay(1);
    }
    closeSession();
}
void worker(void*){
    phase.store(Phase::wifi);
    const auto rc=koko_radio_start(config.ssid.data(),config.ssidSize,config.pass.data(),config.passSize);
    radioError.store(rc);
    diagnostics.startCode.store(rc);
    if(rc==ESP_OK){
        // The driver retains the RAM-only profile; our plaintext password is
        // no longer needed. Reconnect uses the driver profile, never flash.
        wipe(config.pass.data(),config.pass.size());
        for(unsigned attempt=0;attempt<4&&!stop.load(std::memory_order_acquire);++attempt){
            diagnostics.attempts.store(attempt+1);
            if(attempt){phase.store(Phase::retry);if(!waitFor(1000u<<(attempt-1)))break;}
            if(!koko_radio_has_ip()){
                phase.store(Phase::address);
                if(attempt){const auto reconnect=koko_radio_reconnect();radioError.store(reconnect);diagnostics.reconnectCode.store(reconnect);if(reconnect!=ESP_OK)continue;}
                if(!waitFor(15000,true)){if(!stop.load())diagnostics.ipTimeouts.fetch_add(1);continue;}
            }
            if(stop.load(std::memory_order_acquire))break;
            phase.store(Phase::tls);
            if(koko_wss_open(config.ip,config.port,{config.token.data(),config.token.size()},
                             config.ca.data(),config.caSize,config.clock))session();
            else {diagnostics.wssFailures.fetch_add(1);closeSession();}
        }
    }
    closeSession();const auto stopped=koko_radio_stop();diagnostics.stopCode.store(stopped);if(stopped!=ESP_OK)radioError.store(stopped);
    phase.store(Phase::stopped);
    wipe(&config,sizeof config);
    stop.store(true,std::memory_order_release);
    vTaskDelete(nullptr);
}
}
extern "C" DevicePipe* koko_network_pipe(){return &devicePipe;}
extern "C" bool koko_network_worker_start(const koko::radio::Provision* p){
    std::uint64_t low,high;
    if(spent||!p||p->deviceId==Uuid{}||p->bootId==Uuid{}||p->ssidSize>p->ssid.size()||
       p->passSize>p->pass.size()||!koko::radio::validCredentials(p->ssid.data(),p->ssidSize,p->pass.data(),p->passSize)||
       !ws::privateV4(p->ip)||!p->port||p->port>65535||!ws::tokenValid({p->token.data(),p->token.size()})||
       !p->caSize||p->caSize>p->ca.size()||!p->clock.bounds(now(),low,high))return false;
    spent=true;config=*p;
    if(xTaskCreate(worker,"koko-net",12288,nullptr,1,nullptr)!=pdPASS){wipe(&config,sizeof config);return false;}
    return true;
}
extern "C" void koko_network_worker_stop(){
    stop.store(true,std::memory_order_release);
    devicePipe.close(devicePipe.epoch());
}

extern "C" const char* koko_network_phase(){
    switch(phase.load()){
    case Phase::idle:return "IDLE";
    case Phase::wifi:return "WIFI";
    case Phase::address:return "ADDRESS";
    case Phase::tls:return "TLS";
    case Phase::connected:return "CONNECTED";
    case Phase::retry:return "RETRY";
    default:return "STOPPED";
    }
}
extern "C" int koko_network_error(){return radioError.load();}
