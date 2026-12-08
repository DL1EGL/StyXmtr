#include "dsp/alc.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "core/numtext.h"

namespace styxmtr::dsp {

namespace {

constexpr double kSilence = 1e-9;

} // namespace

Alc::Alc(double rateHz, double targetDbfs, double lookaheadS, double blockS, double attackS, double hangS,
         double releaseS)
    : rate_(rateHz), target_(std::pow(10.0, targetDbfs / 20.0)) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (targetDbfs > 0.0) {
        throw std::invalid_argument("der Zielpegel " + numtext::general(targetDbfs) +
                                    " dBFS liegt über Vollausschlag. Dort kann keine Regelung mehr etwas halten");
    }
    block_ = std::size_t(std::max(1L, pyRound(blockS * rateHz)));
    lookahead_ = std::size_t(std::max(1L, pyRound(lookaheadS * rateHz / double(block_))));
    const double step = double(block_) / rateHz;
    aAttack_ = std::exp(-step / std::max(attackS, 1e-9));
    aRelease_ = std::exp(-step / std::max(releaseS, 1e-9));
    hangBlocks_ = int(std::max(0L, pyRound(hangS * rateHz / double(block_))));
}

double Alc::readMeter() {
    const double value = peakReduction_;
    peakReduction_ = 0.0;
    return value;
}

void Alc::reset() {
    gainDb_ = kAlcMaxGainDb;
    hold_ = 0;
    rest_.clear();
    waiting_.clear();
    peaks_.clear();
    primed_ = false;
    peakReduction_ = 0.0;
    acted_ = 0;
}

CVec Alc::operator()(const CVec& block) {
    if (block.empty()) {
        return {};
    }
    CVec x;
    x.reserve(rest_.size() + block.size());
    x.insert(x.end(), rest_.begin(), rest_.end());
    x.insert(x.end(), block.begin(), block.end());
    const std::size_t full = x.size() / block_;
    if (full == 0) {
        rest_ = std::move(x);
        return {};
    }
    rest_.assign(x.begin() + std::ptrdiff_t(full * block_), x.end());
    if (!primed_) {
        for (std::size_t i = 0; i < lookahead_; ++i) {
            waiting_.emplace_back(block_, cf(0.0f, 0.0f));
            peaks_.push_back(0.0);
        }
        primed_ = true;
    }
    CVec out;
    out.reserve(full * block_);
    for (std::size_t i = 0; i < full; ++i) {
        const auto first = x.begin() + std::ptrdiff_t(i * block_);
        CVec group(first, first + std::ptrdiff_t(block_));
        float peak = 0.0f;
        for (const cf& v : group) {
            peak = std::max(peak, std::abs(v)); // |z| in float32, like np.abs on complex64
        }
        waiting_.push_back(std::move(group));
        peaks_.push_back(double(peak));
        if (waiting_.size() <= lookahead_) {
            continue;
        }
        CVec piece = std::move(waiting_.front());
        waiting_.pop_front();
        const double own = peaks_.front();
        peaks_.pop_front();
        // The window: this block and the waiting ones; find where the largest peak is.
        double window = own;
        std::size_t untilPeak = 0;
        std::size_t index = 1;
        for (double p : peaks_) {
            if (p > window) {
                window = p;
                untilPeak = index;
            }
            ++index;
        }
        const double before = gainDb_;
        follow(window, untilPeak);
        apply(piece, before, gainDb_, out);
    }
    return out;
}

void Alc::follow(double peak, std::size_t untilPeak) {
    const double wanted = peak <= kSilence ? kAlcMaxGainDb : std::min(20.0 * std::log10(target_ / peak), kAlcMaxGainDb);
    if (wanted < gainDb_) {
        const double soft = wanted + (gainDb_ - wanted) * aAttack_;
        const double straight = gainDb_ + (wanted - gainDb_) / double(std::max<std::size_t>(1, untilPeak));
        gainDb_ = std::min(soft, straight);
        hold_ = hangBlocks_;
        ++acted_;
        peakReduction_ = std::max(peakReduction_, -gainDb_);
    } else if (hold_ > 0) {
        --hold_;
    } else {
        gainDb_ = wanted + (gainDb_ - wanted) * aRelease_;
    }
    gainDb_ = std::min(gainDb_, kAlcMaxGainDb);
}

// Crossfaded over the block in dB. Constant gain: numpy computes complex64 times
// a Python number in float32; with a ramp in double (float64 array).
void Alc::apply(const CVec& piece, double fromDb, double toDb, CVec& out) const {
    if (std::abs(toDb - fromDb) < 1e-9) {
        if (std::abs(toDb) < 1e-9) {
            out.insert(out.end(), piece.begin(), piece.end());
            return;
        }
        const auto g = static_cast<float>(std::pow(10.0, toDb / 20.0));
        for (const cf& v : piece) {
            out.push_back(v * g);
        }
        return;
    }
    const double step = (toDb - fromDb) / double(piece.size());
    for (std::size_t i = 0; i < piece.size(); ++i) {
        const double db = double(i) * step + fromDb; // np.linspace(..., endpoint=False)
        const double g = std::pow(10.0, db / 20.0);
        out.emplace_back(float(double(piece[i].real()) * g), float(double(piece[i].imag()) * g));
    }
}

} // namespace styxmtr::dsp
