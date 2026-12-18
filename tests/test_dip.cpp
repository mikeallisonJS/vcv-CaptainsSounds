// Tests for Dip's filter kernel (src/DipFilterKernel.hpp). Run with `make -C tests`.
//
// `legacy` below is a copy of today's maths: decimalToHz/hzToDecimal (src/plugin.cpp), the constants they use
// (src/captainssounds.hpp), HuovilainenMoogFilter and CSFilterBase (src/filters/) and the DSP in Dip::process, all
// at dde095a. The one change: sampleRate and resonance, which today's filter constructor reads before they are
// set, start at 44100 and 0 here (each sample overwrites both before they are used, so this can't change the output).
// The cutoff curve is checked against values computed by hand, 10 * 1.081^(100 * knob) clamped to 10..22050 Hz;
// the filter outputs against values recorded from the legacy copy.
#include <cmath>
#include <cstring>
#include <initializer_list>
#include "DipFilterKernel.hpp"
#include "check.hpp"

using captainssounds::DipFilterKernel;

#define MOOG_PI 3.14159265358979323846264338327950288

namespace legacy {
    const int DEFAULT_SAMPLERATE = 44100;
    const int MAX_FILTER_HZ = DEFAULT_SAMPLERATE / 2;
    const int MIN_FILTER_HZ = 10;
    const float FILTER_PARAM_INCREMENT = 1.081f;

    template <typename T>
    T tclamp(T x, T min, T max) {
        T lo = x <= max ? x : max;
        return lo >= min ? lo : min;
    }

    float decimalToHz(float decValue) {
        float pct = decValue * 100;
        float expValue = powf(FILTER_PARAM_INCREMENT, pct);
        float hz = tclamp((float)MIN_FILTER_HZ * expValue, (float)MIN_FILTER_HZ, (float)MAX_FILTER_HZ);
        return hz;
    }

    float hzToDecimal(float hz) {
        float initVal = hz / (float)MIN_FILTER_HZ;
        float reverseExp = logf(initVal) / logf(FILTER_PARAM_INCREMENT);
        float decVal = reverseExp / 100;
        return tclamp(decVal, 0.f, 1.f);
    }

    enum oversamples {
        NO_OVERSAMPLE,
        OVERSAMPLE_2X = 2,
        OVERSAMPLE_4X = 4
    };

    class HuovilainenMoogFilter {
      public:
        float sampleRate = 44100.f;
        int oversample = NO_OVERSAMPLE;
        float output;

        HuovilainenMoogFilter() {
            reset();
            setCutoff(1000.0f);
            setResonance(0.10f);
        }

        void reset() {
            memset(stage, 0, sizeof(stage));
            memset(delay, 0, sizeof(delay));
            memset(stageTanh, 0, sizeof(stageTanh));
            oversample = OVERSAMPLE_2X;
        }

        void process(float sample) {
            for (int j = 0; j < oversample; j++) {
                float input = sample - resQuad * delay[5];
                delay[0] = stage[0] = delay[0] + tune * (tanh(input * thermal) - stageTanh[0]);
                for (int k = 1; k < 4; k++) {
                    input = stage[k - 1];
                    stage[k] = delay[k] + tune * ((stageTanh[k - 1] = tanh(input * thermal)) - (k != 3 ? stageTanh[k] : tanh(delay[k] * thermal)));
                    delay[k] = stage[k];
                }
                output = (stage[3] + delay[4]) * 0.5;
                delay[4] = stage[3];
            }
        }

        void setResonance(float r) {
            resonance = r;
            resQuad = 4.0 * resonance * acr;
        }

        void setCutoff(float c) {
            cutoff = c;
            double fc = cutoff / sampleRate;
            double f = fc * (1.f / oversample);
            double fc2 = pow(fc, 2);
            double fc3 = pow(fc, 3);
            double fcr = 1.8730 * fc3 + 0.4955 * fc2 - 0.6490 * fc + 0.9988;
            acr = -3.9364 * fc2 + 1.8409 * fc + 0.9968;
            tune = (1.0 - exp(-((2 * MOOG_PI) * f * fcr))) / thermal;
            setResonance(resonance);
        }

      private:
        float cutoff;
        float resonance = 0.f;
        double thermal = 0.000025;
        double stage[4];
        double stageTanh[3];
        double delay[6];
        double tune;
        double acr;
        double resQuad;
    };

    // Dip::process after it has read its ports and knobs (a patched CV has already replaced its knob).
    struct Dip {
        HuovilainenMoogFilter lpFilter;
        HuovilainenMoogFilter hpFilter;
        float lp = 0.f, hp = 0.f;  // the two halves of the mix, for the tests

