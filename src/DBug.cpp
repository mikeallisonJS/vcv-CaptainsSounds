#include "DBug.hpp"
#include <cstdio>
#include <rack.hpp>
#include "CSModuleWidget.hpp"
#include "plugin.hpp"

using namespace captainssounds;
using namespace rack;

DBug::DBug() {
    config(NUM_PARAMS, 0, 0);
    dbug::Message* producer = new dbug::Message;
    dbug::Message* consumer = new dbug::Message;
    leftExpander.producerMessage = producer;
    leftExpander.consumerMessage = consumer;
    receiver.reset(producer, consumer, false);
}

DBug::~DBug() {
    delete static_cast<dbug::Message*>(leftExpander.producerMessage);
    delete static_cast<dbug::Message*>(leftExpander.consumerMessage);
}

void DBug::process(const ProcessArgs& args) {
    // Clear the screen after a second without a message.
    receiver.process(static_cast<dbug::Message*>(leftExpander.consumerMessage), leftExpander.module != nullptr, args.sampleTime, 1.0);
    publishScreen();
}

void DBug::processBypass(const ProcessArgs& args) {
    receiver.bypass(static_cast<dbug::Message*>(leftExpander.consumerMessage));
    publishScreen();
}

void DBug::publishScreen() {
    // Never block the engine: if the UI holds the lock, try again next sample.
    if (receiver.dirty && screenMutex.try_lock()) {
        sharedScreen = receiver.screen;
        screenMutex.unlock();
        receiver.dirty = false;
    }
}

void DBug::onExpanderChange(const ExpanderChangeEvent& e) {
    // Called by the engine with no module processing, so both buffers are safe to reset.
    if (e.side == 0) {
        receiver.reset(static_cast<dbug::Message*>(leftExpander.producerMessage),
                       static_cast<dbug::Message*>(leftExpander.consumerMessage), leftExpander.module != nullptr);
    }
}

void DBug::copyScreen(DBugScreen& out) {
    std::lock_guard<std::mutex> lock(screenMutex);
    out = sharedScreen;
}

struct DBugWidget : CSModuleWidget {
    const Vec offset = Vec(8, 30);
    const Vec displaySize = Vec(288, 220);
    DBugWidget(DBug* module) {
        hp = 20;
        setModule(module);
        box.size = Vec(RACK_GRID_WIDTH * hp, RACK_GRID_HEIGHT);

        auto panel = new SvgPanel();
        panel->box.size = box.size;
        panel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/DBug.svg")));
        addChild(panel);

        auto display = new DBugDisplay(module);
        display->box.pos = offset;
        display->box.size = displaySize;
        addChild(display);

        addScrews();
    }
};

void DBugDisplay::drawScreen(const DrawArgs& args) {
    nvgSave(args.vg);
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0, 0, box.size.x - 5, box.size.y);
    nvgFillColor(args.vg, nvgRGBA(0x00, 0x00, 0x00, 0xff));
    nvgFill(args.vg);
    nvgRestore(args.vg);
}

void DBugDisplay::draw(const DrawArgs& args) {
    drawScreen(args);
    Widget::draw(args);
}

// Printable ASCII only, bounded by the line size whatever the input holds.
static void sanitise(const char* in, char* out) {
    int i = 0;
    for (; i < dbug::MAX_CHARS - 1 && in[i] != '\0'; i++) {
        unsigned char c = (unsigned char)in[i];
        out[i] = (c >= 32 && c <= 126) ? (char)c : (c == '\t' ? ' ' : '?');
    }
    out[i] = '\0';
}

void DBugDisplay::drawLayer(const DrawArgs& args, int layer) {
    // Layer 1 is lit, so the text stays readable when the room is dimmed.
    if (layer == 1) {
        std::shared_ptr<window::Font> font = APP->window->loadFont(asset::plugin(pluginInstance, "res/fonts/nunito/Nunito-Bold.ttf"));
        if (font && font->handle >= 0) {
            if (module)
                module->copyScreen(screen);
            else
                screen.clear(DBugScreen::WAITING);  // module browser preview

            nvgSave(args.vg);
            nvgScissor(args.vg, 0, 0, box.size.x - 5, box.size.y);
            nvgFontSize(args.vg, 9);
            nvgFontFaceId(args.vg, font->handle);
            nvgFillColor(args.vg, nvgRGBA(0x00, 0xFF, 0x00, 0xff));

            char line[dbug::MAX_CHARS];
            switch (screen.state) {
                case DBugScreen::NO_NEIGHBOUR:
                    nvgText(args.vg, 5, 15, "No module on the left", NULL);
                    break;
                case DBugScreen::WAITING:
                    nvgText(args.vg, 5, 15, "Waiting for messages from the module on the left", NULL);
                    break;
                case DBugScreen::BYPASSED:
                    nvgText(args.vg, 5, 15, "Bypassed", NULL);
                    break;
                case DBugScreen::REJECTED:
                    snprintf(line, sizeof(line), "Message rejected: %s", dbug::statusText(screen.rejected));
                    nvgText(args.vg, 5, 15, line, NULL);
                    break;
                case DBugScreen::SHOWING:
                    for (int i = 0; i < screen.lineCount && i < dbug::MAX_LINES; i++) {
                        sanitise(screen.lines[i], line);
                        nvgText(args.vg, 5, 15 + (i * yOffset), line, NULL);
                    }
                    break;
            }
            nvgRestore(args.vg);
        }
    }
    Widget::drawLayer(args, layer);
}

Model* modelDBug = createModel<DBug, DBugWidget>("DBug");
