#include "../src/companion_display.h"
#include <cassert>
#include <cstdint>
#include <string>

unsigned long fakeMillis = 0;

namespace {
constexpr uint32_t delayMs = 300000;

bool unknownMark(const TFT_eSPI& screen) {
    return screen.pixels[25 * 320 + 230] == TFT_eSprite::spriteColor(0x07FF);
}

void startUnknown(CompanionDisplay& display, unsigned long now) {
    fakeMillis = now;
    display.setWifiSignal(true, -60);
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
}
}

int main() {
    {
        TFT_eSPI fallbackScreen;
        CompanionDisplay fallback(fallbackScreen);
        assert(fallback.begin());
        startUnknown(fallback, 1000);
        fakeMillis = 301000;
        fallback.tick(fakeMillis);
        fallback.touch(150, 70, fakeMillis);
        fakeMillis += 200;
        fallback.show(CompanionMood::Unknown, "Monitoring status unknown; observed 0 working, 0 input");
        fallback.touch(150, 70, fakeMillis);
        fakeMillis += 200;
        fallback.show(CompanionMood::Unknown, "Monitoring status unknown");
        fallback.touch(150, 70, fakeMillis);
        assert(fallbackScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
        assert(fallbackScreen.message == "Monitoring status unknown");
        fallback.show(CompanionMood::InputRequested, "Input requested");
        assert(fallbackScreen.pixels[45 * 320 + 254] != TFT_eSprite::spriteColor(0xF9D0));
    }

    fakeMillis = 1000;
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    startUnknown(display, 1000);
    assert(unknownMark(screen));

    fakeMillis = 250000;
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    display.show(CompanionMood::Unknown, "Monitoring status unknown; observed 0 working, 0 input");
    const std::string truthful = screen.message;
    assert(truthful.find("Monitoring status unknown") != std::string::npos);
    assert(truthful.find("Observed 0 work, 0 input") != std::string::npos);
    fakeMillis = 300999;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    const int messageClears = screen.messageClears;
    fakeMillis = 301000;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));
    assert(screen.message == truthful && screen.messageClears == messageClears);
    const auto rest = screen.pixels;
    fakeMillis += 10000;
    display.tick(fakeMillis);
    assert(screen.pixels != rest && screen.message == truthful);
    const auto scene = screen.pixels;
    display.show(CompanionMood::Unknown, "Monitoring status unknown; observed 0 working, 0 input");
    assert(screen.pixels == scene && screen.message == truthful);
    fakeMillis = 421000;
    display.tick(fakeMillis);
    assert(screen.pixels[50 * 320 + 240] == TFT_WHITE);
    assert(screen.message == truthful);
    display.touch(150, 70, fakeMillis);
    assert(screen.message == truthful);
    display.touch(10, 180, fakeMillis);
    assert(screen.sceneText.find("No fresh agents") != std::string::npos);
    display.touch(10, 180, fakeMillis);
    assert(screen.message == truthful);

    // Every real state interrupts the visual fallback and requires a new interval.
    for (auto mood : {CompanionMood::Busy, CompanionMood::InputRequested, CompanionMood::Happy,
                      CompanionMood::Error, CompanionMood::Offline}) {
        display.show(CompanionMood::Busy, "Reset");
        startUnknown(display, fakeMillis);
        fakeMillis += delayMs;
        display.tick(fakeMillis);
        assert(!unknownMark(screen));
        display.show(mood, "New status");
        assert(screen.message == "New status");
        fakeMillis += delayMs;
        display.tick(fakeMillis);
        assert(screen.message == "New status");
        startUnknown(display, fakeMillis);
        assert(unknownMark(screen));
        fakeMillis += delayMs - 1;
        display.tick(fakeMillis);
        assert(unknownMark(screen));
        ++fakeMillis;
        display.tick(fakeMillis);
        assert(!unknownMark(screen));
        display.show(CompanionMood::Busy, "Reset");
    }

    // Wi-Fi loss immediately cancels the fallback, even before an offline redraw.
    startUnknown(display, fakeMillis);
    fakeMillis += delayMs;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));
    display.setWifiSignal(false, 0);
    assert(unknownMark(screen));
    display.show(CompanionMood::Offline, "Wi-Fi disconnected");
    fakeMillis += delayMs + 1;
    display.tick(fakeMillis);
    assert(screen.message == "Wi-Fi disconnected");
    startUnknown(display, fakeMillis);
    fakeMillis += delayMs - 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    ++fakeMillis;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));

    // A reported pending input blocks the fallback and restarts the interval.
    display.setAgents(nullptr, 0, 1, 0, 1, true);
    assert(unknownMark(screen));
    fakeMillis += delayMs + 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    fakeMillis += delayMs - 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    ++fakeMillis;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));

    // Working agents also interrupt an unknown fallback, even while a roster page is pending.
    CompanionAgent agents[2];
    agents[0].id = 1;
    agents[1].id = 2;
    display.setAgents(agents, 2, 4, 0, 0, true);
    display.touch(10, 180, fakeMillis);
    display.touch(250, 180, fakeMillis);
    int requestedOffset = 0;
    assert(display.takePageRequest(requestedOffset) && requestedOffset == 2);
    display.setAgents(agents, 2, 4, 1, 0, true, 0);
    display.touch(10, 180, fakeMillis);
    assert(unknownMark(screen));
    fakeMillis += delayMs + 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    display.setAgents(agents, 2, 4, 0, 0, true, 2);
    fakeMillis += delayMs;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));

    // Other statuses encoded with the unknown mood do not qualify.
    display.show(CompanionMood::Unknown, "Session ended");
    fakeMillis += delayMs + 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen) && screen.message == "Session ended");
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    fakeMillis += delayMs - 1;
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    ++fakeMillis;
    display.tick(fakeMillis);
    assert(!unknownMark(screen));

    // Navigation stays open while the continuous unknown interval elapses.
    display.show(CompanionMood::Busy, "Reset");
    startUnknown(display, fakeMillis);
    display.touch(10, 180, fakeMillis);
    assert(screen.sceneText.find("No fresh agents") != std::string::npos);
    fakeMillis += delayMs;
    display.tick(fakeMillis);
    assert(screen.sceneText.find("No fresh agents") != std::string::npos);
    display.touch(10, 180, fakeMillis);
    assert(!unknownMark(screen) && screen.message == "Monitoring status unknown");

    // Subtraction is explicitly 32-bit to match millis() across wraparound.
    display.show(CompanionMood::Offline, "Disconnected");
    const uint32_t start = UINT32_MAX - 100000U;
    startUnknown(display, start);
    fakeMillis = static_cast<uint32_t>(start + delayMs - 1U);
    display.tick(fakeMillis);
    assert(unknownMark(screen));
    fakeMillis = static_cast<uint32_t>(start + delayMs);
    display.tick(fakeMillis);
    assert(!unknownMark(screen));

    // Unknown without Wi-Fi must never start the fallback.
    display.show(CompanionMood::Offline, "Disconnected");
    display.setWifiSignal(false, 0);
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    fakeMillis = static_cast<uint32_t>(fakeMillis + delayMs + 1U);
    display.tick(fakeMillis);
    assert(unknownMark(screen));
}
