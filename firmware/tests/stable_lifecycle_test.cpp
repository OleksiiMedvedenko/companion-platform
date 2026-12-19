#include "../h2-stable/StableLifecycle.hpp"
#include <cassert>
#include <iostream>
using koko::stable::Lifecycle;
using A=Lifecycle::Action;
using S=Lifecycle::State;

void open(Lifecycle& life,std::uint64_t base){
    assert(life.sample(base,false,false)==A::none);
    assert(life.sample(base+30,true,true)==A::none);
    assert(life.sample(base+2030,true,true)==A::none);
    assert(life.sample(base+2060,false,false)==A::openWindow);
    assert(life.state()==S::window);
}
int main(){
    {
        Lifecycle life;life.begin(true,0);
        assert(life.sample(100,true,true)==A::none);
        assert(life.sample(5000,true,true)==A::none);
        assert(life.sample(5030,false,false)==A::none); // held boot cannot pair
        assert(life.sample(5100,true,true)==A::none);
        assert(life.sample(5200,false,false)==A::offlineTap);
        open(life,6000);assert(life.provisioned(8100));
        assert(life.sample(8200,true,true)==A::none);
        assert(life.sample(8300,false,false)==A::networkTap);
        assert(life.sample(8400,true,true)==A::none);
        assert(life.sample(10400,true,true)==A::localStop);
        assert(life.sample(10430,false,false)==A::none);
        assert(!life.provisioned(10500));assert(life.state()==S::stopped);
    }
    {
        Lifecycle life;life.begin(true,0);open(life,0);
        assert(!life.provisioned(32060));
        assert(life.sample(32060,false,false)==A::faultStop);
    }
    {
        Lifecycle life;life.begin(true,0);open(life,0);assert(life.provisioned(2100));
        assert(life.sample(599999,false,false)==A::none);
        assert(life.sample(600000,false,false)==A::faultStop);
        assert(!life.withinTrial(600000));
    }
    {
        Lifecycle life;life.begin(false,0);open(life,700000);assert(life.provisioned(702100));
        assert(life.sample(28800000,false,false)==A::none);
        assert(life.state()==S::running); // VALID boot has no trial timer
        assert(life.sample(28799999,false,false)==A::faultStop);
    }
    {
        Lifecycle life;life.begin(false,10);
        assert(life.sample(10,false,false)==A::none);
        assert(life.sample(20,true,true)==A::none);
        assert(life.sample(10000,false,false)==A::none); // excessive hold never grants
        open(life,11000);
        assert(life.sample(13200,true,true)==A::none);
        assert(life.sample(15201,false,false)==A::localStop); // release edge safe
    }
    {
        Lifecycle life;life.begin(false,0);open(life,0);
        assert(life.fail()==A::faultStop);assert(!life.provisioned(2100));
        assert(life.sample(2400,true,true)==A::none);
    }
    std::cout<<"PASS H29 lifecycle: fresh grant, short tap only, local Stop, expiry, VALID boot, no rearm\n";
}
