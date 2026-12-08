// Wideband FM (WFM): listening to FM broadcast, in mono. Port of
// plutotrx/dsp/wfm.py (the Python predecessor in the AdalmPluto project).
//
// The narrow chain cuts down to 48 kHz right after the NCO. An FM broadcast
// station is about 200 kHz wide, so WFM has its own branch:
//
//     NCO -> decimation to an IF of 240 to 480 kHz (channel filter +-100 kHz)
//         -> instantaneous frequency -> de-emphasis 50 us and lowpass 15 kHz
//         -> decimation to 48 kHz (with a fractional-rate step where needed)
#pragma once

#include <memory>
#include <utility>
#include <vector>

#include "dsp/filters.h"
#include "dsp/resample.h"

namespace styxmtr::dsp {

inline constexpr double kWfmDeviationHz = 75'000.0;
inline constexpr double kWfmChannelHalfHz = 100'000.0;
inline constexpr double kWfmIfMinHz = 240'000.0;
inline constexpr double kWfmIfMaxHz = 480'000.0;
inline constexpr double kWfmDeemphasisTauS = 50e-6;
inline constexpr double kWfmAudioCutoffHz = 16'000.0;
inline constexpr double kWfmAudioTransitionHz = 6'000.0;

// The stages down to the IF, and whether the IF is an integer multiple of the audio rate.
std::pair<std::vector<int>, bool> wfmPlanIf(double rateHz, double audioRateHz = kAudioRateHz);

// One kernel after the demodulator: de-emphasis 50 us and lowpass 15 kHz.
DVec wfmAudioTaps(double ifRateHz);

class WfmReceiver {
public:
    // peak: the level that full deviation produces (target level of the level control).
    WfmReceiver(double rateHz, double audioRateHz, double peak);
    // I/Q shifted to 0 Hz by the NCO, at the device rate -> audio at 48 kHz.
    // ifOut: optionally the IF after the decimator (rate ifRateHz(), channel
    // +-kWfmChannelHalfHz), for the detail view.
    FVec operator()(const CVec& iq, CVec* ifOut = nullptr);
    void reset();
    double ifRateHz() const { return ifRate_; }
    // Level of the channel before the demodulator, in dBFS.
    double levelDbfs() const { return levelDbfs_; }

private:
    double audioRate_;
    double peak_;
    Decimator decimator_;
    double ifRate_;
    Fir audio_;
    std::unique_ptr<FractionalResampler> resampler_;
    cd last_{0.0, 0.0};
    double levelDbfs_ = -300.0;
};

} // namespace styxmtr::dsp
