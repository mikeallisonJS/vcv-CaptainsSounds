#pragma once
#include "CSModule.hpp"
#include "DipFilterKernel.hpp"
#include "plugin.hpp"

using namespace rack;

namespace captainssounds {
    // Shows a cutoff knob's 0..1 value in Hz.
    struct CutoffParamQuantity : ParamQuantity {
        float getDisplayValue() override;
        void setDisplayValue(float displayValue) override;
    };

    struct Dip : CSModule {
        enum ParamIds {
            LP_PARAM,
            HP_PARAM,
            NUM_PARAMS
        };
        enum InputIds {
            INPUT,
            LP_INPUT,
            HP_INPUT,
            NUM_INPUTS
        };
        enum OutputIds {
            OUTPUT,
            NUM_OUTPUTS
        };

        DipFilterKernel filter;

        Dip() {
            config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS);
            configParam<CutoffParamQuantity>(LP_PARAM, 0.f, 1.f, .4f, "Low pass frequency", "Hz");
            configParam<CutoffParamQuantity>(HP_PARAM, 0.f, 1.f, .6f, "High pass frequency", "Hz");
        }

        void onSampleRateChange(const SampleRateChangeEvent& e) override;
        void process(const ProcessArgs& args) override;
    };
}  // namespace captainssounds

extern Model* modelDip;
