#pragma once

#include <cstdint>
#include <cstring>

constexpr int LOW = 0;
constexpr int HIGH = 1;
constexpr int OUTPUT = 1;

unsigned long millis();
void digitalWrite(int pin, int value);
inline void pinMode(int, int) {}
inline void delay(unsigned long) {}

struct TestSerial {
    void println(const char*) {}
    void printf(const char*, ...) {}
};

extern TestSerial Serial;
