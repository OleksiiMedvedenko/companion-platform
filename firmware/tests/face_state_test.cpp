#include "../KoKoH1/src/FaceState.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

using koko::FaceState;

void check(bool value, const char* message) {
    if (!value) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

int main() {
    {
        FaceState s(0);
        check(!s.frame().happy && !s.frame().blinking, "neutral boot");
        std::cout << "PASS neutral boot\n";
    }
    {
        FaceState s(0);
        check(!s.update(10, true) && !s.update(20, false), "short spike rejected");
        check(!s.update(50, false) && !s.frame().happy, "spike not queued");
        std::cout << "PASS debounce\n";
    }
    {
        FaceState s(0);
        check(!s.update(10, true), "press starts debounce");
        check(s.update(40, true) && s.frame().happy, "admitted press");
        check(!s.update(1539, true) && s.frame().happy, "happy duration");
        check(!s.update(1540, true) && !s.frame().happy, "happy expires");
        check(!s.update(5000, true) && !s.frame().happy, "held contact not replayed");
        std::cout << "PASS press, expiry, no held replay\n";
    }
    {
        FaceState s(0);
        s.update(10, true); check(s.update(40, true), "first press");
        s.update(100, false); s.update(130, false);
        s.update(200, true); check(!s.update(230, true), "cooldown rejects second press");
        check(!s.update(2040, true), "no cooldown replay");
        s.update(2050, false); s.update(2080, false);
        s.update(2090, true); check(s.update(2120, true), "fresh press admitted");
        std::cout << "PASS cooldown and new press\n";
    }
    {
        FaceState s(0);
        s.update(3999, false); check(!s.frame().blinking, "before blink");
        s.update(4000, false); check(s.frame().blinking, "blink starts");
        s.update(4159, false); check(s.frame().blinking, "blink duration");
        s.update(4160, false); check(!s.frame().blinking, "blink ends");
        s.update(8160, false); check(s.frame().blinking, "next blink");
        std::cout << "PASS blink timing\n";
    }
    {
        const auto start = std::numeric_limits<std::uint32_t>::max() - 15;
        FaceState s(start);
        s.update(start, true);
        check(s.update(start + 30u, true) && s.frame().happy, "press across wrap");
        s.update(start + 1530u, false); check(!s.frame().happy, "expiry across wrap");
        s.update(start + 4000u, false); check(s.frame().blinking, "blink across wrap");
        std::cout << "PASS uint32 clock wrap\n";
    }
    {
        FaceState s(0);
        s.update(100000, false); check(s.frame().blinking, "late tick starts one blink");
        s.update(100160, false); check(!s.frame().blinking, "no backlog");
        std::cout << "PASS late tick without replay\n";
    }
}
