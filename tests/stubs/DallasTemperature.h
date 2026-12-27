#pragma once

#include "OneWire.h"
#include <cstdint>

using DeviceAddress = uint8_t[8];
constexpr float DEVICE_DISCONNECTED_C = -127.0f;
extern float sensorTemperature;

class DallasTemperature {
public:
    explicit DallasTemperature(OneWire*) {}
    void begin() {}
    int getDeviceCount() { return 1; }
    void getAddress(DeviceAddress, int) {}
    void setResolution(DeviceAddress, int) {}
    void requestTemperatures() {}
    float getTempCByIndex(int) { return sensorTemperature; }
};
