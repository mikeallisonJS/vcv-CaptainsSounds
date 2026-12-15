#pragma once
#include <mutex>
#include <rack.hpp>
#include "DBugProtocol.hpp"
#include "DBugReceiver.hpp"
#include "captainssounds.hpp"
#include "plugin.hpp"

using namespace captainssounds;

namespace captainssounds {
    // Shows the text sent by the module on its left over the DBug protocol (src/DBugProtocol.hpp).
    // It owns both expander buffers and never reads another module's memory.
    struct DBug : Module {
        enum ParamIds {
            REFRESH_PARAM,  // unused; kept so 1.x patches keep their param ids
            NUM_PARAMS
        };

        DBugReceiver receiver;

        // The screen as last published by the engine thread, for the widget. Guarded by screenMutex.
        std::mutex screenMutex;
        DBugScreen sharedScreen;

        DBug();
        ~DBug() override;

        void process(const ProcessArgs& args) override;
        void processBypass(const ProcessArgs& args) override;
        void onExpanderChange(const ExpanderChangeEvent& e) override;

        // Engine thread: hand the receiver's screen to the widget if it changed, without blocking.
        void publishScreen();

        // UI thread: copy the published screen.
        void copyScreen(DBugScreen& out);
    };

    struct DBugDisplay : TransparentWidget {
        DBug* module;
        DBugScreen screen;  // the UI thread's copy
        const int yOffset = 10;

        DBugDisplay(DBug* dbugmodule) {
            module = dbugmodule;
        }

        void drawScreen(const DrawArgs& args);
        void draw(const DrawArgs& args) override;
        void drawLayer(const DrawArgs& args, int layer) override;
    };
}  // namespace captainssounds

extern Model* modelDBug;
