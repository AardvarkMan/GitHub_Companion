#include "companion_display.h"

namespace {
constexpr int sceneBottom = 155;
constexpr int messageTop = 165;
constexpr int wifiTouchLeft = 276;
constexpr int wifiTouchBottom = 40;
constexpr unsigned long blinkInterval = 4000;
constexpr unsigned long blinkDuration = 150;
constexpr unsigned long sceneDuration = 10000;
constexpr unsigned long workSceneDuration = 12000;
constexpr uint32_t attentionSceneDuration = 5000;
constexpr unsigned long petDuration = 1800;
constexpr unsigned long petWindow = 5000;
constexpr unsigned long petDebounce = 180;
constexpr unsigned long heartDuration = 1500;
constexpr unsigned long surpriseInterval = 120000;
constexpr unsigned long surpriseDuration = 5000;
constexpr uint32_t unknownIdleDelay = 300000;
constexpr uint16_t catColor = 0xB5B6;
constexpr uint16_t catShadow = 0x4208;
constexpr uint16_t detail = TFT_BLACK;
constexpr uint16_t accent = 0x07FF;
constexpr uint16_t fishColor = 0xFDA0;
constexpr uint16_t heartColor = 0xF9D0;
constexpr uint16_t raccoonFur = 0x9CF3;
constexpr uint16_t raccoonLight = 0xD6BA;
constexpr uint16_t raccoonMask = 0x39E7;
constexpr uint16_t labFur = 0xED6C;
constexpr uint16_t labLight = 0xFFB8;
constexpr uint16_t labShadow = 0x9C84;
constexpr uint16_t bunnyFur = 0xDEFB;
constexpr uint16_t bunnyShadow = 0x94B2;
constexpr uint16_t bunnyPink = 0xFBD3;
constexpr uint16_t carrotLeaf = 0x4D24;

struct MessageLines {
    char text[3][51] = {};
    int count = 0;
};

bool appendWords(MessageLines& lines, const char* text, size_t length, int width, bool newLine) {
    if (newLine && lines.count) {
        if (lines.count == 3) return false;
        ++lines.count;
    } else if (!lines.count) {
        lines.count = 1;
    }
    size_t i = 0;
    while (i < length) {
        while (i < length && text[i] == ' ') ++i;
        if (i == length) break;
        size_t end = i;
        while (end < length && text[end] != ' ') ++end;
        const int wordLength = static_cast<int>(end - i);
        if (wordLength > width) return false;
        char* line = lines.text[lines.count - 1];
        int used = static_cast<int>(strlen(line));
        if (used && used + 1 + wordLength > width) {
            if (lines.count == 3) return false;
            line = lines.text[lines.count++];
            used = 0;
        }
        if (used) line[used++] = ' ';
        for (; i < end; ++i) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            line[used++] = c >= 32 && c <= 126 ? c : '?';
        }
        line[used] = '\0';
    }
    return true;
}

bool layoutMessage(MessageLines& lines, const char* message, const char* countsStart,
                   int working, int input, bool partial, int width) {
    const size_t statusLength = countsStart ? static_cast<size_t>(countsStart - message) : strlen(message);
    if (!appendWords(lines, message, statusLength, width, false)) return false;
    if (!countsStart) return true;

    char counts[64];
    snprintf(counts, sizeof(counts), "Observed %d work, %d input%s",
             working, input, partial ? " (partial)" : "");
    if (strlen(counts) <= static_cast<size_t>(width))
        return appendWords(lines, counts, strlen(counts), width, true);

    snprintf(counts, sizeof(counts), "Observed %d working", working);
    if (!appendWords(lines, counts, strlen(counts), width, true)) return false;
    snprintf(counts, sizeof(counts), "%d input%s", input, partial ? " (partial)" : "");
    return appendWords(lines, counts, strlen(counts), width, true);
}
}

void CompanionDisplay::setCharacter(CompanionCharacter character) {
    if (character_ == character) return;
    character_ = character;
    if (ready_ && page_ == Page::Cat) drawScene(blinking_);
}

void CompanionDisplay::setWifiSignal(bool connected, int rssi) {
    const int bars = !connected ? -1 : rssi >= 0 || rssi < -127 ? -2 :
        rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
    const bool wifiChanged = !wifiKnown_ || wifiConnected_ != connected;
    wifiKnown_ = true;
    wifiConnected_ = connected;
    const bool presentationChanged = updateUnknownEligibility(millis());
    if (presentationChanged) {
        mood_ = reportedMood_;
        petCount_ = 0;
        resetAnimation(millis());
    }
    if (bars == wifiBars_ && !presentationChanged && !wifiChanged) return;
    wifiBars_ = bars;
    if (ready_ && (page_ == Page::Cat || page_ == Page::Health)) drawScene(blinking_);
}

void CompanionDisplay::setAppLink(CompanionLink state) {
    if (appLink_ == state) return;
    appLink_ = state;
    if (ready_ && page_ == Page::Health) drawScene(false);
}

void CompanionDisplay::setMonitoringHealth(HookHealth state, int age, bool live) {
    if (hookHealth_ == state && hookAge_ == age && healthLive_ == live) return;
    hookHealth_ = state;
    hookAge_ = age;
    healthLive_ = live;
    if (ready_ && page_ == Page::Health) drawScene(false);
}

bool CompanionDisplay::updateUnknownEligibility(unsigned long now) {
    constexpr char status[] = "Monitoring status unknown";
    const size_t length = sizeof(status) - 1;
    const bool eligible = wifiConnected_ && reportedMood_ == CompanionMood::Unknown && working_ == 0 && input_ == 0 &&
        strncmp(message_, status, length) == 0 && (message_[length] == '\0' || message_[length] == ';');
    if (eligible) {
        if (!unknownTiming_) {
            unknownTiming_ = true;
            unknownSince_ = static_cast<uint32_t>(now);
        }
        return false;
    }
    unknownTiming_ = false;
    const bool changed = unknownIdle_;
    unknownIdle_ = false;
    return changed;
}

void CompanionDisplay::resetAnimation(unsigned long now) {
    petting_ = false;
    heart_ = false;
    surprise_ = Surprise::None;
    blinking_ = false;
    alternateFrame_ = false;
    scene_ = IdleScene::Rest;
    sceneAt_ = frameAt_ = blinkAt_ = now;
}

uint32_t CompanionDisplay::animationRandom() {
    if (random_) return random_();
    randomState_ ^= randomState_ << 13;
    randomState_ ^= randomState_ >> 17;
    randomState_ ^= randomState_ << 5;
    return randomState_;
}

int CompanionDisplay::chooseScene(int previous, bool selected) {
    const uint32_t value = animationRandom();
    return selected ? (previous + 1 + value % 3) % 4 : value % 4;
}

bool CompanionDisplay::begin() {
    screen_.init();
    screen_.setRotation(1);
    screen_.fillScreen(TFT_BLACK);
    screen_.setTextColor(TFT_WHITE, TFT_BLACK);
    screen_.setTextDatum(TL_DATUM);
    screen_.setTextSize(2);
    buffer_.setColorDepth(8);
    if (!buffer_.createSprite(screen_.width(), sceneBottom)) {
        drawMessage("Display buffer unavailable");
        return false;
    }
    ready_ = true;
    show(CompanionMood::Offline, "Companion offline");
    blinkAt_ = millis();
    return true;
}

