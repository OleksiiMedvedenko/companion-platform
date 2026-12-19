#include "../KoKoH1/src/BootCheck.hpp"
#include "../KoKoH1/src/FaceState.hpp"
#include <cassert>
#include <iostream>
using Check = koko::h1::BootCheck;
using State = Check::State;
struct TestCheck : Check {
    State observe(std::uint64_t t, bool admitted, bool pressed, bool ok) {
        touch(admitted, pressed, pressed);
        return Check::observe(t, ok);
    }
};
int main() {
    for (unsigned mask = 0; mask < 7; ++mask) {
        TestCheck c;
        c.begin(mask & 1, mask & 2, mask & 4);
        c.begin(true,true,true);
        assert(c.observe(40,false,false,true) == State::blocked);
    }
    TestCheck c;
    c.begin(true,true,true);
    for (int i=1;i<=249;++i)
        assert(c.observe(40*i,i==5,i>=5 && i<=10,true)==State::observing);
    assert(c.observe(10000,false,false,true)==State::readyForReview);
    assert(c.observe(10040,false,false,false)==State::blocked);
    assert(c.observe(10080,false,false,true)==State::blocked);
    for (int mode=0;mode<3;++mode) {
        TestCheck t;
        t.begin(true,true,true);
        for(int i=1;i<=300;++i)
            assert(t.observe(i*40,mode!=0 && i==5,mode==1 || (mode==2 && i>=5),true)==State::observing);
    }
    TestCheck slow;
    slow.begin(true,true,true);
    for(int i=1;i<=10;++i)
        assert(slow.observe(i*1000,i==2,i==2,true)==State::observing);
    assert(slow.observe(11001,false,false,true)==State::blocked);
    TestCheck clock;
    clock.begin(true,true,true);
    clock.observe(80,false,false,true);
    assert(clock.observe(79,false,false,true)==State::blocked);
    // Admission at 90 ms, raw release at 100 ms, next frame at 120 ms.
    for (int mode=0;mode<4;++mode) {
        Check gate;
        gate.begin(true,true,true);
        koko::FaceState face(0);
        State last = State::observing;
        bool reacted = false;
        for (unsigned ms=0;ms<=10000;ms+=10) {
            bool raw = ms>=60 && ms<100;
            if (mode==1) raw = ms>=60 && ms!=100;
            if (mode==2) raw = ms<100;
            if (mode==3) raw = ms>=60 && ms<80;
            const bool admitted = face.update(ms,raw);
            reacted |= admitted;
            gate.touch(admitted,raw,face.stablePressed());
            if (ms && ms%40==0) last=gate.observe(ms,true);
        }
        assert(reacted == (mode!=3));
        assert(last == (mode==0 ? State::readyForReview : State::observing));
    }
    std::cout << "PASS between-frame release, bounce, held at boot, short noise\n";
    std::cout << "PASS dry-run admission, time, resource loss, touch, frame count and stalls\n";
}
