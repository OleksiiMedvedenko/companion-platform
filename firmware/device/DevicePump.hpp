#pragma once
#include "DeviceClient.hpp"
#include "DevicePipe.hpp"

namespace koko::device {
// Display-thread owner of the actual protocol client. All TLS/HTTP I/O belongs
// to the worker. Never waits for a socket. Render submit may draw synchronously.
class DevicePump {
public:
    explicit DevicePump(DevicePipe& pipe):pipe_(pipe){}
    std::uint64_t displayRemaining(std::uint64_t now) { return current_ && pipe_.epoch()==current_ ? client_.displayRemaining(now) : 0; }
    // Boot-trial review evidence is advisory and belongs to the current epoch.
    // It does not grant flash authority or substitute for host-side ACK checks.
    bool reviewReady() const {
        return current_!=0&&pipe_.epoch()==current_&&!needsClear_&&
            client_.leased()&&!client_.armed()&&client_.applied()&&touchQueued_;
    }
    template<class Clock,class Submit>
    bool step(Clock clock,Submit submit,Uuid device,Uuid boot,std::uint32_t heap,std::uint32_t psram,
              const Uuid* touch=nullptr) {
        const auto active=pipe_.epoch();
        if(needsClear_){
            pipe_.close(active);
            needsClear_=!client_.disconnect(submit);
            if(needsClear_)return false;
            return false;
        }
        if(active!=current_){
            if(!client_.disconnect(submit)){pipe_.close(active);current_=0;needsClear_=true;return false;}
            current_=active;touchQueued_=false;
            if(active){
                auto now=clock();heartbeatAt_=now;sentHeartbeat_=false;
                if(!client_.start(true,device,boot,now,out_)||!queue(now))return fail(submit);
            }
        }
        // Drain the bounded batch before submitting a queued pose: an already
        // received Stop/expiry in this batch invalidates it.
        for(unsigned i=0;i<DevicePipe::slots&&pipe_.incoming(in_);++i){
            if(!current_||in_.epoch!=current_)continue;
            const auto now=clock();
            if(pipe_.epoch()!=current_||!DevicePipe::fresh(now,in_.stamp)||
               !client_.receive(in_.text(),now,submit,out_)||!queue(clock()))return fail(submit);
        }
        if(!current_)return true;
        if(pipe_.epoch()!=current_)return fail(submit);
        const auto guardedSubmit=[&](studio::Expression pose){
            return (pose==studio::Expression::neutral||pipe_.epoch()==current_)&&submit(pose);
        };
        if(!client_.poll(clock,guardedSubmit,out_,!pipe_.incomingPending())||!queue(clock()))return fail(submit);
        auto now=clock();
        if(client_.heartbeatReady()&&(!sentHeartbeat_||now-heartbeatAt_>=1000)){
            if(!client_.heartbeat(now,now,heap,psram,out_)||!queue(now))return fail(submit);
            heartbeatAt_=now;sentHeartbeat_=true;
        }
        // Never replay offline touches. The caller supplies one fresh LCD event
        // ID for this iteration; no gesture semantics are assigned here.
        if(touch&&client_.welcomed()&&sentHeartbeat_){
            now=clock();
            if(!client_.touch(now,*touch,now,out_)||!queue(now))return fail(submit);
            if(client_.leased()&&client_.armed())touchQueued_=true;
        }
        if(pipe_.epoch()!=current_)return fail(submit);
        return true;
    }
private:
    bool queue(std::uint64_t now){return pipe_.enqueue(current_,now,out_);}
    template<class Submit> bool fail(Submit submit){
        pipe_.close(current_);
        needsClear_=!client_.disconnect(submit);
        current_=0;
        return false;
    }
    DevicePipe& pipe_;
    DeviceClient client_;
    DevicePipe::Incoming in_{};
    WireOutput out_{};
    std::uint32_t current_=0;
    std::uint64_t heartbeatAt_=0;
    bool sentHeartbeat_=false,needsClear_=false,touchQueued_=false;
};
}
