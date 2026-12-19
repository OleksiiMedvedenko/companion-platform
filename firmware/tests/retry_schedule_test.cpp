#include "../radio-review/RetrySchedule.hpp"
#include <cassert>
#include <iostream>
using koko::radio::RetrySchedule;
int main(){
    RetrySchedule trial(false);
    for(auto wait:{0u,1000u,2000u,4000u}){
        assert(trial.available()&&trial.delayMs()==wait&&trial.next());trial.finished(true);
    }
    assert(!trial.available()&&!trial.next());
    RetrySchedule stable(true);
    for(auto wait:{0u,1000u,2000u,4000u,8000u,8000u}){
        assert(stable.available()&&stable.delayMs()==wait&&stable.next());stable.finished(false);
    }
    for(unsigned i=0;i<20;++i){assert(stable.next()&&stable.delayMs()==8000);stable.finished(false);}
    stable.finished(true);assert(stable.delayMs()==1000&&stable.next());
    stable.finished(false);assert(stable.delayMs()==2000&&stable.next());
    std::cout<<"PASS retry policy: four historical attempts; stable capped backoff and recovery reset\n";
}
