#include "VBNO.hpp"
#include <rack.hpp>
#include "CSModuleWidget.hpp"
#include "plugin.hpp"

using namespace captainssounds;

void VBNO::process(const ProcessArgs& args) {
    VoiceKernel::Controls c;
    c.octaveKnob = params[OCTAVE_PARAM].getValue();
    c.noteKnob = params[NOTE_PARAM].getValue();
    c.waveKnob = params[WAVE_PARAM].getValue();
    c.octaveConnected = inputs[OCTAVE_INPUT].isConnected();
    c.noteConnected = inputs[NOTE_INPUT].isConnected();
    c.waveConnected = inputs[WAVE_INPUT].isConnected();
    c.octaveCv = inputs[OCTAVE_INPUT].getVoltage();
    c.noteCv = inputs[NOTE_INPUT].getVoltage();
    c.waveCv = inputs[WAVE_INPUT].getVoltage();
    c.sync = inputs[SYNC_INPUT].getVoltage();
    outputs[OUTPUT].setVoltage(voice.process(c, args.sampleTime));
}

struct VBNOWidget : CSModuleWidget {
    VBNOWidget(VBNO* module) {
        hp = 3;
        setModule(module);

        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/VBNO.svg")));
        addScrews();

        addParamKnobWithInput(0, VBNO::OCTAVE_PARAM, VBNO::OCTAVE_INPUT, true);
        addParamKnobWithInput(1, VBNO::NOTE_PARAM, VBNO::NOTE_INPUT, true);
        addParamKnobWithInput(2, VBNO::WAVE_PARAM, VBNO::WAVE_INPUT, true);
        addInputJack(VBNO::SYNC_INPUT);
        addOutputJack(VBNO::OUTPUT);
    }
};

Model* modelVBNO = createModel<VBNO, VBNOWidget>("VBNO");