#pragma once
#include <Arduino.h>

class CompanionTouch {
public:
    void begin();
    bool poll(unsigned long now, int& x, int& y);

private:
    uint16_t readAxis(uint8_t command);
    bool pressed_ = false;
    bool releasePending_ = false;
    unsigned long releaseAt_ = 0;
    unsigned long lastPoll_ = 0;
};
