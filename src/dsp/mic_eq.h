// Microphone equalizer. Counterpart of LogRunner's audio/eq.py (audio assignment).
//
// Tailored to speech: a rumble filter (low cut, 50 to 300 Hz; 50 means off) and
// eleven fixed bands from 100 Hz to 3.15 kHz on a half-octave grid (ISO 266),
// each +-12 dB in half-dB steps. Biquads after Robert Bristow-Johnson ("Audio EQ
// Cookbook"), transposed direct form II. A band at 0 dB is not computed at all.
#pragma once

#include <array>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr std::array<int, 11> kMicEqBands = {100, 140, 200, 280, 400, 560, 800, 1120, 1600, 2240, 3150};
inline constexpr double kMicEqGainLimitDb = 12.0;
inline constexpr int kMicEqLowCutMin = 50;
inline constexpr int kMicEqLowCutMax = 300;

struct MicEqCurve {
    int lowCut = kMicEqLowCutMin;
    std::array<double, kMicEqBands.size()> gains{};

    // Limits enforced, gains rounded to half dB (like eq.normalise).
    MicEqCurve normalised() const;
};

class MicEqualizer {
public:
    MicEqualizer(const MicEqCurve& curve, double rateHz);

    bool active() const { return !stages_.empty(); }
    // Processes one block (-1..1), clipped at full scale.
    void process(FVec& samples);
    // The gain of the curve at freqHz in dB, for tests and display.
    double responseDb(double freqHz) const;

private:
    struct Biquad {
        double b0, b1, b2, a1, a2;
        double z1 = 0.0;
        double z2 = 0.0;
    };
    static Biquad make(double b0, double b1, double b2, double a0, double a1, double a2);
    static Biquad peak(double rate, double freq, double octaves, double gainDb);
    static Biquad highpass(double rate, double freq);

    double rate_;
    std::vector<Biquad> stages_;
};

// Width of a band in octaves, from the spacing to its neighbours (eq._band_width).
double micEqBandOctaves(std::size_t index);

} // namespace styxmtr::dsp
