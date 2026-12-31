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
    r.update(10 * minute, 20 + sign * 0.1875f, 20);
    assert(r.mode == Mode::Idle);
    r.update(11 * minute, 20 + sign * 0.2f, 20);
    assert(r.mode == mode);
    r.update(12 * minute, 20 + sign * 0.1875f, 20);
    assert(r.mode == mode);
    r.update(12 * minute + 1000, 20 + sign * 0.15f, 20);
    assert(r.mode == Mode::Idle);
}

void sharedPauseStartsAtStop(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + 3 * sign, 20);
    r.update(35 * minute, 20 + 3 * sign, 20);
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

void timedPulse(Mode mode, float sign, float error, uint32_t duration) {
    RelayControl r(20);
    const uint32_t start = 10 * minute;
    const float temp = 20 + sign * error;
    r.update(start, temp, 20);
    assert(r.mode == mode);
    r.update(start + duration - 1, temp, 20);
    assert(r.mode == mode);
    const uint32_t end = start + duration;
    assert(r.update(end, temp, 20) == Event::None);
    assert(r.mode == Mode::Idle);
    r.update(end + minute, 20 - sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(end + 10 * minute - 1, temp, 20);
    assert(r.mode == Mode::Idle);
    r.update(end + 10 * minute, temp, 20);
    assert(r.mode == mode);
}

void approachTarget(Mode mode, float sign) {
    RelayControl r(20);
    r.update(10 * minute, 20 + 3 * sign, 20);
    r.update(15 * minute, 20 + 2.0625f * sign, 20);
    assert(r.mode == mode);
    r.update(15 * minute + 2000, 20 + 2 * sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(25 * minute, 20 + 1.5f * sign, 20);
    assert(r.mode == Mode::Idle);

    // A shorter limit counts from the original start, even after a noisy reading.
    r.update(26 * minute, 20 + 1.5f * sign, 20);
    r.update(27 * minute, 20 + sign, 20);
    r.update(28 * minute - 1, 20 + 1.0625f * sign, 20);
    assert(r.mode == mode);
    r.update(28 * minute, 20 + 1.0625f * sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(38 * minute, 20 + 0.125f * sign, 20);
    assert(r.mode == Mode::Idle);

    // A manual change can clear the rest, and the normal cutoff still wins.
    r.update(39 * minute, 20 + 0.375f * sign, 20);
    r.update(41 * minute, 20 + 0.375f * sign, 20);
    assert(r.mode == Mode::Idle);
    r.update(42 * minute, 20 + 0.375f * sign, 20 - sign);
    assert(r.mode == mode);
    r.update(43 * minute, 20 - 0.875f * sign, 20 - sign);
    assert(r.mode == Mode::Idle);
}

void watchdogThresholds(Mode mode, float sign) {
    RelayControl r(20);
    // Both outputs must stay outside the pulse range for the watchdog to run.
    const float base = 20 + 3 * sign;
    r.update(10 * minute, base + sign, 20);
    // Flat temperature, correct movement and too little drift are all normal.
    assert(r.update(40 * minute, base + sign, 20) == Event::None);
    assert(r.update(70 * minute, base + sign * 0.5f, 20) == Event::None);
    assert(r.update(100 * minute, base + sign * 0.6875f, 20) == Event::None);
    assert(r.mode == mode);
    // A drift of exactly 0.25 degrees since the last sample triggers a retry.
    assert(r.update(130 * minute, base + sign * 0.9375f, 20) == Event::Retry);
    assert(r.mode == Mode::Idle);
}

void retryOnceThenWarn(Mode mode, float sign) {
    RelayControl r(20);
    const float start = 20 + sign * 2.5f;
    const float worse = start + sign * 0.25f;
    r.update(10 * minute, start, 20);
    assert(r.update(40 * minute - 1, worse, 20) == Event::None);
    assert(r.update(40 * minute, worse, 20) == Event::Retry);
    assert(r.mode == Mode::Idle);
    r.update(50 * minute - 1, worse, 20);
    assert(r.mode == Mode::Idle);
    r.update(50 * minute, worse, 20);
    assert(r.mode == mode);
    assert(r.update(80 * minute - 1, 20 + 3 * sign, 20) == Event::None);
    assert(r.update(80 * minute, 20 + 3 * sign, 20) == Event::Warning);
    assert(r.update(110 * minute, 20 + 4 * sign, 20) == Event::None);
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
    r.update(10 * minute, 20 + 3 * sign, 20);
    assert(r.update(40 * minute, 20 + 4 * sign, 20) == Event::Retry);
    r.update(41 * minute, 20 + 4 * sign, 20 - sign);
    assert(r.mode == mode);
    assert(r.update(71 * minute, 20 + 5 * sign, 20 - sign) == Event::Warning);
}

void timerWraparound() {
    RelayControl r(20);
    const uint32_t start = UINT32_MAX - 15 * minute;
    r.update(start, 23, 20);
    assert(r.update(start + 30 * minute - 1, 24, 20) == Event::None);
    assert(r.update(start + 30 * minute, 24, 20) == Event::Retry);

    RelayControl other(20);
    other.update(start, 17, 20);
    const uint32_t stop = UINT32_MAX - 5 * minute;
    other.update(stop, 20, 20);
    other.update(stop + 10 * minute - 1, 19, 20);
    assert(other.mode == Mode::Idle);
    other.update(stop + 10 * minute, 19, 20);
    assert(other.mode == Mode::Heating);

    RelayControl pulse(20);
    const uint32_t pulseStart = UINT32_MAX - minute;
    pulse.update(pulseStart, 19.6875f, 20);
    pulse.update(pulseStart + 2 * minute - 1, 19.75f, 20);
    assert(pulse.mode == Mode::Heating);
    pulse.update(pulseStart + 2 * minute, 19.75f, 20);
    assert(pulse.mode == Mode::Idle);
}

int main() {
    for (Mode mode : {Mode::Cooling, Mode::Heating}) {
        const float sign = mode == Mode::Cooling ? 1.0f : -1.0f;
        startupAndHysteresis(mode, sign);
        sharedPauseStartsAtStop(mode, sign);
        manualOverride(mode, sign);
        sensorFault(mode, sign);
        for (float error : {0.2f, 0.25f, 0.3f, 0.3125f, 0.5f, 1.0f})
            timedPulse(mode, sign, error, 2 * minute);
        for (float error : {1.0625f, 2.0f})
            timedPulse(mode, sign, error, 4 * minute);
        approachTarget(mode, sign);
        watchdogThresholds(mode, sign);
        retryOnceThenWarn(mode, sign);
        overrideRetryPause(mode, sign);
    }
    timerWraparound();
    std::puts("Relay tests passed");
}
