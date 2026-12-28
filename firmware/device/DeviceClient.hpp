#pragma once
#include "DeviceWire.hpp"

namespace koko::device {
// Single-owner adapter between strict JSON and the typed session gate. Transport
// must authenticate TLS/HTTP before start(), serialize writes, call disconnect
// on send failure and poll regardless of network. submit(neutral) MUST hard-cut
// the old pose; submit returns true only after actual frame submission.
class DeviceClient {
public:
    std::uint64_t displayRemaining(std::uint64_t now) { return displayed_ ? window_.displayRemaining(now) : 0; }
    bool heartbeatReady() const { return window_.heartbeatReady(); }
    bool welcomed() const { return window_.welcomed(); }
    bool leased() const { return window_.leased(); }
    bool armed() const { return window_.armed(); }
    bool applied() const { return applied_; }
    // The look outlives the session. Talking ends with the arm, the generation and the session.
    const Look& look() const { return look_; }
    bool talking(std::uint64_t now) const { return now < talkUntil_; }
    studio::Expression talkPose() const { return talkPose_; }
    int mood() const { return mood_; }
    // The joystick, held right now. An order is worth steerMs.
    static constexpr std::uint64_t steerMs = 500;
    bool steering(std::uint64_t now) const { return now < steerUntil_; }
    int stickYaw() const { return stickYaw_; }
    int stickPitch() const { return stickPitch_; }
    // For an extension that admits its own frames into the same session.
    SessionWindow& window() { return window_; }
    const Uuid& session() const { return session_; }
    bool start(bool authenticated, Uuid device, Uuid boot, std::uint64_t now, WireOutput& out) {
        out.clear(); pending_ = applied_ = false; generation_ = 0; session_ = {};
        if (displayed_ || !window_.start(authenticated,device,boot,now) || !helloFrame(out,device,boot)) {
            window_.close(); return false;
        }
        return true;
    }
    bool heartbeat(std::uint64_t now, std::uint64_t uptime, std::uint32_t heap, std::uint32_t psram, WireOutput& out) {
        out.clear(); const auto seq = window_.heartbeat(now);
        if (!seq || !heartbeatFrame(out,session_,seq,uptime,heap,psram)) { window_.close(); return false; }
        return true;
    }
    bool touch(std::uint64_t now, Uuid event, std::uint64_t uptime, WireOutput& out) {
        out.clear();
        if (!touchFrame(out,session_,window_.outbound(now),event,uptime)) { window_.close(); return false; }
        return true;
    }
    template<class Submit> bool disconnect(Submit submit) {
        window_.close(); pending_ = applied_ = false; session_ = {}; talkUntil_ = steerUntil_ = 0;
        return clear(submit);
    }
    template<class Submit> bool receive(std::string_view text, std::uint64_t now, Submit submit, WireOutput& out) {
        out.clear(); GatewayFrame frame;
        if (!decoder_.read(text, frame)) return fail(submit);
        switch (frame.type) {
        case GatewayFrame::Type::welcome:
            if (!window_.welcome(frame.session,frame.device,frame.boot,frame.host,frame.seq,now)) return fail(submit);
            session_ = frame.session; break;
        case GatewayFrame::Type::echo:
            if (!window_.echo(frame.session,frame.seq,frame.anchor,now)) return fail(submit);
            break;
        case GatewayFrame::Type::control: {
            if (!window_.control(frame.session,frame.seq,frame.control,now)) return fail(submit);
            if (!frame.control.armed || frame.control.generation != generation_) {
                pending_ = false; talkUntil_ = steerUntil_ = 0;
                if (!clear(submit)) return fail(submit);
            }
            generation_ = frame.control.generation;
            if (!controlAck(out,window_.outbound(now),frame)) return fail(submit);
            break;
        }
        case GatewayFrame::Type::scene: {
            const auto& scene = frame.scene;
            if (!window_.scene(frame.session,frame.seq,scene.revision,now)) return fail(submit);
            look_ = scene.look;
            mood_ = scene.mood;
            const bool current = window_.armed() && scene.generation == window_.generation();
            talkUntil_ = current && scene.talking ? now + scene.holdMs : 0;
            stickYaw_ = scene.stickYaw; stickPitch_ = scene.stickPitch;
            steerUntil_ = current && (stickYaw_ || stickPitch_) ? now + steerMs : 0;
            talkPose_ = scene.pose;
            break;
        }
        case GatewayFrame::Type::reaction: {
            const auto result = window_.reaction(frame.session,frame.seq,frame.command,frame.correlation,
                frame.anchor,frame.remaining,frame.generation,frame.pose,now,frame.longExpression);
            if (result == OfferResult::closed) return fail(submit);
            if (result == OfferResult::accepted) { pendingFrame_ = frame; pending_ = true; break; }
            const auto ack = result == OfferResult::expired ? AckResult::expired : result == OfferResult::duplicate ? AckResult::duplicate : AckResult::rejected;
            if (!displayAck(out,window_.outbound(now),frame,ack)) return fail(submit);
            break;
        }
        }
        // Clear an expired display even during incoming traffic. No local reaction.
        if (displayed_ && !window_.visible(now) && !clear(submit)) return fail(submit);
        return true;
    }
    // Poll periodically, independent of socket receive. The clock callback may
    // advance while the real renderer submits, so re-check after submission.
    template<class Clock, class Submit> bool poll(Clock clock, Submit submit, WireOutput& out, bool allowSubmit=true) {
        out.clear(); const auto now = clock();
        if (!window_.tick(now)) return fail(submit);
        if (displayed_ && !window_.visible(now) && !clear(submit)) return fail(submit);
        if (!pending_ || !allowSubmit) return true;
        auto frame = pendingFrame_; pending_ = false;
        studio::Expression pose = studio::Expression::neutral;
        AckResult ack = AckResult::expired;
        if (window_.beginFrame(now,pose)) {
            // A failed/partial submission may have changed pixels: always try
            // to hard-cut neutral on failure, and never ACK it as applied.
            displayed_ = true;
            if (!submit(pose)) return fail(submit);
            if (window_.visible(clock())) ack = AckResult::applied;
            else if (!clear(submit)) return fail(submit);
        }
        if (!displayAck(out,window_.outbound(clock()),frame,ack)) return fail(submit);
        if (ack == AckResult::applied) applied_ = true;
        return true;
    }
private:
    template<class Submit> bool clear(Submit submit) {
        if (!displayed_) return true;
        if (!submit(studio::Expression::neutral)) return false;
        displayed_ = false; return true;
    }
    template<class Submit> bool fail(Submit submit) { disconnect(submit); return false; }
    GatewayDecoder decoder_;
    SessionWindow window_;
    Uuid session_{};
    GatewayFrame pendingFrame_{};
    Look look_{};
    studio::Expression talkPose_ = studio::Expression::neutral;
    std::uint64_t generation_ = 0, talkUntil_ = 0, steerUntil_ = 0;
    int mood_ = 50, stickYaw_ = 0, stickPitch_ = 0;
    bool pending_ = false, displayed_ = false, applied_ = false;
};
}
