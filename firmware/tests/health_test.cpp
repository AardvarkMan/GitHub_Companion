#include "../src/companion_health.h"
#include "../src/companion_page_requests.h"
#include <cassert>
#include <string>
#include <vector>

unsigned long fakeMillis = 100;

int main() {
    DynamicJsonDocument doc(4096);
    auto error = deserializeJson(doc, R"({"events":"recent","age":115,"live":false,"coverage":"unknown"})");
    assert(!error);
    HookHealth state;
    int age;
    bool live;
    assert(parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live) &&
           state == HookHealth::Recent && age == 115 && !live);
    doc["age"] = 120;
    assert(!parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live));
    doc["events"] = "stale";
    assert(parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live) && state == HookHealth::Stale);
    doc["coverage"] = "complete";
    assert(!parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live));
    doc["coverage"] = "unknown";
    doc["events"] = "none"; doc["age"] = -1;
    assert(parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live) && state == HookHealth::None);
    doc["events"] = "clock";
    assert(parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live) && state == HookHealth::ClockUnknown);
    doc["live"] = "true";
    assert(!parseMonitoringHealth(doc.as<JsonVariantConst>(), state, age, live));

    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    display.show(CompanionMood::Idle, "Idle");
    display.setWifiSignal(true, -60);
    display.setAppLink(CompanionLink::Disconnected);
    display.setMonitoringHealth(HookHealth::Recent, 5, true);
    const auto activity = display.activityGeneration();
    display.touch(300, 20, fakeMillis);
    assert(screen.sceneText.find("Wi-Fi: connected") != std::string::npos);
    assert(screen.sceneText.find("App: disconnected") != std::string::npos);
    assert(screen.sceneText.find("Hooks: unavailable") != std::string::npos);
    assert(screen.sceneText.find("Coverage: unknown") != std::string::npos);
    display.setAppLink(CompanionLink::Connected);
    assert(screen.sceneText.find("App: connected") != std::string::npos);
    assert(screen.sceneText.find("Hooks: event") != std::string::npos);
    display.setMonitoringHealth(HookHealth::Stale, 120, false);
    assert(screen.sceneText.find("Hooks: stale") != std::string::npos);
    assert(screen.sceneText.find("Display: demo") != std::string::npos);
    display.setAppLink(CompanionLink::Stale);
    display.show(CompanionMood::Offline, "Status unavailable");
    assert(screen.sceneText.find("App: stale") != std::string::npos);
    assert(screen.sceneText.find("Hooks: unavailable") != std::string::npos);
    display.setWifiSignal(false, 0);
    assert(screen.sceneText.find("Wi-Fi: disconnected") != std::string::npos);
    assert(display.activityGeneration() == activity);
    display.touch(10, 180, fakeMillis);
    assert(screen.message == "Status unavailable");

    TFT_eSPI pageScreen;
    CompanionDisplay pages(pageScreen);
    assert(pages.begin());
    CompanionAgent agents[2];
    agents[0].id = agents[0].session = 1;
    agents[1].id = agents[1].session = 2;
    pages.setAgents(agents, 2, 4, 0, 0, true);
    CompanionHistoryEvent events[2];
    pages.setHistory(events, 2, 4, true);
    pages.touch(10, 180, fakeMillis);
    pages.touch(220, 145, fakeMillis);
    pages.touch(240, 180, fakeMillis);
    std::vector<std::pair<bool, int>> sent;
    assert(sendPendingPageRequests(pages, [&](bool history, int offset) {
        sent.emplace_back(history, offset);
        return true;
    }));
    assert(sent.size() == 1 && sent[0].first && sent[0].second == 2);
    pages.setHistory(events, 2, 4, true, 2);
    pages.touch(10, 180, fakeMillis);
    pages.touch(240, 180, fakeMillis);
    sent.clear();
    assert(sendPendingPageRequests(pages, [&](bool history, int offset) {
        sent.emplace_back(history, offset);
        return true;
    }));
    assert(sent.size() == 1 && !sent[0].first && sent[0].second == 2);
}