void CompanionDisplay::show(CompanionMood mood, const char* message) {
    if (!ready_) return;
    const bool moodChanged = mood != reportedMood_;
    if (moodChanged && (mood == CompanionMood::InputRequested || mood == CompanionMood::Error ||
                        ((mood == CompanionMood::Offline || mood == CompanionMood::Unknown) && page_ != Page::Health)))
        page_ = Page::Cat;
    reportedMood_ = mood;
    if (hasActiveAgentOrAlert()) ++activityGeneration_;
    strncpy(message_, message ? message : "", sizeof(message_) - 1);
    message_[sizeof(message_) - 1] = '\0';
    const unsigned long now = millis();
    const bool presentationChanged = updateUnknownEligibility(now);
    if (!moodChanged && !presentationChanged &&
        (mood == CompanionMood::Unknown || mood == CompanionMood::Idle || mood == CompanionMood::Busy ||
         mood == CompanionMood::Happy || mood == CompanionMood::InputRequested)) {
        drawMessage(page_ == Page::Cat ? message_ : page_ == Page::Detail ? "Back" : "Back       Prev       Next");
        return;
    }
    if (moodChanged && mood == CompanionMood::Busy) {
        workScene_ = static_cast<WorkScene>(chooseScene(static_cast<int>(workScene_), workSelected_));
        workSelected_ = true;
        workSceneAt_ = now;
    } else if (moodChanged && mood == CompanionMood::Happy) {
        celebration_ = static_cast<Celebration>(chooseScene(static_cast<int>(celebration_), celebrationSelected_));
        celebrationSelected_ = true;
    } else if (moodChanged && mood == CompanionMood::InputRequested) {
        attention_ = Attention::Wave;
        attentionAt_ = static_cast<uint32_t>(now);
    }
    if (moodChanged || presentationChanged) petCount_ = 0;
    mood_ = unknownIdle_ ? CompanionMood::Idle : mood;
    if (mood_ == CompanionMood::Idle) lastSurpriseAt_ = now;
    resetAnimation(now);
    drawScene(false);
    drawMessage(page_ == Page::Cat ? message_ : page_ == Page::Detail ? "Back" : "Back       Prev       Next");
}

void CompanionDisplay::tick(unsigned long now) {
    if (!ready_) return;
    if (unknownTiming_ && !unknownIdle_ &&
        static_cast<uint32_t>(static_cast<uint32_t>(now) - unknownSince_) >= unknownIdleDelay) {
        unknownIdle_ = true;
        mood_ = CompanionMood::Idle;
        petCount_ = 0;
        lastSurpriseAt_ = now;
        resetAnimation(now);
        if (page_ == Page::Cat) drawScene(false);
    }
    if (page_ != Page::Cat) return;
    bool reactionChanged = false;
    if (petting_ && now - petAt_ >= petDuration) {
        petting_ = false;
        reactionChanged = true;
    }
    if (heart_ && now - heartAt_ >= heartDuration) {
        heart_ = false;
        reactionChanged = true;
    }
    if (petCount_ && now - firstPetAt_ > petWindow) petCount_ = 0;
    if (reactionChanged) drawScene(blinking_);
    if (mood_ == CompanionMood::InputRequested &&
        static_cast<uint32_t>(static_cast<uint32_t>(now) - attentionAt_) >= attentionSceneDuration) {
        attention_ = static_cast<Attention>((static_cast<int>(attention_) + 1) % 3);
        attentionAt_ = static_cast<uint32_t>(now);
        frameAt_ = now;
        alternateFrame_ = false;
        drawScene(blinking_);
        return;
    }
    if (mood_ == CompanionMood::Busy && !petting_ && now - workSceneAt_ >= workSceneDuration) {
        workScene_ = static_cast<WorkScene>(chooseScene(static_cast<int>(workScene_), true));
        workSceneAt_ = frameAt_ = now;
        alternateFrame_ = false;
        drawScene(blinking_);
        return;
    }
    if (mood_ == CompanionMood::Idle && surprise_ != Surprise::None &&
        now - surpriseAt_ >= surpriseDuration) {
        surprise_ = Surprise::None;
        sceneAt_ = frameAt_ = blinkAt_ = now;
        alternateFrame_ = blinking_ = false;
        drawScene(false);
        return;
    }
    if (mood_ == CompanionMood::Idle && surprise_ == Surprise::None && !petting_ &&
        now - lastSurpriseAt_ >= surpriseInterval) {
        surprise_ = static_cast<Surprise>(1 + nextSurprise_);
        nextSurprise_ = (nextSurprise_ + 1) % 4;
        surpriseAt_ = lastSurpriseAt_ = frameAt_ = now;
        alternateFrame_ = blinking_ = false;
        drawScene(false);
        return;
    }
    if (mood_ == CompanionMood::Idle && surprise_ == Surprise::None && now - sceneAt_ >= sceneDuration) {
        scene_ = static_cast<IdleScene>((static_cast<int>(scene_) + 1) % 5);
        sceneAt_ = frameAt_ = blinkAt_ = now;
        alternateFrame_ = blinking_ = false;
        drawScene(false);
        return;
    }

    const bool animated = surprise_ != Surprise::None || mood_ == CompanionMood::Busy ||
        mood_ == CompanionMood::Happy || mood_ == CompanionMood::InputRequested ||
        (character_ != CompanionCharacter::Cat && mood_ == CompanionMood::Error) ||
        (mood_ == CompanionMood::Idle &&
         (scene_ == IdleScene::Snack || scene_ == IdleScene::Groom || scene_ == IdleScene::Zoom));
    const unsigned long frameDuration = surprise_ != Surprise::None ? 350 :
        mood_ == CompanionMood::InputRequested ? 450 :
        mood_ == CompanionMood::Idle && scene_ == IdleScene::Zoom ? 300 : 700;
    bool redraw = false;
    if (animated && now - frameAt_ >= frameDuration) {
        frameAt_ = now;
        alternateFrame_ = !alternateFrame_;
        redraw = true;
    }
    if (mood_ == CompanionMood::Idle && scene_ == IdleScene::Nap &&
        surprise_ == Surprise::None && !petting_) return;
    if (!blinking_ && now - blinkAt_ >= blinkInterval) {
        blinking_ = true;
        blinkAt_ = now;
        redraw = true;
    } else if (blinking_ && now - blinkAt_ >= blinkDuration) {
        blinking_ = false;
        blinkAt_ = now;
        redraw = true;
    }
    if (redraw) drawScene(blinking_);
}

void CompanionDisplay::drawCat(int x, int y, bool blink, bool raisedPaw) {
    const bool tailUp = alternateFrame_ && (mood_ == CompanionMood::Busy ||
        (mood_ == CompanionMood::Idle && scene_ == IdleScene::Zoom));
    buffer_.fillRect(x + 125, y + 95, 15, 10, catShadow);
    buffer_.fillRect(x + 135, y + (tailUp ? 70 : 85), 10, tailUp ? 35 : 20, catShadow);
    buffer_.fillRect(x + 130, y + (tailUp ? 65 : 80), 10, 10, catShadow);

    buffer_.fillRect(x + 25, y + 85, 100, 40, catShadow);
    buffer_.fillRect(x + 35, y + 95, 80, 30, catShadow);
    const int earLift = mood_ == CompanionMood::InputRequested ? 5 : 0;
    buffer_.fillRect(x + 20, y + 5 - earLift, 10, 45 + earLift, catColor);
    buffer_.fillRect(x + 30, y + 10 - earLift, 10, 40 + earLift, catColor);
    buffer_.fillRect(x + 40, y + 15 - earLift, 10, 35 + earLift, catColor);
    buffer_.fillRect(x + 50, y + 20 - earLift, 10, 30 + earLift, catColor);
    buffer_.fillRect(x + 120, y + 5 - earLift, 10, 45 + earLift, catColor);
    buffer_.fillRect(x + 110, y + 10 - earLift, 10, 40 + earLift, catColor);
    buffer_.fillRect(x + 100, y + 15 - earLift, 10, 35 + earLift, catColor);
    buffer_.fillRect(x + 90, y + 20 - earLift, 10, 30 + earLift, catColor);
    buffer_.fillRect(x + 25, y + 15 - earLift, 5, 25 + earLift, catShadow);
    buffer_.fillRect(x + 30, y + 20 - earLift, 10, 20 + earLift, catShadow);
    buffer_.fillRect(x + 40, y + 25 - earLift, 10, 15 + earLift, catShadow);
    buffer_.fillRect(x + 120, y + 15 - earLift, 5, 25 + earLift, catShadow);
    buffer_.fillRect(x + 110, y + 20 - earLift, 10, 20 + earLift, catShadow);
    buffer_.fillRect(x + 100, y + 25 - earLift, 10, 15 + earLift, catShadow);

    buffer_.fillRect(x + 25, y + 35, 100, 65, catColor);
    buffer_.fillRect(x + 15, y + 50, 120, 35, catColor);
    buffer_.fillRect(x + 20, y + 45, 110, 45, catColor);
    buffer_.fillRect(x + 35, y + 95, 80, 10, catColor);
    buffer_.fillRect(x + 60, y + 105, 30, 10, catColor);

    const bool happyEyes = (mood_ == CompanionMood::Happy || petting_) && !blink;
    buffer_.fillRect(x + 45, y + (happyEyes ? 60 : 55), 10, blink || happyEyes ? 5 : 10, detail);
    buffer_.fillRect(x + 95, y + (happyEyes ? 60 : 55), 10, blink || happyEyes ? 5 : 10, detail);
    if (happyEyes) {
        buffer_.fillRect(x + 50, y + 55, 5, 5, detail);
        buffer_.fillRect(x + 95, y + 55, 5, 5, detail);
    }
    buffer_.fillRect(x + 70, y + 70, 10, 5, detail);
    buffer_.fillRect(x + 73, y + 75, 4, 8, detail);
    buffer_.fillRect(x + 60, y + 80, 5, 5, detail);
    buffer_.fillRect(x + 85, y + 80, 5, 5, detail);
    buffer_.fillRect(x + 65, y + 85, 20, 4, detail);
    buffer_.fillRect(x + 20, y + 70, 15, 4, catShadow);
    buffer_.fillRect(x + 25, y + 78, 15, 4, catShadow);
    buffer_.fillRect(x + 115, y + 70, 15, 4, catShadow);
    buffer_.fillRect(x + 110, y + 78, 15, 4, catShadow);

    const int leftPawY = y + 115 + (mood_ == CompanionMood::Busy && alternateFrame_ ? -5 : 0);
    const int rightPawY = y + 115 + (mood_ == CompanionMood::Busy && !alternateFrame_ ? -5 : 0);
    buffer_.fillRect(x + 30, leftPawY, 30, 15, catColor);
    buffer_.fillRect(x + 90, rightPawY, 30, 15, catColor);
    buffer_.fillRect(x + 40, leftPawY + 10, 5, 5, catShadow);
    buffer_.fillRect(x + 105, rightPawY + 10, 5, 5, catShadow);
    if (raisedPaw) {
        const int wave = mood_ == CompanionMood::InputRequested && attention_ == Attention::Wave &&
            alternateFrame_ ? -9 : 0;
        buffer_.fillRect(x + 130, y + 80 + wave, 10, 30 - wave, catShadow);
        buffer_.fillRect(x + 135, y + 70 + wave, 15, 15, catColor);
    }
}