        float process(float inputV, float lpParam, float hpParam, float sampleRate) {
            float lpFrequency = decimalToHz(lpParam);
            lpFilter.sampleRate = sampleRate;
            lpFilter.setCutoff(lpFrequency);
            lpFilter.process(inputV);
            float hpFrequency = decimalToHz(hpParam);
            hpFilter.sampleRate = sampleRate;
            hpFilter.setCutoff(hpFrequency);
            hpFilter.process(inputV);
            lp = lpFilter.output;
            hp = inputV - hpFilter.output;
            return tclamp((lpFilter.output + (inputV - hpFilter.output)) / 2.f, -5.f, 5.f);
        }
    };
}  // namespace legacy

static const float RATES[] = {44100.f, 48000.f, 96000.f};

// The fixed test input: 110 Hz and 5 kHz sines, 2.5 V each.
static float testInput(int n, float sampleRate) {
    double t = n / (double)sampleRate;
    return (float)(2.5 * std::sin(2 * M_PI * 110 * t) + 2.5 * std::sin(2 * M_PI * 5000 * t));
}

// The knob's 0..1 to Hz curve, at hand-computed points.
static void testLegacyCutoffCurve() {
    const struct {
        float knob;
        double hz;
    } curve[] = {{0.f, 10}, {0.1f, 21.78998541}, {0.25f, 70.08778722}, {0.4f, 225.4383297}, {0.5f, 491.2297917}, {0.6f, 1070.389000}, {0.75f, 3442.920912}, {0.9f, 11074.20238}, {0.98f, 20649.90259}, {0.99f, 22050}, {1.f, 22050}, {-0.5f, 10}, {1.5f, 22050}};
    for (const auto& k : curve)
        CHECK_REL(legacy::decimalToHz(k.knob), k.hz, 1e-5);
    const struct {
        float hz;
        double knob;
    } inverse[] = {{10.f, 0}, {100.f, 0.2956332548}, {1000.f, 0.5912665096}, {10000.f, 0.8868997645}, {22050.f, 0.9884227648}, {5.f, 0}, {30000.f, 1}};
    for (const auto& k : inverse)
        CHECK_NEAR(legacy::hzToDecimal(k.hz), k.knob, 1e-6);
}

// RMS of the LP half, the HP half and the mix over 0.1 s of the fixed input, recorded from the legacy copy.
struct OutputCase {
    float rate, lpKnob, hpKnob;
    double lpRms, hpRms, mixRms;
};
static const OutputCase OUTPUTS[] = {
    {44100.f, 0.4f, 0.6f, 1.14066486, 1.89836343, 0.914700767},
    {44100.f, 0.f, 1.f, 0.036012766, 0.583345211, 0.292225193},
    {44100.f, 1.f, 0.f, 2.38247463, 2.50044877, 2.42462699},
    {44100.f, 0.5f, 0.5f, 1.59732017, 2.2647117, 1.25},
    {44100.f, 0.9f, 0.2f, 2.0881799, 2.50588057, 2.13329922},
    {44100.f, 0.6f, 0.4f, 1.72949054, 2.89401659, 2.01679505},
    {48000.f, 0.4f, 0.6f, 1.14089715, 1.89865325, 0.9144919},
    {48000.f, 0.f, 1.f, 0.0360182955, 0.685065083, 0.343003023},
    {48000.f, 1.f, 0.f, 2.37306828, 2.5004489, 2.41333673},
    {48000.f, 0.5f, 0.5f, 1.59749977, 2.26545064, 1.25},
    {48000.f, 0.9f, 0.2f, 2.0902043, 2.50584683, 2.12472204},
    {48000.f, 0.6f, 0.4f, 1.72958527, 2.89469817, 2.0170279},
    {96000.f, 0.4f, 0.6f, 1.14220399, 1.90032289, 0.913301942},
    {96000.f, 0.f, 1.f, 0.0360409739, 1.15227218, 0.576415602},
    {96000.f, 1.f, 0.f, 2.35679601, 2.50044932, 2.36031926},
    {96000.f, 0.5f, 0.5f, 1.59850957, 2.2696674, 1.25},
    {96000.f, 0.9f, 0.2f, 2.11302149, 2.50565462, 2.08157269},
    {96000.f, 0.6f, 0.4f, 1.73011694, 2.89856395, 2.01833613},
};

struct Rms {
    double lp = 0, hp = 0, mix = 0;
};

static Rms legacyRms(float rate, float lpKnob, float hpKnob) {
    legacy::Dip dip;
    Rms r;
    int n = (int)(rate / 10);
    for (int i = 0; i < n; i++) {
        float mix = dip.process(testInput(i, rate), lpKnob, hpKnob, rate);
        r.lp += dip.lp * dip.lp, r.hp += dip.hp * dip.hp, r.mix += mix * mix;
    }
    r.lp = std::sqrt(r.lp / n), r.hp = std::sqrt(r.hp / n), r.mix = std::sqrt(r.mix / n);
    return r;
}

