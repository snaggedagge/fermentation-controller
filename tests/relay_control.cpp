// Run on a host with: c++ -std=c++11 tests/relay_control.cpp -o relay_test && ./relay_test
#include "../src/RelayControl.h"
#include <cassert>

using Mode = RelayControl::Mode;
using Event = RelayControl::Event;
constexpr uint32_t minute = 60000;

void checkCycle(Mode mode, float sign) {
    RelayControl r(20);
    const float start = 20 + sign * 0.5f;
    const float worse = 20 + sign * 0.75f;
    const Mode opposite = sign > 0 ? Mode::Heating : Mode::Cooling;

    r.update(10 * minute - 1, start, 20);
    assert(r.mode == Mode::Idle);
    r.update(10 * minute, start, 20);
    assert(r.mode == mode);
    r.update(23 * minute, 20 + sign * 0.25f, 20);
    assert(r.mode == mode);
    r.update(24 * minute, 20, 20);
    r.update(34 * minute - 1, 20 - sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(34 * minute, 20 - sign, 20);
    assert(r.mode == opposite);
    r.update(35 * minute, -999, 20);
    assert(r.mode == Mode::Idle);
    r.update(36 * minute, start, 20);
    assert(r.mode == Mode::Idle);
    const float target = 20 - sign;
    r.update(36 * minute, start, target);
    assert(r.mode == mode); // Manual override of an existing pause.

    assert(r.update(66 * minute - 1, worse, target) == Event::None);
    assert(r.update(66 * minute, worse, target) == Event::Retry);
    assert(r.mode == Mode::Idle);
    r.update(76 * minute - 1, worse, target);
    assert(r.mode == Mode::Idle);
    r.update(76 * minute, worse, target);
    assert(r.mode == mode);
    assert(r.update(106 * minute, 20 + sign, target) == Event::Warning);
    assert(r.update(136 * minute, 20 + 2 * sign, target) == Event::None);
    assert(r.mode == mode);

    r.update(137 * minute, target, target);
    r.update(147 * minute, start, target);
    assert(r.update(177 * minute, worse, target) == Event::Retry);
    r.update(187 * minute, target, target);
    assert(r.mode == Mode::Idle); // No blind restart.
}

int main() {
    checkCycle(Mode::Cooling, 1);
    checkCycle(Mode::Heating, -1);

    RelayControl r(20);
    r.update(10 * minute, 20.5f, 20);
    r.update(11 * minute, 20.25f, 20);
    assert(r.update(40 * minute, 20.25f, 20) == Event::None);
    assert(r.update(70 * minute, 20.4375f, 20) == Event::None);
    assert(r.update(100 * minute, 20.25f, 20) == Event::None);
    assert(r.update(130 * minute, 20.5f, 20) == Event::Retry);
    r.update(135 * minute, 20, 20);
    r.update(140 * minute, 20, 20);
    assert(r.mode == Mode::Idle);

    uint32_t t = UINT32_MAX - 15 * minute;
    r.update(t, 20.5f, 20);
    assert(r.update(t += 30 * minute, 20.5f, 20) == Event::None);
    assert(r.update(t += 30 * minute, 20.25f, 20) == Event::None);
    assert(r.update(t += 30 * minute, 20.4375f, 20) == Event::None);
    assert(r.update(t += 30 * minute, 20.6875f, 20) == Event::Retry);
    assert(r.mode == Mode::Idle);
}
