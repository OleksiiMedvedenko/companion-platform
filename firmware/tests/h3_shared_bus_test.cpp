#include "../h3-review/SharedBusGate.hpp"
#include <cassert>
#include <type_traits>

using koko::h3::SharedBusGate;
static_assert(!std::is_copy_constructible_v<SharedBusGate::Lease>);
static_assert(!std::is_move_constructible_v<SharedBusGate::Lease>);

int main() {
    SharedBusGate bus;
    int display = 0, touch = 0, camera = 0;
    auto transfer = [&](int& count) {
        SharedBusGate::Lease lease(bus);
        if (!lease) return false;
        ++count;
        return true;
    };
    {
        SharedBusGate::Lease display_lease(bus);
        assert(display_lease);
        ++display;
        assert(!transfer(touch));
        assert(!transfer(camera));
    }
    assert(transfer(touch));
    {
        SharedBusGate::Lease camera_lease(bus);
        assert(camera_lease);
        ++camera;
        assert(!transfer(display));
        // Simulate an early exit from camera initialization.
    }
    assert(transfer(display));
    assert(display == 2 && touch == 1 && camera == 1);
    try {
        SharedBusGate::Lease lease(bus);
        assert(lease);
        throw 1;
    } catch (int) {}
    assert(transfer(camera));
}
