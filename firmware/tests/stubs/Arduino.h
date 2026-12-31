#pragma once
#include <cstddef>
#include <cstdint>
#include <initializer_list>

extern unsigned long fakeMillis;
inline unsigned long millis() { return fakeMillis; }

constexpr int LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1;
void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
int digitalRead(int pin);
void delayMicroseconds(unsigned int delay);
template <typename T> T constrain(T value, T low, T high) {
    return value < low ? low : value > high ? high : value;
}
