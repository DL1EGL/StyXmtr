#include "dsp/omlsa.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "dsp/filters.h"

namespace styxmtr::dsp {

namespace {

constexpr double kAlphaS = 0.9;
constexpr double kAlphaD = 0.85;
constexpr double kBeta = 1.47;
constexpr double kBMin = 1.66;
constexpr double kSilencePower = 1e-20;
constexpr double kFloorGuard = 0.1;
constexpr double kGamma0 = 4.6;
constexpr double kGamma1 = 3.0;
constexpr double kZeta0 = 1.67;
constexpr int kWindowCount = 8;
constexpr double kWindowSeconds = 0.10;
constexpr int kSmoothBins = 5;
constexpr double kBandEdgeHz = 100.0;
// Speech measure: band and per-frame smoothing (at 32 ms and 75 % overlap, every 8 ms).
constexpr double kSpeechLowHz = 300.0;
constexpr double kSpeechHighHz = 3000.0;
constexpr double kPresenceKeep = 0.85;
// While the noise estimate is settling (minima over 8 x 0.1 s), the measure is high,
// even for pure noise (measured: up to 0.9 in the first 2 s).
constexpr double kPresenceWarmS = 2.0;
const double kInf = std::numeric_limits<double>::infinity();

// Exponential integral E1, approximation after Abramowitz/Stegun (same as _e1).
double e1(double x) {
    x = std::max(x, 1e-12);
    if (x <= 1.0) {
        return -std::log(x) +
               (-0.57721566 +
                x * (0.99999193 + x * (-0.24991055 + x * (0.05519968 + x * (-0.00976004 + x * 0.00107857)))));
    }
    double num = (((x + 8.5733287401) * x + 18.059016973) * x + 8.6347608925) * x;
    num += 0.2677737343;
    double den = (((x + 9.5733223454) * x + 25.6329561486) * x + 21.0996530827) * x;
    den += 3.9584969228;
    return std::exp(-x) / x * (num / den);
}

// exp(E1(v)/2) from a table over log(v), linearly interpolated in between.
constexpr int kLutN = 8192;
const double kLutU0 = std::log(1e-12);
const double kLutU1 = std::log(600.0);

const DVec& lut() {
    static const DVec table = [] {
        DVec t(kLutN);
        for (int i = 0; i < kLutN; ++i) {
            const double u = kLutU0 + (kLutU1 - kLutU0) * double(i) / double(kLutN - 1);
            t[static_cast<std::size_t>(i)] = std::exp(0.5 * e1(std::exp(u)));
        }
        return t;
    }();
    return table;
}

double expHalfE1(double x) {
    const DVec& table = lut();
    const double inverse = (kLutN - 1) / (kLutU1 - kLutU0);
    double pos = (std::log(std::max(x, 1e-12)) - kLutU0) * inverse;
    pos = std::clamp(pos, 0.0, kLutN - 1.0000001);
    const auto left = static_cast<std::size_t>(pos);
    const double rest = pos - double(left);
    return table[left] + rest * (table[left + 1] - table[left]);
}

} // namespace

OmlsaNr::OmlsaNr(double rateHz, double frameMs, double overlap, double floorDb, double alphaDd,
                 std::optional<std::pair<double, double>> band)
    : rate_(rateHz), floorDb_(floorDb), alphaDd_(alphaDd) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    const long raw = pyRound(rate_ * frameMs / 1000.0);
    nfft_ = static_cast<std::size_t>(std::max(64L, raw - raw % 4));
    hop_ = std::max<std::size_t>(1, static_cast<std::size_t>(pyRound(double(nfft_) * (1.0 - overlap))));
    bins_ = nfft_ / 2 + 1;
    win_.resize(nfft_);
    for (std::size_t n = 0; n < nfft_; ++n) {
        win_[n] = std::sqrt(0.5 - 0.5 * std::cos(2.0 * kPi * double(n) / double(nfft_)));
    }
    DVec sum(nfft_, 0.0);
    for (std::size_t start = 0; start < nfft_; start += hop_) {
        for (std::size_t i = start; i < nfft_; ++i) {
            sum[i] += win_[i - start] * win_[i - start];
        }
        for (std::size_t i = 0; i < start; ++i) {
            sum[i] += win_[nfft_ - start + i] * win_[nfft_ - start + i];
        }
    }
    double total = 0.0;
    for (double v : sum) {
        total += v;
    }
    norm_ = total / double(nfft_);
    const DVec h = hanning(kSmoothBins + 2);
    double hs = 0.0;
    for (int i = 1; i <= kSmoothBins; ++i) {
        hs += h[static_cast<std::size_t>(i)];
    }
    for (int i = 1; i <= kSmoothBins; ++i) {
        freqWin_.push_back(h[static_cast<std::size_t>(i)] / hs);
    }
    mask_.assign(bins_, 1.0);
    if (band) {
        const auto [low, high] = *band;
        for (std::size_t k = 0; k < bins_; ++k) {
            const double f = double(k) * rate_ / double(nfft_);
            if (f < low - kBandEdgeHz || f > high + kBandEdgeHz) {
                mask_[k] = 0.0;
            } else if (f < low) {
                mask_[k] = 0.5 - 0.5 * std::cos(kPi * (f - (low - kBandEdgeHz)) / kBandEdgeHz);
            } else if (f > high) {
                mask_[k] = 0.5 + 0.5 * std::cos(kPi * (f - high) / kBandEdgeHz);
            }
        }
    }
    windowFrames_ = std::max(1, static_cast<int>(pyRound(kWindowSeconds * rate_ / double(hop_))));
    presenceWarm_ = static_cast<int>(std::ceil(kPresenceWarmS * rate_ / double(hop_)));
    speechLow_ = std::min(bins_ - 1, static_cast<std::size_t>(std::ceil(kSpeechLowHz * double(nfft_) / rate_)));
    speechHigh_ = std::min(bins_ - 1, static_cast<std::size_t>(std::floor(kSpeechHighHz * double(nfft_) / rate_)));
    reset();
}

