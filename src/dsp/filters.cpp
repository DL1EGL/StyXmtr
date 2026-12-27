#include "dsp/filters.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

namespace styxmtr::dsp {

double kaiserBeta(double a) {
    if (a > 50.0) {
        return 0.1102 * (a - 8.7);
    }
    if (a >= 21.0) {
        return 0.5842 * std::pow(a - 21.0, 0.4) + 0.07886 * (a - 21.0);
    }
    return 0.0;
}

int kaiserTaps(double transitionHz, double rateHz, double attenuationDb) {
    if (transitionHz <= 0) {
        throw std::invalid_argument("die Flankenbreite muss grösser als 0 sein");
    }
    const double n = (attenuationDb - 7.95) / (14.36 * transitionHz / rateHz);
    return std::max(3, static_cast<int>(std::ceil(n)) | 1);
}

int windowTaps(double transitionHz, double rateHz, int minTaps) {
    if (transitionHz <= 0) {
        throw std::invalid_argument("die Flankenbreite muss grösser als 0 sein");
    }
    return std::max(minTaps, static_cast<int>(std::ceil(6.0 * rateHz / transitionHz)) | 1);
}

double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    const double quarter = x * x / 4.0;
    for (int k = 1; k < 300; ++k) {
        term *= quarter / (double(k) * double(k));
        sum += term;
        if (term < sum * 1e-17) {
            break;
        }
    }
    return sum;
}

double sinc(double x) {
    return x == 0.0 ? 1.0 : std::sin(kPi * x) / (kPi * x);
}

DVec kaiserWindow(int n, double beta) {
    DVec w(static_cast<std::size_t>(n));
    if (n == 1) {
        w[0] = 1.0;
        return w;
    }
    const double alpha = (n - 1) / 2.0;
    const double norm = besselI0(beta);
    for (int i = 0; i < n; ++i) {
        const double r = (i - alpha) / alpha;
        w[static_cast<std::size_t>(i)] = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / norm;
    }
    return w;
}

DVec hanning(int n) {
    DVec w(static_cast<std::size_t>(n));
    if (n == 1) {
        w[0] = 1.0;
        return w;
    }
    for (int i = 0; i < n; ++i) {
        w[static_cast<std::size_t>(i)] = 0.5 - 0.5 * std::cos(2.0 * kPi * i / (n - 1));
    }
    return w;
}

DVec blackmanHarris(int n) {
    DVec w(static_cast<std::size_t>(n));
    const double div = std::max(n - 1, 1);
    for (int i = 0; i < n; ++i) {
        const double k = i / div;
        w[static_cast<std::size_t>(i)] = 0.35875 - 0.48829 * std::cos(2 * kPi * k) + 0.14128 * std::cos(4 * kPi * k) -
                                         0.01168 * std::cos(6 * kPi * k);
    }
    return w;
}

DVec lowpass(double cutoffHz, double rateHz, int numtaps, const std::string& window, double beta) {
    if (!(0 < cutoffHz && cutoffHz < rateHz / 2)) {
        throw std::invalid_argument("Grenzfrequenz liegt nicht zwischen 0 und der halben Rate");
    }
    numtaps |= 1;
    const DVec w = window == "kaiser" ? kaiserWindow(numtaps, beta) : blackmanHarris(numtaps);
    DVec h(static_cast<std::size_t>(numtaps));
    const double f = 2.0 * cutoffHz / rateHz;
    for (int i = 0; i < numtaps; ++i) {
        const double n = i - (numtaps - 1) / 2.0;
        h[static_cast<std::size_t>(i)] = f * sinc(f * n) * w[static_cast<std::size_t>(i)];
    }
    const double total = std::accumulate(h.begin(), h.end(), 0.0);
    for (double& v : h) {
        v /= total;
    }
    return h;
}

DVec highpass(double cutoffHz, double rateHz, int numtaps, const std::string& window, double beta) {
    DVec h = lowpass(cutoffHz, rateHz, numtaps, window, beta);
    for (double& v : h) {
        v = -v;
    }
    h[(h.size() - 1) / 2] += 1.0;
    return h;
}

DVec bandpass(double lowHz, double highHz, double rateHz, int numtaps, const std::string& window, double beta) {
    DVec high = lowpass(highHz, rateHz, numtaps, window, beta);
    const DVec low = lowpass(lowHz, rateHz, numtaps, window, beta);
    for (std::size_t i = 0; i < high.size(); ++i) {
        high[i] -= low[i];
    }
    return high;
}

CDVec bandpassComplex(double lowHz, double highHz, double rateHz, int numtaps, const std::string& window, double beta) {
    const double middle = (highHz + lowHz) / 2.0;
    const DVec base = lowpass((highHz - lowHz) / 2.0, rateHz, numtaps, window, beta);
    CDVec out(base.size());
    for (std::size_t i = 0; i < base.size(); ++i) {
        const double n = double(i) - (double(base.size()) - 1.0) / 2.0;
        out[i] = base[i] * std::exp(cd(0.0, 2.0 * kPi * middle * n / rateHz));
    }
    return out;
}

