#include "../src/companion_backlight.h"
#include "../src/companion_display.h"
#include <cassert>
#include <cstdint>
#include <string>

unsigned long fakeMillis = 0;

int main() {
    constexpr uint32_t hour = 3600000;
    CompanionBacklight light;
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    light.begin(1000);
    uint32_t generation = 0;

    const auto sample = [&](uint32_t now) {
        fakeMillis = now;
        if (generation != display.activityGeneration()) {
            generation = display.activityGeneration();
            light.observe(true, now);
        }
        light.observe(display.hasActiveAgentOrAlert(), now);
        light.tick(now);
    };
    const auto tap = [&](uint32_t now, int x, int y) {
        fakeMillis = now;
        if (!light.touch(now)) display.touch(x, y, fakeMillis);
    };

    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    sample(1000 + hour / 2);
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    sample(1000 + hour - 1);
    assert(light.on());
    sample(1000 + hour);
    assert(!light.on() && screen.message == "Monitoring status unknown");

    // The wake tap is consumed; a subsequent tap still navigates normally.
    tap(1000 + hour + 10, 300, 20);
    assert(light.on() && screen.message == "Monitoring status unknown");
    tap(1000 + hour + 20, 300, 20);
    assert(screen.sceneText.find("Connection health") != std::string::npos);
    tap(1000 + hour + 30, 10, 180);
    assert(screen.message == "Monitoring status unknown");
    sample(1000 + 2 * hour + 29);
    assert(light.on());
    sample(1000 + 2 * hour + 30);
    assert(!light.on());

    // A fresh observed agent wakes the screen even when the overall mood is unknown.
    CompanionAgent agent;
    agent.id = 1;
    display.setAgents(&agent, 1, 1, 0, 0, true);
    sample(1000 + 2 * hour + 50);
    assert(light.on() && display.hasActiveAgentOrAlert());
    sample(1000 + 4 * hour);
    assert(light.on());
    display.setAgents(nullptr, 0, 0, 0, 0, true);
    sample(1000 + 4 * hour + 1);
    sample(1000 + 5 * hour);
    assert(light.on());
    sample(1000 + 5 * hour + 1);
    assert(!light.on());

    // Activity followed by inactivity within a single network tick still wakes.
    display.show(CompanionMood::Busy, "Agent working");
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    sample(1000 + 5 * hour + 2);
    assert(light.on() && !display.hasActiveAgentOrAlert());
    sample(1000 + 6 * hour + 2);
    assert(!light.on());

    // Input requests and errors stay visible; disconnection is not labeled idle.
    display.show(CompanionMood::InputRequested, "Input requested");
    sample(1000 + 6 * hour + 3);
    sample(1000 + 8 * hour);
    assert(light.on());
    display.show(CompanionMood::Error, "Agent error");
    sample(1000 + 8 * hour + 1);
    assert(light.on());
    display.show(CompanionMood::Offline, "Host disconnected");
    sample(1000 + 8 * hour + 2);
    sample(1000 + 9 * hour + 2);
    assert(!light.on() && screen.message == "Host disconnected");
    tap(1000 + 9 * hour + 3, 10, 180);
    assert(light.on() && screen.message == "Host disconnected");

    // The timeout is monotonic across the ESP32's 32-bit millis wrap.
    const uint32_t start = UINT32_MAX - 100000;
    light.begin(start);
    light.tick(static_cast<uint32_t>(start + hour - 1));
    assert(light.on());
    light.tick(static_cast<uint32_t>(start + hour));
    assert(!light.on());
}