void OmlsaNr::setLevel(double percent) {
    level_ = std::min(std::max(percent, 0.0), 100.0);
    if (level_ <= 0.0) {
        floorDb_ = 0.0;
        return;
    }
    floorDb_ = -(6.0 + 18.0 * (level_ - 1.0) / 99.0);
}

void OmlsaNr::reset() {
    rest_.assign(nfft_ - hop_, 0.0);
    done_.assign(hop_, 0.0);
    tail_.assign(nfft_ - hop_, 0.0);
    s_.assign(bins_, 0.0);
    sTilde_.assign(bins_, 0.0);
    sMin_.assign(bins_, kInf);
    sMinTilde_.assign(bins_, kInf);
    windowMin_.assign(bins_, kInf);
    windowMinTilde_.assign(bins_, kInf);
    run_.assign(bins_, kInf);
    runTilde_.assign(bins_, kInf);
    windows_.assign(kWindowCount, DVec(bins_, kInf));
    windowsTilde_.assign(kWindowCount, DVec(bins_, kInf));
    windowIndex_ = 0;
    windowRest_ = windowFrames_;
    lambdaD_.assign(bins_, 0.0);
    gain_.assign(bins_, 1.0);
    gamma_.assign(bins_, 1.0);
    lastGain_.assign(bins_, 1.0);
    warm_ = 0;
    presence_ = 0.0;
    presenceFrames_ = 0;
}

FVec OmlsaNr::operator()(const FVec& audio) {
    if (audio.empty()) {
        return {};
    }
    rest_.insert(rest_.end(), audio.begin(), audio.end());
    std::size_t start = 0;
    while (rest_.size() - start >= nfft_) {
        frame(DVec(rest_.begin() + static_cast<std::ptrdiff_t>(start),
                   rest_.begin() + static_cast<std::ptrdiff_t>(start + nfft_)));
        start += hop_;
    }
    rest_.erase(rest_.begin(), rest_.begin() + static_cast<std::ptrdiff_t>(start));
    const std::size_t n = std::min(audio.size(), done_.size());
    FVec out(n);
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = static_cast<float>(done_[i]);
    }
    done_.erase(done_.begin(), done_.begin() + static_cast<std::ptrdiff_t>(n));
    return out;
}

