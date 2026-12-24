// A radio path on the computer, for measuring and testing the own data mode: frequency
// offset, drift, clock error, phase noise and white noise. The same on every system.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>

#include "dsp/types.h"

namespace styxmtr::datalinkchannel {

struct Path {
    double snrDb = 100.0; // in 3 kHz, against the signal while it is there
    double offsetHz = 0.0;
    double driftHzS = 0.0;
    double clockPpm = 0.0;
    double linewidthHz = 0.0; // phase noise like that of a free-running oscillator
    std::uint32_t seed = 1;
};

// Box-Muller, so that every standard library gives the same noise.
class Noise {
public:
    explicit Noise(std::uint32_t seed) : rng_(seed) {}
    double operator()() {
        const double a = (double(rng_()) + 0.5) / 4294967296.0;
        const double b = (double(rng_()) + 0.5) / 4294967296.0;
        return std::sqrt(-2.0 * std::log(a)) * std::cos(2.0 * dsp::kPi * b);
    }

private:
    std::mt19937 rng_;
};

inline dsp::FVec pass(const dsp::FVec& audio, double rateHz, const Path& path) {
    using dsp::cd;
    const std::size_t n = audio.size();
    dsp::CDVec x(n);
    double power = 0.0;
    std::size_t active = 0;
    for (std::size_t i = 0; i < n; ++i) {
        x[i] = double(audio[i]);
        if (audio[i] != 0.0F) {
            power += std::norm(x[i]);
            ++active;
        }
    }
    // Only the positive frequencies, so that turning shifts them.
    dsp::CDVec spectrum = dsp::fft(x, n);
    for (std::size_t i = 1; i < n; ++i) {
        spectrum[i] *= i < (n + 1) / 2 ? 2.0 : 0.0;
    }
    x = dsp::ifft(spectrum);
    Noise noise(path.seed);
    const double sigma = std::sqrt(power / double(active ? active : 1) / std::pow(10.0, path.snrDb / 10.0) *
                                   (rateHz / 2.0) / 3'000.0);
    const double wander = std::sqrt(2.0 * dsp::kPi * path.linewidthHz / rateHz);
    double phase = 0.0;
    dsp::FVec out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double at = double(i) * (1.0 + path.clockPpm * 1e-6);
        const auto whole = std::ptrdiff_t(std::floor(at));
        cd v;
        if (path.clockPpm == 0.0) {
            v = x[i];
        } else {
            for (std::ptrdiff_t k = whole - 7; k <= whole + 8; ++k) {
                if (k >= 0 && k < std::ptrdiff_t(n)) {
                    const double d = at - double(k);
                    const double sinc = std::abs(d) < 1e-9 ? 1.0 : std::sin(dsp::kPi * d) / (dsp::kPi * d);
                    v += x[std::size_t(k)] * sinc * std::pow(std::cos(dsp::kPi * d / 18.0), 2.0);
                }
            }
        }
        const double t = double(i) / rateHz;
        phase += wander > 0.0 ? wander * noise() : 0.0;
        const double angle = 2.0 * dsp::kPi * (path.offsetHz + 0.5 * path.driftHzS * t) * t + phase;
        out[i] = float((v * std::polar(1.0, angle)).real() + sigma * noise());
    }
    return out;
}

} // namespace styxmtr::datalinkchannel
