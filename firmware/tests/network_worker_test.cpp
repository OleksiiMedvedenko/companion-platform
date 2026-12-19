// Native only: synchronous fake task, simulated clock, no real radio or sockets.
#include "../radio-review/NetworkWorker.cpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <vector>
namespace {
unsigned mode=0,opens=0,radioStarts=0,radioStops=0;
std::uint64_t stamp=0;
std::vector<std::uint64_t> openTimes;
std::vector<std::uint32_t> epochs;
}
extern "C" std::int64_t esp_timer_get_time(){return static_cast<std::int64_t>(stamp*1000);}
extern "C" BaseType_t xTaskCreate(void (*task)(void*),const char*,std::uint32_t,void* arg,unsigned,void*){
    task(arg);return pdPASS;
}
extern "C" void vTaskDelay(TickType_t ticks){stamp+=ticks;}
extern "C" void vTaskDelete(void*){}
extern "C" esp_err_t koko_radio_start(const char*,std::size_t,const char*,std::size_t){++radioStarts;return ESP_OK;}
extern "C" esp_err_t koko_radio_stop(){++radioStops;return mode==3?ESP_ERR_INVALID_STATE:ESP_OK;}
extern "C" esp_err_t koko_radio_reconnect(){return ESP_OK;}
extern "C" bool koko_radio_has_ip(){return true;}
extern "C" bool koko_wss_open(const std::array<unsigned char,4>&,unsigned,std::string_view,
    const unsigned char*,std::size_t,koko::device::CertificateClock){
    ++opens;openTimes.push_back(stamp);
    if(mode==3){koko_network_worker_stop();return false;}
    return mode==1&&opens>=7;
}
extern "C" bool koko_wss_poll(bool (*)(std::string_view)){
    epochs.push_back(koko_network_pipe()->epoch());
    stamp+=11000; // first healthy-duration session disconnects, second is stopped
    if(opens==8)koko_network_worker_stop();
    return false;
}
extern "C" bool koko_wss_send(std::string_view){return true;}
extern "C" void koko_wss_close(){}
extern "C" const char* koko_network_phase();
int main(int argc,char** argv){
    mode=argc==2?static_cast<unsigned>(std::atoi(argv[1])):0;assert(mode<=3);
    koko::radio::Provision p{};
    p.deviceId[0]=1;p.bootId[0]=2;p.ip={192,168,1,45};p.port=5081;
    p.ssidSize=4;std::memcpy(p.ssid.data(),"test",4);
    p.passSize=8;std::memcpy(p.pass.data(),"testpass",8);
    p.token.fill('a');p.ca[0]=1;p.caSize=1;
    p.clock={1760000000000ULL,1760000001000ULL,0,true};
    if(mode==2)stamp=8ULL*60*60*1000-500;
    assert(mode==0?koko_network_worker_start(&p):koko_network_worker_start_stable(&p));
    assert(radioStarts==1&&radioStops==1&&koko_network_pipe()->epoch()==0);
    assert(std::strcmp(koko_network_phase(),"STOPPED")==0);
    assert(koko_network_worker_quiesced()==(mode!=3));
    assert(!koko_network_worker_start_stable(&p)); // same boot is spent
    if(mode==0){assert(opens==4);assert((openTimes==std::vector<std::uint64_t>{0,1000,3000,7000}));}
    if(mode==1){assert(opens==8&&epochs.size()==2&&epochs[0]!=0&&epochs[1]>epochs[0]);
        assert(openTimes[6]-openTimes[5]==8000);assert(openTimes[7]-openTimes[6]==12000);}
    if(mode==2||mode==3)assert(opens==1);
    std::cout<<"PASS worker mock "<<mode<<": exact retry/expiration/Stop/teardown\n";
}
