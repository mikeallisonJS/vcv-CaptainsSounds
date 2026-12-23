#include "Dip.hpp"
#include <cstdio>
#include <rack.hpp>
#include "CSModuleWidget.hpp"
#include "captainssounds.hpp"
#include "plugin.hpp"

using namespace captainssounds;
using namespace rack;

float CutoffParamQuantity::getDisplayValue() {
    float value = getValue();
    if (!module)
        return value;
    return DipFilterKernel::knobToHz(value);
}

void CutoffParamQuantity::setDisplayValue(float displayValue) {
    if (!module)
        return;
    setValue(DipFilterKernel::hzToKnob(displayValue));
}

void Dip::onSampleRateChange(const SampleRateChangeEvent& e) {
    filter.setSampleRate(e.sampleRate);
}

void Dip::process(const ProcessArgs& args) {
    // don't waste time if there is no input
    if (!inputs[INPUT].isConnected())
        return;

    float inputV = inputs[INPUT].getVoltage();

    // A patched CV (0..10 V) replaces its knob.
    float lpParam = params[LP_PARAM].getValue();
    if (inputs[LP_INPUT].isConnected())
        lpParam = clamp10VUnipolar(inputs[LP_INPUT].getVoltage()) / 10.f;
    float hpParam = params[HP_PARAM].getValue();
    if (inputs[HP_INPUT].isConnected())
        hpParam = clamp10VUnipolar(inputs[HP_INPUT].getVoltage()) / 10.f;

    float outputV = DipFilterKernel::mix(filter.process(inputV, lpParam, hpParam));
    outputs[OUTPUT].setVoltage(outputV);

    // Debug messages
    if (dBugConnected() && isDBugRefresh()) {
        snprintf(debugMsg[0], sizeof(debugMsg[0]), "LP Param: %f", lpParam);
        snprintf(debugMsg[1], sizeof(debugMsg[1]), "LP Freq: %f", filter.lpHz());
        snprintf(debugMsg[2], sizeof(debugMsg[2]), "HP Param: %f", hpParam);
        snprintf(debugMsg[3], sizeof(debugMsg[3]), "HP Freq: %f", filter.hpHz());
        snprintf(debugMsg[4], sizeof(debugMsg[4]), "Input Voltage: %f", inputV);
        snprintf(debugMsg[5], sizeof(debugMsg[5]), "Output Voltage: %f", outputV);

        sendToDBug(debugMsg, 6);
    }
    increaseSampleCounter();
}

struct DipWidget : CSModuleWidget {
    DipWidget(Dip* module) {
        hp = 2;
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/Dip.svg")));
        addScrews();

        addParamKnobWithInput(0, Dip::LP_PARAM, Dip::LP_INPUT);
        addParamKnobWithInput(1, Dip::HP_PARAM, Dip::HP_INPUT);

        addInputJack(Dip::INPUT);
        addOutputJack(Dip::OUTPUT);
    }
};

Model* modelDip = createModel<Dip, DipWidget>("Dip");