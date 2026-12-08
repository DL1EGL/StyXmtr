#include "dsp/finebeacon.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

#include "dsp/npy.h"

namespace styxmtr::dsp {

namespace {

constexpr std::size_t kAppliedMax = 512;

// np.interp: outside the range the edge values, on a sample point its value,
// linear in between (like arr_interp in numpy).
using npy::interp;

// x % m like numpy (result has the sign of m).
// np.mod: like npy::pyMod, but a zero result gets the sign of m.
double npMod(double x, double m) {
    double r = std::fmod(x, m);
    if (r != 0.0) {
        if ((m < 0) != (r < 0)) {
            r += m;
        }
    } else {
        r = std::copysign(0.0, m);
    }
    return r;
}

} // namespace

double fineDelayFor(double measureSeconds) {
    return 1.5 * measureSeconds + kFineDelayMarginS;
}

FineBeaconCorrector::FineBeaconCorrector(double audioRateHz, double inputRateHz, double delayS, double ifPerOffset,
                                         double lagIn)
    : audioRate_(audioRateHz), inputPerAudio_(inputRateHz / audioRateHz), delayS_(delayS), ifPerOffset_(ifPerOffset),
      lagIn_(lagIn), n_(std::size_t(std::max(1L, pyRound(delayS * audioRateHz)))) {
    reset();
}

void FineBeaconCorrector::reset() {
    buf_.assign(n_, cf(0.0f, 0.0f));
    pos_.assign(n_, std::numeric_limits<double>::quiet_NaN());
    applied_.clear();
    phase_ = 0.0;
    base_.reset();
    count_ = 0;
    nextIndex_.reset();
}

CVec FineBeaconCorrector::operator()(const CVec& z, std::int64_t index, std::int64_t sizeIn, double appliedOffsetHz,
                                     const std::vector<std::pair<double, double>>& track) {
    const std::size_t n = z.size();
    if (!nextIndex_ || index != *nextIndex_) {
        // First block or a gap in the stream: re-anchor to the position.
        base_ = double(index);
        count_ = 0;
    }
    nextIndex_ = index + sizeIn;
    if (n == 0) {
        return z;
    }
    const double base = base_ ? *base_ : double(index);
    std::vector<double> pos(n);
    for (std::size_t i = 0; i < n; ++i) {
        pos[i] = (base - lagIn_) + double(count_ + std::int64_t(i)) * inputPerAudio_;
    }
    count_ += std::int64_t(n);
    applied_.emplace_back(pos[0], appliedOffsetHz);
    while (applied_.size() > kAppliedMax) {
        applied_.pop_front();
    }

    buf_.insert(buf_.end(), z.begin(), z.end());
    pos_.insert(pos_.end(), pos.begin(), pos.end());
    const CVec out(buf_.begin(), buf_.begin() + std::ptrdiff_t(n));
    const std::vector<double> outPos(pos_.begin(), pos_.begin() + std::ptrdiff_t(n));
    buf_.erase(buf_.begin(), buf_.begin() + std::ptrdiff_t(n));
    pos_.erase(pos_.begin(), pos_.begin() + std::ptrdiff_t(n));

    std::vector<double> delta(n, 0.0);
    const bool anyKnown = std::any_of(outPos.begin(), outPos.end(), [](double p) { return !std::isnan(p); });
    if (!track.empty() && anyKnown) {
        std::vector<std::size_t> order(track.size());
        std::iota(order.begin(), order.end(), std::size_t(0));
        std::stable_sort(order.begin(), order.end(),
                         [&](std::size_t a, std::size_t b) { return track[a].first < track[b].first; });
        std::vector<double> centers(track.size());
        std::vector<double> raw(track.size());
        for (std::size_t k = 0; k < order.size(); ++k) {
            centers[k] = track[order[k]].first;
            raw[k] = track[order[k]].second;
        }
        std::vector<double> starts;
        std::vector<double> values;
        for (const auto& [s, v] : applied_) {
            starts.push_back(s);
            values.push_back(v);
        }
        for (std::size_t i = 0; i < n; ++i) {
            if (std::isnan(outPos[i])) {
                continue;
            }
            const double here = interp(outPos[i], centers, raw);
            // searchsorted(starts, p, "right") - 1, clamped at 0 from below
            const auto right = std::upper_bound(starts.begin(), starts.end(), outPos[i]) - starts.begin();
            const std::size_t slot = right > 0 ? std::size_t(right - 1) : 0;
            delta[i] = ifPerOffset_ * (here - values[slot]);
        }
    }
    CVec result(n);
    double cumulative = 0.0;
    double phase = phase_;
    for (std::size_t i = 0; i < n; ++i) {
        cumulative += delta[i];
        phase = phase_ + 2.0 * kPi * cumulative / audioRate_;
        const cd rotated = cd(out[i].real(), out[i].imag()) * cd(std::cos(-phase), std::sin(-phase));
        result[i] = cf(static_cast<float>(rotated.real()), static_cast<float>(rotated.imag()));
    }
    phase_ = npMod(phase, 2.0 * kPi);
    return result;
}

} // namespace styxmtr::dsp