void CompanionDisplay::drawRaccoon(int x, int y, bool blink, bool raisedPaw) {
    const int tailY = y + ((mood_ == CompanionMood::Busy || mood_ == CompanionMood::Happy ||
                            mood_ == CompanionMood::Error) && alternateFrame_ ? 58 : 78);
    buffer_.fillRect(x + 119, tailY + 25, 30, 18, raccoonMask);
    buffer_.fillRect(x + 140, tailY + 10, 25, 30, raccoonFur);
    buffer_.fillRect(x + 145, tailY + 5, 15, 35, raccoonFur);
    buffer_.fillRect(x + 140, tailY + 13, 25, 7, raccoonMask);
    buffer_.fillRect(x + 140, tailY + 29, 25, 7, raccoonMask);

    buffer_.fillRect(x + 25, y + 85, 100, 40, raccoonMask);
    buffer_.fillRect(x + 35, y + 92, 80, 31, raccoonFur);
    buffer_.fillRect(x + 20, y + 10, 30, 38, raccoonFur);
    buffer_.fillRect(x + 25, y + 5, 20, 45, raccoonFur);
    buffer_.fillRect(x + 100, y + 10, 30, 38, raccoonFur);
    buffer_.fillRect(x + 105, y + 5, 20, 45, raccoonFur);
    buffer_.fillRect(x + 27, y + 16, 15, 25, raccoonMask);
    buffer_.fillRect(x + 108, y + 16, 15, 25, raccoonMask);
    buffer_.fillRect(x + 25, y + 32, 100, 68, raccoonFur);
    buffer_.fillRect(x + 15, y + 47, 120, 40, raccoonFur);
    buffer_.fillRect(x + 35, y + 90, 80, 15, raccoonFur);

    // The mask and pale cheeks remain visible in every expression.
    buffer_.fillRect(x + 22, y + 49, 48, 24, raccoonMask);
    buffer_.fillRect(x + 80, y + 49, 48, 24, raccoonMask);
    buffer_.fillRect(x + 25, y + 44, 40, 32, raccoonMask);
    buffer_.fillRect(x + 85, y + 44, 40, 32, raccoonMask);
    buffer_.fillRect(x + 60, y + 44, 30, 33, raccoonLight);
    buffer_.fillRect(x + 35, y + 75, 80, 24, raccoonLight);
    buffer_.fillRect(x + 45, y + 91, 60, 12, raccoonLight);
    const bool happyEyes = (mood_ == CompanionMood::Happy || petting_) && !blink;
    const int eyeY = y + (happyEyes ? 60 : 55);
    buffer_.fillRect(x + 40, eyeY, 18, blink || happyEyes ? 4 : 9, TFT_WHITE);
    buffer_.fillRect(x + 92, eyeY, 18, blink || happyEyes ? 4 : 9, TFT_WHITE);
    if (mood_ == CompanionMood::Error) {
        buffer_.fillRect(x + 40, y + (alternateFrame_ ? 47 : 49), 18, 3, fishColor);
        buffer_.fillRect(x + 92, y + (alternateFrame_ ? 49 : 47), 18, 3, fishColor);
    }
    buffer_.fillRect(x + 69, y + 72, 12, 6, detail);
    buffer_.fillRect(x + 73, y + 78, 4, 7, detail);
    buffer_.fillRect(x + 62, y + 85, 26, 4, detail);
    const int leftPawY = y + 115 + (mood_ == CompanionMood::Busy && alternateFrame_ ? -5 : 0);
    const int rightPawY = y + 115 + (mood_ == CompanionMood::Busy && !alternateFrame_ ? -5 : 0);
    buffer_.fillRect(x + 30, leftPawY, 30, 15, raccoonFur);
    buffer_.fillRect(x + 90, rightPawY, 30, 15, raccoonFur);
    for (int finger = 0; finger < 3; ++finger) {
        buffer_.fillRect(x + 35 + finger * 7, leftPawY + 9, 3, 5, raccoonMask);
        buffer_.fillRect(x + 95 + finger * 7, rightPawY + 9, 3, 5, raccoonMask);
    }
    if (raisedPaw) {
        const int wave = mood_ == CompanionMood::InputRequested && attention_ == Attention::Wave && alternateFrame_ ? -9 : 0;
        buffer_.fillRect(x + 130, y + 80 + wave, 10, 30 - wave, raccoonMask);
        buffer_.fillRect(x + 135, y + 70 + wave, 15, 15, raccoonFur);
    }
}

void CompanionDisplay::drawLabrador(int x, int y, bool blink, bool raisedPaw) {
    const int tailY = y + (alternateFrame_ ? 58 : 78);
    buffer_.fillRect(x + 115, tailY + 27, 24, 12, labShadow);
    buffer_.fillRect(x + 130, tailY + 15, 13, 28, labFur);
    buffer_.fillRect(x + 136, tailY + 8, 12, 19, labFur);
    buffer_.fillRect(x + 25, y + 87, 100, 40, labShadow);
    buffer_.fillRect(x + 35, y + 95, 80, 31, labFur);
    // Broad floppy ears frame the face.
    buffer_.fillRect(x + 8, y + 30, 30, 57, labShadow);
    buffer_.fillRect(x + 12, y + 42, 30, 53, labShadow);
    buffer_.fillRect(x + 112, y + 30, 30, 57, labShadow);
    buffer_.fillRect(x + 108, y + 42, 30, 53, labShadow);
    buffer_.fillRect(x + 30, y + 20, 90, 75, labFur);
    buffer_.fillRect(x + 22, y + 35, 106, 52, labFur);
    buffer_.fillRect(x + 40, y + 87, 70, 18, labFur);
    buffer_.fillRect(x + 43, y + 73, 64, 23, labLight);
    buffer_.fillRect(x + 53, y + 69, 44, 32, labLight);
    const bool happyEyes = (mood_ == CompanionMood::Happy || petting_) && !blink;
    buffer_.fillRect(x + 43, y + (happyEyes ? 58 : 54), 11, blink || happyEyes ? 4 : 9, detail);
    buffer_.fillRect(x + 96, y + (happyEyes ? 58 : 54), 11, blink || happyEyes ? 4 : 9, detail);
    if (mood_ == CompanionMood::Error) {
        buffer_.fillRect(x + 42, y + (alternateFrame_ ? 48 : 50), 15, 3, labShadow);
        buffer_.fillRect(x + 93, y + (alternateFrame_ ? 50 : 48), 15, 3, labShadow);
    }
    buffer_.fillRect(x + 66, y + 72, 18, 8, detail);
    buffer_.fillRect(x + 72, y + 80, 5, 6, detail);
    buffer_.fillRect(x + 60, y + 86, 30, 4, detail);
    if (mood_ == CompanionMood::Happy || petting_) {
        buffer_.fillRect(x + 70, y + 90, 10, 7, heartColor);
    }
    const int leftPawY = y + 115 + (mood_ == CompanionMood::Busy && alternateFrame_ ? -5 : 0);
    const int rightPawY = y + 115 + (mood_ == CompanionMood::Busy && !alternateFrame_ ? -5 : 0);
    buffer_.fillRect(x + 30, leftPawY, 30, 15, labFur);
    buffer_.fillRect(x + 90, rightPawY, 30, 15, labFur);
    buffer_.fillRect(x + 38, leftPawY + 10, 5, 4, labShadow);
    buffer_.fillRect(x + 103, rightPawY + 10, 5, 4, labShadow);
    if (raisedPaw) {
        const int wave = mood_ == CompanionMood::InputRequested && attention_ == Attention::Wave && alternateFrame_ ? -9 : 0;
        buffer_.fillRect(x + 130, y + 80 + wave, 10, 30 - wave, labShadow);
        buffer_.fillRect(x + 135, y + 70 + wave, 15, 15, labFur);
    }
}

