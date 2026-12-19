#include <Arduino.h>
#include <M5GFX.h>
#include <esp_timer.h>
#include "KoKoH1/src/StudioAnimation.hpp"
#include "KoKoH1/src/FaceState.hpp"
#include "device/DevicePump.hpp"
#include "NetworkWorker.hpp"

extern "C" bool koko_radio_startup_blocked();

namespace {
using namespace koko::device;
M5GFX display;
M5Canvas canvas(&display);
koko::studio::Animation animation;
koko::FaceState lcd(0);

Uuid device{},boot{};
std::uint32_t tapSeq=0;
bool ready=false;
std::uint64_t lastRender=0;
std::uint64_t now(){return static_cast<std::uint64_t>(esp_timer_get_time())/1000;}
void render(std::uint64_t stamp){
    canvas.fillSprite(koko::studio::rgb565(koko::studio::background));
    koko::studio::draw(animation.sampleFrame(stamp),[](double x,double y,double r,uint32_t color){
        canvas.fillCircle(static_cast<int>(std::lround(x)),static_cast<int>(std::lround(y)),
                          static_cast<int>(std::lround(r)),koko::studio::rgb565(color));
    });
    canvas.pushSprite(0,0);
    lastRender=now();
}
bool submit(koko::studio::Expression pose){
    if(!ready)return false;
    const auto stamp=now();
    if(pose==koko::studio::Expression::neutral)animation.cut(pose,stamp);
    else animation.change(pose,stamp);
    render(stamp);
    // M5GFX pushSprite submits the frame; no claim of optical feedback.
    return true;
}
}

// Review root only. No call from boot, serial or loop. The future local
// provisioner must be owned by the display thread and explicitly approved.
extern "C" bool koko_review_start(const koko::radio::Provision* p){
    if(!ready||!p||boot!=Uuid{})return false;
    device=p->deviceId;boot=p->bootId;
    if(!koko_network_worker_start(p)){device={};boot={};return false;}
    return true;
}

void setup(){
    Serial.begin(115200);
    if(!koko_radio_startup_blocked())return;
    m5gfx::detect_config_t cfg{};
    cfg.fixed_board=m5gfx::board_t::board_M5StackChan;
    display.setDetectConfig(cfg);
    if(!display.init()||display.getBoard()!=m5gfx::board_t::board_M5StackChan||
       display.width()!=320||display.height()!=240||!display.touch())return;
    canvas.setColorDepth(16);
    if(!canvas.createSprite(320,240))return;
    animation=koko::studio::Animation(now(),millis()^0x73a129b5u);
    lcd=koko::FaceState(millis());
    ready=true;
    render(now());
    Serial.println("H2.6 REVIEW ONLY; RADIO DISABLED; NEVER DEPLOY");
}
void loop(){
    if(!ready){delay(100);return;}
    m5gfx::touch_point_t point{};
    const auto pressed=display.getTouch(&point,1)!=0;
    Uuid event{};const Uuid* tap=nullptr;
    if(lcd.update(millis(),pressed)&&boot!=Uuid{}&&tapSeq!=UINT32_MAX){
        // Unique event identity per randomly provisioned boot; no behavior engine.
        event=boot;const auto seq=++tapSeq;
        for(unsigned i=0;i<4;++i)event[12+i]=static_cast<std::uint8_t>(seq>>(i*8));
        tap=&event;
    }
    static DevicePump pump(*koko_network_pipe());
    pump.step(now,submit,device,boot,ESP.getFreeHeap(),ESP.getFreePsram(),tap);
    const auto stamp=now();
    if(stamp-lastRender>=40)render(stamp);
    delay(5);
}
