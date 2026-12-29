#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace koko::studio {
struct Point { double x, y; };
using Contour = std::array<Point, 13>;
struct Pose { Contour left, right, mouth; };
enum class Expression : unsigned { neutral, happy, affection, sad, angry, sleepy, surprised, curious, shy, wink, skeptical, thinking, crying, offended };
inline constexpr int width = 320, height = 240, pitch = 6;
inline constexpr double radius = 2.25;
inline constexpr std::uint32_t background = 0x050911, defaultColor = 0x63D9FF, pink = 0xff99c6;
inline double clamp(double t, double lo=0, double hi=1) { return std::clamp(t,lo,hi); }
inline double ease(double t) { t=clamp(t); return t*t*(3-2*t); }
inline double lerp(double a,double b,double t) { return a+(b-a)*t; }
inline Contour transform(Contour c,double x,double y,double sx=1,double sy=1) {
    for(auto& p:c) p={x+p.x*sx,y+p.y*sy};
    return c;
}
inline Contour blend(Contour a,const Contour& b,double t) {
    t=clamp(t);
    for(unsigned i=0;i<a.size();++i) a[i]={lerp(a[i].x,b[i].x,t),lerp(a[i].y,b[i].y,t)};
    return a;
}
inline Pose blend(const Pose& a,const Pose& b,double t) {return {blend(a.left,b.left,t),blend(a.right,b.right,t),blend(a.mouth,b.mouth,t)};}
using Polygon=std::array<Point,33>;
inline Polygon sample(const Contour& c) {
    Polygon p{}; p[0]=c[0]; unsigned n=1;
    for(unsigned i=1;i<c.size();i+=3) {
        const auto a=c[i-1],b=c[i],d=c[i+2],cc=c[i+1];
        for(unsigned j=1;j<=8;++j) {
            const double t=j/8.0,u=1-t;
            p[n++]={u*u*u*a.x+3*u*u*t*b.x+3*u*t*t*cc.x+t*t*t*d.x,
                    u*u*u*a.y+3*u*u*t*b.y+3*u*t*t*cc.y+t*t*t*d.y};
        }
    } return p;
}
inline bool contains(const Polygon& p,double x,double y) {
    bool inside=false;
    for(unsigned i=0,j=static_cast<unsigned>(p.size())-1;i<p.size();j=i++) {
        const auto a=p[i],b=p[j];
        if ((a.y>y)!=(b.y>y) && x<(b.x-a.x)*(y-a.y)/(b.y-a.y)+a.x) inside=!inside;
    } return inside;
}
template<class Emit> void matrixDots(const Contour& c,Emit emit) {
    const auto p=sample(c);
    double minx=p[0].x,maxx=minx,miny=p[0].y,maxy=miny;
    for(auto a:p) {minx=std::min(minx,a.x); maxx=std::max(maxx,a.x); miny=std::min(miny,a.y); maxy=std::max(maxy,a.y);}
    auto start=[](double v){return static_cast<int>(std::ceil((std::max(0.,v)-3)/6)*6+3);};
    for(int y=start(miny);y<=std::min(237.,maxy);y+=pitch)
        for(int x=start(minx);x<=std::min(317.,maxx);x+=pitch)
            if(contains(p,x,y)) emit(x,y);
}
inline std::uint32_t tint(std::uint32_t a,std::uint32_t b,double t) {
    std::uint32_t out=0;
    for(int s:{16,8,0}) out|=static_cast<std::uint32_t>(std::lround(lerp((a>>s)&255,(b>>s)&255,t)))<<s;
    return out;
}
inline std::uint32_t gradient(double y,std::uint32_t color=defaultColor) {
    const auto t=clamp((y-56)/123);
    return t<.48?tint(tint(color,0xffffff,.46),color,t/.48):tint(color,tint(color,0x2545b0,.32),(t-.48)/.52);
}
inline std::uint16_t rgb565(std::uint32_t rgb) { return static_cast<std::uint16_t>(((rgb>>8)&0xf800)|((rgb>>5)&0x07e0)|((rgb>>3)&0x001f)); }
}
