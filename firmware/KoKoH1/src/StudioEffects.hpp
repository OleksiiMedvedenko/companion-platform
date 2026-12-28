#pragma once
#include "StudioAnimation.hpp"

namespace koko::studio {
namespace effects {
// Original Studio pixel glyphs, coordinates and animation formulas.
// Opacity is blended toward the existing display background for RGB565.
template<std::size_t Rows,class Emit>
void bitmap(const char* const (&rows)[Rows],int cols,double x,double y,double p,
            std::uint32_t color,double opacity,Emit emit) {
    const auto rgb=tint(background,color,clamp(opacity));
    for(std::size_t i=0;i<Rows;++i)
        for(int j=0;j<cols;++j)
            if(rows[i][j]=='1')
                emit(x+(j-(cols-1)/2.)*p,y+(i-(Rows-1)/2.)*p,p*.37,rgb);
}
inline constexpr const char* heart[]={"0110110","1111111","1111111","0111110","0011100","0001000"};
inline constexpr const char* tear[]={"00100","00100","01110","01110","11111","11111","01110"};
inline constexpr const char* bang[]={"11","11","11","11","00","11"};
inline constexpr const char* z[]={"11111","00010","00100","01000","11111"};
inline constexpr const char* anger[]={"0100010","0110110","0000000","1100011","0100010","1000001"};
inline constexpr double pi=3.14159265358979323846;
inline constexpr double hearts[][4]={{48,47,12,0},{160,37,10,.45},{270,47,16,.95}};
struct HeartFrame {double x,y,size,opacity;};
inline HeartFrame sampleHeart(const double (&h)[4],double age) {
    const double p=std::fmod(std::max(0.,age)+h[3],2.3)/2.3;
    return {h[0]+std::sin(p*4+h[3])*4,h[1]-p*19,h[2]*(.88+std::sin(p*pi)*.19),std::min({1.,p*6+.2,(1-p)*5})};
}
struct TearFrame {
    double x,y,size,opacity,ripple;
};
inline TearFrame sampleTear(double age,Point gaze) {
    const double t=std::fmod(std::max(0.,age),3.2);
    const double x=243+gaze.x*.6,y=137+gaze.y;
    if(t<.65) {
        const double growth=ease(t/.65);
        return {x,y,2+growth*5,growth,-1};
    }
    if(t<1.65) {
        const double fall=t-.65;
        return {x+fall*3,y+(220-y-5)*fall*fall,7-fall*2,1,-1};
    }
    const double ripple=clamp((t-1.65)/1.1);
    return {x+3,220,0,0,ripple<1?ripple:-1};
}
template<class Emit> void drawRipple(double x,double y,double progress,std::uint32_t color,Emit emit) {
    for(int i=0;i<3;++i) {
        const double p=(progress-i*.15)/(1-i*.15);
        if(p<0||p>=1)continue;
        const double r=5+p*30,pitch=3.5;
        const auto rgb=tint(background,color,(1-p)*.82);
        std::array<Point,20> points{};
        unsigned count=0;
        for(int j=0;j<20;++j) {
            const double a=j*pi/10;
            const Point q{std::round((x+std::cos(a)*r)/pitch)*pitch,
                          std::round((y+std::sin(a)*r*.26)/pitch)*pitch};
            bool duplicate=false;
            for(unsigned k=0;k<count;++k) if(points[k].x==q.x&&points[k].y==q.y)duplicate=true;
            if(!duplicate) {points[count++]=q;emit(q.x,q.y,1.1,rgb);}
        }
    }
}
} // namespace effects

// The base renderer already draws blush for happy/affection/shy. These overlays
// are derived solely from the current admitted expression and its age. A cut
// to neutral immediately removes them; no independent timer or output queue.
template<class Emit> void drawExpressionEffects(const Frame& f,Emit output) {
    if(f.effectOpacity<=0)return;
    const auto emit=[&](double x,double y,double radius,std::uint32_t color){
        output(x,y,radius,tint(background,color,f.effectOpacity));
    };
    using namespace effects;
    const double time=std::max(0.,f.age),pulse=std::sin(time*5);
    switch(f.expression) {
    case Expression::affection: {
        for(const auto& item:hearts) {
            const auto h=sampleHeart(item,time);
            bitmap(heart,7,h.x,h.y,std::max(3.5,h.size/3.5),pink,h.opacity,emit);
        }
        break;
    }
    case Expression::sad: {
        if(!f.tear)break; // only a little sad
        const auto t=sampleTear(time,f.gaze);
        const auto water=tint(f.color,0xc6efff,.35);
        if(t.size>0)bitmap(tear,5,t.x,t.y,std::max(2.,t.size/3),water,t.opacity,emit);
        if(t.ripple>=0)drawRipple(t.x,t.y,t.ripple,water,emit);
        break;
    }
    case Expression::angry:
        bitmap(anger,7,277,36,4*(1+pulse*.10),0xff6178,1,emit);
        break;
    case Expression::surprised: {
        const double alpha=.72+.28*(pulse+1)/2;
        bitmap(bang,2,270,40-pulse*2,std::max(3.,(25+pulse*2)/6),0xffd68c,alpha,emit);
        bitmap(bang,2,289,33+pulse*2,3,0xffd68c,alpha,emit);
        break;
    }
    case Expression::sleepy:
        for(double offset:{0.,.35,.7}) {
            const double p=std::fmod(time/3+offset,1.);
            bitmap(z,5,226+p*64,55-p*35,std::max(3.,(10+p*13)/5),
                   tint(f.color,0xffffff,.22),.16+.84*std::sin(p*pi),emit);
        }
        break;
    case Expression::thinking:
        for(int i=0;i<3;++i)
            emit(145+i*15,34,2.25,tint(background,f.color,.25+.75*(.5+.5*std::sin(time*5-i*1.6))));
        break;
    default:break;
    }
}
} // namespace koko::studio
