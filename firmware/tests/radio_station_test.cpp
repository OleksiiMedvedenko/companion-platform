#include "../radio-review/RadioStation.hpp"
#include <cassert>
#include <iostream>

int main() {
    using koko::radio::validCredentials;
    const char* ssid = "01234567890123456789012345678901";
    const char* pw = "01234567890123456789012345678901234567890123456789012345678901234";
    assert(validCredentials(ssid, 32, pw, 63));
    assert(validCredentials("a", 1, "12345678", 8));
    assert(!validCredentials(ssid, 33, pw, 63));
    assert(!validCredentials(ssid, 0, pw, 63));
    assert(!validCredentials(ssid, 32, pw, 64));
    assert(!validCredentials(ssid, 32, pw, 7));
    assert(!validCredentials(nullptr, 1, pw, 8));
    assert(!validCredentials(ssid, 1, nullptr, 8));
    assert(!validCredentials("a\0b", 3, pw, 8));
    assert(!validCredentials(ssid, 1, "1234567\n", 8));
    std::cout << "PASS 10 credential bounds (no radio)\n";
}
