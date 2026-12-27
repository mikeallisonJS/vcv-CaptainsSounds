#pragma once
#include <rack.hpp>
#include "DBugProtocol.hpp"

using namespace rack;

namespace captainssounds {
    struct CSModule : Module {
        static const int NUM_POLY_CHANNELS = 16;
        // Lines for DBug; fill with snprintf, then sendToDBug(debugMsg, lineCount).
        char debugMsg[dbug::MAX_LINES][dbug::MAX_CHARS] = {};
        int dBugRefreshRate = 16;
        int sampleCount = dBugRefreshRate;

        CSModule() {}

        bool dBugConnected();
        void increaseSampleCounter();
        bool isDBugRefresh();
        void resetSampleCounter();
        void sendToDBug(const char msgs[][dbug::MAX_CHARS], int lineCount = dbug::MAX_LINES);
    };
}  // namespace captainssounds