void CompanionDisplay::drawBunny(int x, int y, bool blink, bool raisedPaw) {
    const int earLift = alternateFrame_ ? 4 : 0;
    buffer_.fillRect(x + 115, y + 100, 25, 22, bunnyShadow);
    buffer_.fillRect(x + 124, y + 96, 17, 18, TFT_WHITE);
    buffer_.fillRect(x + 29, y + 86, 92, 40, bunnyShadow);
    buffer_.fillRect(x + 38, y + 92, 74, 34, bunnyFur);
    buffer_.fillRect(x + 29, y + earLift, 24, 58 - earLift, bunnyShadow);
    buffer_.fillRect(x + 33, y + earLift, 16, 55 - earLift, bunnyFur);
    buffer_.fillRect(x + 37, y + 9 + earLift, 8, 35 - earLift, bunnyPink);
    buffer_.fillRect(x + 97, y + 4 - earLift, 24, 58 + earLift, bunnyShadow);
    buffer_.fillRect(x + 101, y + 4 - earLift, 16, 55 + earLift, bunnyFur);
    buffer_.fillRect(x + 105, y + 13 - earLift, 8, 35 + earLift, bunnyPink);
    buffer_.fillRect(x + 28, y + 37, 94, 60, bunnyFur);
    buffer_.fillRect(x + 19, y + 49, 112, 38, bunnyFur);
    buffer_.fillRect(x + 42, y + 87, 66, 15, bunnyFur);
    const bool happyEyes = (mood_ == CompanionMood::Happy || petting_) && !blink;
    buffer_.fillRect(x + 42, y + (happyEyes ? 62 : 58), 10, blink || happyEyes ? 4 : 9, detail);
    buffer_.fillRect(x + 98, y + (happyEyes ? 62 : 58), 10, blink || happyEyes ? 4 : 9, detail);
    if (mood_ == CompanionMood::Error) {
        buffer_.fillRect(x + 40, y + (alternateFrame_ ? 51 : 53), 15, 3, bunnyShadow);
        buffer_.fillRect(x + 95, y + (alternateFrame_ ? 53 : 51), 15, 3, bunnyShadow);
    }
    buffer_.fillRect(x + 52, y + 75, 46, 16, TFT_WHITE);
    buffer_.fillRect(x + 69, y + 74, 12, 6, bunnyPink);
    buffer_.fillRect(x + 73, y + 80, 4, 6, detail);
    buffer_.fillRect(x + 63, y + 85, 10, 3, detail);
    buffer_.fillRect(x + 77, y + 85, 10, 3, detail);
    buffer_.fillRect(x + 25, y + 78, 20, 3, bunnyShadow);
    buffer_.fillRect(x + 105, y + 78, 20, 3, bunnyShadow);
    const int leftPawY = y + 115 + (mood_ == CompanionMood::Busy && alternateFrame_ ? -5 : 0);
    const int rightPawY = y + 115 + (mood_ == CompanionMood::Busy && !alternateFrame_ ? -5 : 0);
    buffer_.fillRect(x + 30, leftPawY, 30, 15, bunnyFur);
    buffer_.fillRect(x + 90, rightPawY, 30, 15, bunnyFur);
    buffer_.fillRect(x + 39, leftPawY + 10, 12, 3, bunnyPink);
    buffer_.fillRect(x + 99, rightPawY + 10, 12, 3, bunnyPink);
    if (raisedPaw) {
        const int wave = mood_ == CompanionMood::InputRequested && attention_ == Attention::Wave && alternateFrame_ ? -9 : 0;
        buffer_.fillRect(x + 130, y + 80 + wave, 10, 30 - wave, bunnyShadow);
        buffer_.fillRect(x + 135, y + 70 + wave, 15, 15, bunnyFur);
    }
}

void CompanionDisplay::drawCarrot(int x, int y) {
    buffer_.fillRect(x + 7, y + 8, 22, 8, fishColor);
    buffer_.fillRect(x + 4, y + 11, 22, 7, fishColor);
    buffer_.fillRect(x, y + 14, 14, 5, fishColor);
    buffer_.fillRect(x + 14, y + 10, 4, 3, labShadow);
    buffer_.fillRect(x + 25, y + 2, 4, 10, carrotLeaf);
    buffer_.fillRect(x + 30, y, 4, 11, carrotLeaf);
    buffer_.fillRect(x + 28, y + 6, 8, 4, carrotLeaf);
}

void CompanionDisplay::drawBone(int x, int y) {
    buffer_.fillRect(x + 4, y + 7, 24, 8, labLight);
    buffer_.fillRect(x, y + 3, 8, 7, labLight);
    buffer_.fillRect(x, y + 12, 8, 7, labLight);
    buffer_.fillRect(x + 25, y + 3, 8, 7, labLight);
    buffer_.fillRect(x + 25, y + 12, 8, 7, labLight);
}

void CompanionDisplay::drawTreasure(int x, int y) {
    buffer_.fillRect(x + 3, y + 6, 25, 19, raccoonFur);
    buffer_.fillRect(x, y + 3, 31, 5, raccoonLight);
    buffer_.fillRect(x + 8, y, 15, 3, raccoonLight);
    for (int stripe = 0; stripe < 3; ++stripe)
        buffer_.fillRect(x + 8 + stripe * 7, y + 10, 3, 11, raccoonMask);
    buffer_.fillRect(x + 31, y - 5, 4, 4, accent);
    buffer_.fillRect(x + 28, y - 2, 10, 2, accent);
}

void CompanionDisplay::drawFish(int x, int y) {
    buffer_.fillRect(x + 5, y + 5, 20, 10, fishColor);
    buffer_.fillRect(x + 10, y, 10, 20, fishColor);
    buffer_.fillRect(x, y, 5, 20, fishColor);
    buffer_.fillRect(x + 20, y + 5, 5, 5, detail);
}

void CompanionDisplay::drawScreenTap() {
    const int py = alternateFrame_ ? 50 : 57;
    const uint16_t fur = character_ == CompanionCharacter::Cat ? catColor :
        character_ == CompanionCharacter::Raccoon ? raccoonFur :
        character_ == CompanionCharacter::Labrador ? labFur : bunnyFur;
    const uint16_t shadow = character_ == CompanionCharacter::Cat ? catShadow :
        character_ == CompanionCharacter::Raccoon ? raccoonMask :
        character_ == CompanionCharacter::Labrador ? labShadow : bunnyShadow;
    buffer_.fillRect(140, py + 20, 45, 37, shadow);
    buffer_.fillRect(145, py + 15, 35, 38, fur);
    buffer_.fillRect(140, py + 6, 10, 18, fur);
    buffer_.fillRect(150, py, 10, 18, fur);
    buffer_.fillRect(160, py - 2, 10, 20, fur);
    buffer_.fillRect(170, py + 4, 10, 20, fur);
    buffer_.fillRect(151, py + 23, 23, 16, shadow);
    buffer_.fillRect(150, py + 12, 5, 6, shadow);
    buffer_.fillRect(161, py + 10, 5, 6, shadow);
    buffer_.fillRect(172, py + 13, 5, 6, shadow);
    if (alternateFrame_) {
        buffer_.fillRect(128, py - 4, 9, 3, accent);
        buffer_.fillRect(184, py - 4, 9, 3, accent);
        buffer_.fillRect(159, py - 13, 3, 7, accent);
    }
}

