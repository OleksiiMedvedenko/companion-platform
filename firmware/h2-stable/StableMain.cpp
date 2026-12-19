#include <Arduino.h>
#include <M5GFX.h>
#include <esp_timer.h>
#include <cstring>
#include "KoKoH1/src/OtaReview.hpp"
#include "KoKoH1/src/StudioAnimation.hpp"
#include "KoKoH1/src/FaceState.hpp"
#include "device/DevicePump.hpp"
#include "NetworkWorker.hpp"
#include "NetworkDiagnostics.hpp"
#include "ProvisionPacket.hpp"
#include "StableLifecycle.hpp"

extern "C" bool koko_radio_startup_blocked();
extern "C" unsigned koko_radio_denies();
extern "C" const char* koko_network_phase();
extern "C" int koko_network_error();

namespace {
using namespace koko::device;
using namespace koko::radio;
using koko::stable::Lifecycle;
using State=Lifecycle::State;
using Action=Lifecycle::Action;
using Expression=koko::studio::Expression;
M5GFX display;
M5Canvas canvas(&display);
koko::studio::Animation animation;
koko::FaceState lcd(0);
Lifecycle lifecycle;
ProvisionPacket packet;
Provision provision{};
Uuid device{},boot{};
std::uint32_t tapSeq=0;
bool ready=false,started=false,reviewEligible=false;
std::uint64_t lastRender=0,lastReport=0,lastPump=0,localHappyUntil=0,nextLocalTap=0;
koko::h1::Review ota=koko::h1::Review::blocked;
std::uint64_t now(){return static_cast<std::uint64_t>(esp_timer_get_time())/1000;}
void render(std::uint64_t stamp){
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    koko::studio::draw(animation.sampleFrame(stamp),[](double x,double y,double r,uint32_t color){
        canvas.fillCircle(static_cast<int>(std::lround(x)),static_cast<int>(std::lround(y)),
                          static_cast<int>(std::lround(r)),koko::studio::rgb565(color));
    });
    canvas.pushSprite(0,0);lastRender=now();
}
bool show(Expression pose){
    if(!ready)return false;
    const auto stamp=now();
    if(pose==Expression::neutral)animation.cut(pose,stamp);
    else animation.change(pose,stamp);
    render(stamp);return true;
}
bool submit(Expression pose){
    return (pose==Expression::neutral||lifecycle.state()==State::running)&&show(pose);
}
void stopped(bool eligible){
    reviewEligible=eligible;
    lifecycle.fail();packet.reset();wipeBytes(&provision,sizeof provision);
    localHappyUntil=0;
    if(started)koko_network_worker_stop();
    show(Expression::neutral);
    Serial.println("H29 STOPPED; NO AUTO REARM");
}
void openWindow(){
    localHappyUntil=0;show(Expression::neutral);
    // Never interpret queued USB bytes from before a physical grant.
    for(unsigned i=0;i<256&&Serial.available();++i)Serial.read();
    if(Serial.available()){stopped(false);return;}
    packet.reset();Serial.println("H29 READY FOR USB PROVISION");
}
}

