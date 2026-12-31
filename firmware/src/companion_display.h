#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "companion_character.h"

enum class CompanionMood {
    Offline,
    Unknown,
    Idle,
    Busy,
    InputRequested,
    Happy,
    Error,
};
enum class CompanionLink { Unconfigured, Connecting, Connected, Disconnected, Stale };
enum class HookHealth { Unavailable, None, Recent, Stale, ClockUnknown };

struct CompanionAgent {
    int id = 0;
    int session = 0;
    bool child = false;
    char state = 'u';
    int age = 0;
    char folder[17] = {};
};

struct CompanionHistoryEvent {
    int id = 0;
    int session = 0;
    bool child = false;
    char code = 0;
    int age = 0;
    char folder[17] = {};
};

class CompanionDisplay {
public:
    using AnimationRandom = uint32_t (*)();
    explicit CompanionDisplay(TFT_eSPI& screen, AnimationRandom random = nullptr)
        : screen_(screen), buffer_(&screen), random_(random) {}

    bool begin();
    void show(CompanionMood mood, const char* message);
    void tick(unsigned long now);
    void setWifiSignal(bool connected, int rssi);
    void setAppLink(CompanionLink state);
    void setMonitoringHealth(HookHealth state, int age, bool live);
    void setCharacter(CompanionCharacter character);
    void setAgents(const CompanionAgent* agents, int count, int total, int working, int input, bool available, int offset = 0, bool partial = false);
    void setHistory(const CompanionHistoryEvent* events, int count, int total, bool available, int offset = 0);
    void touch(int x, int y, unsigned long now);
    bool takePageRequest(int& offset);
    bool takeHistoryRequest(int& offset);
    bool hasActiveAgentOrAlert() const;
    uint32_t activityGeneration() const { return activityGeneration_; }

private:
    enum class IdleScene { Rest, Snack, Nap, Groom, Zoom };
    enum class Surprise { None, Cursor, Bug, Yarn, ScreenTap };
    enum class WorkScene { Keyboard, Headset, Book, Notes };
    enum class Celebration { Fish, Confetti, Dance, Trophy };
    enum class Attention { Wave, ScreenTap, Meow };
    enum class Page { Cat, List, Detail, History, Health };
    void drawScene(bool blink);
    void drawAgents();
    void drawCat(int x, int y, bool blink, bool raisedPaw);
    void drawRaccoon(int x, int y, bool blink, bool raisedPaw);
    void drawLabrador(int x, int y, bool blink, bool raisedPaw);
    void drawBunny(int x, int y, bool blink, bool raisedPaw);
    void drawCarrot(int x, int y);
    void drawTreasure(int x, int y);
    void drawBone(int x, int y);
    void drawFish(int x, int y);
    void drawScreenTap();
    void drawWifiSignal();
    void drawMessage(const char* message);
    bool updateUnknownEligibility(unsigned long now);
    void resetAnimation(unsigned long now);
    uint32_t animationRandom();
    int chooseScene(int previous, bool selected);

    TFT_eSPI& screen_;
    TFT_eSprite buffer_;
    AnimationRandom random_;
    uint32_t randomState_ = 0x4c6f7665;
    bool ready_ = false;
    bool wifiConnected_ = false;
    bool wifiKnown_ = false;
    CompanionLink appLink_ = CompanionLink::Unconfigured;
    HookHealth hookHealth_ = HookHealth::Unavailable;
    int hookAge_ = -1;
    bool healthLive_ = true;
    int wifiBars_ = -2;
    CompanionMood mood_ = CompanionMood::Offline;
    CompanionCharacter character_ = CompanionCharacter::Cat;
    CompanionMood reportedMood_ = CompanionMood::Offline;
    uint32_t activityGeneration_ = 0;
    uint32_t unknownSince_ = 0;
    uint32_t attentionAt_ = 0;
    bool unknownTiming_ = false;
    bool unknownIdle_ = false;
    unsigned long blinkAt_ = 0;
    unsigned long sceneAt_ = 0;
    unsigned long frameAt_ = 0;
    unsigned long petAt_ = 0;
    unsigned long firstPetAt_ = 0;
    unsigned long lastPetAt_ = 0;
    unsigned long heartAt_ = 0;
    unsigned long surpriseAt_ = 0;
    unsigned long lastSurpriseAt_ = 0;
    unsigned long workSceneAt_ = 0;
    bool blinking_ = false;
    bool alternateFrame_ = false;
    bool petting_ = false;
    bool heart_ = false;
    int petCount_ = 0;
    IdleScene scene_ = IdleScene::Rest;
    Surprise surprise_ = Surprise::None;
    WorkScene workScene_ = WorkScene::Keyboard;
    Celebration celebration_ = Celebration::Fish;
    Attention attention_ = Attention::Wave;
    bool workSelected_ = false, celebrationSelected_ = false;
    int nextSurprise_ = 0;
    Page page_ = Page::Cat;
    CompanionAgent agents_[2];
    CompanionHistoryEvent history_[2];
    int historyCount_ = 0, historyTotal_ = 0, historyOffset_ = 0, requestedHistoryOffset_ = 0;
    bool historyAvailable_ = false, historyPending_ = false, historyWaiting_ = false;
    int count_ = 0, total_ = 0, working_ = 0, input_ = 0, offset_ = 0, selectedId_ = 0;
    int requestedOffset_ = 0;
    bool pagePending_ = false, pageWaiting_ = false, selectionGone_ = false;
    bool rosterAvailable_ = false, rosterPartial_ = false;
    char message_[77] = {};
};