void CompanionDisplay::drawWifiSignal() {
    if (wifiBars_ < 0) {
        if (wifiBars_ == -1) {
            for (int i = 0; i < 5; ++i) {
                buffer_.fillRect(297 + i * 2, 11 + i * 2, 2, 2, TFT_WHITE);
                buffer_.fillRect(305 - i * 2, 11 + i * 2, 2, 2, TFT_WHITE);
            }
        } else {
            buffer_.fillRect(297, 10, 8, 2, TFT_WHITE);
            buffer_.fillRect(303, 12, 2, 4, TFT_WHITE);
            buffer_.fillRect(300, 16, 3, 3, TFT_WHITE);
            buffer_.fillRect(300, 21, 3, 2, TFT_WHITE);
        }
        return;
    }
    for (int bar = 0; bar < 4; ++bar) {
        const int height = 4 + bar * 4;
        buffer_.fillRect(288 + bar * 7, 27 - height, 4, height,
                         bar < wifiBars_ ? TFT_WHITE : TFT_DARKGREY);
    }
}

void CompanionDisplay::drawScene(bool blink) {
    if (page_ != Page::Cat) {
        drawAgents();
        return;
    }
    buffer_.fillSprite(TFT_BLACK);
    const bool idle = mood_ == CompanionMood::Idle;
    const int zoomOffset = idle && surprise_ != Surprise::None ? (alternateFrame_ ? 10 : -10) :
        idle && scene_ == IdleScene::Zoom ? (alternateFrame_ ? 25 : -25) :
        mood_ == CompanionMood::Happy && celebration_ == Celebration::Dance ? (alternateFrame_ ? 10 : -10) : 0;
    const int bounce = mood_ == CompanionMood::Happy && alternateFrame_ ? -5 : 0;

    if (idle && scene_ == IdleScene::Nap && surprise_ == Surprise::None && !petting_) {
        const uint16_t napFur = character_ == CompanionCharacter::Cat ? catColor :
            character_ == CompanionCharacter::Raccoon ? raccoonFur :
            character_ == CompanionCharacter::Labrador ? labFur : bunnyFur;
        const uint16_t napShadow = character_ == CompanionCharacter::Cat ? catShadow :
            character_ == CompanionCharacter::Raccoon ? raccoonMask :
            character_ == CompanionCharacter::Labrador ? labShadow : bunnyShadow;
        buffer_.fillRect(135, 90, 65, 40, napShadow);
        buffer_.fillRect(145, 85, 45, 40, napShadow);
        buffer_.fillRect(105, 105, 50, 25, napFur);
        buffer_.fillRect(110, 95, 40, 35, napFur);
        buffer_.fillRect(110, 85, 10, 15, napFur);
        buffer_.fillRect(140, 85, 10, 15, napFur);
        buffer_.fillRect(115, 90, 5, 10, napShadow);
        buffer_.fillRect(140, 90, 5, 10, napShadow);
        if (character_ == CompanionCharacter::Raccoon) {
            buffer_.fillRect(112, 104, 35, 12, napShadow);
            buffer_.fillRect(125, 102, 10, 15, raccoonLight);
        } else if (character_ == CompanionCharacter::Labrador) {
            buffer_.fillRect(105, 96, 10, 25, napShadow);
            buffer_.fillRect(145, 96, 10, 25, napShadow);
            buffer_.fillRect(121, 115, 19, 10, labLight);
        } else if (character_ == CompanionCharacter::Bunny) {
            buffer_.fillRect(108, 65, 12, 35, bunnyFur);
            buffer_.fillRect(138, 70, 12, 30, bunnyFur);
            buffer_.fillRect(112, 71, 4, 19, bunnyPink);
            buffer_.fillRect(142, 76, 4, 14, bunnyPink);
            buffer_.fillRect(121, 115, 19, 10, TFT_WHITE);
        }
        buffer_.fillRect(115, 110, 10, 4, character_ == CompanionCharacter::Raccoon ? TFT_WHITE : detail);
        buffer_.fillRect(135, 110, 10, 4, character_ == CompanionCharacter::Raccoon ? TFT_WHITE : detail);
        buffer_.fillRect(128, 117, 5, 4, detail);
        if (character_ == CompanionCharacter::Bunny) {
            buffer_.fillRect(184, 102, 18, 18, TFT_WHITE);
        } else {
            buffer_.fillRect(150, 115, 50, 15, napFur);
            buffer_.fillRect(190, 105, 15, 20, napFur);
            buffer_.fillRect(185, 100, 15, 10, napFur);
        }
        if (character_ == CompanionCharacter::Raccoon) {
            buffer_.fillRect(160, 115, 7, 15, napShadow);
            buffer_.fillRect(177, 115, 7, 15, napShadow);
            buffer_.fillRect(190, 107, 15, 6, napShadow);
        }
        buffer_.fillRect(215, 50, 20, 5, accent);
        buffer_.fillRect(225, 55, 5, 5, accent);
        buffer_.fillRect(215, 60, 20, 5, accent);
        buffer_.fillRect(240, 35, 15, 5, accent);
        buffer_.fillRect(245, 40, 5, 5, accent);
        buffer_.fillRect(240, 45, 15, 5, accent);
        drawWifiSignal();
        buffer_.pushSprite(0, 0);
        return;
    }

    const bool raisedPaw = mood_ == CompanionMood::InputRequested || surprise_ != Surprise::None ||
        (mood_ == CompanionMood::Happy &&
         (celebration_ == Celebration::Dance || celebration_ == Celebration::Confetti)) ||
        (idle && scene_ == IdleScene::Groom && alternateFrame_);
    const int x = 85 + zoomOffset;
    const int y = 10 + bounce;
    if (character_ == CompanionCharacter::Cat) drawCat(x, y, blink, raisedPaw);
    else if (character_ == CompanionCharacter::Raccoon) drawRaccoon(x, y, blink, raisedPaw);
    else if (character_ == CompanionCharacter::Labrador) drawLabrador(x, y, blink, raisedPaw);
    else drawBunny(x, y, blink, raisedPaw);

    if (mood_ == CompanionMood::Busy) {
        if (workScene_ == WorkScene::Keyboard) {
            buffer_.fillRect(100, 140, 120, 10, accent);
            buffer_.fillRect(105, 135, 110, 5, accent);
            for (int key = 0; key < 8; ++key)
                buffer_.fillRect(110 + key * 13, 140, 8, 4, detail);
        } else if (workScene_ == WorkScene::Headset) {
            buffer_.fillRect(x + 25, y + 44, 8, 28, accent);
            buffer_.fillRect(x + 117, y + 44, 8, 28, accent);
            buffer_.fillRect(x + 30, y + 36, 90, 5, accent);
            buffer_.fillRect(x + 118, y + 69, 8, 16, accent);
            buffer_.fillRect(x + 104, y + 81, 19, 4, accent);
            buffer_.fillRect(x + 100, y + 78, 7, 8, fishColor);
            if (alternateFrame_) {
                buffer_.fillRect(230, 64, 10, 3, accent);
                buffer_.fillRect(234, 72, 10, 3, accent);
            }
        } else if (workScene_ == WorkScene::Book) {
            buffer_.fillRect(108, 121, 104, 29, accent);
            buffer_.fillRect(112, 124, 44, 22, TFT_WHITE);
            buffer_.fillRect(164, 124, 44, 22, TFT_WHITE);
            buffer_.fillRect(158, 122, 4, 27, detail);
            for (int row = 0; row < 3; ++row) {
                buffer_.fillRect(117, 128 + row * 5, alternateFrame_ ? 24 : 30, 2, catShadow);
                buffer_.fillRect(169, 128 + row * 5, alternateFrame_ ? 30 : 24, 2, catShadow);
            }
        } else {
            buffer_.fillRect(113, 120, 92, 30, TFT_WHITE);
            for (int row = 0; row < 3; ++row)
                buffer_.fillRect(119, 124 + row * 7, 55 + (alternateFrame_ ? 8 : 0), 2, catShadow);
            buffer_.fillRect(205, 115 + (alternateFrame_ ? 4 : 0), 6, 32, fishColor);
            buffer_.fillRect(205, 142 + (alternateFrame_ ? 4 : 0), 6, 5, detail);
        }
    } else if (mood_ == CompanionMood::InputRequested) {
        constexpr uint8_t glyphs[4][5] = {
            {5, 7, 7, 5, 5}, {7, 4, 6, 4, 7},
            {7, 5, 5, 5, 7}, {5, 5, 7, 7, 5}
        };
        constexpr uint8_t hey[4][5] = {
            {5, 5, 7, 5, 5}, {7, 4, 6, 4, 7},
            {5, 5, 2, 2, 2}, {2, 2, 2, 0, 2}
        };
        constexpr uint8_t woof[4][5] = {
            {5, 5, 7, 7, 5}, {7, 5, 5, 5, 7},
            {7, 5, 5, 5, 7}, {7, 4, 6, 4, 4}
        };
        constexpr uint8_t hop[4][5] = {
            {5, 5, 7, 5, 5}, {7, 5, 5, 5, 7},
            {6, 5, 6, 4, 4}, {2, 2, 2, 0, 2}
        };
        const auto& speech = character_ == CompanionCharacter::Cat ? glyphs :
            character_ == CompanionCharacter::Raccoon ? hey :
            character_ == CompanionCharacter::Labrador ? woof : hop;
        for (int letter = 0; letter < 4; ++letter)
            for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 3; ++col)
                    if (speech[letter][row] & (1 << (2 - col)))
                        buffer_.fillRect(225 + letter * 12 + col * 3, 25 + row * 3, 3, 3, accent);
        buffer_.fillRect(220, 20, 53, 2, accent);
        buffer_.fillRect(220, 43, 53, 2, accent);
        buffer_.fillRect(220, 20, 2, 25, accent);
        buffer_.fillRect(271, 20, 2, 25, accent);
        buffer_.fillRect(225, 45, 6, 3, accent);
        if (attention_ == Attention::Wave && alternateFrame_) {
            buffer_.fillRect(240, 66, 12, 3, accent);
            buffer_.fillRect(243, 73, 9, 3, accent);
        } else if (attention_ == Attention::ScreenTap) {
            drawScreenTap();
        } else if (attention_ == Attention::Meow && alternateFrame_) {
            buffer_.fillRect(225, 51, 4, 8, accent);
            buffer_.fillRect(235, 53, 4, 8, accent);
            buffer_.fillRect(245, 51, 4, 8, accent);
        }
    } else if (mood_ == CompanionMood::Happy) {
        if (celebration_ == Celebration::Fish) {
            if (character_ == CompanionCharacter::Cat) drawFish(230, 115);
            else if (character_ == CompanionCharacter::Raccoon) drawTreasure(229, 111);
            else if (character_ == CompanionCharacter::Labrador) drawBone(229, 114);
            else drawCarrot(229, 110);
        } else if (celebration_ == Celebration::Confetti) {
            for (int i = 0; i < 10; ++i) {
                const int cx = i < 5 ? 35 + (i % 3) * 13 : 240 + (i % 3) * 13;
                const int cy = 15 + (i * 21 + (alternateFrame_ ? 17 : 0)) % 100;
                buffer_.fillRect(cx, cy, i % 2 ? 4 : 7, i % 2 ? 7 : 4,
                                 i % 3 == 0 ? accent : i % 3 == 1 ? heartColor : fishColor);
            }
        } else if (celebration_ == Celebration::Dance) {
            buffer_.fillRect(235, 35, 4, 23, accent);
            buffer_.fillRect(235, 35, 15, 4, accent);
            buffer_.fillRect(229, 54, 10, 6, accent);
            buffer_.fillRect(258, 58, 4, 20, fishColor);
            buffer_.fillRect(252, 74, 10, 6, fishColor);
        } else {
            buffer_.fillRect(229, 91, 28, 20, fishColor);
            buffer_.fillRect(235, 108, 16, 8, fishColor);
            buffer_.fillRect(241, 115, 5, 12, fishColor);
            buffer_.fillRect(232, 127, 23, 5, fishColor);
            buffer_.fillRect(223, 94, 6, 12, fishColor);
            buffer_.fillRect(257, 94, 6, 12, fishColor);
        }
    } else if (mood_ == CompanionMood::Error) {
        buffer_.fillRect(230, 25, 15, 5, accent);
        buffer_.fillRect(245, 30, 5, 10, accent);
        buffer_.fillRect(235, 40, 10, 5, accent);
        buffer_.fillRect(235, 50, 5, 5, accent);
        if (character_ == CompanionCharacter::Raccoon) {
            drawTreasure(alternateFrame_ ? 226 : 230, 107);
            buffer_.fillRect(alternateFrame_ ? 218 : 222, 97, 8, 3, fishColor);
            buffer_.fillRect(alternateFrame_ ? 261 : 265, 100, 8, 3, fishColor);
        } else if (character_ == CompanionCharacter::Labrador) {
            drawBone(alternateFrame_ ? 226 : 230, 111);
            buffer_.fillRect(245, 111, 3, 5, labShadow);
            buffer_.fillRect(241, 116, 5, 3, labShadow);
            buffer_.fillRect(240, 119, 3, 7, labShadow);
        } else if (character_ == CompanionCharacter::Bunny) {
            drawCarrot(alternateFrame_ ? 226 : 230, 107);
            buffer_.fillRect(242, 116, 4, 5, bunnyShadow);
            buffer_.fillRect(238, 121, 5, 3, bunnyShadow);
        } else {
            buffer_.fillRect(225, 110, 30, 20, fishColor);
            buffer_.fillRect(230, 105, 20, 30, fishColor);
            buffer_.fillRect(225, 115, 30, 5, detail);
            buffer_.fillRect(235, 105, 5, 30, detail);
            buffer_.fillRect(215, 130, 20, 5, fishColor);
            buffer_.fillRect(210, 135, 10, 5, fishColor);
        }
    } else if (mood_ == CompanionMood::Offline) {
        buffer_.fillRect(225, 120, 25, 5, catShadow);
        buffer_.fillRect(225, 110, 10, 15, catShadow);
        buffer_.fillRect(235, 110, 5, 5, catShadow);
        buffer_.fillRect(235, 120, 5, 5, catShadow);
        buffer_.fillRect(255, 115, 20, 5, catShadow);
        buffer_.fillRect(255, 110, 5, 15, catShadow);
    } else if (mood_ == CompanionMood::Unknown) {
        buffer_.fillRect(230, 25, 15, 5, accent);
        buffer_.fillRect(245, 30, 5, 10, accent);
        buffer_.fillRect(235, 40, 10, 5, accent);
        buffer_.fillRect(235, 50, 5, 5, accent);
    } else if (idle && surprise_ == Surprise::Cursor) {
        const int cx = alternateFrame_ ? 260 : 240;
        for (int row = 0; row < 7; ++row)
            buffer_.fillRect(cx, 50 + row * 3, 3 * (row + 1), 3, TFT_WHITE);
        buffer_.fillRect(cx + 9, 68, 3, 9, TFT_WHITE);
    } else if (idle && surprise_ == Surprise::Bug) {
        const int bx = alternateFrame_ ? 255 : 235;
        buffer_.fillRect(bx, 95, 15, 10, fishColor);
        buffer_.fillRect(bx + 5, 90, 5, 20, fishColor);
        buffer_.fillRect(bx - 5, 92, 5, 3, fishColor);
        buffer_.fillRect(bx + 15, 107, 5, 3, fishColor);
    } else if (idle && surprise_ == Surprise::Yarn) {
        const int yx = alternateFrame_ ? 255 : 235;
        if (character_ == CompanionCharacter::Cat) {
            buffer_.fillRect(yx, 110, 25, 15, fishColor);
            buffer_.fillRect(yx + 5, 105, 15, 25, fishColor);
            buffer_.fillRect(yx + 10, 105, 4, 25, detail);
            buffer_.fillRect(yx, 115, 25, 4, detail);
        } else if (character_ == CompanionCharacter::Raccoon) {
            buffer_.fillRect(yx + 5, 105, 15, 25, accent);
            buffer_.fillRect(yx, 110, 25, 15, accent);
            buffer_.fillRect(yx + 8, 108, 6, 6, TFT_WHITE);
            buffer_.fillRect(yx + 28, 102, 3, 10, fishColor);
            buffer_.fillRect(yx + 25, 105, 9, 3, fishColor);
        } else if (character_ == CompanionCharacter::Labrador) {
            drawBone(yx, 106);
        } else {
            drawCarrot(yx, 106);
        }
    } else if (idle && surprise_ == Surprise::ScreenTap) {
        drawScreenTap();
    } else if (idle && scene_ == IdleScene::Snack) {
        if (character_ == CompanionCharacter::Cat)
            drawFish(alternateFrame_ ? 200 : 230, alternateFrame_ ? 80 : 110);
        else if (character_ == CompanionCharacter::Raccoon)
            drawTreasure(alternateFrame_ ? 200 : 230, alternateFrame_ ? 80 : 110);
        else if (character_ == CompanionCharacter::Labrador)
            drawBone(alternateFrame_ ? 200 : 230, alternateFrame_ ? 80 : 110);
        else
            drawCarrot(alternateFrame_ ? 200 : 230, alternateFrame_ ? 80 : 110);
        buffer_.fillRect(220, 135, 40, 5, accent);
    } else if (idle && scene_ == IdleScene::Zoom) {
        const int streakX = alternateFrame_ ? 65 : 230;
        buffer_.fillRect(streakX, 100, 25, 5, accent);
        buffer_.fillRect(streakX + 5, 115, 15, 5, accent);
    }
    if (petting_) {
        buffer_.fillRect(65, 35, 18, 3, accent);
        buffer_.fillRect(70, 43, 13, 3, accent);
        buffer_.fillRect(237, 35, 18, 3, accent);
        buffer_.fillRect(237, 43, 13, 3, accent);
    }
    if (heart_) {
        constexpr uint8_t rows[] = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};
        for (int row = 0; row < 6; ++row)
            for (int col = 0; col < 7; ++col)
                if (rows[row] & (1 << (6 - col)))
                    buffer_.fillRect(250 + col * 4, 45 + row * 4, 4, 4, heartColor);
    }
    drawWifiSignal();
    buffer_.pushSprite(0, 0);
}

