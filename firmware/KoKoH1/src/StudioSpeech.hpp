#pragma once
#include "StudioEffects.hpp"

// A mouth that talks and the soft style, ported from speechModel.ts, voiceMotion.ts and
// faceRenderer.ts. The caller owns the large buffers: neither the stack of the main loop nor
// the internal memory, which the camera needs, has room for them.
namespace koko::studio {
struct Mouth { double openness=0,spread=.65,bubble=0; }; // bubble: how much of the speech bubble is out, 0 to 1

// The robot does not hear the voice of the PC. It moves its mouth as if it read letters:
// words of a few letters with vowels between them, short gaps, and sometimes a breath.
class Speech {
public:
    static constexpr double letterMs=72;
    // random() returns 0 up to but not including 1.
    template<class Random> const Mouth& step(double now,bool talking,Random random) {
        const double dt=clamp(now-last_,0,100);
        last_=now;
        if(!talking) letters_=0,gap_=0,due_=now,target_=0;
        else if(now>=due_) {
            due_=now+letterMs;
            if(gap_>0) {--gap_;target_=0;}
            else if(letters_<=0) {
                letters_=2+static_cast<int>(random()*7);
                gap_=random()<.12?3+static_cast<int>(random()*3):0;
                target_=0;
            } else {
                --letters_;
                vowel_=!vowel_||random()<.15;
                const bool round=vowel_&&random()<.35;
                target_=vowel_?.62+random()*.2:.2+random()*.16;
                spread_=round?.22:vowel_?.85:.62;
            }
        }
        mouth_.openness=lerp(mouth_.openness,target_,1-std::exp(-dt/(target_>mouth_.openness?42:75)));
        mouth_.spread=lerp(mouth_.spread,spread_,1-std::exp(-dt/65));
        mouth_.bubble=clamp(mouth_.bubble+(talking?dt/260:-dt/180));
        if(!talking&&mouth_.openness<.075) mouth_={0,.65,mouth_.bubble};
        return mouth_;
    }
private:
    Mouth mouth_{};
    double last_=0,due_=0,target_=0,spread_=.65;
    int letters_=0,gap_=0;
    bool vowel_=false;
};

inline double speechBend(const Contour& mouth) {
    return clamp(((mouth[3].y+mouth[9].y)/2-mouth[0].y-6)/5.5,-1,1)*3;
}
inline Contour speechOval(double x,double y,double rx,double ry,double smile,double sx,double sy) {
    Contour c{{{-rx,-smile},{-rx,-ry*.72},{-rx*.58,-ry},{0,-ry},{rx*.58,-ry},{rx,-ry*.72},{rx,-smile},
               {rx,ry*.72},{rx*.58,ry},{0,ry},{-rx*.58,ry},{-rx,ry*.72},{-rx,-smile}}};
    return transform(c,x,y,sx,sy);
}
struct SpeechShape { Contour outer,inner; };
// The open mouth, growing out of the resting one. False: the mouth is as good as closed.
inline bool speechShape(const Mouth& m,const Contour& resting,double x,double y,double thickness,SpeechShape& out) {
    if(m.openness<.075) return false;
    const double level=clamp(m.openness),spread=clamp(m.spread);
    const double rx=lerp(14,27,spread)*(.9+level*.1),ry=6+lerp(17,7,spread)*level,smile=speechBend(resting);
    const double opening=ease((m.openness-.075)/.28),grown=std::max(.01,opening);
    out.outer=speechOval(x,y,rx,ry,smile,1,1);
    for(unsigned i=0;i<out.outer.size();++i)
        out.outer[i]={lerp(x+resting[i].x,out.outer[i].x,opening),lerp(y+resting[i].y,out.outer[i].y,opening)};
    out.inner=speechOval(x,y,rx,ry,smile,std::max(.1,(rx-thickness)/rx)*grown,std::max(.1,(ry-thickness)/ry)*grown);
    return true;
}

struct FaceBuffers {
    Polygon edges[2]{},cavity{};
    std::array<float,width> cover{};
    SpeechShape open{};
};
// Fills a shape, optionally with a hole, with smooth edges. span(x,y,width,color) is one row of pixels.
template<class Color,class Span>
void fillSmooth(FaceBuffers& buffers,const Contour& shape,const Contour* hole,Color color,Span span) {
    auto& edges=buffers.edges;
    auto& cover=buffers.cover;
    const unsigned parts=hole?2:1;
    edges[0]=sample(shape);
    if(hole) edges[1]=sample(*hole);
    double top=height,bottom=0;
    for(const auto& p:edges[0]) {top=std::min(top,p.y);bottom=std::max(bottom,p.y);}
    const int last=std::min(height-1,static_cast<int>(std::ceil(bottom)));
    for(int y=std::max(0,static_cast<int>(std::floor(top)));y<=last;++y) {
        int left=width,right=-1;
        for(const float at:{.25f,.75f}) {
            const float row=y+at;
            std::array<float,16> cross;
            unsigned n=0;
            for(unsigned part=0;part<parts;++part)
                for(unsigned i=0,j=static_cast<unsigned>(edges[part].size())-1;i<edges[part].size();j=i++) {
                    const auto a=edges[part][i],b=edges[part][j];
                    if((a.y>row)!=(b.y>row)&&n<cross.size())
                        cross[n++]=static_cast<float>((b.x-a.x)*(row-a.y)/(b.y-a.y)+a.x);
                }
            std::sort(cross.begin(),cross.begin()+n);
            for(unsigned i=0;i+1<n;i+=2) {
                const float from=std::max(0.f,cross[i]),to=std::min(static_cast<float>(width),cross[i+1]);
                if(to<=from) continue;
                const int first=static_cast<int>(from),end=std::min(width-1,static_cast<int>(to));
                for(;left>first;) if(right<0) {left=right=first;cover[first]=0;} else cover[--left]=0;
                for(;right<end;) if(right<0) {left=right=first;cover[first]=0;} else cover[++right]=0;
                for(int x=first;x<=end;++x) cover[x]+=.5f*(std::min(to,x+1.f)-std::max(from,static_cast<float>(x)));
            }
        }
        if(right<0) continue;
        const auto rgb=color(y);
        for(int x=left;x<=right;) {
            int next=x+1;
            if(cover[x]>=.97f) {
                while(next<=right&&cover[next]>=.97f) ++next;
                span(x,y,next-x,rgb);
            } else if(cover[x]>.03f) span(x,y,1,tint(background,rgb,cover[x]));
            x=next;
        }
    }
}

inline constexpr Contour softHeart{{{0,12},{-6,6},{-19,-1},{-14,-10},{-11,-16},{-3,-15},{0,-8},{3,-15},{11,-16},{14,-10},{19,-1},{6,6},{0,12}}};
inline constexpr Contour softCheek{{{-13,0},{-13,-4},{-7,-6},{0,-6},{7,-6},{13,-4},{13,0},{13,4},{7,6},{0,6},{-7,6},{-13,4},{-13,0}}};

inline constexpr Contour bubbleShape{{{-21,0},{-21,-9},{-17,-12},{0,-12},{17,-12},{21,-9},{21,0},{21,9},{17,12},{0,12},{-17,12},{-21,9},{-21,0}}};
inline constexpr Contour bubbleTail{{{-29,8},{-25,7},{-21,3},{-20,-3},{-16,-3},{-13,-3},{-12,0},{-12,4},{-12,8},{-12,10},{-20,10},{-25,10},{-29,8}}};
// Small and quiet beside the mouth: it pops out of the corner, floats a little, and its three
// dots hop one after another, higher when the mouth is wide open.
template<class Emit,class Span>
void drawBubble(FaceBuffers& buffers,const Frame& f,const Mouth& mouth,double mx,double my,Emit emit,Span span) {
    if(mouth.bubble<=.02) return;
    const double t=mouth.bubble,pop=t<1?ease(t)*(1+.35*std::sin(t*3.14159265358979323846)):1;
    const double x=mx+34+26*pop,y=my+3-3*pop+std::sin(f.age*2.1)*1.2;
    const auto shade=[&](int){return tint(background,f.color,.34);};
    fillSmooth(buffers,transform(bubbleTail,x,y,pop,pop),nullptr,shade,span);
    fillSmooth(buffers,transform(bubbleShape,x,y,pop,pop),nullptr,shade,span);
    if(t<.6) return;
    for(int i=0;i<3;++i) {
        const double hop=std::max(0.,std::sin(f.age*7.5-i*1.05));
        emit(x+(i-1)*11.,y+1.5-hop*(2+3*mouth.openness),2.1+hop*.7,tint(f.color,0xffffff,.35+.5*hop));
    }
}

// The face while talking or in the soft style. Otherwise draw() and drawExpressionEffects() do it.
template<class Emit,class Span>
void drawFace(FaceBuffers& buffers,const Frame& f,const Mouth& mouth,bool talking,bool soft,Emit emit,Span span) {
    auto& open=buffers.open;
    const bool blush=f.expression==Expression::happy||f.expression==Expression::affection||f.expression==Expression::shy;
    const bool bouncy=!talking&&(f.expression==Expression::happy||f.expression==Expression::affection||f.expression==Expression::surprised);
    const double settle=1+f.breath*.022,bounce=bouncy?std::sin(f.age*20)*std::exp(-f.age*5)*4:0;
    const double y=100+f.gaze.y+f.breath*1.3-bounce,lids=soft?std::max(.06,f.openness):std::max(.19,f.openness);
    const auto shade=[&](double at){return gradient(at,f.color);};
    const auto fill=[&](const Contour& c){
        if(soft) fillSmooth(buffers,c,nullptr,shade,span);
        else matrixDots(c,[&](int x,int yy){emit(x,yy,radius,shade(yy));});
    };
    fill(transform(f.pose.left,101+f.gaze.x,y,settle,lids*settle));
    fill(transform(f.pose.right,219+f.gaze.x,y,settle,lids*settle));
    const double mx=160+f.gaze.x*.4,my=159+f.gaze.y*.55+f.breath*.7-bounce*.4;
    if(talking&&speechShape(mouth,f.pose.mouth,mx,my,soft?5:7,open)) {
        if(soft) fillSmooth(buffers,open.outer,&open.inner,shade,span);
        else {
            auto& cavity=buffers.cavity;
            cavity=sample(open.inner);
            matrixDots(open.outer,[&](int x,int yy){if(!contains(cavity,x,yy)) emit(x,yy,radius,shade(yy));});
        }
    } else fill(transform(f.pose.mouth,mx,my,1+f.breath*.025,1));
    drawBubble(buffers,f,mouth,mx,my,emit,span);
    if(talking) return;
    if(blush) for(double cx:{71.,249.})
        fillSmooth(buffers,transform(softCheek,cx+f.gaze.x*.4,136+f.gaze.y),nullptr,[&](int){return tint(background,pink,.45*f.effectOpacity);},span);
    if(f.expression!=Expression::affection) {drawExpressionEffects(f,emit);return;}
    if(f.effectOpacity<=0) return;
    for(const auto& h:effects::hearts) {
        const auto at=effects::sampleHeart(h,f.age);
        const auto rgb=tint(background,pink,at.opacity*f.effectOpacity);
        fillSmooth(buffers,transform(softHeart,at.x,at.y,at.size/16,at.size/16),nullptr,[&](int){return rgb;},span);
    }
}
}
