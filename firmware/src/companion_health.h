#pragma once

#include <ArduinoJson.h>
#include <cstring>
#include "companion_display.h"

inline bool parseMonitoringHealth(JsonVariantConst value, HookHealth& state, int& age, bool& live) {
    JsonObjectConst health = value.as<JsonObjectConst>();
    const char* events = health["events"] | "";
    const char* coverage = health["coverage"] | "";
    if (health.isNull() || !health["age"].is<int>() || !health["live"].is<bool>() ||
        std::strcmp(coverage, "unknown") != 0)
        return false;
    age = health["age"];
    live = health["live"];
    if (!std::strcmp(events, "none") && age == -1) state = HookHealth::None;
    else if (!std::strcmp(events, "clock") && age == -1) state = HookHealth::ClockUnknown;
    else if (!std::strcmp(events, "recent") && age >= 0 && age < 120) state = HookHealth::Recent;
    else if (!std::strcmp(events, "stale") && age >= 120 && age <= 8640000) state = HookHealth::Stale;
    else return false;
    return true;
}
