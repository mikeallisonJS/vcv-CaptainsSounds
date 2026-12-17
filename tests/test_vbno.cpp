// Tests for VBNO's voice kernel (src/VoiceKernel.hpp). Run with `make -C tests`.
//
// `legacy` below is a copy of today's maths (src/Oscillator.hpp/.cpp, src/dsp.hpp and VBNO::process at 15952d4),
// with Rack's ports and knobs replaced by a plain struct. The one change: the members today's code leaves
// uninitialised (phase, frequency, sampleOffset) start at 0 here. The golden values it is checked against are
// computed by hand as 440 * 2^(semitones from A4 / 12).
#include <cmath>
#include <initializer_list>
#include "VoiceKernel.hpp"
#include "check.hpp"

using captainssounds::SyncTrigger;
using captainssounds::VoiceKernel;

namespace legacy {
    static const float DEFAULT_FREQ_A4 = 440;
    static const float FREQ_SEMITONE = 1.0594630943592953f;
    static const float TWO_PI = 2 * M_PI;

    struct Oscillator {
        float frequency = 0.f;
        float phase = 0.f;
        float sampleTime = 2.f;  // bogus value to force offset calc
        float sampleOffset = 0.f;
        float tuning = DEFAULT_FREQ_A4;
        int wave = 0;

        void process(float modelSampleTime) {
            if (sampleTime == 2.f) {
                sampleTime = 0.00f;
                sampleOffset = modelSampleTime;
            }
            sampleTime = modelSampleTime + sampleOffset;
            if (sampleTime > 1)
                sampleTime--;
            phase += frequency * sampleTime;
            if (phase >= 0.5f)
                phase--;
        }
        void sync() { sampleTime = 2.f; }
        float calculateFrequencyFromA4Tuning(float octaveFromA4, float notesFromA4) {
            float semitones = (octaveFromA4 * 12) + notesFromA4;
            return tuning * std::pow(FREQ_SEMITONE, semitones);
        }
        static float saw(float phase) {
            float x = phase + 0.5f;
            return 2 * x - 1;
        }
        static float sine(float phase) { return std::sin(TWO_PI * phase); }
        static float square(float phase, float pulseWidth) {
            float pw = std::fmax(std::fmin(pulseWidth, .99f), .01f);
            return phase > pw - .5 ? 1.f : -1.f;
        }
        static float triangle(float phase) {
            float intPart = 0;
            float frac1 = std::modf(phase + .25f, &intPart);
            float frac2 = std::modf(phase + 1.25f, &intPart);
            return 1 - 4 * std::fmin(std::fabs(.5 - frac1), std::fabs(.5 - frac2));
        }
        float buildWave() {
            switch (wave) {
                case 1:
                    return triangle(phase);
                case 2:
                    return saw(phase);
                case 3:
                    return square(phase, 0.5f);
                default:
                    return sine(phase);
            }
        }
        float getVoltage() { return 5.f * buildWave(); }
    };

    // VBNO's ports and knobs. An input that is not connected has no voltage.
    struct Controls {
        float octaveKnob = -1.f, noteKnob = 3.f, waveKnob = 0.f;
        bool octaveConnected = false, noteConnected = false, waveConnected = false;
        float octaveCv = 0.f, noteCv = 0.f, waveCv = 0.f, sync = 0.f;
    };

    struct VBNO {
        Oscillator osc;
        float process(const Controls& c, float sampleTime) {
            if (c.sync > 0.f)
                osc.sync();
            float octavesFromA4, notesFromA;
            if (c.octaveConnected)
                octavesFromA4 = std::round(c.octaveCv) - 2;
            else
                octavesFromA4 = c.octaveKnob - 1;  //TODO: FIND 1 off???
            if (c.noteConnected) {
                float integerPart = 0.f;
                float fractionalPart = std::modf(c.noteCv, &integerPart);
                float note = std::round(fractionalPart * 12.f) + 3.f;
                notesFromA = note <= 11.f ? note : note + 9.f;
            } else {
                notesFromA = c.noteKnob;
            }
            osc.frequency = osc.calculateFrequencyFromA4Tuning(octavesFromA4, notesFromA);
            osc.process(sampleTime);
            if (c.waveConnected) {
                float waveInputV = std::round(c.waveCv);
                osc.wave = std::fmax(std::fmin(std::floor(.4f * waveInputV), 3.f), 0.f);
            } else {
                osc.wave = c.waveKnob;
            }
            return osc.getVoltage();
        }
    };

