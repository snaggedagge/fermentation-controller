#include "../src/RelayControl.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

using Mode = RelayControl::Mode;
using Event = RelayControl::Event;
constexpr uint32_t minute = 60000;

void startupAndHysteresis(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute - 1, 20 + sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(10 * minute, 20 + sign * 0.3f, 20);
    assert(r.mode == Mode::Idle);
    r.update(11 * minute, 20 + sign * 0.3125f, 20);
    assert(r.mode == mode);
    r.update(12 * minute, 20 + sign * 0.25f, 20);
    assert(r.mode == mode);
    r.update(13 * minute, 20 + sign * 0.2f, 20);
    assert(r.mode == Mode::Idle);
}

void sharedPauseStartsAtStop(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + sign, 20);
    r.update(35 * minute, 20 + sign, 20);
    assert(r.mode == mode);
    r.update(36 * minute, 20 - sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(37 * minute, 20 + sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(46 * minute - 1, 20 - sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(46 * minute, 20 - sign, 20);
    const Mode opposite = mode == Mode::Cooling ? Mode::Heating : Mode::Cooling;
    assert(r.mode == opposite);
}

void manualOverride(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + sign, 20);
    r.update(11 * minute, 20, 20);
    r.update(12 * minute, 20 + sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(13 * minute, 20, 20 - sign);
    assert(r.mode == mode);
    // A changed target that ends active operation starts a fresh rest.
    r.update(14 * minute, 20, 20 + sign);
    assert(r.mode == Mode::Idle);
    r.update(15 * minute, 20, 20 + sign);
    assert(r.mode == Mode::Idle);
}

void sensorFault(Mode mode, float sign) {
    for (float fault : {-999.0f, std::numeric_limits<float>::quiet_NaN()}) {
        RelayControl r(20);
        r.update(10 * minute, 20 + sign, 20);
        assert(r.update(40 * minute, fault, 20) == Event::None);
        assert(r.mode == Mode::Idle);
        r.update(41 * minute, 20 + sign, 20);
        assert(r.mode == Mode::Idle);
        r.update(50 * minute, 20 + sign, 20);
        assert(r.mode == mode);
    }
}

void watchdogThresholds(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + sign, 20);
    // Flat temperature, correct movement and too little drift are all normal.
    assert(r.update(40 * minute, 20 + sign, 20) == Event::None);
    assert(r.update(70 * minute, 20 + sign * 0.5f, 20) == Event::None);
    assert(r.update(100 * minute, 20 + sign * 0.6875f, 20) == Event::None);
    // Enough drift, but less than 0.5 degrees away from the target.
    assert(r.update(130 * minute, 20 + sign * 0.22f, 20) == Event::None);
    assert(r.update(160 * minute, 20 + sign * 0.48f, 20) == Event::None);
    assert(r.update(190 * minute, 20 + sign * 0.25f, 20) == Event::None);
    assert(r.mode == mode);
    // Both thresholds are inclusive, and the sample is renewed every window.
    assert(r.update(220 * minute, 20 + sign * 0.5f, 20) == Event::Retry);
    assert(r.mode == Mode::Idle);
}

void retryOnceThenWarn(Mode mode, float sign) {
    RelayControl r(20);
    const float start = 20 + sign * 0.5f;
    const float worse = 20 + sign * 0.75f;
    r.update(10 * minute, start, 20);
    assert(r.update(40 * minute - 1, worse, 20) == Event::None);
    assert(r.update(40 * minute, worse, 20) == Event::Retry);
    assert(r.mode == Mode::Idle);
    r.update(50 * minute - 1, worse, 20);
    assert(r.mode == Mode::Idle);
    r.update(50 * minute, worse, 20);
    assert(r.mode == mode);
    assert(r.update(80 * minute - 1, 20 + sign, 20) == Event::None);
    assert(r.update(80 * minute, 20 + sign, 20) == Event::Warning);
    assert(r.update(110 * minute, 20 + 2 * sign, 20) == Event::None);
    assert(r.mode == mode);

    // Reaching the target ends the cycle and restores one retry.
    r.update(111 * minute, 20, 20);
    r.update(121 * minute, start, 20);
    assert(r.update(151 * minute, worse, 20) == Event::Retry);
    r.update(161 * minute, 20, 20);
    assert(r.mode == Mode::Idle);
}

void overrideRetryPause(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + sign, 20);
    assert(r.update(40 * minute, 20 + 2 * sign, 20) == Event::Retry);
    r.update(41 * minute, 20 + 2 * sign, 20 - sign);
    assert(r.mode == mode);
    assert(r.update(71 * minute, 20 + 3 * sign, 20 - sign) == Event::Warning);
}

void timerWraparound() {
    RelayControl r(20);
    const uint32_t start = UINT32_MAX - 15 * minute;
    r.update(start, 21, 20);
    assert(r.update(start + 30 * minute - 1, 22, 20) == Event::None);
    assert(r.update(start + 30 * minute, 22, 20) == Event::Retry);

    RelayControl other(20);
    other.update(start, 19, 20);
    const uint32_t stop = UINT32_MAX - 5 * minute;
    other.update(stop, 20, 20);
    other.update(stop + 10 * minute - 1, 19, 20);
    assert(other.mode == Mode::Idle);
    other.update(stop + 10 * minute, 19, 20);
    assert(other.mode == Mode::Heating);
}

int main() {
    for (Mode mode : {Mode::Cooling, Mode::Heating}) {
        const float sign = mode == Mode::Cooling ? 1.0f : -1.0f;
        startupAndHysteresis(mode, sign);
        sharedPauseStartsAtStop(mode, sign);
        manualOverride(mode, sign);
        sensorFault(mode, sign);
        watchdogThresholds(mode, sign);
        retryOnceThenWarn(mode, sign);
        overrideRetryPause(mode, sign);
    }
    timerWraparound();
    std::puts("Relay tests passed");
}
