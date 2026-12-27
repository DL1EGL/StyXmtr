#include "dsp/compressor.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "dsp/npy.h"

namespace styxmtr::dsp {

CompSetting compSetting(int level, double headroomDb) {
    if (level < 0 || level > 10) {
        throw std::invalid_argument("COMP-Stufe " + std::to_string(level) + " liegt ausserhalb von 0 bis 10");
    }
    if (level == 0) {
        return {};
    }
    const double part = (level - 1) / 9.0;
    const double threshold = -6.0 + part * (-30.0 - -6.0);
    const double ratio = 2.0 + part * (6.0 - 2.0);
    const double makeup = (-threshold) * (1.0 - 1.0 / ratio) - headroomDb;
    return {level, threshold, ratio, makeup};
}

double crestFactorDb(const FVec& x) {
    if (x.empty()) {
        return 0.0;
    }
    DVec squares(x.size());
    double peak = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double v = x[i];
        squares[i] = v * v;
        peak = std::max(peak, double(std::abs(x[i])));
    }
    const double rms = std::sqrt(npy::pairwiseSum(squares.data(), squares.size()) / double(squares.size()));
    if (rms <= 0.0 || peak <= 0.0) {
        return 0.0;
    }
    return 20.0 * std::log10(peak / rms);
}

Compressor::Compressor(double rateHz, int level, double blockS, double kneeDb, double attackS, double releaseFastS,
                       double releaseSlowS)
    : rate_(rateHz), knee_(kneeDb) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (kneeDb < 0) {
        throw std::invalid_argument("der Knick darf nicht negativ sein");
    }
    block_ = std::size_t(std::max(1L, pyRound(blockS * rateHz)));
    const double step = double(block_) / rateHz;
    aAttack_ = std::exp(-step / std::max(attackS, 1e-9));
    aFast_ = std::exp(-step / std::max(releaseFastS, 1e-9));
    aSlow_ = std::exp(-step / std::max(releaseSlowS, 1e-9));
    setLevel(level);
}

double Compressor::readMeter() {
    const double value = grPeak_;
    grPeak_ = 0.0;
    return value;
}

void Compressor::reset() {
    rest_.clear();
    grFast_ = grSlow_ = gr_ = grPeak_ = 0.0;
}

double Compressor::reductionDb(double levelDbfs) const {
    const CompSetting& s = setting_;
    if (!s.active()) {
        return 0.0;
    }
    const double factor = 1.0 - 1.0 / s.ratio;
    const double over = levelDbfs - s.thresholdDbfs;
    if (knee_ <= 0.0) {
        return over > 0.0 ? factor * over : 0.0;
    }
    const double half = knee_ / 2.0;
    if (over <= -half) {
        return 0.0;
    }
    if (over >= half) {
        return factor * over;
    }
    return factor * (over + half) * (over + half) / (2.0 * knee_);
}

FVec Compressor::operator()(const FVec& audio) {
    if (audio.empty()) {
        return {};
    }
    FVec x;
    x.reserve(rest_.size() + audio.size());
    x.insert(x.end(), rest_.begin(), rest_.end());
    x.insert(x.end(), audio.begin(), audio.end());
    const std::size_t full = x.size() / block_;
    if (full == 0) {
        rest_ = std::move(x);
        return {};
    }
    rest_.assign(x.begin() + std::ptrdiff_t(full * block_), x.end());
    const std::size_t n = full * block_;
    if (!setting_.active()) {
        gr_ = 0.0;
        return FVec(x.begin(), x.begin() + std::ptrdiff_t(n));
    }
    DVec curve(full + 1);
    curve[0] = gr_;
    DVec squares(block_);
    for (std::size_t i = 0; i < full; ++i) {
        for (std::size_t k = 0; k < block_; ++k) {
            const double v = x[i * block_ + k];
            squares[k] = v * v;
        }
        const double rms = std::sqrt(npy::pairwiseSum(squares.data(), block_) / double(block_));
        const double levelDb = 20.0 * std::log10(std::max(rms, 1e-9));
        const double target = reductionDb(levelDb);
        if (target > grFast_) {
            grFast_ = target + (grFast_ - target) * aAttack_;
        } else {
            grFast_ = target + (grFast_ - target) * aFast_;
        }
        grSlow_ = target + (grSlow_ - target) * aSlow_;
        gr_ = std::max(grFast_, grSlow_);
        grPeak_ = std::max(grPeak_, gr_);
        curve[i + 1] = gr_;
    }
    const double makeup = setting_.makeupDb;
    FVec out(n);
    for (std::size_t i = 0; i < full; ++i) {
        const double from = curve[i];
        const double to = curve[i + 1];
        // Linear in dB is a constant factor from sample to sample: two powers per
        // block instead of one per sample.
        double gain = std::pow(10.0, (makeup - from) / 20.0);
        const double ratio = std::pow(10.0, (from - to) / double(block_) / 20.0);
        for (std::size_t k = 0; k < block_; ++k) {
            out[i * block_ + k] = float(double(x[i * block_ + k]) * gain);
            gain *= ratio;
        }
    }
    return out;
}

} // namespace styxmtr::dsp
