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
            if (temp > target + (mode == Mode::Cooling ? 0.2f : 0.3f))
                demand = Mode::Cooling;
            else if (temp < target - (mode == Mode::Heating ? 0.2f : 0.3f))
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

        if (mode == Mode::Idle) {
            mode = demand;
            sampleAt = now;
            sampleTemp = temp;
            if (mode == Mode::Heating) {
                heatingStartedAt = now;
                heatLimitMs = heatingLimit(target - temp);
            }
            return Event::None;
        }

        if (mode == Mode::Heating) {
            const uint32_t limit = heatingLimit(target - temp);
            // End continuous heating on entering the pulse range. A warmer
            // reading can shorten a pulse, but noise must never extend one.
            if (limit && limit < heatLimitMs) heatLimitMs = limit;
            const bool finished = heatLimitMs == 0 ? limit != 0
                                                   : now - heatingStartedAt >= heatLimitMs;
            if (finished) {
                stop(now);
                return Event::None;
            }
        }

        if (warned || now - sampleAt < windowMs) return Event::None;

        // Only movement away from the target counts. A slow response is normal.
        const float drift = mode == Mode::Cooling ? temp - sampleTemp : sampleTemp - temp;
        const float error = mode == Mode::Cooling ? temp - target : target - temp;
        sampleAt = now;
        sampleTemp = temp;
        if (drift < 0.25f || error < 0.5f) return Event::None;

        if (retryMode == Mode::Idle) {
            retryMode = mode;
            stop(now);
            return Event::Retry;
        }
        warned = true;
        return Event::Warning;
    }

private:
    static constexpr uint32_t pauseMs = 10UL * 60000;
    static constexpr uint32_t windowMs = 30UL * 60000;
    float lastTarget;
    bool paused = true; // Keep the existing startup delay.
    uint32_t stoppedAt = 0;
    uint32_t heatingStartedAt = 0;
    uint32_t heatLimitMs = 0;
    uint32_t sampleAt = 0;
    float sampleTemp = 0;
    Mode retryMode = Mode::Idle;
    bool warned = false;

    static uint32_t heatingLimit(float deficit) {
        if (deficit > 2.0f) return 0; // Continuous heating
        if (deficit > 1.0f) return 240000;
        if (deficit > 0.5f) return 120000;
        return 90000;
    }

    void stop(uint32_t now) {
        mode = Mode::Idle;
        stoppedAt = now;
        paused = true;
    }
};
