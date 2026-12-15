#include "CSModule.hpp"

using namespace captainssounds;

bool CSModule::dBugConnected() {
    return dbug::isDBug(rightExpander.module);
}

bool CSModule::isDBugRefresh() {
    return sampleCount >= dBugRefreshRate;
}

void CSModule::increaseSampleCounter() {
    // Saturate, so the counter can't overflow while no DBug is connected.
    if (sampleCount < dBugRefreshRate)
        sampleCount++;
}

void CSModule::resetSampleCounter() {
    sampleCount = 0;
}

void CSModule::sendToDBug(const char msgs[][dbug::MAX_CHARS], int lineCount) {
    if (isDBugRefresh()) {
        if (dbug::Message* msg = dbug::beginMessage(this)) {
            if (lineCount > dbug::MAX_LINES)
                lineCount = dbug::MAX_LINES;
            for (int i = 0; i < lineCount; i++)
                dbug::setLine(msg, i, msgs[i]);
            dbug::sendMessage(this, msg, lineCount);
        }
    }
    resetSampleCounter();
}
