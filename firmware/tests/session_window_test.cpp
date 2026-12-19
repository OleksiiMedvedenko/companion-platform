#include "../device/SessionWindow.hpp"
#include <cassert>
#include <iostream>
using namespace koko::device;
using koko::studio::Expression;
Uuid id(unsigned number) { Uuid value{}; value[0] = number & 255; value[1] = (number >> 8) & 255; return value; }
const auto device = id(1), boot = id(2), host = id(3), session = id(4), corr = id(5);
void ready(SessionWindow& gate) {
    assert(gate.start(true, device, boot, 0));
    assert(gate.welcome(session, device, boot, host, 1, 10));
    assert(!gate.armed() && gate.muted());
    assert(gate.heartbeat(20) == 2);
    assert(gate.echo(session, 2, 2, 30));
    assert(gate.control(session, 3, {1, 0, true, false, true}, 40));
    assert(gate.outbound(40) == 3);
}
OfferResult offer(SessionWindow& gate, unsigned seq, unsigned command, std::uint64_t now = 50,
                  unsigned anchor = 2, unsigned remaining = 1890, unsigned generation = 0) {
    return gate.reaction(session, seq, id(command), corr, anchor, remaining, generation, Expression::affection, now);
}
int main() {
    SessionWindow gate;
    Expression pose = Expression::neutral;
    assert(!gate.start(false, device, boot, 0));
    ready(gate);
    assert(gate.outbound(41) == 4); // touch
    assert(offer(gate, 4, 6) == OfferResult::accepted);
    assert(!gate.visible(50));
    assert(gate.beginFrame(60, pose) && pose == Expression::affection);
    assert(gate.outbound(60) == 5); // actual adapter may ACK after submission
    assert(offer(gate, 5, 6, 61) == OfferResult::duplicate);
    assert(offer(gate, 6, 7, 62) == OfferResult::rejected); // active slot
    assert(gate.control(session, 7, {2, 1, false, true, true}, 63));
    assert(!gate.visible(63) && !gate.armed() && gate.muted());
    assert(offer(gate, 8, 8, 64) == OfferResult::rejected);
    gate.close();
    assert(!gate.visible(65));
    assert(gate.start(true, device, boot, 70));
    assert(!gate.welcome(session, device, boot, host, 1, 71)); // reused session
    assert(gate.start(true, device, boot, 80));
    assert(gate.welcome(id(9), device, boot, id(10), 1, 81));
    assert(!gate.armed() && gate.muted());
    assert(!gate.echo(session, 2, 2, 82)); // old session
    SessionWindow expired; ready(expired);
    assert(offer(expired, 4, 6, 1900) == OfferResult::expired);
    assert(offer(expired, 5, 7, 1901, 1) == OfferResult::rejected);
    assert(!expired.tick(6020)); // lease expiry
    SessionWindow late; ready(late);
    assert(late.heartbeat(2000) == 4);
    assert(!late.echo(session, 4, 4, 4000)); // response timeout equality
    SessionWindow gap; ready(gap);
    assert(offer(gap, 5, 6) == OfferResult::closed);
    SessionWindow noLease;
    assert(noLease.start(true, device, boot, 0));
    assert(noLease.welcome(session, device, boot, host, 1, 1));
    assert(!noLease.control(session, 2, {1, 0, true, false, true}, 2));
    SessionWindow invalid; ready(invalid);
    assert(!invalid.control(session, 4, {1, 0, true, false, false}, 50));
    SessionWindow regression; ready(regression);
    assert(!regression.tick(39));
    SessionWindow bounded; ready(bounded);
    assert(bounded.control(session, 4, {2, 0, false, true, true}, 50));
    for (unsigned i = 0; i < SessionWindow::commandLimit; ++i)
        assert(offer(bounded, 5+i, 100+i) == OfferResult::rejected);
    assert(offer(bounded, 5+SessionWindow::commandLimit, 500) == OfferResult::closed);
    std::cout << "PASS typed session: auth, fresh welcome, heartbeat, sequence, bounded IDs/slot, Stop, mute, TTL and reconnect\n";
}
