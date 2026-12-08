// Receive volume (AF gain), applied after the tap for recording: the chain
// delivers the received audio without volume, and the UI's audio output (and the
// hand-over to LogRunner guests) applies it afterwards. This way Record captures
// the signal as it is received.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

#include "dsp/limiter.h"
#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kAfGainMax = 200.0; // percent
inline constexpr double kAfBoostDb = 12.0;  // at 200 %

// 0-100 %: quadratic up to 1.0; above that linear in dB up to +12 dB.
inline double volumeFactor(double percent) {
    const double p = std::clamp(percent, 0.0, kAfGainMax);
    if (p <= 100.0) {
        const double share = p / 100.0;
        return share * share;
    }
    const double db = kAfBoostDb * (p - 100.0) / (kAfGainMax - 100.0);
    return std::pow(10.0, db / 20.0);
}

// Applies the factor: changes ramp over one block (no clicks); above 1.0 the
// limiter clips softly, as it does in the chain.
// setFactor may be called from a different thread than operator().
class VolumeStage {
public:
    explicit VolumeStage(double limitDbfs = kDefaultLimitDbfs) : limiter_(limitDbfs) {}

    void setFactor(double factor) { wanted_ = std::clamp(factor, 0.0, std::pow(10.0, kAfBoostDb / 20.0)); }
    double factor() const { return wanted_; }

    FVec operator()(const FVec& audio) {
        const double goal = wanted_;
        if (audio.empty() || (goal == 1.0 && gain_ == 1.0)) {
            return audio;
        }
        FVec out(audio.size());
        const double step = (goal - gain_) / double(audio.size());
        for (std::size_t i = 0; i < audio.size(); ++i) {
            out[i] = float(double(audio[i]) * (gain_ + step * double(i + 1)));
        }
        const bool loud = std::max(gain_, goal) > 1.0;
        gain_ = goal;
        return loud ? limiter_(out) : out;
    }

private:
    std::atomic<double> wanted_{1.0};
    double gain_ = 1.0; // only in the thread of operator()
    Limiter limiter_;
};

} // namespace styxmtr::dsp