// The image is permanently read-only at runtime, even when OTA1 is VALID.
// A pending candidate can only become VALID via the separately reviewed PC tool.
extern "C" bool koko_review_start(const Provision* p){
    if(!ready||lifecycle.state()!=State::window||!p||boot!=Uuid{}||started||
       !lifecycle.provisioned(now()))return false;
    device=p->deviceId;boot=p->bootId;
    if(!koko_network_worker_start_stable(p)){device={};boot={};return false;}
    started=true;return true;
}
void setup(){
    Serial.begin(115200);
    ota=koko::h1::inspectOta();
    if(!koko_radio_startup_blocked()||ota==koko::h1::Review::blocked){
        Serial.println("H29 BLOCKED: unexpected OTA metadata or missing flash guard");return;
    }
    m5gfx::detect_config_t cfg{};cfg.fixed_board=m5gfx::board_t::board_M5StackChan;
    display.setDetectConfig(cfg);
    if(!display.init()||display.getBoard()!=m5gfx::board_t::board_M5StackChan||
       display.width()!=320||display.height()!=240||!display.touch()){
        Serial.println("H29 BLOCKED: display or touch mismatch");return;
    }
    canvas.setColorDepth(16);
    if(!canvas.createSprite(320,240)||ESP.getFreePsram()==0){
        Serial.println("H29 BLOCKED: canvas or PSRAM unavailable");return;
    }
    const auto stamp=now();
    animation=koko::studio::Animation(stamp,millis()^0x73a129b5u);
    lcd=koko::FaceState(millis());
    lifecycle.begin(ota==koko::h1::Review::trial,stamp);
    ready=true;render(stamp);
    Serial.println(ota==koko::h1::Review::trial?
        "H29 PENDING; TAP LCD OR HOLD 2S RELEASE TO PAIR; PC REVIEW REQUIRED":
        "H29 VALID; TAP LCD OR HOLD 2S RELEASE TO PAIR");
}
void loop(){
    if(!ready){delay(100);return;}
    const auto stamp=now();
    static DevicePump pump(*koko_network_pipe());
    m5gfx::touch_point_t point{};
    const bool raw=display.getTouch(&point,1)!=0;
    lcd.update(millis(),raw);
    const auto action=koko_radio_denies()!=0?lifecycle.fail():lifecycle.sample(stamp,raw,lcd.stablePressed());
    if(action==Action::localStop||action==Action::faultStop){
        const bool eligible=action==Action::localStop&&lifecycle.pending()&&started&&
            stamp>=lastPump&&stamp-lastPump<250&&pump.reviewReady()&&koko_radio_denies()==0;
        stopped(eligible);
    }else if(action==Action::openWindow)openWindow();
    else if(action==Action::offlineTap&&stamp>=nextLocalTap){
        nextLocalTap=stamp+2000;localHappyUntil=stamp+1500;
        show(Expression::happy);Serial.println("H29 LCD LOCAL TAP");
    }
    if(localHappyUntil&&stamp>=localHappyUntil){localHappyUntil=0;show(Expression::neutral);}
    if(lifecycle.state()==State::window&&packet.expired(stamp))stopped(false);
    for(unsigned i=0;i<128&&Serial.available();++i){
        const int c=Serial.read();if(c<0)break;
        if(lifecycle.state()!=State::window)continue;
        const auto result=packet.feed(static_cast<unsigned char>(c),now(),provision);
        if(result==ProvisionPacket::Result::waiting)continue;
        const bool ok=result==ProvisionPacket::Result::accepted&&koko_review_start(&provision);
        wipeBytes(&provision,sizeof provision);
        if(ok)Serial.println("H29 PROVISION ACCEPTED; WIFI STARTING");
        else stopped(false);
    }
    if(lifecycle.state()==State::running){
        if(std::strcmp(koko_network_phase(),"STOPPED")==0){stopped(false);}
        else {
            Uuid event{};const Uuid* tap=nullptr;
            if(action==Action::networkTap&&tapSeq!=UINT32_MAX){
                event=boot;const auto seq=++tapSeq;
                for(unsigned i=0;i<4;++i)event[12+i]=static_cast<std::uint8_t>(seq>>(i*8));
                tap=&event;
            }
            if(pump.step(now,submit,device,boot,ESP.getFreeHeap(),ESP.getFreePsram(),tap))lastPump=now();
        }
    }
    const auto next=now();
    if(next-lastRender>=40)render(next);
    if(next-lastReport>=2000){
        lastReport=next;
        const bool review=reviewEligible&&lifecycle.withinTrial(next)&&
            koko_radio_denies()==0&&koko_network_worker_quiesced()&&koko_network_pipe()->epoch()==0&&
            !raw&&!lcd.stablePressed();
        Serial.printf("H29 state=%u ota=%s net=%s error=%d guard_denies=%u review=%s uptime_ms=%llu heap=%lu psram=%lu\n",
            static_cast<unsigned>(lifecycle.state()),lifecycle.pending()?"PENDING":"VALID",
            koko_network_phase(),koko_network_error(),koko_radio_denies(),review?"READY":
            lifecycle.pending()&&lifecycle.state()==State::running&&pump.reviewReady()?"HOLD_STOP":"WAIT",
            static_cast<unsigned long long>(next),static_cast<unsigned long>(ESP.getFreeHeap()),
            static_cast<unsigned long>(ESP.getFreePsram()));
        auto& d=koko::radio::diagnostics;
        Serial.printf("H29 radio attempts=%u assoc=%u ip=%u disconnects=%u reason=%u ip_timeouts=%u start=%d reconnect=%d stop=%d\n",
            d.attempts.load(),d.associated.load(),d.gotIp.load(),d.disconnects.load(),d.disconnectReason.load(),
            d.ipTimeouts.load(),d.startCode.load(),d.reconnectCode.load(),d.stopCode.load());
        Serial.printf("H29 wss tcp=%u tls=%u ws=%u sessions=%u failures=%u stage=%s code=%d flags=%08lx\n",
            d.tcpOk.load(),d.tlsOk.load(),d.wsOk.load(),d.sessions.load(),d.wssFailures.load(),
            koko::radio::stageName(d.stage.load(std::memory_order_acquire)),d.code.load(),
            static_cast<unsigned long>(d.verifyFlags.load()));
    }
    delay(5);
}