void CompanionDisplay::setAgents(const CompanionAgent* agents, int count, int total, int working, int input, bool available, int offset, bool partial) {
    const bool waitingForAnotherPage = available && pageWaiting_ && offset != requestedOffset_ && requestedOffset_ < total;
    total_ = total;
    working_ = working;
    input_ = input;
    rosterAvailable_ = available;
    rosterPartial_ = partial;
    if (hasActiveAgentOrAlert()) ++activityGeneration_;
    if (updateUnknownEligibility(millis())) {
        mood_ = reportedMood_;
        petCount_ = 0;
        resetAnimation(millis());
        if (ready_ && page_ == Page::Cat) drawScene(false);
    }
    if (waitingForAnotherPage) {
        if (ready_ && page_ != Page::Cat) drawAgents();
        return;
    }
    pageWaiting_ = pagePending_ = false;
    count_ = count < 0 ? 0 : count > 2 ? 2 : count;
    offset_ = offset;
    for (int i = 0; i < count_; ++i) agents_[i] = agents[i];
    bool found = false;
    for (int i = 0; i < count_; ++i) found |= agents_[i].id == selectedId_;
    if (page_ == Page::Detail && !found) {
        page_ = Page::List;
        selectionGone_ = true;
        if (ready_) drawMessage("Back       Prev       Next");
    }
    if (ready_ && page_ != Page::Cat) drawAgents();
}