    // The pitch VBNO plays, measured from how far one sample moves the phase of a fresh oscillator.
    static double hz(const Controls& c, float sampleRate) {
        VBNO v;
        v.process(c, 1.f / sampleRate);
        return (double)v.osc.phase * sampleRate;
    }
}  // namespace legacy

// 440 Hz * 2^(semitones / 12): the hand-computed golden pitch.
static double hzFromA4(double semitones) {
    return 440.0 * std::pow(2.0, semitones / 12.0);
}

// The old semitone constant is a float, so today's pitches are off by up to 4 ppm (0.007 cent).
static const double PITCH_TOLERANCE = 1e-5;
static const float RATES[] = {44100.f, 48000.f, 96000.f};

// Knobs: octave -5..3 and note 0..11 (A..G#) play 440 * 2^((12 * octave + note) / 12) at any constant rate.
static void testLegacyKnobPitch() {
    for (float rate : RATES) {
        for (int octave = -5; octave <= 3; octave++) {
            for (int note = 0; note <= 11; note++) {
                legacy::Controls c;
                c.octaveKnob = octave;
                c.noteKnob = note;
                CHECK_REL(legacy::hz(c, rate), hzFromA4(12 * octave + note), PITCH_TOLERANCE);
            }
        }
    }
    legacy::Controls c;  // default: octave -1, note 3
    CHECK_REL(legacy::hz(c, 44100.f), 261.6256, 1e-5);  // C4
    c.octaveKnob = -5, c.noteKnob = 0;
    CHECK_REL(legacy::hz(c, 44100.f), 13.75, 1e-5);  // A0
    c.octaveKnob = 3, c.noteKnob = 11;
    CHECK_REL(legacy::hz(c, 44100.f), 6644.875, 1e-5);  // G#7
    c.octaveKnob = 0, c.noteKnob = 0;
    CHECK_REL(legacy::hz(c, 44100.f), 440.0, 1e-5);  // A4
}

// Pitch CV today, with the other knob at its default. Semitones from A4, worked out by hand from VBNO::process.
struct CvCase {
    float volts;
    int noteOnly, octaveOnly, both;
};
static const CvCase LEGACY_CV[] = {
    {0.f, -9, -9, -9},        // C4, C4, C4
    {0.25f, -6, -9, -6},      // D#4, C4, D#4
    {0.75f, 9, 3, 21},        // F#5, C5, F#6: A is pushed 21 semitones up
    {0.9167f, 11, 3, 23},     // G#5, C5, G#6
    {1.0f, -9, 3, 3},         // C4, C5, C5: note CV drops the integer volts
    {-0.25f, -12, -9, -12},   // A3, C4, A3: round(-0.25) = 0
    {-0.75f, -18, -21, -30},  // D#3, C3, D#2
};

static void testLegacyPitchCv() {
    for (const CvCase& k : LEGACY_CV) {
        legacy::Controls c;
        c.noteConnected = true, c.noteCv = k.volts;
        CHECK_REL(legacy::hz(c, 44100.f), hzFromA4(k.noteOnly), PITCH_TOLERANCE);
        c = legacy::Controls();
        c.octaveConnected = true, c.octaveCv = k.volts;
        CHECK_REL(legacy::hz(c, 44100.f), hzFromA4(k.octaveOnly), PITCH_TOLERANCE);
        c.noteConnected = true, c.noteCv = k.volts;
        CHECK_REL(legacy::hz(c, 44100.f), hzFromA4(k.both), PITCH_TOLERANCE);
    }
}

// Today the phase advance is fixed on the first sample, so after a rate change the pitch is wrong: start at
// 44.1 kHz, switch to 96 kHz and C4 plays at (1/96000 + 1/44100) / (2/96000) = 1.588x, about 8 semitones sharp.
static void testLegacySampleRateChange() {
    legacy::VBNO v;
    legacy::Controls c;
    v.process(c, 1.f / 44100.f);
    float before = v.osc.phase;
    v.process(c, 1.f / 96000.f);
    double hz = (double)(v.osc.phase - before) * 96000.0;
    CHECK_REL(hz, hzFromA4(-9) * (1.0 / 96000 + 1.0 / 44100) / (2.0 / 96000), 1e-4);
}

