#include "companion_network.h"
#include "companion_history.h"
#include "companion_health.h"
#include "companion_page_requests.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <time.h>

namespace {
constexpr size_t setupLimit = 4096;
constexpr size_t snapshotLimit = 2048;
constexpr unsigned long staleAfter = 8000;
constexpr unsigned long wifiSignalInterval = 5000;
constexpr char serverName[] = "github-companion.local";
}

void CompanionNetwork::begin() {
    if (!preferences_.begin("companion", false)) {
        offline("Storage unavailable", CompanionLink::Unconfigured);
        return;
    }
    provisioned_ = preferences_.getBool("valid", false);
    if (!provisioned_) return;
    ssid_ = preferences_.getString("ssid");
    password_ = preferences_.getString("password");
    host_ = preferences_.getString("host");
    certificate_ = preferences_.getString("certificate");
    token_ = preferences_.getString("token");
    port_ = preferences_.getUShort("port");
    if (ssid_.isEmpty() || host_.isEmpty() || certificate_.isEmpty() ||
        token_.length() != 64 || port_ == 0) {
        provisioned_ = false;
        offline("Invalid setup", CompanionLink::Unconfigured);
    }
}

void CompanionNetwork::offline(const char* message, CompanionLink link) {
    client_.stop();
    hasSnapshot_ = false;
    epoch_ = "";
    lastSequence_ = -1;
    staleStatus_ = link == CompanionLink::Stale;
    display_.setAppLink(link);
    display_.setMonitoringHealth(HookHealth::Unavailable, -1, true);
    display_.setAgents(nullptr, 0, 0, 0, 0, false);
    display_.setHistory(nullptr, 0, 0, false);
    display_.show(CompanionMood::Offline, message);
}

void CompanionNetwork::readSetup() {
    while (Serial.available()) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n') {
            if (!serialOverflow_ && !serialLine_.isEmpty()) saveSetup(serialLine_.c_str());
            else if (serialOverflow_) Serial.println("Companion: setup too large");
            serialLine_ = "";
            serialOverflow_ = false;
        } else if (c != '\r' && !serialOverflow_) {
            if (serialLine_.length() >= setupLimit) {
                serialLine_ = "";
                serialOverflow_ = true;
            } else serialLine_ += c;
        }
    }
}

void CompanionNetwork::saveSetup(const char* line) {
    DynamicJsonDocument doc(6144);
    if (deserializeJson(doc, line) || doc["version"] != 1) {
        Serial.println("Companion: invalid setup");
        return;
    }
    const char* ssid = doc["ssid"] | "";
    const char* password = doc["password"] | "";
    const char* host = doc["host"] | "";
    const char* certificate = doc["certificate"] | "";
    const char* token = doc["token"] | "";
    const int port = doc["port"] | 0;
    IPAddress ip;
    if (!*ssid || strlen(ssid) > 32 || strlen(password) < 8 || strlen(password) > 63 ||
        !ip.fromString(host) || strlen(certificate) < 100 || strlen(certificate) > 2500 ||
        strlen(token) != 64 || port < 1 || port > 65535) {
        Serial.println("Companion: invalid setup fields");
        return;
    }
    if (!preferences_.putBool("valid", false) ||
        !preferences_.putString("ssid", ssid) ||
        preferences_.putString("password", password) != strlen(password) ||
        !preferences_.putString("host", host) ||
        !preferences_.putString("certificate", certificate) ||
        !preferences_.putString("token", token) ||
        !preferences_.putUShort("port", static_cast<uint16_t>(port)) ||
        !preferences_.putBool("valid", true)) {
        provisioned_ = false;
        offline("Setup storage failed", CompanionLink::Unconfigured);
        Serial.println("Companion: setup storage failed");
        return;
    }
    ssid_ = ssid;
    password_ = password;
    host_ = host;
    certificate_ = certificate;
    token_ = token;
    port_ = static_cast<uint16_t>(port);
    provisioned_ = true;
    wifiStarted_ = false;
    clockStarted_ = false;
    retryAt_ = 0;
    retryDelay_ = 2000;
    WiFi.disconnect();
    offline("Connecting", CompanionLink::Connecting);
    Serial.println("Companion: setup saved");
}