bool CompanionDisplay::hasActiveAgentOrAlert() const {
    return total_ > 0 || working_ > 0 || input_ > 0 ||
        reportedMood_ == CompanionMood::Busy || reportedMood_ == CompanionMood::InputRequested ||
        reportedMood_ == CompanionMood::Error;
}

bool CompanionDisplay::takePageRequest(int& offset) {
    if (!pagePending_) return false;
    offset = requestedOffset_;
    pagePending_ = false;
    return true;
}

void CompanionDisplay::setHistory(const CompanionHistoryEvent* events, int count, int total, bool available, int offset) {
    const bool waiting = available && historyWaiting_ && offset != requestedHistoryOffset_ && requestedHistoryOffset_ < total;
    historyAvailable_ = available;
    historyTotal_ = total;
    if (!waiting) {
        historyPending_ = historyWaiting_ = false;
        historyCount_ = count < 0 ? 0 : count > 2 ? 2 : count;
        historyOffset_ = offset;
        for (int i = 0; i < historyCount_; ++i) history_[i] = events[i];
    }
    if (ready_ && page_ == Page::History) drawAgents();
}

bool CompanionDisplay::takeHistoryRequest(int& offset) {
    if (!historyPending_) return false;
    offset = requestedHistoryOffset_;
    historyPending_ = false;
    return true;
}

void CompanionDisplay::touch(int x, int y, unsigned long now) {
    if (!ready_ || x < 0 || x >= 320 || y < 0 || y >= 240) return;
    selectionGone_ = false;
    if (page_ == Page::Cat) {
        const bool wifiTouch = x >= wifiTouchLeft && y < wifiTouchBottom;
        if (y < messageTop && !wifiTouch) {
            if (x >= 75 && x < 260 && y >= 10 &&
                (mood_ == CompanionMood::Idle || mood_ == CompanionMood::Busy || mood_ == CompanionMood::Happy)) {
                if ((!petCount_ && !heart_) || now - lastPetAt_ >= petDebounce) {
                    if (!petCount_ || now - firstPetAt_ > petWindow) {
                        petCount_ = 1;
                        firstPetAt_ = now;
                    } else if (++petCount_ == 3) {
                        heart_ = true;
                        heartAt_ = now;
                        petCount_ = 0;
                    }
                    lastPetAt_ = now;
                }
                petting_ = true;
                petAt_ = now;
                drawScene(false);
            }
            return;
        }
        petting_ = false;
        heart_ = false;
        petCount_ = 0;
        surprise_ = Surprise::None;
        page_ = wifiTouch ? Page::Health : Page::List;
    } else if (y >= messageTop) {
        if (x < 106) {
            if (page_ == Page::Detail || page_ == Page::History) page_ = Page::List;
            else page_ = Page::Cat;
        } else if (page_ == Page::List && !pageWaiting_ && x < 213 && offset_ > 0) {
            requestedOffset_ = offset_ - 2;
            pagePending_ = pageWaiting_ = true;
        } else if (page_ == Page::List && !pageWaiting_ && x >= 213 && offset_ + count_ < total_) {
            requestedOffset_ = offset_ + 2;
            pagePending_ = pageWaiting_ = true;
        } else if (page_ == Page::History && !historyWaiting_ && x < 213 && historyOffset_ > 0) {
            requestedHistoryOffset_ = historyOffset_ - 2;
            historyPending_ = historyWaiting_ = true;
        } else if (page_ == Page::History && !historyWaiting_ && x >= 213 && historyOffset_ + historyCount_ < historyTotal_) {
            requestedHistoryOffset_ = historyOffset_ + 2;
            historyPending_ = historyWaiting_ = true;
        }
    } else if (page_ == Page::List && y >= 130 && x >= 180) {
        page_ = Page::History;
    } else if (page_ == Page::List && y >= 35 && y < 135) {
        const int index = (y - 35) / 50;
        if (!pageWaiting_ && index < count_) {
            selectedId_ = agents_[index].id;
            page_ = Page::Detail;
        }
    }
    drawScene(false);
    drawMessage(page_ == Page::Cat ? message_ : page_ == Page::Detail ? "Back" : "Back       Prev       Next");
}

