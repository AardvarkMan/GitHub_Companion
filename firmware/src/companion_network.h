#pragma once

#include "companion_display.h"
#include <WiFiClientSecure.h>
#include <Preferences.h>

class CompanionNetwork {
public:
    explicit CompanionNetwork(CompanionDisplay& display) : display_(display) {}
    void begin();
    void tick(unsigned long now);

private:
    void readSetup();
    void saveSetup(const char* line);
    void readSnapshots(unsigned long now);
    void offline(const char* message, CompanionLink link = CompanionLink::Disconnected);

    CompanionDisplay& display_;
    Preferences preferences_;
    WiFiClientSecure client_;
    String ssid_, password_, host_, certificate_, token_;
    String serialLine_, networkLine_, epoch_, lastMessage_, lastMood_;
    CompanionCharacter lastCharacter_ = CompanionCharacter::Cat;
    uint16_t port_ = 0;
    unsigned long retryAt_ = 0, lastSnapshotAt_ = 0, retryDelay_ = 2000;
    unsigned long wifiSignalAt_ = 0;
    int64_t lastSequence_ = -1;
    bool provisioned_ = false, wifiStarted_ = false, clockStarted_ = false;
    bool wifiSignalConnected_ = false;
    bool staleStatus_ = false;
    bool serialOverflow_ = false, networkOverflow_ = false, hasSnapshot_ = false;
};
