#pragma once

#include "companion_display.h"

template <typename Send>
bool sendPendingPageRequests(CompanionDisplay& display, Send send) {
    int offset;
    if (display.takePageRequest(offset) && !send(false, offset)) return false;
    if (display.takeHistoryRequest(offset) && !send(true, offset)) return false;
    return true;
}
