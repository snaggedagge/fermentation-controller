#include "TemperatureController.h"
#include <cassert>

TestSerial Serial;
float sensorTemperature = 20.0f;

namespace {
uint32_t clockMs = 0;
int coolingPin = HIGH;
int heatingPin = HIGH;
constexpr uint32_t TEN_MINUTES = 600000;
}

unsigned long millis() {
    return clockMs;
}

void digitalWrite(int pin, int value) {
    assert(pin == COOLING_RELAY_PIN || pin == HEATING_RELAY_PIN);
    if (pin == COOLING_RELAY_PIN) {
        coolingPin = value;
    } else {
        heatingPin = value;
    }
    assert(coolingPin == HIGH || heatingPin == HIGH);
}

static void checkRelays(bool cooling, bool heating) {
    assert(coolingPin == (cooling ? LOW : HIGH));
    assert(heatingPin == (heating ? LOW : HIGH));
}

int main() {
    TemperatureController controller;
    controller.begin();

    // A setpoint update before the first sample must leave the relays off.
    controller.setTargetTemperature(24.0f);
    checkRelays(false, false);

    clockMs = 2000;
    controller.controlRelays(controller.readTemperature());
    checkRelays(false, true);

    // A lower setpoint stops heating immediately, even during cooling lockout.
    ++clockMs;
    controller.setTargetTemperature(16.0f);
    checkRelays(false, false);
    clockMs = TEN_MINUTES - 1;
    controller.controlRelays(controller.readTemperature(false));
    checkRelays(false, false);

    // Heating can give way to cooling as soon as the compressor is available.
    clockMs = TEN_MINUTES;
    controller.setTargetTemperature(24.0f);
    checkRelays(false, true);
    ++clockMs;
    controller.setTargetTemperature(16.0f);
    checkRelays(true, false);

    // Cooling stays on as it crosses back into its hysteresis band.
    controller.setTargetTemperature(19.75f);
    checkRelays(true, false);

    // A later cooling stop starts a full off interval. Heating needs no wait.
    clockMs += TEN_MINUTES;
    controller.setTargetTemperature(24.0f);
    checkRelays(false, true);
    ++clockMs;
    controller.setTargetTemperature(16.0f);
    checkRelays(false, false);
    clockMs += TEN_MINUTES - 2;
    controller.controlRelays(controller.readTemperature(false));
    checkRelays(false, false);
    ++clockMs;
    controller.controlRelays(controller.readTemperature(false));
    checkRelays(true, false);

    // A sensor failure also shuts off cooling and starts the off interval.
    sensorTemperature = DEVICE_DISCONNECTED_C;
    controller.controlRelays(controller.readTemperature());
    checkRelays(false, false);
    clockMs += 2000;
    sensorTemperature = 20.0f;
    controller.controlRelays(controller.readTemperature());
    checkRelays(false, false);
}
