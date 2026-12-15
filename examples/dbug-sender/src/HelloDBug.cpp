// A minimal third-party module that sends text to Captain's Sounds DBug.
// Place DBug directly to the right of this module in Rack to see the lines.
//
// The only DBug-specific parts are the #include and the block marked "DBug" in process().
#include <rack.hpp>
#include "DBugProtocol.hpp"  // copied verbatim from vcv-CaptainsSounds/src/DBugProtocol.hpp

using namespace rack;

Plugin* pluginInstance;

struct HelloDBug : Module {
    enum ParamIds {
        NUM_PARAMS
    };
    enum InputIds {
        IN_INPUT,
        NUM_INPUTS
    };
    enum OutputIds {
        NUM_OUTPUTS
    };

    float phase = 0.f;
    float peak = 0.f;
    dsp::ClockDivider dbugDivider;

    HelloDBug() {
        config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS);
        configInput(IN_INPUT, "Signal to inspect");
        // Text is for people: about 170 messages a second at 44.1 kHz is plenty.
        dbugDivider.setDivision(256);
    }

    void process(const ProcessArgs& args) override {
        phase += args.sampleTime;
        if (phase >= 1.f)
            phase -= 1.f;
        float in = inputs[IN_INPUT].getVoltage();
        peak = std::max(std::fabs(in), peak * 0.9999f);

        // DBug
        if (dbugDivider.process()) {
            // nullptr unless DBug is directly on our right, so this is safe next to any module.
            if (dbug::Message* msg = dbug::beginMessage(this)) {
                dbug::printLine(msg, 0, "Hello from %s", model->plugin->name.c_str());
                dbug::printLine(msg, 1, "Sample rate: %.0f Hz", args.sampleRate);
                dbug::printLine(msg, 2, "Phase: %.3f", phase);
                dbug::printLine(msg, 3, "Input: %.3f V  (%d channels)", in, inputs[IN_INPUT].getChannels());
                dbug::printLine(msg, 4, "Peak: %.3f V", peak);
                dbug::sendMessage(this, msg, 5);
            }
        }
    }
};

struct HelloDBugWidget : ModuleWidget {
    HelloDBugWidget(HelloDBug* module) {
        setModule(module);
        box.size = Vec(RACK_GRID_WIDTH * 3, RACK_GRID_HEIGHT);
        addInput(createInputCentered<PJ301MPort>(Vec(box.size.x / 2, 300), module, HelloDBug::IN_INPUT));
    }

    void draw(const DrawArgs& args) override {
        nvgBeginPath(args.vg);
        nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
        nvgFillColor(args.vg, nvgRGB(0x30, 0x30, 0x40));
        nvgFill(args.vg);
        ModuleWidget::draw(args);
    }
};

Model* modelHelloDBug = createModel<HelloDBug, HelloDBugWidget>("HelloDBug");

void init(Plugin* p) {
    pluginInstance = p;
    p->addModel(modelHelloDBug);
}
