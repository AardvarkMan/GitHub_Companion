#pragma once

#include <ArduinoJson.h>
#include <cstring>
#include "companion_display.h"

inline bool parseHistory(JsonVariantConst value, CompanionHistoryEvent (&events)[2],
                         int& count, int& total, int& offset) {
    JsonObjectConst history = value.as<JsonObjectConst>();
    JsonArrayConst list = history["events"].as<JsonArrayConst>();
    if (history.isNull() || list.isNull() || list.size() > 2 ||
        !history["total"].is<int>() || !history["offset"].is<int>())
        return false;
    total = history["total"];
    offset = history["offset"];
    if (total < static_cast<int>(list.size()) || total > 32 ||
        offset < 0 || offset % 2 != 0 || (total == 0 ? offset != 0 : offset >= total) ||
        offset + static_cast<int>(list.size()) > total)
        return false;
    count = 0;
    for (JsonObjectConst item : list) {
        const char* code = item["code"] | "";
        if (!item["id"].is<int>() || item["id"].as<int>() <= 0 ||
            !item["root"].is<int>() || item["root"].as<int>() <= 0 ||
            !item["child"].is<bool>() || !item["age"].is<int>() ||
            item["age"].as<int>() < 0 || item["age"].as<int>() > 8640000 ||
            strlen(code) != 1 || !strchr("spbfitex", code[0]))
            return false;
        auto& event = events[count++];
        event = {};
        event.id = item["id"];
        event.session = item["root"];
        event.child = item["child"];
        event.age = item["age"];
        event.code = code[0];
        if (!item["folder"].isNull()) {
            if (!item["folder"].is<const char*>()) return false;
            const char* folder = item["folder"];
            size_t length = strlen(folder);
            if (length == 0 || length > 16) return false;
            for (size_t j = 0; j < length; ++j)
                if (folder[j] < 32 || folder[j] > 126 || folder[j] == '/' ||
                    folder[j] == '\\' || folder[j] == ':')
                    return false;
            memcpy(event.folder, folder, length + 1);
        }
    }
    return true;
}
