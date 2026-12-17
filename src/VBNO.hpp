#pragma once
#include "CSModule.hpp"
#include "VoiceKernel.hpp"


namespace captainssounds {
    struct VBNO : CSModule {
        enum ParamIds {
            OCTAVE_PARAM,
            NOTE_PARAM,
            WAVE_PARAM,
            NUM_PARAMS
        };
        enum InputIds {
            NOTE_INPUT,
            OCTAVE_INPUT,
            SYNC_INPUT,
            WAVE_INPUT,
            NUM_INPUTS
        };
        enum OutputIds {
            OUTPUT,
            NUM_OUTPUTS
        };

        VoiceKernel voice;

        VBNO() {
            config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS);
            configParam(OCTAVE_PARAM, -5.f, 3.f, VoiceKernel::DEFAULT_OCTAVE, "Octave");
            configParam(NOTE_PARAM, 0.f, 11.f, VoiceKernel::DEFAULT_NOTE, "Base note");
            configParam(WAVE_PARAM, 0.f, VoiceKernel::NUM_WAVES - 1, VoiceKernel::SINE, "Wave shape");
        }

        void process(const ProcessArgs& args) override;
    };
}  // namespace captainssounds

extern Model* modelVBNO;
