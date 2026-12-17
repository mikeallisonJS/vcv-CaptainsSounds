// VBNO's voice kernel: note and octave quantising, frequency, phase, sync and wave shape.
// Rack-free (no rack.hpp) so tests/ can build it; VBNO::process only reads ports and knobs into Controls.
// See GLOSSARY.md.
#pragma once
#include <cmath>

namespace captainssounds {
    // Rising-edge detector with hysteresis, like Rack's dsp::SchmittTrigger: fires once when the input reaches
    // 1 V and re-arms when it falls to 0 V. An input that is already high on the first sample does not fire.
    struct SyncTrigger {
        enum State {
            UNKNOWN,
            LOW,
            HIGH
        };
        State state = UNKNOWN;

        bool process(float volts) {
            if (volts >= 1.f) {
                bool fired = state == LOW;
                state = HIGH;
                return fired;
            }
            if (volts <= 0.f)
                state = LOW;
            return false;
        }
    };

    struct VoiceKernel {
        enum Wave {
            SINE,
            TRIANGLE,
            SAW,
            SQUARE,
            NUM_WAVES
        };

        static constexpr float A4_HZ = 440.f;
        static constexpr float TWO_PI = 6.28318530717958647692f;
        // The knobs' defaults play C4.
        static constexpr float DEFAULT_OCTAVE = -1.f;
        static constexpr float DEFAULT_NOTE = 3.f;  // C

        // VBNO's knobs and inputs for one sample. A CV replaces its knob while it is patched.
        struct Controls {
            float octaveKnob = DEFAULT_OCTAVE;  // -5..3
            float noteKnob = DEFAULT_NOTE;      // 0..11 = A..G#
            float waveKnob = SINE;              // 0..3
            bool octaveConnected = false;
            bool noteConnected = false;
            bool waveConnected = false;
            float octaveCv = 0.f;
            float noteCv = 0.f;
            float waveCv = 0.f;
            float sync = 0.f;  // hard sync: a rising edge restarts the cycle
        };

        // Pitch is counted in semitones from C4; the octave and the note each add their part.
        // Octave knob: -1 is the octave that holds C4.
        static float octaveKnobSemitones(float knob) { return 12.f * (knob + 1.f); }
        // Note knob: A, A# and B sit below C, so octave -1 runs A3..G#4.
        static float noteKnobSemitones(float knob) { return knob - 3.f; }
        // Pitch CV is 1V/oct with 0 V = C4. Octave CV takes the volts rounded down (0 V = octave 4, -0.25 V =
        // octave 3); note CV takes the nearest semitone above C in the fractional part. With the same V/oct in
        // both, VBNO plays the nearest semitone to it (0.99 V rounds up to the next C).
        static float octaveCvSemitones(float volts) { return 12.f * std::floor(volts); }
        static float noteCvSemitones(float volts) { return std::round((volts - std::floor(volts)) * 12.f); }

        static float semitonesFromC4(const Controls& c) {
            float octave = c.octaveConnected ? octaveCvSemitones(c.octaveCv) : octaveKnobSemitones(c.octaveKnob);
            float note = c.noteConnected ? noteCvSemitones(c.noteCv) : noteKnobSemitones(c.noteKnob);
            return octave + note;
        }

        static float frequency(float semitonesFromC4) { return A4_HZ * std::exp2((semitonesFromC4 - 9.f) / 12.f); }

        // Wave CV: 0..10 V picks one of four shapes, as floor(0.4 * round(V)) clamped to 0..3.
        static int waveFromCv(float volts) { return (int)std::fmax(std::fmin(std::floor(.4f * std::round(volts)), 3.f), 0.f); }
        static int wave(const Controls& c) { return c.waveConnected ? waveFromCv(c.waveCv) : (int)c.waveKnob; }

        // The shapes over one cycle of phase -0.5..0.5, in -1..1.
        static float shape(int wave, float phase) {
            switch (wave) {
                case TRIANGLE: {
                    float intPart = 0;
                    float frac1 = std::modf(phase + .25f, &intPart);
                    float frac2 = std::modf(phase + 1.25f, &intPart);
                    return 1 - 4 * std::fmin(std::fabs(.5 - frac1), std::fabs(.5 - frac2));
                }
                case SAW:
                    return 2 * (phase + 0.5f) - 1;
                case SQUARE:
                    return phase > 0.f ? 1.f : -1.f;
                default:
                    return std::sin(TWO_PI * phase);
            }
        }

        float phase = 0.f;  // -0.5..0.5
        SyncTrigger sync;

        // Advances one sample and returns the output, in volts (+/-5 V). On a sync edge the phase restarts at 0.
        float process(const Controls& c, float sampleTime) {
            phase += frequency(semitonesFromC4(c)) * sampleTime;
            if (phase >= 0.5f)
                phase -= 1.f;
            if (sync.process(c.sync))
                phase = 0.f;
            return 5.f * shape(wave(c), phase);
        }
    };
}  // namespace captainssounds
