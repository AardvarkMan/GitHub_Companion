#include "../src/companion_display.h"
#include <cassert>
#include <cstdint>
#include <set>
#include <vector>

unsigned long fakeMillis = 100;
uint32_t chooseFirst() { return 0; }
uint32_t chooseThird() { return 2; }

static void checkPlacement(const TFT_eSPI& screen) {
    for (size_t i = 0; i + 4 < screen.sceneRects.size(); ++i) {
        const auto r = screen.sceneRects[i];
        assert(r.x >= 0 && r.y >= 0 && r.x + r.width <= 320 && r.y + r.height <= 155);
        assert(r.x + r.width <= 288 || r.x >= 313 || r.y + r.height <= 10 || r.y >= 27);
    }
}

int main() {
    TFT_eSPI screen;
    CompanionDisplay display(screen, chooseFirst);
    assert(display.begin());
    display.setWifiSignal(true, -55);
    display.show(CompanionMood::Busy, "Agent working");
    const int messageClears = screen.messageClears;
    const auto keyboardFrame = screen.pixels;
    std::set<std::vector<uint16_t>> workFrames;
    for (int scene = 0; scene < 4; ++scene) {
        workFrames.insert(screen.pixels);
        checkPlacement(screen);
        const auto first = screen.pixels;
        fakeMillis += 700;
        display.tick(fakeMillis);
        assert(screen.pixels != first);
        checkPlacement(screen);
        assert(screen.message == "Agent working" && screen.messageClears == messageClears);
        fakeMillis += 11300;
        display.tick(fakeMillis);
    }
    assert(workFrames.size() == 4 && screen.directSceneWrites == 0);

    // Same-state updates do not restart the frame or selection timer.
    const auto beforeUpdate = screen.pixels;
    display.show(CompanionMood::Busy, "Agent working; observed 1 working, 0 input");
    assert(screen.pixels == beforeUpdate);
    fakeMillis += 12000;
    display.tick(fakeMillis);
    assert(screen.pixels != beforeUpdate);

    // Selection uses the supplied random value rather than a fixed sequence.
    fakeMillis = 100;
    TFT_eSPI alternateScreen;
    CompanionDisplay alternate(alternateScreen, chooseThird);
    assert(alternate.begin());
    alternate.setWifiSignal(true, -55);
    alternate.show(CompanionMood::Busy, "Agent working");
    assert(alternateScreen.pixels[124 * 320 + 112] == TFT_WHITE);
    assert(keyboardFrame[124 * 320 + 112] != TFT_WHITE);
    assert(alternateScreen.pixels != keyboardFrame);

    // Completion chooses a new scene on each entry; each has animated frames.
    fakeMillis = 100;
    TFT_eSPI finishedScreen;
    CompanionDisplay finished(finishedScreen, chooseFirst);
    assert(finished.begin());
    finished.setWifiSignal(true, -55);
    std::set<std::vector<uint16_t>> finishedFrames;
    for (int scene = 0; scene < 4; ++scene) {
        finished.show(CompanionMood::Happy, "Turn finished");
        const auto first = finishedScreen.pixels;
        finishedFrames.insert(first);
        checkPlacement(finishedScreen);
        finished.show(CompanionMood::Happy, "Turn finished");
        assert(finishedScreen.pixels == first);
        const int clears = finishedScreen.messageClears;
        fakeMillis += 700;
        finished.tick(fakeMillis);
        assert(finishedScreen.pixels != first);
        checkPlacement(finishedScreen);
        assert(finishedScreen.message == "Turn finished" && finishedScreen.messageClears == clears);
        finished.show(CompanionMood::InputRequested, "Input requested");
        assert(finishedScreen.message == "Input requested");
        finished.show(CompanionMood::Offline, "Disconnected");
        assert(finishedScreen.message == "Disconnected");
    }
    assert(finishedFrames.size() == 4 && finishedScreen.directSceneWrites == 0);
}
