#include "../src/companion_touch.h"
#include "../src/companion_display.h"
#include "../src/companion_backlight.h"
#include <cassert>

unsigned long fakeMillis = 0;
bool fingerDown = false;
int readBit = 0;

void pinMode(int, int) {}
void digitalWrite(int pin, int value) {
    if (pin == 33 && value == LOW) readBit = 0;
}
int digitalRead(int pin) {
    if (pin == 36) return fingerDown ? LOW : HIGH;
    assert(pin == 39);
    return (0x7d00 >> (15 - readBit++)) & 1;
}
void delayMicroseconds(unsigned int) {}

int main() {
    CompanionTouch touch;
    touch.begin();
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    display.show(CompanionMood::Idle, "Idle");
    int x = -1, y = -1;
    const auto poll = [&](unsigned long now) {
        fakeMillis = now;
        if (!touch.poll(now, x, y)) return false;
        display.touch(x, y, fakeMillis);
        return true;
    };
    const auto heart = [&] { return screen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0); };
    fingerDown = true;
    assert(poll(50));
    assert(x >= 75 && x < 260 && y >= 10 && y < 155);
    assert(!poll(100));
    assert(!poll(150));
    fingerDown = false;
    assert(!poll(200));
    fingerDown = true;
    assert(!poll(250));
    assert(!heart());
    fingerDown = false;
    assert(!poll(300));
    assert(!poll(350));
    assert(!poll(400));
    fingerDown = true;
    assert(poll(450));
    assert(!poll(500));
    assert(!heart());
    fingerDown = false;
    assert(!poll(550));
    assert(!poll(600));
    assert(!poll(650));
    fingerDown = true;
    assert(poll(700));
    assert(heart());

    // Distinct taps 200 ms apart have a stable release and should all count.
    CompanionTouch quickTouch;
    quickTouch.begin();
    TFT_eSPI quickScreen;
    CompanionDisplay quickDisplay(quickScreen);
    assert(quickDisplay.begin());
    quickDisplay.show(CompanionMood::Idle, "Idle");
    const auto quickPoll = [&](unsigned long now, bool down) {
        fakeMillis = now;
        fingerDown = down;
        if (!quickTouch.poll(now, x, y)) return false;
        quickDisplay.touch(x, y, fakeMillis);
        return true;
    };
    assert(quickPoll(1000, true));
    assert(!quickPoll(1050, false));
    assert(!quickPoll(1100, false));
    assert(quickPoll(1200, true));
    assert(!quickPoll(1250, false));
    assert(!quickPoll(1300, false));
    assert(quickPoll(1400, true));
    assert(quickScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));

    // The loop's sampled time must also timestamp a touch, even if polling
    // crosses a millisecond boundary before the display handles it.
    CompanionTouch clockedTouch;
    clockedTouch.begin();
    TFT_eSPI clockedScreen;
    CompanionDisplay clockedDisplay(clockedScreen);
    fakeMillis = 10000;
    assert(clockedDisplay.begin());
    clockedDisplay.show(CompanionMood::Idle, "Idle");
    const auto clockedPoll = [&](unsigned long sampled, bool down) {
        fakeMillis = sampled + 1;
        fingerDown = down;
        const bool touched = clockedTouch.poll(sampled, x, y);
        if (touched) clockedDisplay.touch(x, y, sampled);
        const auto reaction = clockedScreen.pixels;
        clockedDisplay.tick(sampled);
        if (touched) assert(clockedScreen.pixels == reaction);
        return touched;
    };
    assert(clockedPoll(10050, true));
    assert(!clockedPoll(10100, false));
    assert(!clockedPoll(10150, false));
    assert(clockedPoll(11050, true));
    assert(!clockedPoll(11100, false));
    assert(!clockedPoll(11150, false));
    assert(clockedPoll(12050, true));
    assert(clockedScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));

    // Brief release-signal bounces during one held touch do not count as pets.
    CompanionTouch bouncingTouch;
    bouncingTouch.begin();
    TFT_eSPI bouncingScreen;
    CompanionDisplay bouncing(bouncingScreen);
    fakeMillis = 1000;
    assert(bouncing.begin());
    bouncing.show(CompanionMood::Idle, "Idle");
    const auto bouncePoll = [&](unsigned long now, bool down) {
        fakeMillis = now;
        fingerDown = down;
        if (!bouncingTouch.poll(now, x, y)) return false;
        bouncing.touch(x, y, fakeMillis);
        return true;
    };
    assert(bouncePoll(2000, true));
    for (unsigned long now = 2050; now <= 2300; now += 50)
        assert(!bouncePoll(now, now % 100 == 0));
    assert(bouncingScreen.pixels[45 * 320 + 254] != TFT_eSprite::spriteColor(0xF9D0));

    // Unknown-to-idle fallback accepts the same physical tap pattern.
    CompanionTouch fallbackTouch;
    fallbackTouch.begin();
    TFT_eSPI fallbackScreen;
    CompanionDisplay fallback(fallbackScreen);
    fakeMillis = 10000;
    assert(fallback.begin());
    fallback.setWifiSignal(true, -60);
    fallback.setAgents(nullptr, 0, 0, 0, 0, true);
    fallback.show(CompanionMood::Unknown, "Monitoring status unknown");
    fakeMillis = 310000;
    fallback.tick(fakeMillis);
    const auto fallbackPoll = [&](unsigned long now, bool down) {
        fakeMillis = now;
        fingerDown = down;
        if (!fallbackTouch.poll(now, x, y)) return false;
        fallback.touch(x, y, fakeMillis);
        return true;
    };
    assert(fallbackPoll(310050, true));
    assert(!fallbackPoll(310100, false));
    assert(!fallbackPoll(310150, false));
    assert(fallbackPoll(310250, true));
    assert(!fallbackPoll(310300, false));
    assert(!fallbackPoll(310350, false));
    assert(fallbackPoll(310450, true));
    assert(fallbackScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
    assert(fallbackScreen.message == "Monitoring status unknown");

    // A dark screen consumes the wake tap before the next three pet taps.
    CompanionTouch sleepingTouch;
    sleepingTouch.begin();
    CompanionBacklight light;
    TFT_eSPI sleepingScreen;
    CompanionDisplay sleeping(sleepingScreen);
    fakeMillis = 1000;
    assert(sleeping.begin());
    sleeping.show(CompanionMood::Idle, "Idle");
    light.begin(1000);
    light.tick(3601000);
    assert(!light.on());
    const auto sleepingPoll = [&](unsigned long now, bool down) {
        fakeMillis = now;
        fingerDown = down;
        if (!sleepingTouch.poll(now, x, y)) return false;
        if (!light.touch(now)) sleeping.touch(x, y, fakeMillis);
        return true;
    };
    assert(sleepingPoll(3601050, true));
    assert(!sleepingPoll(3601100, false));
    assert(!sleepingPoll(3601150, false));
    assert(sleepingPoll(3601250, true));
    assert(!sleepingPoll(3601300, false));
    assert(!sleepingPoll(3601350, false));
    assert(sleepingPoll(3601450, true));
    assert(sleepingScreen.pixels[45 * 320 + 254] != TFT_eSprite::spriteColor(0xF9D0));
    assert(!sleepingPoll(3601500, false));
    assert(!sleepingPoll(3601550, false));
    assert(sleepingPoll(3601650, true));
    assert(light.on() && sleepingScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
}
