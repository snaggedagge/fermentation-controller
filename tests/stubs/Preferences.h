#pragma once

class Preferences {
public:
    void begin(const char*, bool) {}
    void end() {}
    float getFloat(const char*, float fallback) { return fallback; }
    void putFloat(const char*, float) {}
};
