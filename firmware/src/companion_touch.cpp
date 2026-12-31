#include "companion_touch.h"

#ifndef CYD_TOUCH_X_MIN
#define CYD_TOUCH_X_MIN 210
#define CYD_TOUCH_Y_MIN 260
#define CYD_TOUCH_X_RANGE 3600
#define CYD_TOUCH_Y_RANGE 3600
#endif

namespace {
constexpr int cs = 33, clockPin = 25, mosi = 32, miso = 39, irq = 36;
constexpr unsigned long releaseDebounce = 50;
constexpr int xMin = CYD_TOUCH_X_MIN, yMin = CYD_TOUCH_Y_MIN;
constexpr int xRange = CYD_TOUCH_X_RANGE, yRange = CYD_TOUCH_Y_RANGE;
static_assert(xRange > 0 && yRange > 0, "Invalid touch calibration");
}

void CompanionTouch::begin() {
    pinMode(cs, OUTPUT);
    pinMode(clockPin, OUTPUT);
    pinMode(mosi, OUTPUT);
    pinMode(miso, INPUT);
    pinMode(irq, INPUT);
    digitalWrite(cs, HIGH);
    digitalWrite(clockPin, LOW);
}

uint16_t CompanionTouch::readAxis(uint8_t command) {
    digitalWrite(cs, LOW);
    for (int bit = 7; bit >= 0; --bit) {
        digitalWrite(mosi, (command >> bit) & 1);
        digitalWrite(clockPin, HIGH);
        digitalWrite(clockPin, LOW);
    }
    delayMicroseconds(6);
    digitalWrite(clockPin, HIGH);
    digitalWrite(clockPin, LOW);
    uint16_t value = 0;
    for (int bit = 0; bit < 16; ++bit) {
        digitalWrite(clockPin, HIGH);
        value = (value << 1) | digitalRead(miso);
        digitalWrite(clockPin, LOW);
    }
    digitalWrite(cs, HIGH);
    return value >> 4;
}

bool CompanionTouch::poll(unsigned long now, int& x, int& y) {
    if (now - lastPoll_ < 50) return false;
    lastPoll_ = now;
    if (digitalRead(irq) != LOW) {
        if (pressed_ && !releasePending_) {
            releasePending_ = true;
            releaseAt_ = now;
        } else if (pressed_ && now - releaseAt_ >= releaseDebounce) {
            pressed_ = false;
            releasePending_ = false;
        }
        return false;
    }
    releasePending_ = false;
    if (pressed_) return false;
    int sx = 0, sy = 0;
    for (int i = 0; i < 5; ++i) {
        sx += readAxis(0x90);
        sy += readAxis(0xD0);
    }
    sx /= 5;
    sy /= 5;
    if (sx < xMin || sx > xMin + xRange || sy < yMin || sy > yMin + yRange) return false;
    pressed_ = true;
    x = constrain((sx - xMin) * 320 / xRange, 0, 319);
    y = constrain((sy - yMin) * 240 / yRange, 0, 239);
    return true;
}