void CompanionNetwork::readSnapshots(unsigned long now) {
    while (client_.available()) {
        const char c = static_cast<char>(client_.read());
        if (c == '\n') {
            if (networkOverflow_) {
                offline("Invalid snapshot");
                return;
            }
            DynamicJsonDocument doc(4096);
            const auto result = deserializeJson(doc, networkLine_);
            networkLine_ = "";
            const char* epoch = doc["epoch"] | "";
            const char* mood = doc["mood"] | "";
            const char* message = doc["message"] | "";
            CompanionCharacter character;
            if ((doc.containsKey("character") && !doc["character"].is<const char*>()) ||
                !parseCharacter(doc.containsKey("character") ? doc["character"].as<const char*>() : nullptr, character)) {
                offline("Invalid character");
                return;
            }
            if (result || doc["version"] != 1 || strlen(epoch) != 32 ||
                !doc["sequence"].is<int64_t>() || strlen(message) > 76 ||
                (epoch_.length() && epoch_ != epoch)) {
                offline("Invalid snapshot");
                return;
            }
            const int64_t sequence = doc["sequence"];
            if (sequence < 0 || sequence < lastSequence_) {
                offline("Out-of-order status");
                return;
            }
            CompanionMood expression;
            if (!strcmp(mood, "idle")) expression = CompanionMood::Idle;
            else if (!strcmp(mood, "busy")) expression = CompanionMood::Busy;
            else if (!strcmp(mood, "input")) expression = CompanionMood::InputRequested;
            else if (!strcmp(mood, "happy")) expression = CompanionMood::Happy;
            else if (!strcmp(mood, "error")) expression = CompanionMood::Error;
            else if (!strcmp(mood, "unknown")) expression = CompanionMood::Unknown;
            else {
                offline("Unknown status");
                return;
            }
            if (!hasSnapshot_ || sequence > lastSequence_) {
                CompanionAgent agents[2];
                int count = 0, total = 0, working = 0, input = 0, offset = 0;
                if (!doc["observed"].isNull()) {
                    JsonObject observed = doc["observed"].as<JsonObject>();
                    JsonArray list = observed["agents"].as<JsonArray>();
                    if (observed.isNull() || list.isNull() || list.size() > 2 ||
                        !observed["total"].is<int>() || !observed["working"].is<int>() ||
                        !observed["input"].is<int>() || !observed["offset"].is<int>() ||
                        !observed["partial"].is<bool>()) {
                        offline("Invalid agent list");
                        return;
                    }
                    total = observed["total"];
                    working = observed["working"];
                    input = observed["input"];
                    offset = observed["offset"];
                    if (total < static_cast<int>(list.size()) || total > 256 ||
                        offset < 0 || offset % 2 != 0 || (total == 0 ? offset != 0 : offset >= total) ||
                        offset + static_cast<int>(list.size()) > total ||
                        working < 0 || working > total || input < 0 || input > total) {
                        offline("Invalid agent count");
                        return;
                    }
                    for (JsonObject item : list) {
                        const char* state = item["state"] | "";
                        if (!item["id"].is<int>() || !item["root"].is<int>() ||
                            !item["child"].is<bool>() || !item["age"].is<int>() ||
                            item["id"].as<int>() <= 0 || item["root"].as<int>() <= 0 ||
                            item["age"].as<int>() < 0 || item["age"].as<int>() > 120 ||
                            strlen(state) != 1 || !strchr("witdeu", state[0])) {
                            offline("Invalid agent entry");
                            return;
                        }
                        for (int i = 0; i < count; ++i)
                            if (agents[i].id == item["id"].as<int>()) {
                                offline("Invalid agent entry");
                                return;
                            }
                        agents[count].id = item["id"].as<int>();
                        agents[count].session = item["root"].as<int>();
                        agents[count].child = item["child"].as<bool>();
                        agents[count].state = state[0];
                        agents[count].age = item["age"].as<int>();
                        if (!item["folder"].isNull()) {
                            if (!item["folder"].is<const char*>()) {
                                offline("Invalid agent folder");
                                return;
                            }
                            const char* folder = item["folder"];
                            size_t length = strlen(folder);
                            if (length == 0 || length > 16) {
                                offline("Invalid agent folder");
                                return;
                            }
                            for (size_t j = 0; j < length; ++j)
                                if (folder[j] < 32 || folder[j] > 126 || folder[j] == '/' ||
                                    folder[j] == '\\' || folder[j] == ':') {
                                    offline("Invalid agent folder");
                                    return;
                                }
                            memcpy(agents[count].folder, folder, length + 1);
                        }
                        ++count;
                    }
                }
                CompanionHistoryEvent events[2];
                int historyCount = 0, historyTotal = 0, historyOffset = 0;
                const bool historyAvailable = !doc["history"].isNull();
                if (historyAvailable && !parseHistory(doc["history"], events, historyCount, historyTotal, historyOffset)) {
                    offline("Invalid history");
                    return;
                }
                HookHealth hookHealth = HookHealth::Unavailable;
                int hookAge = -1;
                bool healthLive = true;
                if (!doc["health"].isNull() &&
                    !parseMonitoringHealth(doc["health"], hookHealth, hookAge, healthLive)) {
                    offline("Invalid health");
                    return;
                }
                display_.setHistory(events, historyCount, historyTotal, historyAvailable, historyOffset);
                display_.setAgents(agents, count, total, working, input, !doc["observed"].isNull(), offset,
                                   doc["observed"]["partial"] | false);
                display_.setCharacter(character);
                display_.setMonitoringHealth(hookHealth, hookAge, healthLive);
                if (!hasSnapshot_ || lastMood_ != mood || lastMessage_ != message)
                    display_.show(expression, message);
                lastMood_ = mood;
                lastMessage_ = message;
                lastCharacter_ = character;
            } else if (lastMood_ != mood || lastMessage_ != message || lastCharacter_ != character) {
                offline("Invalid status sequence");
                return;
            }
            if (!hasSnapshot_) {
                Serial.printf("Companion: status received; free heap %u, largest block %u\n",
                              ESP.getFreeHeap(), ESP.getMaxAllocHeap());
            }
            epoch_ = epoch;
            lastSequence_ = sequence;
            hasSnapshot_ = true;
            lastSnapshotAt_ = now;
            staleStatus_ = false;
            display_.setAppLink(CompanionLink::Connected);
        } else if (c != '\r' && !networkOverflow_) {
            if (networkLine_.length() >= snapshotLimit) {
                networkLine_ = "";
                networkOverflow_ = true;
            } else networkLine_ += c;
        }
    }
}

