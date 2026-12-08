#include "dsp/wfm.h"

#include <cmath>

#include "dsp/channel.h"

namespace styxmtr::dsp {

std::pair<std::vector<int>, bool> wfmPlanIf(double rateHz, double audioRateHz) {
    for (int k = int(std::ceil(kWfmIfMinHz / audioRateHz)); double(k) * audioRateHz <= kWfmIfMaxHz; ++k) {
        const double ratio = rateHz / (double(k) * audioRateHz);
        const long whole = std::lround(ratio);
        if (whole >= 1 && std::abs(ratio - double(whole)) < 1e-9) {
            std::vector<int> stages = splitFactors(int(whole));
            if (!stages.empty()) {
                return {stages, true};
            }
        }
    }
    return {planStages(rateHz, kWfmIfMinHz), false};
}

DVec wfmAudioTaps(double ifRateHz) {
    const DVec band = lowpass(kWfmAudioCutoffHz, ifRateHz, windowTaps(kWfmAudioTransitionHz, ifRateHz));
    const DVec emphasis = emphasisFallTaps(ifRateHz, kWfmDeemphasisTauS);
    // np.convolve(de-emphasis, lowpass)
    DVec out(emphasis.size() + band.size() - 1, 0.0);
    for (std::size_t i = 0; i < emphasis.size(); ++i) {
        for (std::size_t j = 0; j < band.size(); ++j) {
            out[i + j] += emphasis[i] * band[j];
        }
    }
    return out;
}

namespace {

Decimator ifDecimator(double rateHz, double audioRateHz) {
    return Decimator(rateHz, wfmPlanIf(rateHz, audioRateHz).first, kWfmChannelHalfHz);
}

} // namespace

WfmReceiver::WfmReceiver(double rateHz, double audioRateHz, double peak)
    : audioRate_(audioRateHz), peak_(peak), decimator_(ifDecimator(rateHz, audioRateHz)), ifRate_(decimator_.rateOut()),
      audio_(wfmAudioTaps(ifRate_), int(std::floor(ifRate_ / audioRateHz))) {
    const bool exact = wfmPlanIf(rateHz, audioRateHz).second;
    const double rateAfter = ifRate_ / std::floor(ifRate_ / audioRateHz);
    if (!exact || std::abs(rateAfter - audioRate_) > 1e-6) {
        resampler_ = std::make_unique<FractionalResampler>(rateAfter, audioRate_);
    }
}

void WfmReceiver::reset() {
    decimator_.reset();
    audio_.reset();
    if (resampler_) {
        resampler_->reset();
    }
    last_ = cd(0.0, 0.0);
}

FVec WfmReceiver::operator()(const CVec& iq, CVec* ifOut) {
    if (iq.empty()) {
        return {};
    }
    const CVec channel = decimator_(iq);
    if (ifOut != nullptr) {
        *ifOut = channel;
    }
    if (channel.empty()) {
        return {};
    }
    double power = 0.0;
    CDVec raw(channel.size());
    cd previous = last_;
    for (std::size_t i = 0; i < channel.size(); ++i) {
        const cd current(channel[i].real(), channel[i].imag());
        power += std::norm(current);
        // The rotation per sample is the instantaneous frequency, as in NFM.
        const double rotation = std::arg(current * std::conj(previous));
        raw[i] = cd(rotation * (ifRate_ / (2.0 * kPi)) * (peak_ / kWfmDeviationHz), 0.0);
        previous = current;
    }
    last_ = previous;
    power /= double(channel.size());
    levelDbfs_ = power > 0 ? 10.0 * std::log10(power) : -300.0;
    const CDVec filtered = audio_.process(raw);
    FVec out;
    if (resampler_ && !filtered.empty()) {
        CVec narrow(filtered.size());
        for (std::size_t i = 0; i < filtered.size(); ++i) {
            narrow[i] = cf(static_cast<float>(filtered[i].real()), 0.0f);
        }
        const CVec resampled = (*resampler_)(narrow);
        out.resize(resampled.size());
        for (std::size_t i = 0; i < resampled.size(); ++i) {
            out[i] = resampled[i].real();
        }
        return out;
    }
    out.resize(filtered.size());
    for (std::size_t i = 0; i < filtered.size(); ++i) {
        out[i] = static_cast<float>(filtered[i].real());
    }
    return out;
}

} // namespace styxmtr::dsp