void OmlsaNr::frame(const DVec& piece) {
    DVec windowed(nfft_);
    for (std::size_t i = 0; i < nfft_; ++i) {
        windowed[i] = piece[i] * win_[i];
    }
    CDVec spectrum = rfft(windowed);
    DVec power(bins_);
    for (std::size_t k = 0; k < bins_; ++k) {
        power[k] = spectrum[k].real() * spectrum[k].real() + spectrum[k].imag() * spectrum[k].imag();
    }
    DVec gain = attenuation(power);
    if (!enabled) {
        gain.assign(bins_, 1.0);
    }
    lastGain_ = gain;
    for (std::size_t k = 0; k < bins_; ++k) {
        spectrum[k] *= gain[k];
    }
    const DVec back = irfft(spectrum, nfft_);
    for (std::size_t i = 0; i < hop_; ++i) {
        done_.push_back(back[i] * win_[i] / norm_ + tail_[i]);
    }
    std::move(tail_.begin() + static_cast<std::ptrdiff_t>(hop_), tail_.end(), tail_.begin());
    std::fill(tail_.end() - static_cast<std::ptrdiff_t>(hop_), tail_.end(), 0.0);
    for (std::size_t i = 0; i < tail_.size(); ++i) {
        tail_[i] += back[hop_ + i] * win_[hop_ + i] / norm_;
    }
}

DVec OmlsaNr::smoothF(const DVec& values) const {
    const int edge = kSmoothBins / 2;
    DVec padded(values.size() + 2 * static_cast<std::size_t>(edge));
    for (int i = 0; i < edge; ++i) {
        padded[static_cast<std::size_t>(i)] = values.front();
        padded[padded.size() - 1 - static_cast<std::size_t>(i)] = values.back();
    }
    std::copy(values.begin(), values.end(), padded.begin() + edge);
    DVec out(values.size());
    for (std::size_t k = 0; k < values.size(); ++k) {
        double acc = 0.0;
        for (int j = 0; j < kSmoothBins; ++j) {
            // np.convolve flips the kernel; it is symmetric.
            acc += padded[k + static_cast<std::size_t>(j)] * freqWin_[static_cast<std::size_t>(kSmoothBins - 1 - j)];
        }
        out[k] = acc;
    }
    return out;
}

void OmlsaNr::feedMinima(const DVec& s, const DVec& sTilde) {
    for (std::size_t k = 0; k < bins_; ++k) {
        run_[k] = std::min(run_[k], s[k]);
        runTilde_[k] = std::min(runTilde_[k], sTilde[k]);
    }
    if (--windowRest_ <= 0) {
        windows_[static_cast<std::size_t>(windowIndex_)] = run_;
        windowsTilde_[static_cast<std::size_t>(windowIndex_)] = runTilde_;
        windowIndex_ = (windowIndex_ + 1) % kWindowCount;
        run_.assign(bins_, kInf);
        runTilde_.assign(bins_, kInf);
        windowRest_ = windowFrames_;
        for (std::size_t k = 0; k < bins_; ++k) {
            double a = kInf;
            double b = kInf;
            for (int w = 0; w < kWindowCount; ++w) {
                a = std::min(a, windows_[static_cast<std::size_t>(w)][k]);
                b = std::min(b, windowsTilde_[static_cast<std::size_t>(w)][k]);
            }
            windowMin_[k] = a;
            windowMinTilde_[k] = b;
        }
    }
    for (std::size_t k = 0; k < bins_; ++k) {
        sMin_[k] = std::min(windowMin_[k], run_[k]);
        sMinTilde_[k] = std::min(windowMinTilde_[k], runTilde_[k]);
    }
}

