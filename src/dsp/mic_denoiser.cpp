#include "dsp/mic_denoiser.h"

#include <algorithm>
#include <cmath>

namespace styxmtr::dsp::mic_nr {

MicDenoiser::MicDenoiser(const std::vector<char>& model) : net_(model) {
    window_.resize(kFft);
    for (std::size_t i = 0; i < kFft; ++i) {
        window_[i] = std::sqrt(0.5 * (1.0 - std::cos(2.0 * kPi * double(i) / double(kFft))));
    }
    reset();
}

void MicDenoiser::reset() {
    net_.reset();
    frame_.assign(kFft, 0.0);
    overlap_.assign(kFft, 0.0);
    pending_.clear();
    ready_.assign(kHop, 0.0f); // one step of reserve, see kDelaySamples
    skipped_.clear();
    paused_ = false;
}

void MicDenoiser::step() {
    // Shift the window on and append the new step.
    std::copy(frame_.begin() + kHop, frame_.end(), frame_.begin());
    for (std::size_t i = 0; i < kHop; ++i) {
        frame_[kFft - kHop + i] = double(pending_[i]);
    }
    pending_.erase(pending_.begin(), pending_.begin() + std::ptrdiff_t(kHop));

    DVec windowed(kFft);
    for (std::size_t i = 0; i < kFft; ++i) {
        windowed[i] = frame_[i] * window_[i];
    }
    const CDVec spec = rfft(windowed);
    FVec mix(kBins * 2); // real, imaginary per bin
    for (std::size_t k = 0; k < kBins; ++k) {
        mix[2 * k] = float(spec[k].real());
        mix[2 * k + 1] = float(spec[k].imag());
    }
    net_.step(mix.data(), mix.data());

    CDVec clean(kBins);
    for (std::size_t k = 0; k < kBins; ++k) {
        clean[k] = cd(mix[2 * k], mix[2 * k + 1]);
    }
    const DVec frame = irfft(clean, kFft);
    std::copy(overlap_.begin() + kHop, overlap_.end(), overlap_.begin());
    std::fill(overlap_.end() - std::ptrdiff_t(kHop), overlap_.end(), 0.0);
    for (std::size_t i = 0; i < kFft; ++i) {
        overlap_[i] += frame[i] * window_[i];
    }
    for (std::size_t i = 0; i < kHop; ++i) {
        ready_.push_back(float(std::clamp(overlap_[i], -1.0, 1.0)));
    }
}

void MicDenoiser::skip(const FVec& audio) {
    if (!paused_) {
        // What process() was given last, at least kDelaySamples.
        skipped_.clear();
        for (const double v : frame_) {
            skipped_.push_back(float(v));
        }
        skipped_.insert(skipped_.end(), pending_.begin(), pending_.end());
    }
    paused_ = true;
    skipped_.insert(skipped_.end(), audio.begin(), audio.end());
    if (skipped_.size() > kWarmUpSamples) {
        skipped_.erase(skipped_.begin(), skipped_.end() - std::ptrdiff_t(kWarmUpSamples));
    }
}

void MicDenoiser::skipDelayed(FVec& audio) {
    skip(audio);
    const std::size_t end = skipped_.size() - std::min(skipped_.size(), kDelaySamples);
    const std::size_t n = std::min(audio.size(), end);
    std::fill(audio.begin(), audio.end() - std::ptrdiff_t(n), 0.0f);
    std::copy(skipped_.begin() + std::ptrdiff_t(end - n), skipped_.begin() + std::ptrdiff_t(end),
              audio.end() - std::ptrdiff_t(n));
}

void MicDenoiser::process(FVec& audio) {
    if (paused_) {
        // Fresh, so that nothing from before the pause comes out, then the history.
        FVec history = std::move(skipped_);
        reset();
        process(history);
    }
    pending_.insert(pending_.end(), audio.begin(), audio.end());
    while (pending_.size() >= kHop) {
        step();
    }
    // The reserve is always enough: after n samples at least n - 255 have been
    // computed, plus the 256 from the start.
    const std::size_t n = std::min(audio.size(), ready_.size());
    std::copy(ready_.begin(), ready_.begin() + std::ptrdiff_t(n), audio.begin());
    std::fill(audio.begin() + std::ptrdiff_t(n), audio.end(), 0.0f);
    ready_.erase(ready_.begin(), ready_.begin() + std::ptrdiff_t(n));
}

} // namespace styxmtr::dsp::mic_nr
