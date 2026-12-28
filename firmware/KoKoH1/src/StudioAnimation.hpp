#pragma once
#include "StudioPoses.hpp"
namespace koko::studio {
struct Frame {Expression expression; Pose pose; Point gaze; double openness,breath,age; double effectOpacity=1; std::uint32_t color=defaultColor; bool tear=true;};
inline Frame fadeToNeutral(Frame f,double remainingMs) {
    const double strength=ease(clamp(remainingMs/400.));
    f.pose=blend(poses[0],f.pose,strength);
    f.effectOpacity=strength;
    return f;
}
inline double blinkOpenness(double elapsed,double duration) {
    if(elapsed<0||elapsed>=duration) return 1;
    const auto t=elapsed/duration;
    return t<.42?lerp(1,.1,ease(t/.42)):lerp(.1,1,ease((t-.42)/.58));
}
inline double gazeEnvelope(double elapsed,double hold) {
    if(elapsed<0)return 0;
    if(elapsed<220)return ease(elapsed/220);
    if(elapsed<220+hold)return 1;
    return 1-ease((elapsed-220-hold)/380);
}
// Presentation only: does not select emotions or admit commands. Time is monotonic ms.
class Animation {
public:
    explicit Animation(double now=0,std::uint32_t seed=1):rng_(seed?seed:1),from_(poses[0]),changed_(now-400),effect_(now) {
        nextBlink_=now+delay(1800,6500); blinkDuration_=delay(170,240); doubleBlink_=random()<.18;
        nextGaze_=now+delay(1300,4200); gazeHold_=delay(450,1600); gazeTarget_=randomGaze(); phase_=random()*6.283185307179586;
    }
    Pose poseAt(double now)const{return blend(from_,poses[static_cast<unsigned>(expression_)],ease((now-changed_)/360));}
    void change(Expression e,double now) {
        if(e==expression_)return;
        from_=poseAt(now);expression_=e;changed_=effect_=now;
    }
    // A Stop or lease expiry must never blend the previous reaction back in.
    void cut(Expression e,double now) {
        expression_=e;from_=poses[static_cast<unsigned>(e)];changed_=effect_=now;
    }
    Frame sampleFrame(double now) {
        if(now>=nextBlink_+(doubleBlink_?blinkDuration_*2+95:blinkDuration_)) {
            nextBlink_=now+delay(1800,7400);blinkDuration_=delay(170,240);doubleBlink_=random()<.18;
        }
        auto elapsed=now-nextBlink_;
        if(doubleBlink_&&elapsed>=blinkDuration_+95) elapsed-=blinkDuration_+95;
        const auto openness=expression_==Expression::sleepy?1:blinkOpenness(elapsed,blinkDuration_);
        if(now>=nextGaze_+gazeHold_+600) {nextGaze_=now+delay(1800,7000);gazeHold_=delay(450,1600);gazeTarget_=randomGaze();}
        const auto amount=gazeEnvelope(now-nextGaze_,gazeHold_), seconds=now/1000;
        const double rest=expression_==Expression::sleepy?.25:1, thinking=expression_==Expression::thinking?-4:0;
        Point gaze{clamp((amount*gazeTarget_.x+std::sin(seconds*1.6+phase_)*1.4)*rest,-12,12),
                   clamp((amount*gazeTarget_.y+std::sin(seconds*1.12+phase_)*.8)*rest+thinking,-6,6)};
        return {expression_,poseAt(now),gaze,openness,std::sin(seconds*1.65+phase_),std::max(0.,(now-effect_)/1000)};
    }
private:
    double random(){rng_^=rng_<<13;rng_^=rng_>>17;rng_^=rng_<<5;return rng_/4294967296.;}
    double delay(double lo,double hi){return std::floor(lo+(hi-lo)*random()+.5);}
    Point randomGaze(){return {delay(-12,12),delay(-6,6)};}
    std::uint32_t rng_; Expression expression_=Expression::neutral; Pose from_;
    double changed_,effect_,nextBlink_,blinkDuration_,nextGaze_,gazeHold_,phase_;
    bool doubleBlink_;Point gazeTarget_;
};
// Canvas coordinate port, emitting display-independent circles. H1 supports only blush effects.
template<class Emit> void draw(const Frame& f,Emit emit) {
    const double settle=1+f.breath*.022;
    const bool bouncy=f.expression==Expression::happy||f.expression==Expression::affection||f.expression==Expression::surprised;
    const double bounce=bouncy?std::sin(f.age*20)*std::exp(-f.age*5)*4:0;
    const double y=100+f.gaze.y+f.breath*1.3-bounce,open=std::max(.19,f.openness);
    auto contour=[&](const Contour& c){matrixDots(c,[&](int x,int yy){emit(x,yy,radius,gradient(yy,f.color));});};
    contour(transform(f.pose.left,101+f.gaze.x,y,settle,open*settle));
    contour(transform(f.pose.right,219+f.gaze.x,y,settle,open*settle));
    contour(transform(f.pose.mouth,160+f.gaze.x*.4,159+f.gaze.y*.55+f.breath*.7-bounce*.4,1+f.breath*.025,1));
    if(f.expression==Expression::happy||f.expression==Expression::affection||f.expression==Expression::shy)
        for(double cx:{71.,249.}) for(int dy:{-2,2}) for(int dx:{-8,0,8}) emit(cx+f.gaze.x*.4+dx,136+f.gaze.y+dy,1.48,tint(background,pink,f.effectOpacity));
}
}