// Today sync is level-checked and only re-reads the sample time, so at a constant rate it changes nothing: the
// output with sync held high, or pulsed, is the output with no sync.
static void testLegacySyncIsANoOp() {
    for (int wave = 0; wave < 4; wave++) {
        legacy::VBNO plain, held, pulsed;
        legacy::Controls c;
        c.waveKnob = wave;
        c.octaveKnob = 1;
        legacy::Controls high = c;
        high.sync = 10.f;
        bool same = true;
        for (int i = 0; i < 2000; i++) {
            float out = plain.process(c, 1.f / 48000.f);
            same &= out == held.process(high, 1.f / 48000.f);
            same &= out == pulsed.process(i % 100 < 5 ? high : c, 1.f / 48000.f);
        }
        CHECK(same);
    }
}

// Wave CV: floor(0.4 * round(V)), clamped to 0..3. The knob is truncated to an int.
static void testLegacyWaveSelection() {
    const struct {
        float volts;
        int wave;
    } cases[] = {{-5.f, 0}, {-0.4f, 0}, {0.f, 0}, {2.f, 0}, {2.4f, 0}, {2.5f, 1}, {4.9f, 2}, {5.f, 2}, {7.4f, 2}, {7.5f, 3}, {10.f, 3}, {12.f, 3}};
    for (const auto& k : cases) {
        legacy::VBNO v;
        legacy::Controls c;
        c.waveConnected = true, c.waveCv = k.volts;
        v.process(c, 1.f / 44100.f);
        CHECK(v.osc.wave == k.wave);
    }
    for (float knob : {0.f, 1.f, 2.f, 3.f, 2.7f}) {
        legacy::VBNO v;
        legacy::Controls c;
        c.waveKnob = knob;
        v.process(c, 1.f / 44100.f);
        CHECK(v.osc.wave == (int)knob);
    }
}

// The four shapes at fixed phases (phase runs -0.5..0.5), in volts, worked out by hand.
struct ShapeCase {
    float phase;
    float sine, triangle, saw, square;
};
static const ShapeCase SHAPES[] = {
    {-0.5f, 0.f, 0.f, -5.f, -5.f},
    {-0.25f, -5.f, -5.f, -2.5f, -5.f},
    {0.f, 0.f, 0.f, 0.f, -5.f},  // square is high only above phase 0
    {0.125f, 3.5355339f, 2.5f, 1.25f, 5.f},
    {0.25f, 5.f, 5.f, 2.5f, 5.f},
    {0.4f, 2.9389262f, 2.f, 4.f, 5.f},
};

static void testLegacyShapes() {
    for (const ShapeCase& k : SHAPES) {
        legacy::Oscillator o;
        o.phase = k.phase;
        const float expected[] = {k.sine, k.triangle, k.saw, k.square};
        for (int wave = 0; wave < 4; wave++) {
            o.wave = wave;
            CHECK_NEAR(o.getVoltage(), expected[wave], 1e-5);
        }
    }
}

// ---- The voice kernel reproduces the goldens above ----

// What VBNO::process hands the kernel for the same ports and knobs.
static VoiceKernel::Controls toKernel(const legacy::Controls& l) {
    VoiceKernel::Controls c;
    c.octaveKnob = l.octaveKnob, c.noteKnob = l.noteKnob, c.waveKnob = l.waveKnob;
    c.octaveConnected = l.octaveConnected, c.noteConnected = l.noteConnected, c.waveConnected = l.waveConnected;
    c.octaveCv = l.octaveCv, c.noteCv = l.noteCv, c.waveCv = l.waveCv, c.sync = l.sync;
    return c;
}

static double kernelHz(const VoiceKernel::Controls& c, float sampleRate) {
    VoiceKernel v;
    v.process(c, 1.f / sampleRate);
    return (double)v.phase * sampleRate;
}

