#include "../src/companion_display.h"
#include <cassert>
#include <climits>
#include <map>
#include <string>

unsigned long fakeMillis = 0;

static std::map<int, std::string> lines(const std::vector<TextGlyph>& glyphs, int bottom) {
    std::map<int, std::string> result;
    for (const auto& glyph : glyphs) {
        assert(glyph.x >= 0 && glyph.x + 6 * glyph.size <= 320);
        assert(glyph.y >= 0 && glyph.y + 8 * glyph.size <= bottom);
        result[glyph.y] += glyph.value;
    }
    return result;
}

int main() {
    TFT_eSPI screen;
    CompanionDisplay display(screen);
    assert(display.begin());
    CompanionAgent agents[2];
    agents[0].id = INT_MAX;
    agents[0].session = INT_MAX;
    agents[0].age = 120;
    agents[0].state = 'i';
    strcpy(agents[0].folder, "LongProjectName1");
    agents[1].id = 2;
    agents[1].session = 2;
    agents[1].state = 'w';
    display.setAgents(agents, 2, 2, 0, 0, true);
    display.show(CompanionMood::Idle, "Last turn finished; observed 0 working, 0 input");
    auto text = lines(screen.messageGlyphs, 240);
    assert(text.size() == 2);
    assert(text[172] == "Last turn finished");
    assert(text[194] == "Observed 0 work, 0 input");

    display.setAgents(agents, 2, 256, 128, 128, true);
    display.show(CompanionMood::InputRequested, "Input requested; observed 128 working, 128 input");
    text = lines(screen.messageGlyphs, 240);
    assert(text.size() == 3);
    assert(text[172] == "Input requested");
    assert(text[194] == "Observed 128 working");
    assert(text[216] == "128 input");
    display.touch(10, 180, fakeMillis);
    auto roster = lines(screen.sceneGlyphs, 155);
    assert(roster[1] == "Observed 128 working");
    assert(roster[20] == "128 input");
    assert(roster[45].find("S2147483647 LongProjectN") != std::string::npos);
    assert(roster[136] == "Page 1 of 128History >");
    auto controls = lines(screen.messageGlyphs, 240);
    assert(controls[177] == "BackPrevNext");
    assert(screen.messageGlyphs[0].x == 29);
    assert(screen.messageGlyphs[4].x == 136);
    assert(screen.messageGlyphs[8].x == 243);
    CompanionHistoryEvent history[2];
    history[0].id = history[0].session = INT_MAX;
    history[0].code = 'p';
    history[0].age = 8640000;
    strcpy(history[0].folder, "LongProjectName1");
    history[1].id = history[1].session = 2;
    history[1].code = 'e';
    display.setHistory(history, 2, 2, true);
    display.touch(220, 145, fakeMillis);
    auto historyLines = lines(screen.sceneGlyphs, 155);
    assert(historyLines[40] == "S2147483647 LongProjectN");
    assert(historyLines[58] == "Prompt submitted100d+");
    assert(historyLines[106] == "Error or timeout0s");
    display.touch(10, 180, fakeMillis);
    display.touch(10, 40, fakeMillis);
    auto detail = lines(screen.sceneGlyphs, 155);
    assert(detail[35] == "Folder: LongProjectName1");

    display.touch(10, 180, fakeMillis);
    display.touch(10, 180, fakeMillis);
    display.setAgents(agents, 2, 256, 128, 128, true, 0, true);
    display.show(CompanionMood::Busy, "Agent working; 128 work, 128 input (partial)");
    text = lines(screen.messageGlyphs, 240);
    assert(text[172] == "Agent working");
    assert(text[194] == "Observed 128 working");
    assert(text[216] == "128 input (partial)");
    display.touch(10, 180, fakeMillis);
    roster = lines(screen.sceneGlyphs, 155);
    assert(roster[1] == "Observed 128 working");
    assert(roster[20] == "128 input (partial)");

    display.touch(10, 180, fakeMillis);
    display.setAgents(nullptr, 0, 0, 0, 0, false);
    display.show(CompanionMood::Unknown, "Monitoring status unknown");
    text = lines(screen.messageGlyphs, 240);
    assert(text.size() == 1 && text[172] == "Monitoring status unknown");
    display.show(CompanionMood::Unknown, "A long status message with several words that needs a clean wrap");
    text = lines(screen.messageGlyphs, 240);
    assert(text.size() == 3);
    assert(text[172] == "A long status message");
    assert(text[194] == "with several words that");
    assert(text[216] == "needs a clean wrap");
    display.show(CompanionMood::Unknown, "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWX");
    text = lines(screen.messageGlyphs, 240);
    assert(text.size() == 1 && text[172].size() == 50);
    assert(text[172].substr(47) == "...");
    assert(screen.messageGlyphs[0].size == 1);
}
