#include "../src/companion_display.h"
#include <cassert>

unsigned long fakeMillis = 0;

static void checkBars(const TFT_eSPI& screen, int count) {
    for (int bar = 0; bar < 4; ++bar) {
        auto pixel = screen.pixels[26 * 320 + 289 + bar * 7];
        assert(pixel == TFT_eSprite::spriteColor(bar < count ? TFT_WHITE : TFT_DARKGREY));
    }
}

static void checkPlacement(const TFT_eSPI& screen) {
    assert(screen.sceneRects.size() >= 4);
    for (size_t i = 0; i + 4 < screen.sceneRects.size(); ++i) {
        auto r = screen.sceneRects[i];
        assert(r.x + r.width <= 288 || r.x >= 313 || r.y + r.height <= 10 || r.y >= 27);
    }
}

int main() {
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    int pushes = screen.spritePushes;
    display.setWifiSignal(false, 0);
    assert(screen.spritePushes == pushes + 1);
    assert(screen.pixels[11 * 320 + 297] == TFT_eSprite::spriteColor(TFT_WHITE));
    display.setWifiSignal(false, -40);
    assert(screen.spritePushes == pushes + 1);

    struct Sample { int rssi; int bars; };
    for (auto sample : {Sample{-55, 4}, {-56, 3}, {-65, 3}, {-66, 2}, {-75, 2},
                         {-76, 1}, {-127, 1}, {-1, 4}}) {
        display.setWifiSignal(true, sample.rssi);
        checkBars(screen, sample.bars);
        checkPlacement(screen);
    }
    pushes = screen.spritePushes;
    display.setWifiSignal(true, -54);
    assert(screen.spritePushes == pushes);
    display.setWifiSignal(true, 0);
    assert(screen.spritePushes == pushes + 1);
    assert(screen.pixels[10 * 320 + 297] == TFT_eSprite::spriteColor(TFT_WHITE));
    display.setWifiSignal(true, -128);
    assert(screen.spritePushes == pushes + 1);

    for (auto mood : {CompanionMood::Offline, CompanionMood::Unknown, CompanionMood::Busy,
                      CompanionMood::InputRequested, CompanionMood::Happy, CompanionMood::Error, CompanionMood::Idle}) {
        display.show(mood, "Status");
        display.setWifiSignal(true, -55);
        checkPlacement(screen);
        auto before = screen.pixels;
        display.setWifiSignal(true, -76);
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 320; ++x)
                if (x < 288 || x >= 313 || y < 10 || y >= 27)
                    assert(screen.pixels[y * 320 + x] == before[y * 320 + x]);
    }
    for (unsigned long t = 10000; t <= 650000; t += 5000) {
        fakeMillis = t;
        display.tick(t);
        display.setWifiSignal(true, (t / 5000) % 2 ? -55 : -76);
        checkPlacement(screen);
    }
    display.show(CompanionMood::Idle, "Idle");
    for (int i = 0; i < 3; ++i) {
        fakeMillis += 250;
        display.touch(150, 80, fakeMillis);
        checkPlacement(screen);
    }
    assert(screen.pixels[45 * 320 + 258] != TFT_BLACK);
    display.touch(10, 180, fakeMillis);
    pushes = screen.spritePushes;
    display.setWifiSignal(false, 0);
    assert(screen.spritePushes == pushes);
    display.touch(10, 180, fakeMillis);
    assert(screen.pixels[11 * 320 + 297] == TFT_eSprite::spriteColor(TFT_WHITE));

    TFT_eSPI shortcutScreen;
    CompanionDisplay shortcut(shortcutScreen);
    assert(shortcut.begin());
    CompanionHistoryEvent events[2];
    events[0].id = events[0].session = 1;
    events[0].code = 's';
    events[1].id = events[1].session = 2;
    events[1].code = 't';
    shortcut.setHistory(events, 2, 4, true);
    int connectionState = 0;
    for (auto mood : {CompanionMood::Offline, CompanionMood::Unknown, CompanionMood::Busy,
                      CompanionMood::InputRequested, CompanionMood::Happy, CompanionMood::Error, CompanionMood::Idle}) {
        if (connectionState++ % 2 == 0) shortcut.setWifiSignal(false, 0);
        else shortcut.setWifiSignal(true, -55);
        shortcut.show(mood, "Status");
        shortcut.touch(300, 20, fakeMillis);
        assert(shortcutScreen.sceneText.find("Connection health") != std::string::npos);
        shortcut.touch(10, 180, fakeMillis);
        assert(shortcutScreen.message == "Status");
        shortcut.touch(10, 180, fakeMillis);
        assert(shortcutScreen.sceneText.find("History >") != std::string::npos);
        assert(shortcutScreen.message.find("Health") == std::string::npos);
        shortcut.touch(150, 220, fakeMillis);
        assert(shortcutScreen.sceneText.find("History >") != std::string::npos);
        shortcut.touch(300, 20, fakeMillis);
        assert(shortcutScreen.sceneText.find("History >") != std::string::npos);
        shortcut.touch(10, 180, fakeMillis);
        assert(shortcutScreen.message == "Status");
    }
    shortcut.touch(275, 39, fakeMillis);
    assert(shortcutScreen.message == "Status");
    shortcut.touch(276, 40, fakeMillis);
    assert(shortcutScreen.message == "Status");
    shortcut.touch(276, 0, fakeMillis);
    assert(shortcutScreen.sceneText.find("Connection health") != std::string::npos);
    shortcut.touch(10, 180, fakeMillis);
    shortcut.touch(10, 180, fakeMillis);
    shortcut.touch(220, 145, fakeMillis);
    assert(shortcutScreen.sceneText.find("Recent observed events") != std::string::npos);
    shortcut.touch(240, 180, fakeMillis);
    int offset = -1;
    assert(shortcut.takeHistoryRequest(offset) && offset == 2);
    shortcut.setHistory(events, 2, 4, true, 2);
    shortcut.touch(10, 180, fakeMillis);
    shortcut.touch(10, 180, fakeMillis);
    shortcut.touch(319, 39, fakeMillis);
    assert(shortcutScreen.sceneText.find("Connection health") != std::string::npos);
}