static void testKnobPitch() {
    for (float rate : RATES) {
        for (int octave = -5; octave <= 3; octave++) {
            for (int note = 0; note <= 11; note++) {
                legacy::Controls l;
                l.octaveKnob = octave;
                l.noteKnob = note;
                double golden = hzFromA4(12 * octave + note);
                CHECK_REL(kernelHz(toKernel(l), rate), golden, PITCH_TOLERANCE);
                CHECK_REL(kernelHz(toKernel(l), rate), legacy::hz(l, rate), PITCH_TOLERANCE);
            }
        }
    }
    VoiceKernel::Controls c;  // default: octave -1, note 3
    CHECK_REL(kernelHz(c, 44100.f), 261.6256, 1e-6);  // C4
    c.octaveKnob = -5, c.noteKnob = 0;
    CHECK_REL(kernelHz(c, 44100.f), 13.75, 1e-6);  // A0
    c.octaveKnob = 3, c.noteKnob = 11;
    CHECK_REL(kernelHz(c, 44100.f), 6644.875, 1e-6);  // G#7
    c.octaveKnob = 0, c.noteKnob = 0;
    CHECK(VoiceKernel::frequency(VoiceKernel::semitonesFromC4(c)) == 440.f);  // A4, exactly
    CHECK_REL(kernelHz(c, 44100.f), 440.0, 1e-6);
}

// Pitch CV is 1V/oct with 0 V = C4 (semitones from A4; the other knob at its default).
static const CvCase CV_1V_OCT[] = {
    {0.f, -9, -9, -9},          // C4, C4, C4
    {0.25f, -6, -9, -6},        // D#4, C4, D#4
    {0.75f, 0, -9, 0},          // A4, C4, A4
    {0.9167f, 2, -9, 2},        // B4, C4, B4
    {1.0f, -9, 3, 3},           // C4, C5, C5
    {-0.25f, 0, -21, -12},      // A4, C3, A3
    {-0.75f, -6, -21, -18},     // D#4, C3, D#3
};

static void testPitchCv() {
    for (const CvCase& k : CV_1V_OCT) {
        VoiceKernel::Controls c;
        c.noteConnected = true, c.noteCv = k.volts;
        CHECK_REL(kernelHz(c, 44100.f), hzFromA4(k.noteOnly), 1e-6);
        c = VoiceKernel::Controls();
        c.octaveConnected = true, c.octaveCv = k.volts;
        CHECK_REL(kernelHz(c, 44100.f), hzFromA4(k.octaveOnly), 1e-6);
        c.noteConnected = true, c.noteCv = k.volts;
        CHECK_REL(kernelHz(c, 44100.f), hzFromA4(k.both), 1e-6);
    }
    // The same V/oct into both plays the nearest semitone, across A2..C6 including A, A# and B.
    for (int semitone = -15; semitone <= 24; semitone++) {
        for (float offset : {-0.4f, -0.1f, 0.f, 0.1f, 0.4f}) {
            VoiceKernel::Controls c;
            c.octaveConnected = c.noteConnected = true;
            c.octaveCv = c.noteCv = (semitone + offset) / 12.f;
            CHECK(VoiceKernel::semitonesFromC4(c) == semitone);
        }
    }
    // Octave CV picks the octave the knob would: 0 V is octave knob -1, so note knob A plays A3.
    VoiceKernel::Controls c;
    c.octaveConnected = true, c.noteKnob = 0.f;
    CHECK(VoiceKernel::semitonesFromC4(c) == -3);
}

// Pitch is right at any rate, including after a change of rate.
static void testSampleRateChange() {
    const float rates[] = {44100.f, 96000.f, 48000.f, 192000.f, 22050.f};
    VoiceKernel v;
    VoiceKernel::Controls c;
    for (float rate : rates) {
        for (int i = 0; i < 10; i++) {
            float before = v.phase;
            v.process(c, 1.f / rate);
            double step = v.phase - before;
            if (step < 0)
                step += 1;
            CHECK_REL(step * rate, hzFromA4(-9), 1e-4);  // C4
        }
    }
}

