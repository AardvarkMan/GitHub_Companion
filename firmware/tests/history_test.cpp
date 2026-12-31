#include "../src/companion_history.h"
#include <cassert>
#include <cstring>
#include <string>

int main() {
    DynamicJsonDocument doc(4096);
    auto error = deserializeJson(doc, R"({
        "version":1,"epoch":"0123456789ABCDEF0123456789ABCDEF","sequence":42,
        "mood":"busy","message":"Agent working; observed 256 working, 0 input","character":"bunny",
        "observed":{"working":256,"input":0,"total":256,"offset":254,"partial":false,
          "agents":[{"id":2147483646,"root":2147483646,"child":true,"folder":"LongProjectName1","state":"w","age":120},
                    {"id":2147483647,"root":2147483647,"child":false,"folder":"LongProjectName2","state":"i","age":120}]},
        "history":{"total":32,"offset":30,
          "events":[{"id":2147483646,"root":2147483646,"child":true,"folder":"LongProjectName1","code":"i","age":8640000},
                    {"id":2147483647,"root":2147483647,"child":false,"folder":"LongProjectName2","code":"t","age":0}]}})");
    assert(!error);
    doc["health"]["events"] = "stale";
    doc["health"]["age"] = 8640000;
    doc["health"]["live"] = true;
    doc["health"]["coverage"] = "unknown";
    assert(!doc.overflowed());
    assert(measureJson(doc) < 2048);
    StaticJsonDocument<384> hello;
    std::string token(64, 'a');
    hello["token"] = token;
    hello["agents"] = true;
    hello["labrador"] = true;
    hello["bunny"] = true;
    hello["history"] = true;
    hello["health"] = true;
    assert(!hello.overflowed() && hello["history"] == true);
    CompanionHistoryEvent events[2];
    int count = 0, total = 0, offset = 0;
    assert(parseHistory(doc["history"], events, count, total, offset));
    assert(count == 2 && total == 32 && offset == 30 && events[0].child &&
           events[0].code == 'i' && events[0].age == 8640000 &&
           !std::strcmp(events[0].folder, "LongProjectName1"));
    doc["history"]["events"][0]["folder"] = "private/path";
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["events"][0]["folder"] = nullptr;
    doc["history"]["events"][0]["code"] = "z";
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["events"][0]["code"] = "i";
    doc["history"]["events"][0]["age"] = 8640001;
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["events"][0]["age"] = 0;
    doc["history"]["offset"] = 31;
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["offset"] = 30;
    doc["history"]["total"] = 33;
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["total"] = 32;
    doc["history"]["events"].add(nullptr);
    assert(!parseHistory(doc["history"], events, count, total, offset));
    doc["history"]["events"].as<JsonArray>().clear();
    doc["history"]["total"] = 0;
    doc["history"]["offset"] = 0;
    assert(parseHistory(doc["history"], events, count, total, offset) && count == 0);
}
