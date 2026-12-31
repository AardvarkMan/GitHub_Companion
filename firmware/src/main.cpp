#include <Arduino.h>
#include <TFT_eSPI.h>
#include <esp_system.h>
#include "companion_backlight.h"
#include "companion_display.h"
#include "companion_network.h"
#include "companion_touch.h"

#if !defined(ST7789_DRIVER) || !defined(LOAD_GLCD)
#error "The CYD bring-up requires the ST7789 driver and GLCD font"
#endif

TFT_eSPI display;
CompanionDisplay companion(display, esp_random);
CompanionNetwork network(companion);
CompanionTouch touch;
CompanionBacklight backlight;
bool backlightOn = true;
uint32_t lastActivityGeneration = 0;

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("Companion: initializing");
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
    backlight.begin(millis());
    if (companion.begin()) {
        Serial.printf("Companion: display buffer ready; free heap %u, largest block %u\n",
                      ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    } else {
        Serial.println("Companion: display buffer allocation failed");
    }
    network.begin();
    touch.begin();
    Serial.println("Companion: offline");
}

void loop() {
    network.tick(millis());
    const unsigned long now = millis();
    if (lastActivityGeneration != companion.activityGeneration()) {
        lastActivityGeneration = companion.activityGeneration();
        backlight.observe(true, now);
    }
    backlight.observe(companion.hasActiveAgentOrAlert(), now);
    int x, y;
    if (touch.poll(now, x, y) && !backlight.touch(now)) companion.touch(x, y, now);
    backlight.tick(now);
    if (backlightOn != backlight.on()) {
        backlightOn = backlight.on();
        digitalWrite(TFT_BL, backlightOn ? TFT_BACKLIGHT_ON : !TFT_BACKLIGHT_ON);
    }
    companion.tick(now);
    delay(10);
}