DVec OmlsaNr::attenuation(const DVec& power) {
    if (warm_ < 2) {
        // Silence does not count towards the warm-up.
        if (std::none_of(power.begin(), power.end(), [](double p) { return p > kSilencePower; })) {
            return DVec(bins_, 1.0);
        }
        for (std::size_t k = 0; k < bins_; ++k) {
            lambdaD_[k] = warm_ == 0 ? power[k] : 0.5 * (lambdaD_[k] + power[k]);
        }
        s_ = power;
        sTilde_ = power;
        ++warm_;
        feedMinima(s_, sTilde_);
        return DVec(bins_, 1.0);
    }
    const DVec sf = smoothF(power);
    for (std::size_t k = 0; k < bins_; ++k) {
        s_[k] = kAlphaS * s_[k] + (1.0 - kAlphaS) * sf[k];
        const double guard = std::isfinite(sMinTilde_[k]) ? kFloorGuard * kBMin * sMinTilde_[k] : 0.0;
        lambdaD_[k] = std::max(lambdaD_[k], guard);
    }
    DVec onlyNoise(bins_);
    DVec onlyNoisePower(bins_);
    for (std::size_t k = 0; k < bins_; ++k) {
        const double den = kBMin * std::max(sMin_[k], 1e-30);
        const bool noise = power[k] / den < kGamma0 && s_[k] / den < kZeta0;
        onlyNoise[k] = noise ? 1.0 : 0.0;
        onlyNoisePower[k] = noise ? power[k] : 0.0;
    }
    const DVec weight = smoothF(onlyNoise);
    const DVec numerator = smoothF(onlyNoisePower);
    for (std::size_t k = 0; k < bins_; ++k) {
        const double sfTilde = weight[k] > 1e-6 ? numerator[k] / std::max(weight[k], 1e-6) : sTilde_[k];
        sTilde_[k] = kAlphaS * sTilde_[k] + (1.0 - kAlphaS) * sfTilde;
    }
    feedMinima(s_, sTilde_);
    const double gMin = std::pow(10.0, floorDb_ / 20.0);
    DVec gain(bins_);
    double presenceSum = 0.0;
    for (std::size_t k = 0; k < bins_; ++k) {
        const double floorK = kBeta * std::max(lambdaD_[k], 1e-30);
        const double denT = kBMin * std::max(sMinTilde_[k], 1e-30);
        const double gammaMinT = power[k] / denT;
        const double zetaT = sTilde_[k] / denT;
        double q = zetaT < kZeta0 ? std::min((kGamma1 - gammaMinT) / (kGamma1 - 1.0), 1.0) : 0.0;
        q = std::clamp(q, 0.0, 0.95);
        const double gamma = power[k] / floorK;
        double xi = gain_[k] * gain_[k] * alphaDd_ * gamma_[k] + std::max(gamma - 1.0, 0.0) * (1.0 - alphaDd_);
        xi = std::max(xi, 1e-10);
        gamma_[k] = gamma;
        const double onePlus = 1.0 + xi;
        const double share = xi / onePlus;
        const double v = share * gamma;
        const double p = 1.0 / (1.0 + q / (1.0 - q) * onePlus * std::exp(-std::min(v, 500.0)));
        if (k >= speechLow_ && k <= speechHigh_) {
            presenceSum += p;
        }
        const double alphaTilde = kAlphaD + (1.0 - kAlphaD) * p;
        lambdaD_[k] = alphaTilde * lambdaD_[k] + (1.0 - alphaTilde) * power[k];
        const double gLsa = std::clamp(share * expHalfE1(v), 1e-6, 1.0);
        gain[k] = std::clamp(std::pow(gLsa, p) * std::pow(gMin, 1.0 - p), gMin, 1.0) * mask_[k];
    }
    gain_ = gain;
    if (speechHigh_ >= speechLow_) {
        const double mean = presenceSum / double(speechHigh_ - speechLow_ + 1);
        presence_ = kPresenceKeep * presence_ + (1.0 - kPresenceKeep) * mean;
        if (presenceFrames_ < presenceWarm_) {
            ++presenceFrames_;
            presence_ = 0.0;
        }
    }
    return gain;
}

} // namespace styxmtr::dsp