namespace {
CDVec toComplex(const DVec& taps) {
    CDVec out(taps.size());
    for (std::size_t i = 0; i < taps.size(); ++i) {
        out[i] = cd(taps[i], 0.0);
    }
    return out;
}
} // namespace

Fir::Fir(const DVec& taps, int decimation, std::size_t nfft) : Fir(toComplex(taps), decimation, nfft) {}

Fir::Fir(CDVec taps, int decimation, std::size_t nfft) : taps_(std::move(taps)), decimation_(decimation) {
    if (taps_.empty() || decimation_ < 1) {
        throw std::invalid_argument("FIR braucht Koeffizienten und eine Dezimierung >= 1");
    }
    tail_.assign(taps_.size() - 1, cd(0.0, 0.0));
    nfft_ = nfft ? nfft : nextPow2(std::max<std::size_t>(8 * taps_.size(), 1024));
    if (nfft_ < taps_.size()) {
        throw std::invalid_argument("nfft ist kleiner als die Filterlänge");
    }
    chunk_ = nfft_ - taps_.size() + 1;
    spectrum_ = fft(taps_, nfft_);
}

const CDVec& Fir::shortSpectrum(std::size_t n) {
    auto found = shortSpectra_.find(n);
    if (found == shortSpectra_.end()) {
        found = shortSpectra_.emplace(n, fft(taps_, n)).first;
    }
    return found->second;
}

void Fir::reset() {
    std::fill(tail_.begin(), tail_.end(), cd(0.0, 0.0));
    phase_ = 0;
}

CDVec Fir::process(const CDVec& block) {
    if (block.empty()) {
        return {};
    }
    const std::size_t overlap = taps_.size() - 1;
    CDVec data;
    data.reserve(tail_.size() + block.size());
    data.insert(data.end(), tail_.begin(), tail_.end());
    data.insert(data.end(), block.begin(), block.end());
    const std::size_t shortN = nextPow2(data.size());
    CDVec y(block.size());
    if (shortN < nfft_) {
        CDVec spec = fft(data, shortN);
        const CDVec& h = shortSpectrum(shortN);
        for (std::size_t i = 0; i < shortN; ++i) {
            spec[i] *= h[i];
        }
        const CDVec folded = ifft(spec);
        std::copy_n(folded.begin() + static_cast<std::ptrdiff_t>(overlap), block.size(), y.begin());
    } else {
        for (std::size_t start = 0; start < block.size(); start += chunk_) {
            const std::size_t length = std::min(chunk_, block.size() - start);
            CDVec piece(data.begin() + static_cast<std::ptrdiff_t>(start),
                        data.begin() + static_cast<std::ptrdiff_t>(start + overlap + length));
            CDVec spec = fft(piece, nfft_);
            for (std::size_t i = 0; i < nfft_; ++i) {
                spec[i] *= spectrum_[i];
            }
            const CDVec folded = ifft(spec);
            std::copy_n(folded.begin() + static_cast<std::ptrdiff_t>(overlap), length,
                        y.begin() + static_cast<std::ptrdiff_t>(start));
        }
    }
    if (overlap > 0) {
        tail_.assign(data.end() - static_cast<std::ptrdiff_t>(overlap), data.end());
    }
    if (decimation_ == 1) {
        return y;
    }
    CDVec out;
    for (std::size_t i = static_cast<std::size_t>(phase_); i < y.size(); i += static_cast<std::size_t>(decimation_)) {
        out.push_back(y[i]);
    }
    const long long next = (static_cast<long long>(phase_) - static_cast<long long>(y.size())) % decimation_;
    phase_ = static_cast<int>(next < 0 ? next + decimation_ : next);
    return out;
}

FVec Fir::real(const FVec& block) {
    if (decimation_ != 1 || std::any_of(taps_.begin(), taps_.end(), [](const cd& t) { return t.imag() != 0.0; })) {
        throw std::logic_error("Fir::real braucht reelle Koeffizienten ohne Dezimierung");
    }
    if (block.empty()) {
        return {};
    }
    const std::size_t overlap = taps_.size() - 1;
    const std::size_t total = overlap + block.size();
    const std::size_t n = nextPow2(total);
    DVec data(n, 0.0);
    for (std::size_t i = 0; i < overlap; ++i) {
        data[i] = tail_[i].real();
    }
    std::copy(block.begin(), block.end(), data.begin() + static_cast<std::ptrdiff_t>(overlap));
    for (std::size_t i = 0; i < overlap; ++i) {
        tail_[i] = cd(data[total - overlap + i], 0.0);
    }
    CDVec spec = rfft(data);
    const CDVec& h = shortSpectrum(n);
    for (std::size_t i = 0; i < spec.size(); ++i) {
        spec[i] *= h[i];
    }
    const DVec y = irfft(spec, n);
    FVec out(block.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<float>(y[overlap + i]);
    }
    return out;
}

CVec Fir::operator()(const CVec& block) {
    CDVec in(block.size());
    for (std::size_t i = 0; i < block.size(); ++i) {
        in[i] = cd(block[i].real(), block[i].imag());
    }
    const CDVec out = process(in);
    CVec result(out.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        result[i] = cf(static_cast<float>(out[i].real()), static_cast<float>(out[i].imag()));
    }
    return result;
}

} // namespace styxmtr::dsp
