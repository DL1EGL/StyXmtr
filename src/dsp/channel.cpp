#include "core/numtext.h"
#include "dsp/channel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <stdexcept>

#include "base/log.h"

namespace styxmtr::dsp {

namespace {

constexpr double kMinBandwidthHz = 100.0;
constexpr double kMaxBandwidthHz = 3500.0;
constexpr double kMinDsbBandwidthHz = 2000.0;
constexpr double kMaxDsbBandwidthHz = 20000.0;
constexpr double kLowestEdgeHz = 20.0;
constexpr double kSilence = 1e-9;
// Held noise (Agc::setHoldNoise): what rises by less counts as the noise itself drifting,
// and the held value follows slowly, per partial window of 0.375 s.
constexpr double kNoiseDriftDb = 3.0;
constexpr double kNoiseRiseDb = 0.1;

std::size_t channelNfft(std::size_t taps) {
    return nextPow2(std::max<std::size_t>(2 * taps, 1024));
}

// np.linspace(a, b, n, endpoint=False)[i]
double ramp(double a, double b, std::size_t n, std::size_t i) {
    return a + (b - a) * double(i) / double(n);
}

} // namespace

std::pair<double, double> FilterPreset::passband(double pitchHz, std::optional<double> bandwidth) const {
    const double given = bandwidth.value_or(0.0);
    if (isCw()) {
        const double width = given != 0.0 ? given : bandwidthHz.value_or(0.0);
        return {pitchHz - width / 2.0, pitchHz + width / 2.0};
    }
    if (twoSided) {
        const double half = (given != 0.0 ? given : 2.0 * highHz.value_or(0.0)) / 2.0;
        return {-half, half};
    }
    const double low = lowHz.value_or(0.0);
    const double width = given != 0.0 ? given : highHz.value_or(0.0) - low;
    return {low, low + width};
}

const std::vector<FilterPreset>& filterPresets() {
    static const std::vector<FilterPreset> presets = {
        {"ssb_weit", 100.0, 80.0, 100.0, 3600.0, std::nullopt, false},
        {"ssb_breit", 100.0, 80.0, 100.0, 3000.0, std::nullopt, false},
        {"ssb_standard", 100.0, 80.0, 200.0, 2600.0, std::nullopt, false},
        {"ssb_eng", 100.0, 80.0, 300.0, 2100.0, std::nullopt, false},
        {"cw_500", 100.0, 60.0, std::nullopt, std::nullopt, 500.0, false},
        {"cw_250", 60.0, 60.0, std::nullopt, std::nullopt, 250.0, false},
        {"cw_100", 40.0, 60.0, std::nullopt, std::nullopt, 100.0, false},
        {"am_breit", 1000.0, 70.0, std::nullopt, 4500.0, std::nullopt, true},
        {"am_standard", 1000.0, 70.0, std::nullopt, 3000.0, std::nullopt, true},
        {"am_eng", 500.0, 70.0, std::nullopt, 1500.0, std::nullopt, true},
        {"fm_breit", 2000.0, 70.0, std::nullopt, 7500.0, std::nullopt, true},
        {"fm_standard", 2000.0, 70.0, std::nullopt, 5000.0, std::nullopt, true},
        {"fm_eng", 1000.0, 70.0, std::nullopt, 3500.0, std::nullopt, true},
    };
    return presets;
}

const FilterPreset& filterPreset(const std::string& name) {
    for (const FilterPreset& preset : filterPresets()) {
        if (preset.name == name) {
            return preset;
        }
    }
    throw std::invalid_argument("unbekanntes Preset '" + name + "'");
}

double noiseBandwidth(const CDVec& taps, double rateHz, std::size_t nfft) {
    const CDVec spectrum = fft(taps, nfft);
    double peak = 0.0;
    double total = 0.0;
    for (const cd& v : spectrum) {
        const double p = std::norm(v);
        total += p;
        peak = std::max(peak, p);
    }
    return peak <= 0.0 ? 0.0 : total / peak * (rateHz / double(nfft));
}

// -- Channel filter --------------------------------------------------------------

ChannelFilter::ChannelFilter(double rateHz, const std::string& preset, double pitchHz, const std::string& sideband,
                             std::optional<double> bandwidthHz, double fadeS, bool alignDelay)
    : rate_(rateHz), pitch_(pitchHz), alignDelay_(alignDelay),
      fadeSamples_(std::max(1, static_cast<int>(pyRound(fadeS * rateHz)))), preset_(&filterPreset("ssb_standard")) {
    setSideband(sideband);
    referenceTaps_ = 0;
    for (const FilterPreset& p : filterPresets()) {
        referenceTaps_ = std::max(referenceTaps_,
                                  kaiserTaps(std::min(p.transitionHz, kMinBandwidthHz / 2.0), rate_, p.attenuationDb));
    }
    setPreset(preset, bandwidthHz);
}

void ChannelFilter::setSideband(const std::string& sideband) {
    if (sideband != "USB" && sideband != "LSB" && sideband != "DSB") {
        throw std::invalid_argument("Seitenband muss USB, LSB oder DSB sein");
    }
    if (sideband == sideband_) {
        return;
    }
    sideband_ = sideband;
    if (fir_) {
        design();
    }
}

void ChannelFilter::setPreset(const std::string& preset, std::optional<double> bandwidthHz) {
    preset_ = &filterPreset(preset);
    bandwidth_.reset();
    if (bandwidthHz && *bandwidthHz != 0.0) {
        setBandwidth(*bandwidthHz);
        return;
    }
    design();
}

void ChannelFilter::setBandwidth(double hz) {
    const bool dsb = preset_->twoSided;
    const double low = dsb ? kMinDsbBandwidthHz : kMinBandwidthHz;
    const double high = dsb ? kMaxDsbBandwidthHz : kMaxBandwidthHz;
    if (!(low <= hz && hz <= high)) {
        throw std::invalid_argument("Bandbreite " + numtext::fixed(hz, 0) + " Hz liegt ausserhalb von " +
                                    numtext::fixed(low, 0) + " bis " + numtext::fixed(high, 0) + " Hz (" +
                                    preset_->name + ")");
    }
    bandwidth_ = hz;
    design();
}

CDVec ChannelFilter::kernel(double middle, double width, int taps, double beta) const {
    const double low = middle - width / 2.0;
    const double high = middle + width / 2.0;
    if (sideband_ == "USB" || preset_->twoSided) {
        return bandpassComplex(low, high, rate_, taps, "kaiser", beta);
    }
    return bandpassComplex(-high, -low, rate_, taps, "kaiser", beta);
}

void ChannelFilter::design() {
    auto [low, high] = preset_->passband(pitch_, bandwidth_);
    if (low < kLowestEdgeHz && !preset_->twoSided) {
        high += kLowestEdgeHz - low;
        low = kLowestEdgeHz;
    }
    const double width = high - low;
    const double flank = std::min(preset_->transitionHz, width / 2.0);
    const int taps = kaiserTaps(flank, rate_, preset_->attenuationDb);
    const double beta = kaiserBeta(preset_->attenuationDb);
    const double middle = (low + high) / 2.0;
    double designWidth = width;
    CDVec k = kernel(middle, designWidth, taps, beta);
    for (int i = 0; i < 3; ++i) {
        const double measured = noiseBandwidth(k, rate_);
        if (measured <= 0 || std::abs(width / measured - 1.0) < 0.002) {
            break;
        }
        designWidth *= width / measured;
        k = kernel(middle, designWidth, taps, beta);
    }
    noiseBandwidth_ = noiseBandwidth(k, rate_);
    if (alignDelay_ && referenceTaps_ > static_cast<int>(k.size())) {
        const std::size_t missing = static_cast<std::size_t>(referenceTaps_) - k.size();
        CDVec padded(missing / 2, cd(0.0, 0.0));
        padded.insert(padded.end(), k.begin(), k.end());
        padded.resize(padded.size() + (missing - missing / 2), cd(0.0, 0.0));
        k.swap(padded);
    }
    auto fresh = std::make_unique<Fir>(k, 1, channelNfft(k.size()));
    if (fir_) {
        old_ = std::move(fir_);
        fadeRest_ = fadeSamples_;
    }
    fir_ = std::move(fresh);
    passband_ = {low, high};
    log::info(log::kRig, "Kanalfilter " + preset_->name + " " + sideband_ + ": " + numtext::fixed(low, 0) + ".." +
                             numtext::fixed(high, 0) + " Hz (Rauschbandbreite " + numtext::fixed(noiseBandwidth_, 1) +
                             " Hz), Flanke " + numtext::fixed(flank, 0) + " Hz, " +
                             numtext::fixed(preset_->attenuationDb, 0) + " dB, " + std::to_string(taps) +
                             " Koeffizienten (" + std::to_string(fir_->size()) + " mit Ausgleich)");
}

double ChannelFilter::groupDelayS() const {
    return fir_ ? (double(fir_->size()) - 1.0) / 2.0 / rate_ : 0.0;
}

void ChannelFilter::reset() {
    if (fir_) {
        fir_->reset();
    }
    old_.reset();
    fadeRest_ = 0;
}

CVec ChannelFilter::operator()(const CVec& z) {
    if (!fir_ || z.empty()) {
        return {};
    }
    CVec fresh = (*fir_)(z);
    if (!old_) {
        return fresh;
    }
    // As in Python: the new response in complex64, the mix in double precision.
    CDVec in(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        in[i] = cd(z[i].real(), z[i].imag());
    }
    const CDVec oldOut = old_->process(in);
    const std::size_t n = std::min(fresh.size(), oldOut.size());
    if (n == 0) {
        return fresh;
    }
    const std::size_t share = std::min<std::size_t>(n, static_cast<std::size_t>(fadeRest_));
    const double start = 1.0 - double(fadeRest_) / fadeSamples_;
    const double end = 1.0 - double(fadeRest_ - static_cast<int>(share)) / fadeSamples_;
    for (std::size_t i = 0; i < share; ++i) {
        const double r = ramp(start, end, share, i);
        // in Python the old output was rounded to complex64 before mixing
        const cd oldValue(static_cast<float>(oldOut[i].real()), static_cast<float>(oldOut[i].imag()));
        const cd mixed = oldValue * (1.0 - r) + cd(fresh[i].real(), fresh[i].imag()) * r;
        fresh[i] = cf(static_cast<float>(mixed.real()), static_cast<float>(mixed.imag()));
    }
    fadeRest_ -= static_cast<int>(share);
    if (fadeRest_ <= 0) {
        old_.reset();
    }
    return fresh;
}

// -- AGC ---------------------------------------------------------------------------

namespace {
struct AgcPreset {
    double attackS;
    double hangS;
    double decayS;
};
const std::map<std::string, AgcPreset>& agcPresets() {
    static const std::map<std::string, AgcPreset> presets = {
        {"ssb_schnell", {0.002, 0.05, 0.15}}, {"ssb_mittel", {0.003, 0.15, 0.4}}, {"ssb_langsam", {0.005, 0.3, 1.5}},
        {"cw", {0.002, 0.25, 0.5}},           {"am", {0.005, 1.0, 1.5}},          {"aus", {0.0, 0.0, 0.0}},
    };
    return presets;
}
} // namespace

Agc::Agc(double rateHz, const std::string& mode, double targetDbfs, double lookaheadS, double blockS, double maxGainDb,
         double thresholdDb, std::optional<double> noiseFloorDbfsPerHz, double bandwidthHz, double noiseWindowS)
    : rate_(rateHz), targetDbfs_(targetDbfs), target_(std::pow(10.0, targetDbfs / 20.0)), thresholdDb_(thresholdDb),
      absoluteMaxGainDb_(maxGainDb), bandwidth_(bandwidthHz), noiseFloor_(noiseFloorDbfsPerHz) {
    block_ = std::max(1, static_cast<int>(pyRound(blockS * rate_)));
    lookaheadBlocks_ = std::max(0, static_cast<int>(pyRound(lookaheadS * rate_ / block_)));
    smoothCount_ = std::max(1, static_cast<int>(pyRound(0.05 * rate_ / block_)));
    smoothRing_.assign(static_cast<std::size_t>(smoothCount_), 0.0);
    const int blocks = std::max(1, static_cast<int>(pyRound(noiseWindowS * rate_ / block_)));
    windowLength_ = std::max(1, blocks / subWindows_);
    windowMin_ = std::numeric_limits<double>::infinity();
    windowRest_ = windowLength_;
    setMode(mode);
}

void Agc::setMode(const std::string& mode) {
    const auto found = agcPresets().find(mode);
    if (found == agcPresets().end()) {
        throw std::invalid_argument("unbekannte AGC-Betriebsart '" + mode + "'");
    }
    mode_ = mode;
    const double step = block_ / rate_;
    aAttack_ = found->second.attackS <= 0 ? 0.0 : std::exp(-step / found->second.attackS);
    aDecay_ = found->second.decayS <= 0 ? 0.0 : std::exp(-step / found->second.decayS);
    hangBlocks_ = static_cast<int>(pyRound(found->second.hangS / step));
}

void Agc::setBandwidth(double hz) {
    if (holdNoise_ && hz > 0.0 && bandwidth_ > 0.0) {
        shiftNoise(10.0 * std::log10(hz / bandwidth_));
    }
    bandwidth_ = hz;
}

void Agc::setHoldNoise(bool on) {
    if (on == holdNoise_) {
        return;
    }
    // Starts from what the sliding minimum knows so far.
    heldNoise_ = on ? estimatedNoise() : std::nullopt;
    holdNoise_ = on;
}

void Agc::shiftNoise(double db) {
    if (!holdNoise_ || db == 0.0) {
        return;
    }
    const double factor = std::pow(10.0, db / 20.0);
    if (heldNoise_) {
        *heldNoise_ *= factor;
    }
    for (double& value : minima_) {
        value *= factor;
    }
    windowMin_ *= factor * factor; // power
}

void Agc::forgetNoise() {
    if (!holdNoise_) {
        return;
    }
    heldNoise_.reset();
    minima_.clear();
    windowMin_ = std::numeric_limits<double>::infinity();
    windowRest_ = windowLength_;
}

void Agc::setManualGain(std::optional<double> db) {
    manualGainDb_ = db;
    hold_ = 0;
}

// At the end of each partial window. Down at once, but only when two windows in a row say
// so: a short gap in the stream or the filters filling up must not leave a value that is
// far too low, since nothing would lift it again.
void Agc::holdNoise() {
    if (minima_.size() < 2) {
        return;
    }
    const double recent = std::max(minima_.back(), minima_[minima_.size() - 2]);
    if (recent <= kSilence) {
        return;
    }
    if (!heldNoise_ || recent < *heldNoise_) {
        heldNoise_ = recent;
        return;
    }
    const double lowest = *std::min_element(minima_.begin(), minima_.end());
    if (static_cast<int>(minima_.size()) < subWindows_ || lowest <= *heldNoise_) {
        return;
    }
    const double rise = 20.0 * std::log10(lowest / *heldNoise_);
    if (rise < kNoiseDriftDb) {
        *heldNoise_ *= std::pow(10.0, std::min(rise, kNoiseRiseDb) / 20.0);
    }
}

std::optional<double> Agc::estimatedNoise() const {
    if (holdNoise_ && heldNoise_) {
        return heldNoise_;
    }
    if (minima_.empty()) {
        return std::nullopt;
    }
    const double value = *std::min_element(minima_.begin(), minima_.end());
    if (!std::isfinite(value) || value <= kSilence) {
        return std::nullopt;
    }
    return value;
}

std::optional<double> Agc::noiseLevelDbfs() const {
    if (noiseFloor_) {
        return *noiseFloor_ + 10.0 * std::log10(bandwidth_);
    }
    const auto estimate = estimatedNoise();
    return estimate ? std::optional<double>(20.0 * std::log10(*estimate)) : std::nullopt;
}

double Agc::maxGainDb() const {
    if (!noiseFloor_ && !estimateCapsGain) {
        return absoluteMaxGainDb_;
    }
    const auto level = noiseLevelDbfs();
    if (!level) {
        return absoluteMaxGainDb_;
    }
    return std::min(absoluteMaxGainDb_, targetDbfs_ - thresholdDb_ - *level);
}

void Agc::reset() {
    rest_.clear();
    waiting_.clear();
    peaks_.clear();
    gainDb_ = 0.0;
    hold_ = 0;
    primed_ = false;
    minima_.clear();
    heldNoise_.reset();
    windowMin_ = std::numeric_limits<double>::infinity();
    windowRest_ = windowLength_;
    std::fill(smoothRing_.begin(), smoothRing_.end(), 0.0);
    smoothIndex_ = 0;
    smoothSum_ = 0.0;
    smoothFull_ = 0;
}

void Agc::feedNoise(double rms) {
    const double power = rms * rms;
    smoothSum_ += power - smoothRing_[static_cast<std::size_t>(smoothIndex_)];
    smoothRing_[static_cast<std::size_t>(smoothIndex_)] = power;
    smoothIndex_ = (smoothIndex_ + 1) % smoothCount_;
    if (smoothFull_ < smoothCount_) {
        ++smoothFull_;
    }
    if (smoothFull_ >= smoothCount_) {
        windowMin_ = std::min(windowMin_, std::max(smoothSum_, 0.0) / smoothCount_);
    }
    if (--windowRest_ <= 0) {
        if (std::isfinite(windowMin_)) {
            minima_.push_back(std::sqrt(windowMin_));
            if (static_cast<int>(minima_.size()) > subWindows_) {
                minima_.pop_front();
            }
            if (holdNoise_) {
                holdNoise();
            }
        }
        windowMin_ = std::numeric_limits<double>::infinity();
        windowRest_ = windowLength_;
    }
}

void Agc::follow(double peak, int toPeak) {
    if (manualGainDb_) {
        gainDb_ = *manualGainDb_; // as a ramp over one block, like every change
        return;
    }
    const double limit = maxGainDb();
    if (mode_ == "aus") {
        gainDb_ = std::min(gainDb_, limit);
        return;
    }
    double wanted = peak > kSilence ? 20.0 * std::log10(target_ / peak) : limit;
    wanted = std::min(wanted, limit);
    if (wanted < gainDb_) {
        const double soft = wanted + (gainDb_ - wanted) * aAttack_;
        const double straight = gainDb_ + (wanted - gainDb_) / std::max(1, toPeak);
        gainDb_ = std::min(soft, straight);
        hold_ = hangBlocks_;
    } else if (hold_ > 0) {
        --hold_;
    } else {
        gainDb_ = wanted + (gainDb_ - wanted) * aDecay_;
    }
    gainDb_ = std::min(gainDb_, limit);
}

CVec Agc::operator()(const CVec& block) {
    if (block.empty()) {
        return block;
    }
    CVec x;
    x.reserve(rest_.size() + block.size());
    x.insert(x.end(), rest_.begin(), rest_.end());
    x.insert(x.end(), block.begin(), block.end());
    const std::size_t full = x.size() / static_cast<std::size_t>(block_);
    if (full == 0) {
        rest_ = x;
        return {};
    }
    const std::size_t used = full * static_cast<std::size_t>(block_);
    rest_.assign(x.begin() + static_cast<std::ptrdiff_t>(used), x.end());
    if (!primed_) {
        for (int i = 0; i < lookaheadBlocks_; ++i) {
            waiting_.emplace_back(static_cast<std::size_t>(block_), cf(0.0f, 0.0f));
            peaks_.push_back(0.0);
        }
        primed_ = true;
        float first = 0.0f;
        for (int j = 0; j < block_; ++j) {
            first = std::max(first, std::abs(x[static_cast<std::size_t>(j)]));
        }
        if (first > kSilence && mode_ != "aus") {
            gainDb_ = std::min(20.0 * std::log10(target_ / double(first)), maxGainDb());
        }
    }
    CVec out;
    out.reserve(used);
    for (std::size_t g = 0; g < full; ++g) {
        CVec group(x.begin() + static_cast<std::ptrdiff_t>(g * block_),
                   x.begin() + static_cast<std::ptrdiff_t>((g + 1) * block_));
        float peak = 0.0f;
        double power = 0.0;
        for (const cf& v : group) {
            const float a = std::abs(v);
            peak = std::max(peak, a);
            power += double(a) * double(a);
        }
        feedNoise(std::sqrt(power / double(group.size())));
        waiting_.push_back(std::move(group));
        peaks_.push_back(double(peak));
        if (static_cast<int>(waiting_.size()) <= lookaheadBlocks_) {
            continue;
        }
        CVec piece = std::move(waiting_.front());
        waiting_.pop_front();
        const double own = peaks_.front();
        peaks_.pop_front();
        double window = own;
        int toPeak = 0;
        int index = 1;
        for (double p : peaks_) {
            if (p > window) {
                window = p;
                toPeak = index;
            }
            ++index;
        }
        const double before = gainDb_;
        follow(window, toPeak);
        if (std::abs(gainDb_ - before) < 1e-9) {
            const float factor = static_cast<float>(std::pow(10.0, gainDb_ / 20.0));
            for (cf& v : piece) {
                out.push_back(v * factor);
            }
        } else {
            for (std::size_t i = 0; i < piece.size(); ++i) {
                const double db = ramp(before, gainDb_, piece.size(), i);
                const double factor = std::pow(10.0, db / 20.0);
                out.emplace_back(static_cast<float>(double(piece[i].real()) * factor),
                                 static_cast<float>(double(piece[i].imag()) * factor));
            }
        }
    }
    return out;
}

// -- Demodulation ------------------------------------------------------------------

FVec AmDemodulator::operator()(const CVec& z) {
    if (z.empty()) {
        return {};
    }
    DVec envelope(z.size());
    double mean = 0.0;
    for (std::size_t i = 0; i < z.size(); ++i) {
        envelope[i] = std::abs(cd(z[i].real(), z[i].imag()));
        mean += envelope[i];
    }
    mean /= double(z.size());
    const double old = carrier_ ? *carrier_ : mean;
    const double fresh = old + smoothing_ * (mean - old);
    carrier_ = fresh;
    FVec out(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        out[i] = static_cast<float>((envelope[i] - ramp(old, fresh, z.size(), i)) * gain_);
    }
    return out;
}

DVec emphasisFallTaps(double rateHz, double tau, int numtaps) {
    return emphasisTaps(rateHz, false, tau, numtaps);
}

DVec emphasisTaps(double rateHz, bool rise, double tau, int numtaps) {
    numtaps |= 1;
    constexpr std::size_t nfft = std::size_t(1) << 15;
    const double corner = 1.0 / (2.0 * kPi * tau);
    const double reference = std::sqrt(1.0 + std::pow(1000.0 / corner, 2.0));
    CDVec magnitude(nfft / 2 + 1);
    for (std::size_t k = 0; k < magnitude.size(); ++k) {
        const double f = double(k) * rateHz / double(nfft);
        const double raw = std::sqrt(1.0 + std::pow(f / corner, 2.0));
        magnitude[k] = cd(rise ? raw / reference : reference / raw, 0.0);
    }
    const DVec impulse = irfft(magnitude, nfft);
    const int half = numtaps / 2;
    const DVec window = kaiserWindow(numtaps, kaiserBeta(60.0));
    DVec emphasis(static_cast<std::size_t>(numtaps));
    for (int i = 0; i < numtaps; ++i) {
        const std::size_t source = i < half ? nfft - static_cast<std::size_t>(half - i)
                                            : static_cast<std::size_t>(i - half);
        emphasis[static_cast<std::size_t>(i)] = impulse[source] * window[static_cast<std::size_t>(i)];
    }
    return emphasis;
}

namespace {

DVec fmAudioTaps(double rateHz) {
    const DVec emphasis = emphasisFallTaps(rateHz, 0.00075);
    const double edge = 100.0;
    const DVec band = bandpass(300.0 - edge / 2.0, 3000.0 + edge / 2.0, rateHz, kaiserTaps(edge, rateHz, 60.0),
                               "kaiser", kaiserBeta(60.0));
    DVec out(emphasis.size() + band.size() - 1, 0.0);
    for (std::size_t i = 0; i < emphasis.size(); ++i) {
        for (std::size_t j = 0; j < band.size(); ++j) {
            out[i + j] += emphasis[i] * band[j];
        }
    }
    return out;
}

} // namespace

FmDemodulator::FmDemodulator(double rateHz, double deviationHz, double peak)
    : rate_(rateHz), deviation_(deviationHz), peak_(peak), audio_(fmAudioTaps(rateHz)) {}

void FmDemodulator::setDeviation(double deviationHz) {
    if (!(deviationHz > 0.0)) {
        throw std::invalid_argument("der Hub muss grösser als 0 sein");
    }
    deviation_ = deviationHz;
}

void FmDemodulator::reset() {
    audio_.reset();
    last_ = cd(0.0, 0.0);
}

FVec FmDemodulator::operator()(const CVec& z) {
    if (z.empty()) {
        return {};
    }
    CDVec raw(z.size());
    cd previous = last_;
    for (std::size_t i = 0; i < z.size(); ++i) {
        const cd current(z[i].real(), z[i].imag());
        const double rotation = std::arg(current * std::conj(previous));
        raw[i] = cd(rotation * (rate_ / (2.0 * kPi)) * (peak_ / deviation_), 0.0);
        previous = current;
    }
    last_ = previous;
    const CDVec filtered = audio_.process(raw);
    FVec out(filtered.size());
    for (std::size_t i = 0; i < filtered.size(); ++i) {
        out[i] = static_cast<float>(filtered[i].real());
    }
    return out;
}

// -- Limiter and output --------------------------------------------------------------

void Output::setVolume(double factor) {
    volume_ = std::min(std::max(factor, 0.0), std::pow(10.0, 12.0 / 20.0));
}

void Output::setThresholdDb(std::optional<double> db) {
    thresholdDb_ = db;
    if (!db && !voice_) {
        open_ = true;
        sinceOk_ = 0;
    }
}

void Output::setVoice(bool on) {
    // Closed when switched on: it opens immediately as soon as someone speaks.
    if (on && !voice_) {
        open_ = false;
        sinceOk_ = 0;
    }
    voice_ = on;
    if (!on && !thresholdDb_) {
        open_ = true;
        sinceOk_ = 0;
    }
}

void Output::reset() {
    gain_ = volume_;
    open_ = true;
    sinceOk_ = 0;
}

void Output::decide(std::optional<double> snrDb, double speech, std::size_t samples) {
    if (!thresholdDb_ && !voice_) {
        open_ = true;
        sinceOk_ = 0;
        return;
    }
    // Without a measurement (no noise floor) the level counts as good.
    const bool levelOk = !thresholdDb_ || !snrDb || *snrDb >= *thresholdDb_;
    const bool levelHold = !thresholdDb_ || !snrDb || *snrDb >= *thresholdDb_ - hysteresisDb_;
    const bool speechOk = !voice_ || speech >= kSpeechOpen;
    const bool speechHold = !voice_ || speech >= kSpeechHold;
    if (levelOk && speechOk) {
        open_ = true;
        sinceOk_ = 0;
        return;
    }
    if (!open_) {
        return;
    }
    if (levelHold && speechHold) {
        sinceOk_ = 0;
        return;
    }
    sinceOk_ += static_cast<long long>(samples);
    if (sinceOk_ >= static_cast<long long>((voice_ ? voiceHangS_ : hangS_) * rate_)) {
        open_ = false;
    }
}

FVec Output::operator()(const FVec& audio, std::optional<double> snrDb, double speech) {
    if (audio.empty()) {
        return audio;
    }
    decide(snrDb, speech, audio.size());
    const double goal = open_ ? volume_ : 0.0;
    FVec out(audio.size());
    if (goal == gain_) {
        const float g = static_cast<float>(gain_);
        for (std::size_t i = 0; i < audio.size(); ++i) {
            out[i] = audio[i] * g;
        }
        return out;
    }
    const int steps = std::max(1, static_cast<int>(fadeS_ * rate_));
    const float step = static_cast<float>((goal > gain_ ? 1.0 : -1.0) / steps);
    const float low = static_cast<float>(std::min(gain_, goal));
    const float high = static_cast<float>(std::max(gain_, goal));
    float factor = static_cast<float>(gain_);
    for (std::size_t i = 0; i < audio.size(); ++i) {
        factor = std::clamp(static_cast<float>(gain_) + step * static_cast<float>(i + 1), low, high);
        out[i] = audio[i] * factor;
    }
    gain_ = factor;
    return out;
}

} // namespace styxmtr::dsp