static void testLegacyOutputs() {
    for (const OutputCase& k : OUTPUTS) {
        Rms r = legacyRms(k.rate, k.lpKnob, k.hpKnob);
        CHECK_REL(r.lp, k.lpRms, 1e-5);
        CHECK_REL(r.hp, k.hpRms, 1e-5);
        CHECK_REL(r.mix, k.mixRms, 1e-5);
    }
}

// ---- The filter kernel reproduces today's output bit for bit ----

static void testCutoffCurve() {
    bool same = true;
    for (int i = -100; i <= 1100; i++) {
        float knob = i / 1000.f;
        same &= DipFilterKernel::knobToHz(knob) == legacy::decimalToHz(knob);
    }
    for (float hz = 1.f; hz < 40000.f; hz *= 1.01f)
        same &= DipFilterKernel::hzToKnob(hz) == legacy::hzToDecimal(hz);
    CHECK(same);
    CHECK(DipFilterKernel::knobToHz(0.f) == 10.f);
    CHECK(DipFilterKernel::knobToHz(1.f) == 22050.f);
}

// Runs today's Dip and the kernel side by side on the fixed input. knobs(i) gives the LP and HP knob and the
// sample rate for sample i; returns true if every LP, HP and mix sample is identical.
template <typename Knobs>
static bool sameAsLegacy(int samples, Knobs knobs) {
    legacy::Dip old;
    DipFilterKernel now;
    bool same = true;
    for (int i = 0; i < samples; i++) {
        float lp, hp, rate;
        knobs(i, lp, hp, rate);
        now.setSampleRate(rate);
        float in = testInput(i, rate);
        float mix = old.process(in, lp, hp, rate);
        DipFilterKernel::Output o = now.process(in, lp, hp);
        same &= o.lp == old.lp && o.hp == old.hp && DipFilterKernel::mix(o) == mix;
        same &= now.lpHz() == legacy::decimalToHz(lp) && now.hpHz() == legacy::decimalToHz(hp);
    }
    return same;
}

static void testOutputs() {
    for (const OutputCase& k : OUTPUTS) {
        CHECK(sameAsLegacy((int)(k.rate / 10), [&](int, float& lp, float& hp, float& rate) {
            lp = k.lpKnob, hp = k.hpKnob, rate = k.rate;
        }));
        DipFilterKernel now(k.rate);
        Rms r;
        int n = (int)(k.rate / 10);
        for (int i = 0; i < n; i++) {
            DipFilterKernel::Output o = now.process(testInput(i, k.rate), k.lpKnob, k.hpKnob);
            float mix = DipFilterKernel::mix(o);
            r.lp += o.lp * o.lp, r.hp += o.hp * o.hp, r.mix += mix * mix;
        }
        CHECK_REL(std::sqrt(r.lp / n), k.lpRms, 1e-5);
        CHECK_REL(std::sqrt(r.hp / n), k.hpRms, 1e-5);
        CHECK_REL(std::sqrt(r.mix / n), k.mixRms, 1e-5);
    }
}

// Knobs that move every sample, jump, sit still and come back, and sample-rate changes mid-run, so the kernel
// recomputing a cutoff only on change is checked against today's every-sample recompute.
static void testMovingKnobsAndRates() {
    for (float rate : RATES) {
        CHECK(sameAsLegacy(20000, [&](int i, float& lp, float& hp, float& r) {
            lp = 0.5f + 0.5f * std::sin(i * 0.001f);
            hp = 1.f - lp;
            r = rate;
        }));
        CHECK(sameAsLegacy(20000, [&](int i, float& lp, float& hp, float& r) {
            lp = (i / 3000) % 2 ? 0.9f : 0.1f;
            hp = (i / 1700) % 3 * 0.4f;
            r = rate;
        }));
    }
    CHECK(sameAsLegacy(40000, [&](int i, float& lp, float& hp, float& r) {
        lp = 0.4f, hp = 0.6f;
        r = RATES[(i / 7000) % 3];
    }));
}

int main(int argc, char**) {
    if (argc > 1) {  // print the golden table: test_dip --record
        const float knobs[][2] = {{0.4f, 0.6f}, {0.f, 1.f}, {1.f, 0.f}, {0.5f, 0.5f}, {0.9f, 0.2f}, {0.6f, 0.4f}};
        for (float rate : RATES) {
            for (const auto& k : knobs) {
                Rms r = legacyRms(rate, k[0], k[1]);
                std::printf("    {%.1ff, %.1ff, %.1ff, %.9g, %.9g, %.9g},\n", rate, k[0], k[1], r.lp, r.hp, r.mix);
            }
        }
        return 0;
    }
    testLegacyCutoffCurve();
    testLegacyOutputs();

    testCutoffCurve();
    testOutputs();
    testMovingKnobsAndRates();
    return report();
}