// Hard sync: the phase restarts at 0 on the sample of each rising edge, once per edge.
static void testHardSync() {
    VoiceKernel::Controls c;
    c.octaveKnob = 1;
    VoiceKernel::Controls high = c;
    high.sync = 10.f;
    for (int wave = 0; wave < 4; wave++) {
        c.waveKnob = high.waveKnob = wave;
        VoiceKernel plain, synced;
        int resets = 0;
        bool sameUntilFirstEdge = true, restartsAtZero = true;
        for (int i = 0; i < 2000; i++) {
            bool on = i >= 150 && i % 100 < 5;  // 5-sample pulses from sample 200
            float expectedAtEdge = 5.f * VoiceKernel::shape(wave, 0.f);
            float out = synced.process(on ? high : c, 1.f / 48000.f);
            float free = plain.process(c, 1.f / 48000.f);
            if (i < 200)
                sameUntilFirstEdge &= out == free;
            if (synced.phase == 0.f) {
                resets++;
                restartsAtZero &= i % 100 == 0 && out == expectedAtEdge;
            }
        }
        CHECK(sameUntilFirstEdge);
        CHECK(restartsAtZero);
        CHECK(resets == 18);  // samples 200, 300, ..., 1900
    }
    // Held high from the start (an input already high on load) never resets; nor does an unpatched 0 V input.
    VoiceKernel held;
    bool neverZero = true;
    for (int i = 0; i < 1000; i++) {
        held.process(high, 1.f / 48000.f);
        neverZero &= held.phase != 0.f;
    }
    CHECK(neverZero);
    // Hysteresis: 0.5 V neither fires nor re-arms; the input must reach 1 V, then fall to 0 V before the next edge.
    SyncTrigger t;
    CHECK(!t.process(0.f));
    CHECK(!t.process(0.5f));
    CHECK(t.process(1.f));
    CHECK(!t.process(5.f));
    CHECK(!t.process(0.5f));
    CHECK(!t.process(1.f));
    CHECK(!t.process(0.f));
    CHECK(t.process(1.f));
    CHECK(!t.process(-1.f));
    CHECK(t.process(10.f));
}

static void testWaveSelection() {
    for (float volts = -12.f; volts <= 12.f; volts += 0.05f) {
        legacy::VBNO v;
        legacy::Controls l;
        l.waveConnected = true, l.waveCv = volts;
        v.process(l, 1.f / 44100.f);
        CHECK(VoiceKernel::wave(toKernel(l)) == v.osc.wave);
    }
    for (float knob : {0.f, 1.f, 2.f, 3.f, 2.7f}) {
        VoiceKernel::Controls c;
        c.waveKnob = knob;
        CHECK(VoiceKernel::wave(c) == (int)knob);
    }
}

// The kernel's shapes are today's, bit for bit, over the whole cycle.
static void testShapes() {
    for (const ShapeCase& k : SHAPES) {
        const float expected[] = {k.sine, k.triangle, k.saw, k.square};
        for (int wave = 0; wave < 4; wave++)
            CHECK_NEAR(5.f * VoiceKernel::shape(wave, k.phase), expected[wave], 1e-5);
    }
    bool same = true;
    for (int i = 0; i < 4096; i++) {
        legacy::Oscillator o;
        o.phase = -0.5f + i / 4096.f;
        for (int wave = 0; wave < 4; wave++) {
            o.wave = wave;
            same &= o.getVoltage() == 5.f * VoiceKernel::shape(wave, o.phase);
        }
    }
    CHECK(same);
}

// Over 0.1 s the kernel's phase stays within 0.002 cycle (0.7 degrees) of today's oscillator. They drift apart by
// the few ppm of pitch that today's float semitone constant is off by, plus float rounding in the phase sum.
static void testPhaseMatchesLegacy() {
    for (float rate : RATES) {
        for (int octave = -5; octave <= 3; octave++) {
            for (int note = 0; note <= 11; note++) {
                legacy::VBNO old;
                VoiceKernel now;
                legacy::Controls l;
                l.octaveKnob = octave, l.noteKnob = note;
                double worst = 0;
                for (int i = 0; i < rate / 10; i++) {
                    old.process(l, 1.f / rate);
                    now.process(toKernel(l), 1.f / rate);
                    double d = std::fabs(old.osc.phase - now.phase);
                    worst = std::fmax(worst, std::fmin(d, 1 - d));
                }
                CHECK_NEAR(worst, 0.0, 0.002);
            }
        }
    }
}

int main() {
    testLegacyKnobPitch();
    testLegacyPitchCv();
    testLegacySampleRateChange();
    testLegacySyncIsANoOp();
    testLegacyWaveSelection();
    testLegacyShapes();

    testKnobPitch();
    testPitchCv();
    testSampleRateChange();
    testHardSync();
    testWaveSelection();
    testShapes();
    testPhaseMatchesLegacy();
    return report();
}
