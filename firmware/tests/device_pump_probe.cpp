#include "../device/DevicePump.hpp"
#include "../KoKoH1/src/StudioAnimation.hpp"
#include <iostream>
#include <sstream>
#include <string>
using namespace koko::device;
using koko::studio::Expression;
int main(){
    DevicePipe pipe;
    DevicePump pump(pipe);
    GatewayDecoder decoder;
    Uuid d{},b{};
    bool shown=false;
    auto submit=[&](Expression pose){
        koko::studio::Animation animation(0,99);
        animation.cut(pose,0);
        unsigned dots=0;
        koko::studio::draw(animation.sampleFrame(0),[&](double,double,double,std::uint32_t){++dots;});
        shown=pose!=Expression::neutral;
        return dots>0;
    };
    for(std::string line;std::getline(std::cin,line);){
        std::istringstream input(line);
        std::string action;std::uint64_t now=0;
        input>>action>>now;
        if(action=="visible"){std::cout<<(shown?"1":"0")<<std::endl;continue;}
        bool ok=true;Uuid event{};const Uuid* tap=nullptr;
        if(action=="decode"){
            std::string json;std::getline(input,json);GatewayFrame frame;
            std::cout<<(decoder.read(json,frame)?"OK":"REJECT")<<std::endl;continue;
        }
        if(action=="start"){
            std::string dt,bt;input>>dt>>bt;
            ok=parseUuid(dt,d)&&parseUuid(bt,b)&&pipe.opened()!=0;
        }else if(action=="receive"){
            std::string json;std::getline(input,json);
            ok=pipe.receive(pipe.epoch(),now,json);
        }else if(action=="touch"){
            std::string id;input>>id;ok=parseUuid(id,event);tap=&event;
        }else if(action=="close")pipe.close(pipe.epoch());
        else if(action!="tick")return 2;
        if(ok)ok=pump.step([&]{return now;},submit,d,b,344656,8230096,tap);
        DevicePipe::Outgoing msg{};
        if(!ok)std::cout<<"REJECT";
        else if(pipe.outgoing(msg))std::cout<<msg.text();
        else std::cout<<"OK";
        std::cout<<std::endl;
    }
}
