#pragma once

#include <stdint.h>

class RelayControl {
public:
    enum class Mode { Idle, Cooling, Heating };
    enum class Event { None, Retry, Warning };

    Mode mode = Mode::Idle;

    explicit RelayControl(float target) : lastTarget(target) {}

    Event update(uint32_t now, float temp, float target) {
        // A manual setpoint change clears an existing pause for troubleshooting.
        if (target != lastTarget) {
            lastTarget = target;
            paused = false;
        }

        Mode demand = Mode::Idle;
        // Negative readings, including the sensor error sentinel, switch both relays off.
        if (temp >= 0) {
            if (mode == Mode::Cooling ? temp > target + stopGap : temp >= target + startGap)
                demand = Mode::Cooling;
            else if (mode == Mode::Heating ? temp < target - stopGap : temp <= target - startGap)
                demand = Mode::Heating;
        }

        if (mode != Mode::Idle && mode != demand) {
            stop(now);
        }
        // Keep the retry limit through the pause only while the same demand persists.
        if (demand != retryMode) {
            retryMode = Mode::Idle;
            warned = false;
        }
        if (paused && now - stoppedAt >= pauseMs) paused = false;
        if (paused || demand == Mode::Idle) return Event::None;

        const float error = demand == Mode::Cooling ? temp - target : target - temp;
        const uint32_t limit = pulseLimit(error);
        if (mode == Mode::Idle) {
            mode = demand;
            sampleAt = now;
            sampleTemp = temp;
            pulseMs = limit;
            return Event::None;
        }

        if (pulseMs != 0) {
            // A pulse can shorten but never extend or restart on a noisy reading.
            if (limit && limit < pulseMs) pulseMs = limit;
            if (now - sampleAt >= pulseMs) stop(now);
            return Event::None;
        }
        if (limit != 0) {
            // Rest when continuous operation first enters the pulse range.
            stop(now);
            return Event::None;
        }

        if (warned || now - sampleAt < windowMs) return Event::None;

        // Only movement away from the target counts. A slow response is normal.
        const float drift = mode == Mode::Cooling ? temp - sampleTemp : sampleTemp - temp;
        sampleAt = now;
        sampleTemp = temp;
        if (drift < 0.25f) return Event::None;

        if (retryMode == Mode::Idle) {
            retryMode = mode;
            stop(now);
            return Event::Retry;
        }
        warned = true;
        return Event::Warning;
    }

private:
    static constexpr float startGap = 0.2f;
    static constexpr float stopGap = 0.15f;
    static constexpr uint32_t pauseMs = 10UL * 60000;
    static constexpr uint32_t windowMs = 30UL * 60000;
    float lastTarget;
    bool paused = true; // Keep the existing startup delay.
    uint32_t stoppedAt = 0;
    uint32_t pulseMs = 0;
    uint32_t sampleAt = 0;
    float sampleTemp = 0;
    Mode retryMode = Mode::Idle;
    bool warned = false;

    static uint32_t pulseLimit(float error) {
        if (error > 2.0f) return 0; // Continuous operation
        return error > 1.0f ? 4UL * 60000 : 2UL * 60000;
    }

    void stop(uint32_t now) {
        mode = Mode::Idle;
        stoppedAt = now;
        paused = true;
    }
};