void CompanionDisplay::drawAgents() {
    buffer_.fillSprite(TFT_BLACK);
    buffer_.setTextColor(TFT_WHITE, TFT_BLACK);
    buffer_.setTextSize(2);
    buffer_.setCursor(5, 5);
    if (page_ == Page::List) {
        char header[64];
        snprintf(header, sizeof(header), "Observed %d work %d input", working_, input_);
        if (rosterAvailable_ && (rosterPartial_ || strlen(header) > 25)) {
            buffer_.setCursor(5, 1);
            buffer_.printf("Observed %d working", working_);
            buffer_.setCursor(5, 20);
            buffer_.printf("%d input%s", input_, rosterPartial_ ? " (partial)" : "");
        } else if (rosterAvailable_ && total_ == 0) buffer_.print("No fresh agents");
        else if (rosterAvailable_) buffer_.print(header);
        else buffer_.print("Live data unavailable");
        for (int row = 0; row < 2; ++row) {
            int i = row;
            if (i >= count_) break;
            const auto& agent = agents_[i];
            const char* state = agent.state == 'w' ? "working" : agent.state == 'i' ? "input" :
                agent.state == 't' ? "turn done" : agent.state == 'd' ? "idle" :
                agent.state == 'e' ? "error" : "unknown";
            buffer_.setCursor(5, 45 + row * 50);
            buffer_.printf("%c%d %.12s", agent.child ? 'A' : 'S',
                           agent.child ? agent.id : agent.session, agent.folder[0] ? agent.folder : "unknown");
            buffer_.setCursor(5, 64 + row * 50);
            buffer_.print(state);
        }
        buffer_.setCursor(5, 136);
        if (selectionGone_) buffer_.print("Agent expired");
        else if (pageWaiting_) buffer_.print("Loading page...");
        else buffer_.printf("Page %d of %d", offset_ / 2 + 1, total_ ? (total_ + 1) / 2 : 1);
        buffer_.setCursor(190, 136);
        buffer_.print("History >");
    } else if (page_ == Page::Health) {
        buffer_.print("Connection health");
        buffer_.setCursor(5, 28);
        buffer_.printf("Wi-Fi: %s", !wifiKnown_ ? "unknown" : wifiConnected_ ? "connected" : "disconnected");
        buffer_.setCursor(5, 53);
        const char* link = appLink_ == CompanionLink::Connected ? "connected" :
            appLink_ == CompanionLink::Connecting ? "connecting" :
            appLink_ == CompanionLink::Stale ? "stale" :
            appLink_ == CompanionLink::Unconfigured ? "not configured" : "disconnected";
        buffer_.printf("App: %s", link);
        buffer_.setCursor(5, 78);
        if (appLink_ != CompanionLink::Connected || hookHealth_ == HookHealth::Unavailable)
            buffer_.print("Hooks: unavailable");
        else if (hookHealth_ == HookHealth::None) buffer_.print("Hooks: no events yet");
        else if (hookHealth_ == HookHealth::ClockUnknown) buffer_.print("Hooks: age unknown");
        else {
            buffer_.print(hookHealth_ == HookHealth::Stale ? "Hooks: stale " : "Hooks: event ");
            if (hookAge_ >= 8640000) buffer_.print("100d+");
            else if (hookAge_ >= 86400) buffer_.printf("%dd ago", hookAge_ / 86400);
            else if (hookAge_ >= 3600) buffer_.printf("%dh ago", hookAge_ / 3600);
            else if (hookAge_ >= 60) buffer_.printf("%dm ago", hookAge_ / 60);
            else buffer_.printf("%ds ago", hookAge_);
        }
        buffer_.setCursor(5, 103);
        buffer_.print("Coverage: unknown");
        buffer_.setCursor(5, 128);
        if (appLink_ != CompanionLink::Connected || hookHealth_ == HookHealth::Unavailable)
            buffer_.print("Display mode: unknown");
        else buffer_.printf("Display: %s", healthLive_ ? "live" : "demo");
    } else if (page_ == Page::History) {
        buffer_.print(historyAvailable_ ? "Recent observed events" : "History unavailable");
        for (int i = 0; i < historyCount_ && historyAvailable_; ++i) {
            const auto& event = history_[i];
            const char* label = event.code == 's' ? "Session started" : event.code == 'p' ? "Prompt submitted" :
                event.code == 'b' ? "Tool started" : event.code == 'f' ? "Tool finished" :
                event.code == 'i' ? "Input requested" : event.code == 't' ? (event.child ? "Agent stopped" : "Turn finished") :
                event.code == 'e' ? "Error or timeout" : "Session ended";
            buffer_.setCursor(5, 40 + i * 48);
            buffer_.printf("%c%d %.12s", event.child ? 'A' : 'S',
                           event.child ? event.id : event.session, event.folder[0] ? event.folder : "unknown");
            buffer_.setCursor(5, 58 + i * 48);
            buffer_.print(label);
            buffer_.setCursor(220, 58 + i * 48);
            if (event.age >= 8640000) buffer_.print("100d+");
            else if (event.age >= 86400) buffer_.printf("%dd", event.age / 86400);
            else if (event.age >= 3600) buffer_.printf("%dh", event.age / 3600);
            else if (event.age >= 60) buffer_.printf("%dm", event.age / 60);
            else buffer_.printf("%ds", event.age);
        }
        buffer_.setCursor(5, 136);
        if (historyWaiting_) buffer_.print("Loading page...");
        else if (historyAvailable_ && !historyTotal_) buffer_.print("No events observed");
        else if (historyAvailable_) buffer_.printf("Page %d of %d", historyOffset_ / 2 + 1, (historyTotal_ + 1) / 2);
    } else {
        for (int i = 0; i < count_; ++i) {
            const auto& agent = agents_[i];
            if (agent.id != selectedId_) continue;
            buffer_.printf("%s %d", agent.child ? "Subagent" : "Session",
                           agent.child ? agent.id : agent.session);
            buffer_.setCursor(5, 35);
            buffer_.printf("Folder: %.16s", agent.folder[0] ? agent.folder : "unknown");
            buffer_.setCursor(5, 65);
            const char* state = agent.state == 'w' ? "Working" : agent.state == 'i' ? "Needs input" :
                agent.state == 't' ? "Turn finished" : agent.state == 'd' ? "Idle" :
                agent.state == 'e' ? "Error" : "Unknown";
            buffer_.printf("State: %s", state);
            buffer_.setCursor(5, 95);
            buffer_.printf("Updated: %ds ago", agent.age);
            break;
        }
    }
    buffer_.pushSprite(0, 0);
}

void CompanionDisplay::drawMessage(const char* message) {
    screen_.fillRect(0, messageTop, screen_.width(), screen_.height() - messageTop, TFT_BLACK);
    screen_.drawFastHLine(0, messageTop, screen_.width(), TFT_DARKGREY);
    screen_.setTextWrap(false, false);
    if (!message) return;

    if (page_ != Page::Cat) {
        screen_.setTextSize(2);
        screen_.setCursor(29, messageTop + 12);
        for (const char* p = "Back"; *p; ++p) screen_.write(*p);
        if (page_ == Page::List || page_ == Page::History) {
            screen_.setCursor(136, messageTop + 12);
            for (const char* p = "Prev"; *p; ++p) screen_.write(*p);
            screen_.setCursor(243, messageTop + 12);
            for (const char* p = "Next"; *p; ++p) screen_.write(*p);
        }
        return;
    }

    const char* countsStart = nullptr;
    if (rosterAvailable_) {
        char suffix[64];
        snprintf(suffix, sizeof(suffix), rosterPartial_ ?
                 "; %d work, %d input (partial)" : "; observed %d working, %d input",
                 working_, input_);
        const char* match = strstr(message, suffix);
        if (match && match[strlen(suffix)] == '\0') countsStart = match;
    }
    MessageLines lines;
    int textSize = 2;
    if (!layoutMessage(lines, message, countsStart, working_, input_, rosterPartial_, 25)) {
        lines = {};
        textSize = 1;
        if (!layoutMessage(lines, message, countsStart, working_, input_, rosterPartial_, 50)) {
            lines = {};
            lines.count = 1;
            for (int i = 0; i < 47 && message[i]; ++i) {
                const unsigned char c = static_cast<unsigned char>(message[i]);
                lines.text[0][i] = c >= 32 && c <= 126 ? c : '?';
            }
            strcat(lines.text[0], "...");
        }
    }
    screen_.setTextSize(textSize);
    for (int line = 0; line < lines.count; ++line) {
        screen_.setCursor(8, messageTop + 7 + line * (textSize == 2 ? 22 : 14));
        for (const char* p = lines.text[line]; *p; ++p) screen_.write(*p);
    }
}
