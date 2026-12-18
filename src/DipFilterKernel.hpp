// Dip's filter kernel: knob-to-cutoff mapping and the parallel low-pass and high-pass.
// Rack-free (no rack.hpp) so tests/ can build it; Dip::process only reads ports and knobs into it.
// See GLOSSARY.md.
#pragma once
#include <math.h>

namespace captainssounds {
    // A Huovilainen Moog ladder low-pass, adapted from HuovilainenModel.h in MoogLadders
    // (https://github.com/ddiakopoulos/MoogLadders, The Unlicense), run twice per sample (2x oversampling).
    // The original's resonance feedback read a delay slot that was never written, so it had no resonance; that
    // dead feedback path is left out.
    class HuovilainenLowpass {
      public:
        HuovilainenLowpass() {
            for (int k = 0; k < 4; k++)
                stage[k] = 0;
            for (int k = 0; k < 3; k++)
                stageTanh[k] = 0;
            for (int k = 0; k < 5; k++)
                delay[k] = 0;
        }

        void setCutoff(float hz, float sampleRate) {
            double fc = hz / sampleRate;
            double f = fc * (1.f / OVERSAMPLE);
            double fc2 = pow(fc, 2);
            double fc3 = pow(fc, 3);
            double fcr = 1.8730 * fc3 + 0.4955 * fc2 - 0.6490 * fc + 0.9988;
            tune = (1.0 - exp(-(TWO_PI * f * fcr))) / THERMAL;
        }

        float process(float sample) {
            float output = 0.f;
            for (int j = 0; j < OVERSAMPLE; j++) {
                float input = sample;
                delay[0] = stage[0] = delay[0] + tune * (tanh(input * THERMAL) - stageTanh[0]);
                for (int k = 1; k < 4; k++) {
                    input = stage[k - 1];
                    stage[k] = delay[k] + tune * ((stageTanh[k - 1] = tanh(input * THERMAL)) - (k != 3 ? stageTanh[k] : tanh(delay[k] * THERMAL)));
                    delay[k] = stage[k];
                }
                // 0.5 sample delay for phase compensation
                output = (stage[3] + delay[4]) * 0.5;
                delay[4] = stage[3];
            }
            return output;
        }

      private:
        static constexpr int OVERSAMPLE = 2;
        static constexpr double THERMAL = 0.000025;
        static constexpr double TWO_PI = 2 * 3.14159265358979323846264338327950288;
        double stage[4];
        double stageTanh[3];
        double delay[5];
        double tune = 0;
    };

    struct DipFilterKernel {
        // The knobs (0..1) map to 10 Hz * 1.081^(100 * knob), so each 1% of travel raises the cutoff by 8.1%.
        static constexpr float MIN_CUTOFF_HZ = 10.f;
        // The top of the knob: half of 44.1 kHz, the same at every sample rate so a patch's knobs keep their Hz.
        static constexpr float MAX_CUTOFF_HZ = 22050.f;
        static constexpr float KNOB_STEP = 1.081f;

        static float clampf(float x, float lo, float hi) {
            x = x <= hi ? x : hi;
            return x >= lo ? x : lo;
        }
        static float knobToHz(float knob) { return clampf(MIN_CUTOFF_HZ * powf(KNOB_STEP, knob * 100), MIN_CUTOFF_HZ, MAX_CUTOFF_HZ); }
        static float hzToKnob(float hz) { return clampf(logf(hz / MIN_CUTOFF_HZ) / logf(KNOB_STEP) / 100, 0.f, 1.f); }

        struct Output {
            float lp;  // low-passed input
            float hp;  // input minus the input low-passed at the HP cutoff
        };

        // Dip's output: the mean of the two, clamped to +/-5 V.
        static float mix(const Output& o) { return clampf((o.lp + o.hp) / 2.f, -5.f, 5.f); }

        explicit DipFilterKernel(float sampleRate = 44100.f) : sampleRate(sampleRate) {}

        void setSampleRate(float rate) {
            if (rate == sampleRate)
                return;
            sampleRate = rate;
            dirty = true;
        }

        // One sample. The cutoffs are recomputed only when a knob or the sample rate changes.
        Output process(float in, float lpKnob, float hpKnob) {
            if (dirty || lpKnob != lpKnobNow) {
                lpKnobNow = lpKnob;
                lpHzNow = knobToHz(lpKnob);
                lowpass.setCutoff(lpHzNow, sampleRate);
            }
            if (dirty || hpKnob != hpKnobNow) {
                hpKnobNow = hpKnob;
                hpHzNow = knobToHz(hpKnob);
                hpLowpass.setCutoff(hpHzNow, sampleRate);
            }
            dirty = false;
            Output o;
            o.lp = lowpass.process(in);
            o.hp = in - hpLowpass.process(in);
            return o;
        }

        float lpHz() const { return lpHzNow; }
        float hpHz() const { return hpHzNow; }

      private:
        float sampleRate;
        bool dirty = true;
        float lpKnobNow = 0.f, hpKnobNow = 0.f;
        float lpHzNow = 0.f, hpHzNow = 0.f;
        HuovilainenLowpass lowpass, hpLowpass;
    };
}  // namespace captainssounds
