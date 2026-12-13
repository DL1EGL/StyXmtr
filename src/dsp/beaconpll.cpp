#include "dsp/beaconpll.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <tuple>

#include "core/numtext.h"
#include "dsp/npy.h"

namespace styxmtr::dsp {

std::pair<double, double> pllLoopGains(double bandwidthHz, double rateHz, double damping) {
    const double omegaN = 2.0 * bandwidthHz / (damping + 1.0 / (4.0 * damping));
    const double step = omegaN / rateHz;
    return {2.0 * damping * step, step * step};
}

BeaconPll::BeaconPll(double rateHz, int power, double bandwidthHz, double inputPerSample, double delayIn)
    : rate_(rateHz), power_(power), bandwidth_(bandwidthHz), inputPerSample_(inputPerSample), delayIn_(delayIn) {
    if (power != 1 && power != 2) {
        throw std::invalid_argument("Potenz " + std::to_string(power) +
                                    ": die Schleife kann Träger und BPSK, mehr nicht");
    }
    if (bandwidthHz <= 0 || bandwidthHz >= rateHz / 8.0) {
        throw std::invalid_argument("Bandbreite " + numtext::general(bandwidthHz) + " Hz passt nicht zur Rate " +
                                    numtext::fixed(rateHz, 0) + " Hz");
    }
    std::tie(kp_, ki_) = pllLoopGains(bandwidth_, rate_);
    alpha_ = 1.0 / std::max(1.0, kPllQualitySeconds * rate_);
    reset();
}

void BeaconPll::reset() {
    running_ = false;
    locked_ = false;
    quality_ = 0.0;
    phase_ = 0.0;
    omega_ = 0.0;
    tuned_.reset();
    samples_ = 0;
    emitCount_ = 0;
    emitPhase_ = 0.0;
    emitPos_ = 0.0;
    disagree_ = 0;
    track_.clear();
}

void BeaconPll::start() {
    reset();
    running_ = true;
}

std::optional<double> BeaconPll::offsetHz() const {
    if (!locked_ || track_.empty()) {
        return std::nullopt;
    }
    return track_.back().second;
}

void BeaconPll::feed(const CVec& narrow, double firstPos, double tunedOffsetHz) {
    if (!running_ || narrow.empty()) {
        return;
    }
    const double tuned = tunedOffsetHz;
    if (tuned_ && tuned != *tuned_) {
        // The beacon jumps in the narrow stream by exactly the difference; apply it in advance.
        omega_ += 2.0 * kPi * power_ * (tuned - *tuned_) / rate_;
    }
    tuned_ = tuned;
    if (samples_ == 0) {
        emitPos_ = firstPos - delayIn_;
        emitPhase_ = phase_;
    }
    double phase = phase_;
    double omega = omega_;
    double quality = quality_;
    int count = emitCount_;
    const double per = inputPerSample_;
    const double scale = rate_ / (2.0 * kPi * power_);
    std::vector<std::pair<double, double>> emitted;
    for (const cf& value : narrow) {
        cd y(value.real(), value.imag());
        if (power_ == 2) {
            y = y * y;
        }
        double betrag = std::hypot(y.real(), y.imag());
        if (betrag == 0.0) {
            betrag = 1.0;
        }
        y = npy::divide(y, betrag);
        const double a = y.real();
        const double b = y.imag();
        const double c = std::cos(phase);
        const double s = std::sin(phase);
        const double iPart = a * c + b * s;
        const double qPart = b * c - a * s;
        const double err = std::atan2(qPart, iPart);
        quality += alpha_ * (iPart - quality);
        omega += ki_ * err;
        phase += omega + kp_ * err;
        ++count;
        if (count == kPllEmitEvery) {
            // Mean frequency over the track point, from the phase increment.
            const double freq = (phase - emitPhase_) * scale / kPllEmitEvery;
            const double center = emitPos_ + (kPllEmitEvery / 2.0) * per;
            emitted.emplace_back(center, tuned - freq);
            emitPos_ += kPllEmitEvery * per;
            // Keep the phase small without distorting the increment.
            const double wrap = 2.0 * kPi * std::floor(phase / (2.0 * kPi));
            phase -= wrap;
            emitPhase_ = phase;
            count = 0;
        }
    }
    phase_ = phase;
    omega_ = omega;
    quality_ = quality;
    emitCount_ = count;
    samples_ += std::int64_t(narrow.size());

    const bool settled = double(samples_) >= kPllQualitySeconds * rate_;
    if (!locked_ && settled && quality >= kPllLockOn) {
        locked_ = true;
    } else if (locked_ && quality < kPllLockOff) {
        locked_ = false;
        track_.clear();
    }
    if (locked_) {
        for (const auto& point : emitted) {
            track_.push_back(point);
            while (track_.size() > kPllTrackLen) {
                track_.pop_front();
            }
        }
    }
}

bool BeaconPll::check(double center, double halfWidth, double measuredHz) {
    if (!locked_) {
        return true;
    }
    const double lo = center - halfWidth;
    const double hi = center + halfWidth;
    std::vector<double> values;
    for (const auto& [p, v] : track_) {
        if (lo <= p && p <= hi) {
            values.push_back(v);
        }
    }
    if (values.size() < 4) {
        return true;
    }
    const double mean = npy::mean(values);
    double sumSq = 0.0;
    for (double v : values) {
        sumSq += (v - mean) * (v - mean);
    }
    const double spread = std::sqrt(sumSq / double(values.size()));
    const double tolerance = std::min(kPllAgreeHz + kPllAgreeSpread * spread, kPllAgreeMaxHz);
    if (std::abs(mean - measuredHz) <= tolerance) {
        disagree_ = 0;
        return true;
    }
    ++disagree_;
    if (disagree_ < kPllDisagreeLimit) {
        return true;
    }
    ++restarts_;
    start();
    return false;
}

} // namespace styxmtr::dsp
