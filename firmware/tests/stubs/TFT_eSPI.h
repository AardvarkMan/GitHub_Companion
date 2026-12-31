#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

#ifdef COMPANION_RENDER_TEXT
#define PROGMEM
#include <Fonts/glcdfont.c>
#endif

constexpr uint16_t TFT_BLACK = 0x0000, TFT_WHITE = 0xFFFF, TFT_DARKGREY = 0x7BEF;
constexpr int TL_DATUM = 0;

struct TextGlyph {
    char value;
    int x, y, size;
};
struct DrawRect {
    int x, y, width, height;
};

struct TFT_eSPI {
    std::vector<uint16_t> pixels = std::vector<uint16_t>(320 * 240);
    std::string message;
    std::string sceneText;
    std::vector<TextGlyph> messageGlyphs;
    std::vector<TextGlyph> sceneGlyphs;
    std::vector<DrawRect> sceneRects;
    int cursorX = 0, cursorY = 0, textSize = 1;
    bool wrapX = true;
    int messageClears = 0;
    int directSceneWrites = 0;
    int spritePushes = 0;
    bool failSpriteAllocation = false;
    void init() {}
    void setRotation(int) {}
    int width() const { return 320; }
    int height() const { return 240; }
    void fillScreen(uint16_t color) { std::fill(pixels.begin(), pixels.end(), color); }
    void setTextColor(uint16_t, uint16_t) {}
    void setTextDatum(int) {}
    void setTextSize(int size) { textSize = size; }
    void fillRect(int x, int y, int w, int h, uint16_t color) {
        if (y == 165) { ++messageClears; message.clear(); messageGlyphs.clear(); }
        if (y < 155) ++directSceneWrites;
        for (int row = std::max(y, 0); row < std::min(y + h, height()); ++row)
            for (int col = std::max(x, 0); col < std::min(x + w, width()); ++col)
                pixels[row * width() + col] = color;
    }
    void drawFastHLine(int x, int y, int w, uint16_t color) { fillRect(x, y, w, 1, color); }
    void setCursor(int x, int y) {
        if (!message.empty() && y != cursorY) message += ' ';
        cursorX = x; cursorY = y;
    }
    void setTextWrap(bool x, bool) { wrapX = x; }
    void write(char c) {
        if (wrapX && cursorX + 6 * textSize > width()) { cursorX = 0; cursorY += 8 * textSize; }
        message += c;
        messageGlyphs.push_back({c, cursorX, cursorY, textSize});
#ifdef COMPANION_RENDER_TEXT
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 8; ++row)
                if (font[static_cast<unsigned char>(c) * 5 + col] & (1 << row))
                    fillRect(cursorX + col * textSize, cursorY + row * textSize, textSize, textSize, TFT_WHITE);
#endif
        cursorX += 6 * textSize;
    }
};

struct TFT_eSprite {
    explicit TFT_eSprite(TFT_eSPI* screen) : screen(screen) {}
    TFT_eSPI* screen;
    int w = 0;
    int h = 0;
    int depth = 0;
    std::vector<uint16_t> pixels;
    std::string text;
    std::vector<TextGlyph> glyphs;
    std::vector<DrawRect> rects;
    int cursorX = 0, cursorY = 0, textSize = 1;
    void setColorDepth(int value) { depth = value; }
    void* createSprite(int width, int height) {
        if (screen->failSpriteAllocation || depth != 8) return nullptr;
        w = width;
        h = height;
        pixels.resize(w * h);
        return pixels.data();
    }
    static uint16_t spriteColor(uint16_t color) {
        const uint8_t rgb332 = ((color & 0xE000) >> 8) | ((color & 0x0700) >> 6) | ((color & 0x0018) >> 3);
        constexpr uint8_t blue[] = {0, 11, 21, 31};
        return ((rgb332 & 0x1C) << 6) | ((rgb332 & 0xC0) << 5) |
            ((rgb332 & 0xE0) << 8) | ((rgb332 & 0x1C) << 3) | blue[rgb332 & 3];
    }
    void fillSprite(uint16_t color) { std::fill(pixels.begin(), pixels.end(), spriteColor(color)); text.clear(); glyphs.clear(); rects.clear(); }
    void setTextColor(uint16_t, uint16_t) {}
    void setTextSize(int size) { textSize = size; }
    void setCursor(int x, int y) { cursorX = x; cursorY = y; }
    void print(const char* value) {
        text += value; text += '\n';
        while (*value) {
            const char c = *value++;
            if (cursorX + 6 * textSize > w) { cursorX = 0; cursorY += 8 * textSize; }
            glyphs.push_back({c, cursorX, cursorY, textSize});
#ifdef COMPANION_RENDER_TEXT
            for (int col = 0; col < 5; ++col)
                for (int row = 0; row < 8; ++row)
                    if (font[static_cast<unsigned char>(c) * 5 + col] & (1 << row))
                        fillRect(cursorX + col * textSize, cursorY + row * textSize, textSize, textSize, TFT_WHITE);
#endif
            cursorX += 6 * textSize;
        }
    }
    void printf(const char* format, ...) {
        char output[128];
        va_list args;
        va_start(args, format);
        std::vsnprintf(output, sizeof(output), format, args);
        va_end(args);
        print(output);
    }
    void fillRect(int x, int y, int width, int height, uint16_t color) {
        rects.push_back({x, y, width, height});
        color = spriteColor(color);
        for (int row = std::max(y, 0); row < std::min(y + height, h); ++row)
            for (int col = std::max(x, 0); col < std::min(x + width, w); ++col)
                pixels[row * w + col] = color;
    }
    void pushSprite(int x, int y) {
        ++screen->spritePushes;
        screen->sceneText = text;
        screen->sceneGlyphs = glyphs;
        screen->sceneRects = rects;
        for (int row = 0; row < h; ++row)
            for (int col = 0; col < w; ++col)
                if (y + row < screen->height() && x + col < screen->width())
                    screen->pixels[(y + row) * screen->width() + x + col] = pixels[row * w + col];
    }
};