void CompanionNetwork::tick(unsigned long now) {
    readSetup();
    const bool wifiConnected = WiFi.status() == WL_CONNECTED;
    if (!wifiConnected) {
        wifiSignalConnected_ = false;
        display_.setWifiSignal(false, 0);
    } else if (!wifiSignalConnected_ || now - wifiSignalAt_ >= wifiSignalInterval) {
        wifiSignalConnected_ = true;
        wifiSignalAt_ = now;
        display_.setWifiSignal(true, WiFi.RSSI());
    }
    if (!provisioned_) return;
    if (!wifiStarted_) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid_.c_str(), password_.c_str());
        wifiStarted_ = true;
        offline("Connecting Wi-Fi", CompanionLink::Connecting);
    }
    if (!wifiConnected) {
        if (client_.connected() || hasSnapshot_ || staleStatus_) offline("Wi-Fi disconnected");
        else display_.setAppLink(CompanionLink::Disconnected);
        clockStarted_ = false;
        return;
    }
    if (!clockStarted_) {
        configTime(0, 0, "pool.ntp.org", "time.google.com");
        clockStarted_ = true;
        offline("Waiting for time", CompanionLink::Connecting);
    }
    if (time(nullptr) < 1700000000) return;
    if (!client_.connected()) {
        if (hasSnapshot_) offline("Host disconnected");
        if (static_cast<long>(now - retryAt_) < 0) return;
        IPAddress ip;
        if (!ip.fromString(host_)) { offline("Invalid host"); return; }
        client_.setTimeout(3);
        client_.setHandshakeTimeout(3);
        if (!client_.connect(ip, port_, serverName, certificate_.c_str(), nullptr, nullptr)) {
            offline("Host unavailable", staleStatus_ ? CompanionLink::Stale : CompanionLink::Disconnected);
            retryAt_ = millis() + retryDelay_;
            retryDelay_ = min(retryDelay_ * 2, 30000UL);
            return;
        }
        retryDelay_ = 2000;
        display_.setAppLink(staleStatus_ ? CompanionLink::Stale : CompanionLink::Connecting);
        networkLine_ = "";
        networkOverflow_ = false;
        StaticJsonDocument<384> hello;
        hello["token"] = token_;
        hello["agents"] = true;
        hello["labrador"] = true;
        hello["bunny"] = true;
        hello["history"] = true;
        hello["health"] = true;
        if (hello.overflowed() || serializeJson(hello, client_) == 0 || client_.print('\n') != 1) {
            offline("Handshake failed");
            return;
        }
        lastSnapshotAt_ = millis();
    }
    const unsigned long current = millis();
    if (!sendPendingPageRequests(display_, [this](bool history, int offset) {
        StaticJsonDocument<64> request;
        request[history ? "history" : "offset"] = offset;
        return serializeJson(request, client_) != 0 && client_.print('\n') == 1;
    })) {
        offline("Page request failed");
        return;
    }
    readSnapshots(current);
    if (client_.connected() && millis() - lastSnapshotAt_ >= staleAfter)
        offline("Status unavailable", CompanionLink::Stale);
}
