#include <Arduino.h>
#include <M5GFX.h>
#include <esp_timer.h>
#include "KoKoH1/src/OtaReview.hpp"
#include "KoKoH1/src/StudioAnimation.hpp"
#include "KoKoH1/src/FaceState.hpp"
#include "device/DevicePump.hpp"
#include "NetworkWorker.hpp"
#include "NetworkDiagnostics.hpp"
#include "ProvisionPacket.hpp"

extern "C" bool koko_radio_startup_blocked();
extern "C" unsigned koko_radio_denies();
extern "C" const char* koko_network_phase();
extern "C" int koko_network_error();

namespace {
using namespace koko::device;
using namespace koko::radio;
M5GFX display;
M5Canvas canvas(&display);
koko::studio::Animation animation;
koko::FaceState lcd(0);
ProvisionPacket packet;
Provision provision{};
Uuid device{},boot{};
std::uint32_t tapSeq=0;
bool ready=false,pressedPrev=false,hold=false,started=false;
enum class Stage { locked, window, running, stopped };
Stage state=Stage::locked;
std::uint64_t began=0,pressedAt=0,windowAt=0,lastRender=0,lastReport=0;
std::uint64_t now(){return static_cast<std::uint64_t>(esp_timer_get_time())/1000;}
void render(std::uint64_t stamp){
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    koko::studio::draw(animation.sampleFrame(stamp),[](double x,double y,double r,uint32_t color){
        canvas.fillCircle(static_cast<int>(std::lround(x)),static_cast<int>(std::lround(y)),
                          static_cast<int>(std::lround(r)),koko::studio::rgb565(color));
    });
    canvas.pushSprite(0,0);lastRender=now();
}
bool submit(koko::studio::Expression pose){
    if(!ready)return false;
    const auto stamp=now();
    if(pose==koko::studio::Expression::neutral)animation.cut(pose,stamp);
    else animation.change(pose,stamp);
    render(stamp);return true;
}
void stopTrial(){
    state=Stage::stopped;packet.reset();wipeBytes(&provision,sizeof provision);
    if(started)koko_network_worker_stop();
    if(ready)submit(koko::studio::Expression::neutral);
    Serial.println("H28 STOPPED; RESTORE H1 BEFORE RESET");
}
}

// No persistent config. This root can succeed only inside a locally opened
// consent window and the already reviewed, pending OTA1 boot.
extern "C" bool koko_review_start(const Provision* p){
    if(!ready||state!=Stage::window||!p||boot!=Uuid{}||started)return false;
    device=p->deviceId;boot=p->bootId;
    if(!koko_network_worker_start(p)){device={};boot={};return false;}
    started=true;state=Stage::running;return true;
}
void setup(){
    Serial.begin(115200);
    if(!koko_radio_startup_blocked()||koko::h1::inspectOta()!=koko::h1::Review::trial){
        Serial.println("H28 BLOCKED: expected guarded PENDING OTA1");return;
    }
    m5gfx::detect_config_t cfg{};
    cfg.fixed_board=m5gfx::board_t::board_M5StackChan;
    display.setDetectConfig(cfg);
    if(!display.init()||display.getBoard()!=m5gfx::board_t::board_M5StackChan||
       display.width()!=320||display.height()!=240||!display.touch())return;
    canvas.setColorDepth(16);
    if(!canvas.createSprite(320,240)||ESP.getFreePsram()==0)return;
    animation=koko::studio::Animation(now(),millis()^0x73a129b5u);
    lcd=koko::FaceState(millis());
    ready=true;began=now();render(began);
    Serial.println("H28 TRIAL LOCKED; HOLD LCD 2S THEN RELEASE; NO OTA CONFIRM");
}
void loop(){
    if(!ready){delay(100);return;}
    const auto stamp=now();
    if(stamp-began>=600000&&state!=Stage::stopped)stopTrial();
    m5gfx::touch_point_t point{};
    const bool pressed=display.getTouch(&point,1)!=0;
    const bool admitted=lcd.update(millis(),pressed);
    if(pressed&&!pressedPrev){pressedAt=stamp;hold=false;}
    if(pressed&&stamp-pressedAt>=2000){
        hold=true;
        if(state==Stage::running||state==Stage::window)stopTrial();
    }
    if(!pressed&&pressedPrev&&hold&&state==Stage::locked){
        // Consume a bounded amount of stale input before grant; if more remains,
        // refuse this gesture rather than interpreting it as provisioning bytes.
        for(unsigned i=0;i<256&&Serial.available();++i)Serial.read();
        if(!Serial.available()){
            state=Stage::window;windowAt=stamp;packet.reset();
            Serial.println("H28 READY FOR USB PROVISION");
        }
    }
    pressedPrev=pressed;
    if(state==Stage::window&&(stamp-windowAt>=30000||packet.expired(stamp)))stopTrial();
    for(unsigned i=0;i<128&&Serial.available();++i){
        const int c=Serial.read();
        if(c<0)break;
        if(state!=Stage::window)continue;
        const auto result=packet.feed(static_cast<unsigned char>(c),now(),provision);
        if(result==ProvisionPacket::Result::waiting)continue;
        const bool ok=result==ProvisionPacket::Result::accepted&&koko_review_start(&provision);
        wipeBytes(&provision,sizeof provision);
        if(ok)Serial.println("H28 PROVISION ACCEPTED; WIFI STARTING");
        else stopTrial();
    }
    Uuid event{};const Uuid* tap=nullptr;
    if(state==Stage::running&&admitted&&tapSeq!=UINT32_MAX){
        event=boot;const auto seq=++tapSeq;
        for(unsigned i=0;i<4;++i)event[12+i]=static_cast<std::uint8_t>(seq>>(i*8));
        tap=&event;
    }
    static DevicePump pump(*koko_network_pipe());
    pump.step(now,submit,device,boot,ESP.getFreeHeap(),ESP.getFreePsram(),tap);
    const auto next=now();
    if(next-lastRender>=40)render(next);
    if(next-lastReport>=2000){
        lastReport=next;
        Serial.printf("H28 state=%u net=%s error=%d guard_denies=%u uptime_ms=%llu heap=%lu psram=%lu\n",
            static_cast<unsigned>(state),koko_network_phase(),koko_network_error(),koko_radio_denies(),
            static_cast<unsigned long long>(next),static_cast<unsigned long>(ESP.getFreeHeap()),
            static_cast<unsigned long>(ESP.getFreePsram()));
        auto& d=koko::radio::diagnostics;
        Serial.printf("H28 radio attempts=%u assoc=%u ip=%u disconnects=%u reason=%u ip_timeouts=%u start=%d reconnect=%d stop=%d\n",
            d.attempts.load(),d.associated.load(),d.gotIp.load(),d.disconnects.load(),d.disconnectReason.load(),
            d.ipTimeouts.load(),d.startCode.load(),d.reconnectCode.load(),d.stopCode.load());
        Serial.printf("H28 wss tcp=%u tls=%u ws=%u sessions=%u failures=%u stage=%s code=%d flags=%08lx\n",
            d.tcpOk.load(),d.tlsOk.load(),d.wsOk.load(),d.sessions.load(),d.wssFailures.load(),
            koko::radio::stageName(d.stage.load(std::memory_order_acquire)),d.code.load(),
            static_cast<unsigned long>(d.verifyFlags.load()));
    }
    delay(5);
}
