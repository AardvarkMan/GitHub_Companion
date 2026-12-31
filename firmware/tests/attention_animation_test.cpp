#include "../src/companion_display.h"
#include <cassert>
#include <cstdint>
#include <string>

unsigned long fakeMillis = 100;

static bool hasTapPaw(const TFT_eSPI& screen) {
    for (const auto& r : screen.sceneRects)
        if (r.x == 151 && (r.y == 80 || r.y == 73) && r.width == 23 && r.height == 16)
            return true;
    return false;
}

static void checkPlacement(const TFT_eSPI& screen) {
    for (size_t i = 0; i + 4 < screen.sceneRects.size(); ++i) {
        const auto r = screen.sceneRects[i];
        assert(r.x >= 0 && r.y >= 0 && r.x + r.width <= 320 && r.y + r.height <= 155);
        assert(r.x + r.width <= 288 || r.x >= 313 || r.y + r.height <= 10 || r.y >= 27);
    }
}

int main() {
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    display.setWifiSignal(true, -60);
    display.show(CompanionMood::InputRequested, "Input requested");
    const auto wave = screen.pixels;
    const int messageClears = screen.messageClears;
    checkPlacement(screen);
    fakeMillis += 450;
    display.tick(fakeMillis);
    assert(screen.pixels != wave && !hasTapPaw(screen));
    checkPlacement(screen);

    // Same-state updates do not restart the attention sequence.
    const auto waving = screen.pixels;
    display.show(CompanionMood::InputRequested, "Input requested; observed 0 working, 1 input");
    assert(screen.pixels == waving);
    const std::string message = screen.message;
    const int clearsAfterUpdate = screen.messageClears;
    fakeMillis = 5099;
    display.tick(fakeMillis);
    assert(!hasTapPaw(screen));
    fakeMillis = 5100;
    display.tick(fakeMillis);
    assert(hasTapPaw(screen) && screen.message == message);
    checkPlacement(screen);
    const auto tap = screen.pixels;
    fakeMillis += 450;
    display.tick(fakeMillis);
    assert(hasTapPaw(screen) && screen.pixels != tap);
    checkPlacement(screen);

    fakeMillis = 10100;
    display.tick(fakeMillis);
    assert(!hasTapPaw(screen));
    const auto meow = screen.pixels;
    fakeMillis += 450;
    display.tick(fakeMillis);
    assert(screen.pixels != meow && screen.message == message);
    assert(screen.messageClears == clearsAfterUpdate && clearsAfterUpdate > messageClears);
    checkPlacement(screen);
    fakeMillis = 15100;
    display.tick(fakeMillis);
    assert(!hasTapPaw(screen) && screen.message == message);

    // Roster navigation and immediate state interruption remain available.
    display.touch(10, 180, fakeMillis);
    assert(screen.message.find("Back") != std::string::npos);
    fakeMillis += 5000;
    display.tick(fakeMillis);
    assert(screen.message.find("Back") != std::string::npos);
    display.touch(10, 180, fakeMillis);
    display.tick(fakeMillis);
    assert(hasTapPaw(screen) && screen.message == message);
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    assert(!hasTapPaw(screen) && screen.message == "Monitoring status unknown");
    fakeMillis += 10000;
    display.tick(fakeMillis);
    assert(!hasTapPaw(screen) && screen.message == "Monitoring status unknown");
    display.show(CompanionMood::InputRequested, "Input requested");
    assert(!hasTapPaw(screen));

    // The scene timer handles the ESP32's 32-bit millis wrap.
    display.show(CompanionMood::Offline, "Disconnected");
    const uint32_t start = UINT32_MAX - 2000U;
    fakeMillis = start;
    display.show(CompanionMood::InputRequested, "Input requested");
    fakeMillis = static_cast<uint32_t>(start + 4999U);
    display.tick(fakeMillis);
    assert(!hasTapPaw(screen));
    fakeMillis = static_cast<uint32_t>(start + 5000U);
    display.tick(fakeMillis);
    assert(hasTapPaw(screen) && screen.message == "Input requested");
    assert(screen.directSceneWrites == 0);
}
