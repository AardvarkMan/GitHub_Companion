#pragma once

#include <stdint.h>

class CompanionBacklight {
public:
    void begin(uint32_t now) {
        inactiveSince_ = now;
        active_ = false;
        on_ = true;
    }

    void observe(bool active, uint32_t now) {
        if (active) {
            active_ = true;
            on_ = true;
        } else if (active_) {
            active_ = false;
            inactiveSince_ = now;
        }
    }

    bool touch(uint32_t now) {
        const bool waking = !on_;
        on_ = true;
        if (!active_) inactiveSince_ = now;
        return waking;
    }

    void tick(uint32_t now) {
        if (!active_ && static_cast<uint32_t>(now - inactiveSince_) >= timeoutMs)
            on_ = false;
    }

    bool on() const { return on_; }

private:
    static constexpr uint32_t timeoutMs = 60UL * 60UL * 1000UL;
    uint32_t inactiveSince_ = 0;
    bool active_ = false;
    bool on_ = true;
};
