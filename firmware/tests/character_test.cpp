#include "../src/companion_display.h"
#include <cassert>
#include <cstdint>
#include <set>
#include <vector>

unsigned long fakeMillis = 100;
uint32_t chooseFirst() { return 0; }

static void checkPlacement(const TFT_eSPI& screen) {
    for (size_t i = 0; i + 4 < screen.sceneRects.size(); ++i) {
        const auto r = screen.sceneRects[i];
        assert(r.x >= 0 && r.y >= 0 && r.x + r.width <= 320 && r.y + r.height <= 155);
        assert(r.x + r.width <= 288 || r.x >= 313 || r.y + r.height <= 10 || r.y >= 27);
    }
}

int main() {
    CompanionCharacter parsed = CompanionCharacter::Raccoon;
    assert(parseCharacter(nullptr, parsed) && parsed == CompanionCharacter::Cat);
    assert(parseCharacter("cat", parsed) && parsed == CompanionCharacter::Cat);
    assert(parseCharacter("raccoon", parsed) && parsed == CompanionCharacter::Raccoon);
    assert(parseCharacter("labrador", parsed) && parsed == CompanionCharacter::Labrador);
    assert(parseCharacter("bunny", parsed) && parsed == CompanionCharacter::Bunny);
    assert(!parseCharacter("", parsed) && !parseCharacter("dog", parsed));

    TFT_eSPI catScreen, raccoonScreen;
    CompanionDisplay cat(catScreen, chooseFirst), raccoon(raccoonScreen, chooseFirst);
    assert(cat.begin() && raccoon.begin());
    raccoon.setCharacter(CompanionCharacter::Raccoon);
    for (const auto mood : {CompanionMood::Idle, CompanionMood::Busy, CompanionMood::InputRequested,
                            CompanionMood::Happy, CompanionMood::Error, CompanionMood::Unknown, CompanionMood::Offline}) {
        cat.show(mood, "Status");
        raccoon.show(mood, "Status");
        assert(catScreen.pixels != raccoonScreen.pixels);
        assert(raccoonScreen.message == "Status");
        checkPlacement(raccoonScreen);
    }

    // Every idle scene, including the sleeping pose, stays recognizable as raccoon.
    cat.show(CompanionMood::Idle, "Idle");
    raccoon.show(CompanionMood::Idle, "Idle");
    for (int scene = 0; scene < 5; ++scene) {
        assert(catScreen.pixels != raccoonScreen.pixels);
        checkPlacement(raccoonScreen);
        fakeMillis += 10000;
        cat.tick(fakeMillis);
        raccoon.tick(fakeMillis);
    }

    raccoon.show(CompanionMood::Busy, "Working");
    std::set<std::vector<uint16_t>> work;
    for (int scene = 0; scene < 4; ++scene) {
        work.insert(raccoonScreen.pixels);
        const auto frame = raccoonScreen.pixels;
        fakeMillis += 700;
        raccoon.tick(fakeMillis);
        assert(raccoonScreen.pixels != frame);
        checkPlacement(raccoonScreen);
        fakeMillis += 11300;
        raccoon.tick(fakeMillis);
    }
    assert(work.size() == 4);
    std::set<std::vector<uint16_t>> celebrations;
    for (int scene = 0; scene < 4; ++scene) {
        raccoon.show(CompanionMood::Happy, "Done");
        celebrations.insert(raccoonScreen.pixels);
        const auto frame = raccoonScreen.pixels;
        fakeMillis += 700;
        raccoon.tick(fakeMillis);
        assert(raccoonScreen.pixels != frame);
        checkPlacement(raccoonScreen);
        raccoon.show(CompanionMood::Offline, "Offline");
    }
    assert(celebrations.size() == 4);
    raccoon.show(CompanionMood::InputRequested, "Input requested");
    std::set<std::vector<uint16_t>> attention;
    for (int scene = 0; scene < 3; ++scene) {
        fakeMillis += 450;
        raccoon.tick(fakeMillis);
        attention.insert(raccoonScreen.pixels);
        fakeMillis += 4550;
        raccoon.tick(fakeMillis);
        checkPlacement(raccoonScreen);
    }
    assert(attention.size() == 3 && raccoonScreen.message == "Input requested");
    raccoon.show(CompanionMood::Error, "Error");
    const auto error = raccoonScreen.pixels;
    fakeMillis += 700;
    raccoon.tick(fakeMillis);
    assert(raccoonScreen.pixels != error && raccoonScreen.message == "Error");

    // Switching characters preserves the current message, roster and pet count.
    raccoon.show(CompanionMood::Idle, "Idle");
    raccoon.touch(150, 70, fakeMillis);
    fakeMillis += 250;
    raccoon.touch(150, 70, fakeMillis);
    raccoon.setCharacter(CompanionCharacter::Cat);
    raccoon.setCharacter(CompanionCharacter::Raccoon);
    fakeMillis += 250;
    raccoon.touch(150, 70, fakeMillis);
    assert(raccoonScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
    raccoon.touch(10, 180, fakeMillis);
    assert(raccoonScreen.message.find("Back") != std::string::npos);
    raccoon.setCharacter(CompanionCharacter::Cat);
    assert(raccoonScreen.message.find("Back") != std::string::npos);
    raccoon.touch(10, 180, fakeMillis);
    assert(raccoonScreen.message == "Idle" && raccoonScreen.directSceneWrites == 0);

    TFT_eSPI unknownScreen;
    CompanionDisplay unknown(unknownScreen);
    fakeMillis = 1000;
    assert(unknown.begin());
    unknown.setCharacter(CompanionCharacter::Raccoon);
    unknown.setWifiSignal(true, -60);
    unknown.show(CompanionMood::Unknown, "Monitoring status unknown");
    const auto waiting = unknownScreen.pixels;
    fakeMillis += 300000;
    unknown.tick(fakeMillis);
    assert(unknownScreen.pixels != waiting && unknownScreen.message == "Monitoring status unknown");
    unknown.show(CompanionMood::Offline, "Disconnected");
    assert(unknownScreen.message == "Disconnected");

    TFT_eSPI treasureScreen;
    CompanionDisplay treasure(treasureScreen);
    fakeMillis = 100;
    assert(treasure.begin());
    treasure.setCharacter(CompanionCharacter::Raccoon);
    treasure.show(CompanionMood::Idle, "Idle");
    for (unsigned long t : {120100UL, 125100UL, 240100UL, 245100UL, 360100UL}) {
        fakeMillis = t;
        treasure.tick(fakeMillis);
    }
    assert(treasureScreen.pixels[105 * 320 + 240] == TFT_eSprite::spriteColor(0x07FF));
    checkPlacement(treasureScreen);

    TFT_eSPI dogScreen, dogCatScreen;
    CompanionDisplay dog(dogScreen, chooseFirst), dogCat(dogCatScreen, chooseFirst);
    fakeMillis = 100;
    assert(dog.begin() && dogCat.begin());
    dog.setCharacter(CompanionCharacter::Labrador);
    for (const auto mood : {CompanionMood::Idle, CompanionMood::Busy, CompanionMood::InputRequested,
                            CompanionMood::Happy, CompanionMood::Error, CompanionMood::Unknown, CompanionMood::Offline}) {
        dog.show(mood, "Status");
        dogCat.show(mood, "Status");
        assert(dogScreen.pixels != dogCatScreen.pixels && dogScreen.message == "Status");
        checkPlacement(dogScreen);
    }
    dog.show(CompanionMood::Idle, "Idle");
    dogCat.show(CompanionMood::Idle, "Idle");
    for (int scene = 0; scene < 5; ++scene) {
        assert(dogScreen.pixels != dogCatScreen.pixels);
        checkPlacement(dogScreen);
        fakeMillis += 10000;
        dog.tick(fakeMillis);
        dogCat.tick(fakeMillis);
    }
    dog.show(CompanionMood::Busy, "Working");
    std::set<std::vector<uint16_t>> dogWork;
    for (int scene = 0; scene < 4; ++scene) {
        dogWork.insert(dogScreen.pixels);
        const auto frame = dogScreen.pixels;
        fakeMillis += 700;
        dog.tick(fakeMillis);
        assert(dogScreen.pixels != frame);
        checkPlacement(dogScreen);
        fakeMillis += 11300;
        dog.tick(fakeMillis);
    }
    assert(dogWork.size() == 4);
    std::set<std::vector<uint16_t>> dogCelebrations;
    for (int scene = 0; scene < 4; ++scene) {
        dog.show(CompanionMood::Happy, "Done");
        dogCelebrations.insert(dogScreen.pixels);
        const auto frame = dogScreen.pixels;
        fakeMillis += 700;
        dog.tick(fakeMillis);
        assert(dogScreen.pixels != frame);
        dog.show(CompanionMood::Offline, "Offline");
    }
    assert(dogCelebrations.size() == 4);
    dog.show(CompanionMood::InputRequested, "Input requested");
    std::set<std::vector<uint16_t>> dogAttention;
    for (int scene = 0; scene < 3; ++scene) {
        fakeMillis += 450;
        dog.tick(fakeMillis);
        dogAttention.insert(dogScreen.pixels);
        checkPlacement(dogScreen);
        fakeMillis += 4550;
        dog.tick(fakeMillis);
    }
    assert(dogAttention.size() == 3 && dogScreen.message == "Input requested");
    dog.show(CompanionMood::Error, "Error");
    const auto dogError = dogScreen.pixels;
    fakeMillis += 700;
    dog.tick(fakeMillis);
    assert(dogScreen.pixels != dogError && dogScreen.message == "Error");
    dog.show(CompanionMood::Idle, "Idle");
    for (int i = 0; i < 3; ++i) {
        fakeMillis += 250;
        dog.touch(150, 70, fakeMillis);
    }
    assert(dogScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
    dog.touch(10, 180, fakeMillis);
    assert(dogScreen.message.find("Back") != std::string::npos);
    dog.touch(10, 180, fakeMillis);
    assert(dogScreen.message == "Idle" && dogScreen.directSceneWrites == 0);

    TFT_eSPI bunnyScreen, bunnyCatScreen;
    CompanionDisplay bunny(bunnyScreen, chooseFirst), bunnyCat(bunnyCatScreen, chooseFirst);
    fakeMillis = 100;
    assert(bunny.begin() && bunnyCat.begin());
    bunny.setCharacter(CompanionCharacter::Bunny);
    for (const auto mood : {CompanionMood::Idle, CompanionMood::Busy, CompanionMood::InputRequested,
                            CompanionMood::Happy, CompanionMood::Error, CompanionMood::Unknown, CompanionMood::Offline}) {
        bunny.show(mood, "Status");
        bunnyCat.show(mood, "Status");
        assert(bunnyScreen.pixels != bunnyCatScreen.pixels && bunnyScreen.message == "Status");
        checkPlacement(bunnyScreen);
    }
    bunny.show(CompanionMood::Idle, "Idle");
    bunnyCat.show(CompanionMood::Idle, "Idle");
    for (int scene = 0; scene < 5; ++scene) {
        assert(bunnyScreen.pixels != bunnyCatScreen.pixels);
        checkPlacement(bunnyScreen);
        fakeMillis += 10000;
        bunny.tick(fakeMillis);
        bunnyCat.tick(fakeMillis);
    }
    bunny.show(CompanionMood::Busy, "Working");
    std::set<std::vector<uint16_t>> bunnyWork;
    for (int scene = 0; scene < 4; ++scene) {
        bunnyWork.insert(bunnyScreen.pixels);
        const auto frame = bunnyScreen.pixels;
        fakeMillis += 700;
        bunny.tick(fakeMillis);
        assert(bunnyScreen.pixels != frame);
        checkPlacement(bunnyScreen);
        fakeMillis += 11300;
        bunny.tick(fakeMillis);
    }
    assert(bunnyWork.size() == 4);
    std::set<std::vector<uint16_t>> bunnyCelebrations;
    for (int scene = 0; scene < 4; ++scene) {
        bunny.show(CompanionMood::Happy, "Done");
        bunnyCelebrations.insert(bunnyScreen.pixels);
        const auto frame = bunnyScreen.pixels;
        fakeMillis += 700;
        bunny.tick(fakeMillis);
        assert(bunnyScreen.pixels != frame);
        checkPlacement(bunnyScreen);
        bunny.show(CompanionMood::Offline, "Offline");
    }
    assert(bunnyCelebrations.size() == 4);
    bunny.show(CompanionMood::InputRequested, "Input requested");
    std::set<std::vector<uint16_t>> bunnyAttention;
    for (int scene = 0; scene < 3; ++scene) {
        fakeMillis += 450;
        bunny.tick(fakeMillis);
        bunnyAttention.insert(bunnyScreen.pixels);
        checkPlacement(bunnyScreen);
        fakeMillis += 4550;
        bunny.tick(fakeMillis);
    }
    assert(bunnyAttention.size() == 3 && bunnyScreen.message == "Input requested");
    bunny.show(CompanionMood::Error, "Error");
    const auto bunnyError = bunnyScreen.pixels;
    fakeMillis += 700;
    bunny.tick(fakeMillis);
    assert(bunnyScreen.pixels != bunnyError && bunnyScreen.message == "Error");
    bunny.show(CompanionMood::Idle, "Idle");
    bunny.touch(150, 70, fakeMillis);
    fakeMillis += 250;
    bunny.touch(150, 70, fakeMillis);
    bunny.setCharacter(CompanionCharacter::Cat);
    bunny.setCharacter(CompanionCharacter::Bunny);
    fakeMillis += 250;
    bunny.touch(150, 70, fakeMillis);
    assert(bunnyScreen.pixels[45 * 320 + 254] == TFT_eSprite::spriteColor(0xF9D0));
    bunny.touch(10, 180, fakeMillis);
    assert(bunnyScreen.message.find("Back") != std::string::npos);
    bunny.touch(10, 180, fakeMillis);
    assert(bunnyScreen.message == "Idle" && bunnyScreen.directSceneWrites == 0);

    TFT_eSPI bunnyUnknownScreen;
    CompanionDisplay bunnyUnknown(bunnyUnknownScreen);
    fakeMillis = 1000;
    assert(bunnyUnknown.begin());
    bunnyUnknown.setCharacter(CompanionCharacter::Bunny);
    bunnyUnknown.setWifiSignal(true, -60);
    bunnyUnknown.show(CompanionMood::Unknown, "Monitoring status unknown");
    const auto bunnyWaiting = bunnyUnknownScreen.pixels;
    fakeMillis += 300000;
    bunnyUnknown.tick(fakeMillis);
    assert(bunnyUnknownScreen.pixels != bunnyWaiting && bunnyUnknownScreen.message == "Monitoring status unknown");
    bunnyUnknown.show(CompanionMood::Offline, "Disconnected");
    assert(bunnyUnknownScreen.message == "Disconnected");
}
