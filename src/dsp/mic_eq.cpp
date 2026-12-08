#include "dsp/mic_eq.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace styxmtr::dsp {

double micEqBandOctaves(std::size_t index) {
    const double f0 = kMicEqBands[index];
    const double below = index > 0 ? kMicEqBands[index - 1] : f0 * f0 / kMicEqBands[index + 1];
    const double above = index + 1 < kMicEqBands.size() ? kMicEqBands[index + 1] : f0 * f0 / kMicEqBands[index - 1];
    return std::log2(std::sqrt(above / below));
}

MicEqCurve MicEqCurve::normalised() const {
    MicEqCurve out;
    out.lowCut = int(std::lround(std::clamp(double(lowCut), double(kMicEqLowCutMin), double(kMicEqLowCutMax))));
    for (std::size_t i = 0; i < gains.size(); ++i) {
        const double g = std::isfinite(gains[i]) ? std::clamp(gains[i], -kMicEqGainLimitDb, kMicEqGainLimitDb) : 0.0;
        out.gains[i] = std::round(g * 2.0) / 2.0;
    }
    return out;
}

MicEqualizer::Biquad MicEqualizer::make(double b0, double b1, double b2, double a0, double a1, double a2) {
    return Biquad{b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

MicEqualizer::Biquad MicEqualizer::peak(double rate, double freq, double octaves, double gainDb) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * std::numbers::pi * freq / rate;
    const double alpha = std::sin(w0) * std::sinh(std::log(2.0) / 2.0 * octaves * w0 / std::sin(w0));
    const double c = std::cos(w0);
    return make(1.0 + alpha * a, -2.0 * c, 1.0 - alpha * a, 1.0 + alpha / a, -2.0 * c, 1.0 - alpha / a);
}

MicEqualizer::Biquad MicEqualizer::highpass(double rate, double freq) {
    const double w0 = 2.0 * std::numbers::pi * freq / rate;
    const double alpha = std::sin(w0) / (2.0 * std::sqrt(0.5));
    const double c = std::cos(w0);
    return make((1.0 + c) / 2.0, -(1.0 + c), (1.0 + c) / 2.0, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
}

MicEqualizer::MicEqualizer(const MicEqCurve& curve, double rateHz) : rate_(rateHz) {
    const MicEqCurve c = curve.normalised();
    if (c.lowCut > kMicEqLowCutMin) {
        stages_.push_back(highpass(rate_, c.lowCut));
    }
    for (std::size_t i = 0; i < kMicEqBands.size(); ++i) {
        if (c.gains[i] != 0.0 && kMicEqBands[i] < rate_ / 2.0) {
            stages_.push_back(peak(rate_, kMicEqBands[i], micEqBandOctaves(i), c.gains[i]));
        }
    }
}

void MicEqualizer::process(FVec& samples) {
    if (stages_.empty()) {
        return;
    }
    for (float& sample : samples) {
        double x = sample;
        for (Biquad& s : stages_) {
            const double y = s.b0 * x + s.z1;
            s.z1 = s.b1 * x - s.a1 * y + s.z2;
            s.z2 = s.b2 * x - s.a2 * y;
            x = y;
        }
        sample = float(std::clamp(x, -1.0, 1.0));
    }
}

double MicEqualizer::responseDb(double freqHz) const {
    const std::complex<double> z1 = std::polar(1.0, -2.0 * std::numbers::pi * freqHz / rate_);
    const std::complex<double> z2 = z1 * z1;
    double total = 0.0;
    for (const Biquad& s : stages_) {
        const std::complex<double> num = s.b0 + s.b1 * z1 + s.b2 * z2;
        const std::complex<double> den = 1.0 + s.a1 * z1 + s.a2 * z2;
        total += 20.0 * std::log10(std::abs(num / den));
    }
    return total;
}

} // namespace styxmtr::dsp
