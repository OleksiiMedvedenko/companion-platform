#include "../KoKoH1/src/StudioEffects.hpp"
#include <cassert>
#include <iomanip>
#include <iostream>

using namespace koko::studio;
int main() {
    // Output deterministic overlay samples for the real Studio Canvas oracle.
    std::cout<<std::setprecision(15);
    constexpr double ages[]={0,.17,.4,.77,1.08,1.35,1.67,1.9,2.3,2.8,3.2,4.5};
    constexpr Point gazes[]={{0,0},{-12,6},{12,-6}};
    for(unsigned i=0;i<poses.size();++i)for(double age:ages)for(auto gaze:gazes) {
        Frame f{static_cast<Expression>(i),poses[i],gaze,1,0,age};
        std::cout<<"FRAME "<<i<<" "<<age<<" "<<gaze.x<<" "<<gaze.y<<"\n";
        const auto emit=[&](double x,double y,double r,std::uint32_t color){
            assert(x-r>=0&&x+r<width&&y-r>=0&&y+r<height&&r>0&&color<=0xffffff);
            std::cout<<x<<" "<<y<<" "<<r<<" "<<color<<"\n";
        };
        draw(f,emit);
        drawExpressionEffects(f,emit);
    }
    for(unsigned i=0;i<poses.size();++i) {
        Frame f{static_cast<Expression>(i),poses[i],{0,0},1,0,1.3};
        const auto start=fadeToNeutral(f,400),half=fadeToNeutral(f,200),end=fadeToNeutral(f,0);
        assert(start.effectOpacity==1&&half.effectOpacity==.5&&end.effectOpacity==0);
        for(unsigned j=0;j<f.pose.left.size();++j) {
            assert(std::abs(end.pose.left[j].x-poses[0].left[j].x)<1e-8);
            assert(std::abs(half.pose.left[j].y-(poses[0].left[j].y+f.pose.left[j].y)/2)<1e-8);
            assert(std::abs(end.pose.right[j].x-poses[0].right[j].x)<1e-8);
            assert(std::abs(end.pose.mouth[j].y-poses[0].mouth[j].y)<1e-8);
        }
        unsigned extra=0;
        drawExpressionEffects(end,[&](double,double,double,std::uint32_t){++extra;});
        assert(extra==0);
    }
    Animation animation(0,123);
    for(unsigned i=0;i<poses.size();++i) {
        animation.change(static_cast<Expression>(i),100);
        animation.cut(Expression::neutral,200);
        unsigned extra=0;
        drawExpressionEffects(animation.sampleFrame(201),[&](double,double,double,std::uint32_t){++extra;});
        assert(extra==0);
    }
}
