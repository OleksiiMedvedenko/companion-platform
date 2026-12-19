#include "../KoKoH1/src/OtaReview.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace koko::h1;
int main() {
    Record a{1,{},2,0x4743989a}, b{2,{},1,0x55f63774};
    std::memset(a.label,255,20);
    std::memset(b.label,255,20);
    assert(classify(a,b,2,1,true)==Review::trial);
    assert(classify(a,b,2,1,false)==Review::blocked);
    assert(classify(a,b,2,2,true)==Review::blocked);
    assert(classify(a,b,1,1,true)==Review::blocked);
    for (unsigned i=0;i<512;i++) {
        Record x=a,y=b;
        auto* bytes=reinterpret_cast<unsigned char*>(i<256 ? &x : &y);
        bytes[(i%256)/8]^=1u<<(i%8);
        assert(classify(x,y,x.state,y.state,true)==Review::blocked);
    }
    for (unsigned state : {0u,3u,4u,0xffffffffu}) {
        b.state=state;
        assert(classify(a,b,2,state,true)==Review::blocked);
    }
    b.state=2;
    assert(classify(a,b,2,2,true)==Review::alreadyValid);
    std::cout<<"PASS OTA classification, SDK disagreement, fallback loss, 512 record bit flips\n";
}
