#include "../h3-review/DisplayAccess.hpp"
#include <cassert>

using namespace koko::h3;
struct FakeDisplay {
    int calls = 0;
    bool ok = true, pressed = true;
    bool begin() { ++calls; return ok; }
    bool touch() { ++calls; return pressed; }
    bool present() { ++calls; return ok; }
};

int main() {
    SharedBusGate bus;
    FakeDisplay adapter;
    DisplayAccess<FakeDisplay> display(adapter, bus);
    bool pressed = true;
    {
        SharedBusGate::Lease camera(bus);
        assert(camera);
        assert(display.begin() == DisplayResult::busy);
        assert(display.touch(pressed) == DisplayResult::busy && !pressed);
        assert(display.present() == DisplayResult::busy && adapter.calls == 0);
    }
    assert(display.begin() == DisplayResult::ok);
    assert(display.touch(pressed) == DisplayResult::ok && pressed);
    assert(display.present() == DisplayResult::ok);
    adapter.ok = false;
    assert(display.present() == DisplayResult::failed);
    assert(display.begin() == DisplayResult::failed);
    assert(adapter.calls == 5);
}
