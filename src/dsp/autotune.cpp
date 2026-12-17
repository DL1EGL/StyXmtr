#include "dsp/autotune.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "dsp/filters.h"
#include "dsp/npy.h"

namespace styxmtr::dsp::autotune {

namespace {

constexpr int kFrame = 512;
constexpr int kHop = 256;
constexpr std::size_t kNfft = 8192;
constexpr double kVoicing = 0.5;
// Minimum share of the harmonic series in the spectrum autocorrelation: a carrier
// would be "periodic" in the time domain at every lag.
constexpr double kSpecPeriodicity = 0.3;
constexpr double kPi = 3.14159265358979323846;

// Peak between the sample points, limited to +-0.5.
double parabolic(const DVec& values, std::size_t index) {
    if (index == 0 || index + 1 >= values.size()) {
        return 0.0;
    }
    const double y0 = values[index - 1];
    const double y1 = values[index];
    const double y2 = values[index + 1];
    const double den = y0 - 2.0 * y1 + y2;
    if (den == 0.0) {
        return 0.0;
    }
    return std::clamp(0.5 * (y0 - y2) / den, -0.5, 0.5);
}

// np.percentile, linear (like numpy: computed from below or from above).
double percentile(DVec values, double q) {
    std::sort(values.begin(), values.end());
    const double pos = q / 100.0 * double(values.size() - 1);
    const auto low = static_cast<std::size_t>(std::floor(pos));
    const std::size_t high = std::min(low + 1, values.size() - 1);
    const double t = pos - double(low);
    const double a = values[low];
    const double b = values[high];
    return t >= 0.5 ? b - (b - a) * (1.0 - t) : a + (b - a) * t;
}

// np.searchsorted(sorted, value): the first index with sorted[i] >= value.
std::size_t searchsorted(const DVec& sorted, double value) {
    return std::size_t(std::lower_bound(sorted.begin(), sorted.end(), value) - sorted.begin());
}

DVec slice(const DVec& x, std::size_t from, std::size_t to) {
    to = std::min(to, x.size());
    from = std::min(from, to);
    return DVec(x.begin() + std::ptrdiff_t(from), x.begin() + std::ptrdiff_t(to));
}

} // namespace

std::optional<double> coarseCarrier(const CDVec& z, double rateHz) {
    constexpr std::size_t nfft = 1024;
    constexpr std::size_t hop = 512;
    if (z.size() < nfft) {
        return std::nullopt;
    }
    const std::size_t frames = (z.size() - nfft) / hop + 1;
    if (frames < 4) {
        return std::nullopt;
    }
    const DVec win = hanning(int(nfft));
    DVec acc(nfft, 0.0);
    CDVec part(nfft);
    for (std::size_t i = 0; i < frames; ++i) {
        for (std::size_t k = 0; k < nfft; ++k) {
            part[k] = z[i * hop + k] * win[k];
        }
        const CDVec spec = fft(part, nfft);
        for (std::size_t k = 0; k < nfft; ++k) {
            const double m = std::abs(spec[k]);
            acc[k] += m * m;
        }
    }
    // fftshift: the negative half to the front.
    const DVec raw = npy::fftfreq(nfft, 1.0 / rateHz);
    DVec freqs(nfft);
    DVec shifted(nfft);
    const std::size_t half = nfft / 2;
    for (std::size_t k = 0; k < nfft; ++k) {
        freqs[k] = raw[(k + half) % nfft];
        shifted[k] = acc[(k + half) % nfft];
    }
    const double step = freqs[1] - freqs[0];
    DVec db(nfft);
    for (std::size_t k = 0; k < nfft; ++k) {
        db[k] = 10.0 * std::log10(shifted[k] / double(frames) + 1e-20);
    }
    // np.convolve(psd, ones(5) / 5, mode="same")
    DVec psd(nfft, 0.0);
    for (std::size_t k = 0; k < nfft; ++k) {
        double sum = 0.0;
        for (int j = -2; j <= 2; ++j) {
            const auto at = std::ptrdiff_t(k) + j;
            if (at >= 0 && at < std::ptrdiff_t(nfft)) {
                sum += db[std::size_t(at)] * 0.2;
            }
        }
        psd[k] = sum;
    }
    // Noise floor below the search range; the lower fifth (20th percentile),
    // because on QO-100 a neighbouring station often sits there.
    DVec below;
    for (std::size_t k = 0; k < nfft; ++k) {
        if (freqs[k] > -rateHz * 0.475 && freqs[k] < -kSearchHz - 300.0) {
            below.push_back(psd[k]);
        }
    }
    if (below.empty()) {
        return std::nullopt;
    }
    const double floor = percentile(below, 20.0);
    std::vector<bool> above(nfft);
    for (std::size_t k = 0; k < nfft; ++k) {
        above[k] = psd[k] > floor + 4.0;
    }
    const auto width = static_cast<std::size_t>(150.0 / step);
    std::size_t i = searchsorted(freqs, -kSearchHz);
    const std::size_t stop = searchsorted(freqs, kSearchHz + 500.0);
    // If the search range starts in the middle of an occupied stretch, that is the
    // upper half of a neighbour; continue searching only after its end.
    while (i < stop && above[i]) {
        ++i;
    }
    std::optional<std::size_t> hit;
    for (std::size_t j = i; j < stop; ++j) {
        const std::size_t end = std::min(j + width, nfft);
        if (end <= j) {
            continue;
        }
        std::size_t count = 0;
        for (std::size_t k = j; k < end; ++k) {
            count += above[k] ? 1 : 0;
        }
        if (double(count) / double(end - j) > 0.8) {
            hit = j;
            break;
        }
    }
    if (!hit) {
        return std::nullopt;
    }
    const double level = percentile(slice(psd, *hit, *hit + static_cast<std::size_t>(600.0 / step)), 75.0);
    const double middle = floor + (level - floor) / 2.0;
    std::size_t j = *hit >= 21 ? *hit - 20 : 1;
    while (j < *hit + width && psd[j] < middle) {
        ++j;
    }
    const double y0 = psd[j - 1];
    const double y1 = psd[j];
    const double frac = y1 == y0 ? 0.0 : std::clamp((middle - y0) / (y1 - y0), 0.0, 1.0);
    return freqs[j - 1] + frac * step - kEdgeOffsetHz;
}

Frames::Frames(double rateHz) : rate_(rateHz), win_(hanning(kFrame)) {
    CDVec w(win_.begin(), win_.end());
    const CDVec spec = fft(w, kNfft);
    CDVec power(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        const double m = std::abs(spec[k]);
        power[k] = m * m;
    }
    const CDVec autoCorr = ifft(power);
    winAuto_.resize(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        winAuto_[k] = autoCorr[k].real() / autoCorr[0].real();
    }
    const DVec freqs = npy::fftfreq(kNfft, 1.0 / rateHz);
    band_.resize(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        band_[k] = freqs[k] >= 150.0 && freqs[k] <= 2600.0;
    }
    binHz_ = rateHz / double(kNfft);
    tauMin_ = int(rateHz / 350.0);
    tauMax_ = int(rateHz / 70.0);
    const int smooth = int(250.0 / binHz_) | 1;
    // np.roll(kernel, -(smooth // 2)): value i comes from i + smooth // 2.
    CDVec kernel(kNfft, cd(0.0, 0.0));
    for (std::size_t k = 0; k < kNfft; ++k) {
        const std::size_t from = (k + std::size_t(smooth / 2)) % kNfft;
        kernel[k] = from < std::size_t(smooth) ? cd(1.0 / smooth, 0.0) : cd(0.0, 0.0);
    }
    smoothF_ = fft(kernel, kNfft);
}

std::optional<Frames::Found> Frames::analyse(const CDVec& frame) const {
    CDVec windowed(frame.size());
    for (std::size_t k = 0; k < frame.size(); ++k) {
        windowed[k] = frame[k] * win_[k];
    }
    const CDVec spec = fft(windowed, kNfft);
    DVec power(kNfft);
    CDVec banded(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        const double m = std::abs(spec[k]);
        power[k] = m * m;
        banded[k] = band_[k] ? cd(power[k], 0.0) : cd(0.0, 0.0);
    }
    const CDVec r = ifft(banded);
    const double r0 = std::abs(r[0]);
    if (r0 < 1e-20) {
        return std::nullopt;
    }
    const int top = tauMax_ + 2;
    DVec rn(static_cast<std::size_t>(top));
    for (int k = 0; k < top; ++k) {
        rn[std::size_t(k)] = std::abs(r[std::size_t(k)]) / r0 / std::max(winAuto_[std::size_t(k)], 1e-3);
    }
    const DVec lags(rn.begin() + tauMin_, rn.begin() + tauMax_ + 1);
    const double best = *std::max_element(lags.begin(), lags.end());
    if (best < kVoicing) {
        return std::nullopt;
    }
    // The smallest tau with nearly the highest similarity, against octave errors.
    std::optional<std::size_t> first;
    for (std::size_t t = 1; t + 1 < lags.size(); ++t) {
        if (lags[t] >= lags[t - 1] && lags[t] >= lags[t + 1] && lags[t] > 0.9 * best) {
            first = t;
            break;
        }
    }
    double f0 = rate_ / double(tauMin_ + int(first ? *first : npy::argmax(lags)));
    DVec mag(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        mag[k] = std::sqrt(power[k]);
    }
    // f0 from the spacing of the harmonics: autocorrelation of the magnitude
    // spectrum over frequency, independent of the mistuning.
    const auto npos = static_cast<std::size_t>(2600.0 / binHz_);
    const DVec head(mag.begin(), mag.begin() + std::ptrdiff_t(npos));
    const double headMean = npy::mean(head);
    CDVec part(npos);
    for (std::size_t k = 0; k < npos; ++k) {
        part[k] = cd(head[k] - headMean, 0.0);
    }
    const CDVec partSpec = fft(part, 2 * npos);
    CDVec partPower(2 * npos);
    for (std::size_t k = 0; k < 2 * npos; ++k) {
        const double m = std::abs(partSpec[k]);
        partPower[k] = cd(m * m, 0.0);
    }
    const CDVec specAutoFull = ifft(partPower);
    DVec specAuto(npos);
    for (std::size_t k = 0; k < npos; ++k) {
        specAuto[k] = specAutoFull[k].real();
    }
    const auto guess = static_cast<std::int64_t>(std::nearbyint(f0 / binHz_));
    const std::int64_t reach = std::max<std::int64_t>(3, static_cast<std::int64_t>(0.15 * f0 / binHz_));
    if (guess - reach < 1 || guess + reach + 1 >= std::int64_t(npos)) {
        return std::nullopt;
    }
    const DVec around(specAuto.begin() + (guess - reach), specAuto.begin() + (guess + reach + 1));
    const std::size_t j = npy::argmax(around) + std::size_t(guess - reach);
    if (specAuto[0] <= 0.0 || specAuto[j] / specAuto[0] < kSpecPeriodicity) {
        return std::nullopt;
    }
    f0 = (double(j) + parabolic(specAuto, j)) * binHz_;
    // Smoothed: every harmonic counts equally.
    CDVec magC(mag.begin(), mag.end());
    CDVec magSpec = fft(magC, kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        magSpec[k] *= smoothF_[k];
    }
    const CDVec env = ifft(magSpec);
    const double floorValue = 2.0 * npy::median(mag);
    DVec out(kNfft);
    for (std::size_t k = 0; k < kNfft; ++k) {
        out[k] = mag[k] / std::max(env[k].real(), floorValue);
    }
    return Found{best, f0, std::move(out)};
}

DVec comb(const DVec& spectrum, double f0, const DVec& grid, double binHz) {
    const int kMax = int(kCombHighHz / f0) + int(kFineSpanHz / f0) + 3; // arange(1, kMax)
    const std::size_t n = spectrum.size();
    DVec out(grid.size());
    DVec values(std::size_t(std::max(kMax - 1, 0)));
    for (std::size_t g = 0; g < grid.size(); ++g) {
        std::size_t inside = 0;
        for (int k = 1; k < kMax; ++k) {
            const double pos = double(k) * f0 + grid[g];
            const bool in = pos >= kCombLowHz && pos <= kCombHighHz;
            double idx = pos / binHz;
            if (idx < 0.0) {
                idx += double(n);
            }
            const double fl = std::floor(idx);
            const auto low = static_cast<std::size_t>(static_cast<std::int64_t>(fl) % std::int64_t(n));
            const double frac = idx - fl;
            const double v = spectrum[low] * (1.0 - frac) + spectrum[(low + 1) % n] * frac;
            values[std::size_t(k - 1)] = in ? v : v * 0.0;
            inside += in ? 1 : 0;
        }
        out[g] = npy::pairwiseSum(values.data(), values.size()) / double(std::max<std::size_t>(inside, 1));
    }
    return out;
}

Estimator::Estimator(const std::string& sideband, double rateHz, std::optional<double> windowS)
    : sideband_(sideband), rate_(rateHz), frames_(rateHz) {
    if (sideband != "USB" && sideband != "LSB") {
        throw std::invalid_argument("Auto-VFO und Auto-RIT nur in USB oder LSB, nicht '" + sideband + "'");
    }
    if (windowS && *windowS > 0.0) {
        window_ = static_cast<std::int64_t>(*windowS * rate_);
    }
    for (double d = -kFineSpanHz; d < kFineSpanHz + 0.5; d += 1.0) {
        grid_.push_back(d);
    }
    acc_.assign(grid_.size(), 0.0);
}

void Estimator::push(const CVec& samples) {
    if (samples.empty()) {
        return;
    }
    CDVec copy(samples.size());
    for (std::size_t k = 0; k < samples.size(); ++k) {
        copy[k] = cd(double(samples[k].real()), double(samples[k].imag()));
    }
    std::lock_guard lock(mutex_);
    chunks_.push_back(std::move(copy));
}

void Estimator::push(const CDVec& samples) {
    if (samples.empty()) {
        return;
    }
    std::lock_guard lock(mutex_);
    chunks_.push_back(samples);
}

double Estimator::seconds() {
    std::size_t waiting = 0;
    {
        std::lock_guard lock(mutex_);
        for (const CDVec& c : chunks_) {
            waiting += c.size();
        }
    }
    return double(base_ + std::int64_t(samples_.size()) + std::int64_t(waiting)) / rate_;
}

Result Estimator::update() {
    std::vector<CDVec> chunks;
    {
        std::lock_guard lock(mutex_);
        chunks.swap(chunks_);
    }
    for (CDVec& chunk : chunks) {
        // LSB mirrored: then it is the same task as USB.
        if (sideband_ == "LSB") {
            for (cd& v : chunk) {
                v = std::conj(v);
            }
        }
        samples_.insert(samples_.end(), chunk.begin(), chunk.end());
    }
    if (!coarseFixed_) {
        if (double(samples_.size()) < kCoarseAfterS * rate_) {
            return result();
        }
        // Without an edge the VFO counts as the centre; the computation continues,
        // but no result is accepted.
        coarse_ = coarseCarrier(samples_, rate_);
        coarseFixed_ = true;
    }
    consume();
    if (window_) {
        forget();
    }
    return result();
}

void Estimator::consume() {
    const double center = coarse_.value_or(0.0);
    const double binHz = frames_.binHz();
    CDVec frame(kFrame);
    while (done_ + kFrame <= base_ + std::int64_t(samples_.size())) {
        const std::int64_t start = done_;
        const std::int64_t local = start - base_;
        const double w = -2.0 * kPi * center; // (-2j * np.pi) * center
        for (int k = 0; k < kFrame; ++k) {
            const double t = double(start + k) / rate_;
            const double angle = w * t;
            frame[std::size_t(k)] = samples_[std::size_t(local + k)] * cd(std::cos(angle), std::sin(angle));
        }
        done_ += kHop;
        const std::optional<Frames::Found> found = frames_.analyse(frame);
        if (!found) {
            continue;
        }
        const DVec curve = comb(found->spectrum, found->f0, grid_, binHz);
        const double m = npy::mean(curve);
        const double sd = npy::stdPop(curve);
        DVec share(curve.size());
        for (std::size_t k = 0; k < curve.size(); ++k) {
            share[k] = found->weight * (curve[k] - m) / (sd + 1e-12);
            acc_[k] += share[k];
        }
        ++voiced_;
        if (window_) {
            kept_.emplace_back(start, std::move(share));
        }
    }
}

void Estimator::forget() {
    const std::int64_t oldest = done_ - window_.value_or(0);
    while (!kept_.empty() && kept_.front().first < oldest) {
        const DVec& share = kept_.front().second;
        for (std::size_t k = 0; k < share.size(); ++k) {
            acc_[k] -= share[k];
        }
        --voiced_;
        kept_.pop_front();
    }
    const std::int64_t cut = done_ - base_;
    if (cut > 0) {
        samples_.erase(samples_.begin(),
                       samples_.begin() + std::min<std::ptrdiff_t>(cut, std::ptrdiff_t(samples_.size())));
        base_ = done_;
    }
}

Result Estimator::result() const {
    Result out;
    out.seconds = double(base_ + std::int64_t(samples_.size())) / rate_;
    out.voiced = voiced_;
    out.coarseHz = coarse_;
    if (sideband_ == "LSB" && out.coarseHz) {
        out.coarseHz = -*out.coarseHz;
    }
    const double top = *std::max_element(acc_.begin(), acc_.end());
    if (voiced_ == 0 || top <= 0.0) {
        return out;
    }
    const std::size_t index = npy::argmax(acc_);
    const double fine = grid_[index] + parabolic(acc_, index);
    // Margin to the next-best peak outside +-25 Hz.
    std::optional<double> farBest;
    for (std::size_t k = 0; k < grid_.size(); ++k) {
        if (std::abs(grid_[k] - fine) > 25.0) {
            farBest = farBest ? std::max(*farBest, acc_[k]) : acc_[k];
        }
    }
    out.margin = farBest ? (top - *farBest) / top : 0.0;
    double offset = coarse_.value_or(0.0) + fine - kSpeechBiasHz;
    if (sideband_ == "LSB") {
        offset = -offset;
    }
    out.offsetHz = offset;
    // No edge, no result (measured on 713 real HF recordings).
    out.accepted = out.margin >= kMinMargin && voiced_ >= kMinVoiced && coarse_.has_value();
    return out;
}

} // namespace styxmtr::dsp::autotune
