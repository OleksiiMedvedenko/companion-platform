#include "../KoKoH1/src/StudioAnimation.hpp"
#include "studio_pose_fixtures.hpp"
#include <cassert>
#include <iostream>
using namespace koko::studio;
int main() {
    for(unsigned i=0;i<poses.size();++i) {
        unsigned count=0; std::uint32_t hash=2166136261u;
        auto emit=[&](int x,int y){++count;hash=(hash^static_cast<unsigned>(x))*16777619u;hash=(hash^static_cast<unsigned>(y))*16777619u;};
        matrixDots(transform(poses[i].left,101,100),emit);
        matrixDots(transform(poses[i].right,219,100),emit);
        matrixDots(transform(poses[i].mouth,160,159),emit);
        assert(count==fixtures[i].count && hash==fixtures[i].hash);
        std::cout<<"PASS React geometry expression "<<i<<" ("<<count<<" dots)\n";
    }
    assert(blinkOpenness(-1,200)==1 && std::abs(blinkOpenness(84,200)-.1)<1e-12 && blinkOpenness(200,200)==1);
    assert(gazeEnvelope(0,500)==0 && gazeEnvelope(220,500)==1 && gazeEnvelope(1100,500)==0);
    Animation a(0,99);a.change(Expression::happy,100);
    assert(a.poseAt(100).left[0].x==poses[0].left[0].x);
    assert(a.poseAt(460).left[0].x==poses[1].left[0].x);
    auto before=a.poseAt(250); a.change(Expression::neutral,250); assert(a.poseAt(250).left[0].x==before.left[0].x);
    for(unsigned t=250;t<100000;t+=40) {auto f=a.sampleFrame(t);assert(f.openness>=.1-1e-12&&f.openness<=1);assert(f.gaze.x>=-12&&f.gaze.x<=12&&f.gaze.y>=-6&&f.gaze.y<=6);}
    unsigned n=0;draw(a.sampleFrame(100000),[&](double x,double y,double r,std::uint32_t){assert(x>=0&&x<320&&y>=0&&y<240&&r>0);++n;});assert(n>0);
    std::cout<<"PASS animation envelopes, transition continuity, bounds and draw smoke\n";
}
