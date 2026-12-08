#include "dsp/upconv.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "dsp/filters.h"

namespace styxmtr::dsp {

namespace {

constexpr int kNcoResync = 4096;

} // namespace

std::vector<int> planInterpolation(int factor) {
    if (factor < 1) {
        throw std::invalid_argument("der Faktor muss mindestens 1 sein");
    }
    int rest = factor;
    std::vector<int> primes;
    for (int divisor = 2; divisor * divisor <= rest; ++divisor) {
        while (rest % divisor == 0) {
            primes.push_back(divisor);
            rest /= divisor;
        }
    }
    if (rest > 1) {
        primes.push_back(rest);
    }
    std::sort(primes.rbegin(), primes.rend());
    std::vector<int> stages;
    for (int p : primes) {
        if (!stages.empty() && p <= 3 && stages.back() * p <= 8) {
            stages.back() *= p;
        } else {
            stages.push_back(p);
        }
    }
    return stages.empty() ? std::vector<int>{1} : stages;
}

Interpolator::Interpolator(double rateInHz, int factor, double signalHz, double attenuationDb)
    : rateIn_(rateInHz), stages_(planInterpolation(factor)) {
    if (rateInHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
    if (signalHz <= 0 || signalHz >= rateInHz / 2.0) {
        throw std::invalid_argument("das Nutzband muss unter der halben Eingangsrate liegen");
    }
    double rate = rateInHz;
    for (int f : stages_) {
        if (f == 1) {
            continue;
        }
        const double next = rate * f;
        const int n = kaiserTaps(rate - 2.0 * signalHz, next, attenuationDb);
        const DVec h = lowpass(rate / 2.0, next, n, "kaiser", kaiserBeta(attenuationDb));
        Stage s;
        s.factor = f;
        s.taps = int(h.size());
        s.length = (s.taps + f - 1) / f;
        s.phases.assign(std::size_t(f) * std::size_t(s.length), 0.0f);
        for (int k = 0; k < f; ++k) {
            for (int m = 0; m < s.length; ++m) {
                const int idx = k + m * f;
                // As in upconv.c: first float32 (np.astype), then times f in float.
                const float v = idx < s.taps ? float(f) * float(h[std::size_t(idx)]) : 0.0f;
                s.phases[std::size_t(k * s.length + (s.length - 1 - m))] = v;
            }
        }
        s.re.assign(std::size_t(s.length - 1), 0.0f);
        s.im.assign(std::size_t(s.length - 1), 0.0f);
        firs_.push_back(std::move(s));
        total_ *= f;
        rate = next;
    }
    rateOut_ = rate;
}

std::vector<int> Interpolator::taps() const {
    std::vector<int> out;
    for (const Stage& s : firs_) {
        out.push_back(s.taps);
    }
    return out;
}

double Interpolator::latencyS() const {
    double s = 0.0;
    double rate = rateIn_;
    for (const Stage& st : firs_) {
        rate *= st.factor;
        s += (double(st.taps) - 1.0) / 2.0 / rate;
    }
    return s;
}

void Interpolator::reset() {
    for (Stage& s : firs_) {
        std::fill(s.re.begin(), s.re.end(), 0.0f);
        std::fill(s.im.begin(), s.im.end(), 0.0f);
    }
}

CVec Interpolator::shifted(const CVec& block, Nco& nco) {
    if (block.empty()) {
        return {};
    }
    const auto [phase, step] = nco.advance(block.size() * std::size_t(total_));
    return run(block, phase, step);
}

CVec Interpolator::operator()(const CVec& block) {
    return run(block, 0.0, 0.0);
}

CVec Interpolator::run(const CVec& block, double phase, double step) {
    if (block.empty()) {
        return {};
    }
    FVec re(block.size());
    FVec im(block.size());
    for (std::size_t i = 0; i < block.size(); ++i) {
        re[i] = block[i].real();
        im[i] = block[i].imag();
    }
    for (Stage& s : firs_) {
        const std::size_t n = re.size();
        const std::size_t keep = std::size_t(s.length - 1);
        s.re.resize(keep);
        s.im.resize(keep);
        s.re.insert(s.re.end(), re.begin(), re.end());
        s.im.insert(s.im.end(), im.begin(), im.end());
        const std::size_t f = std::size_t(s.factor);
        FVec outRe(n * f);
        FVec outIm(n * f);
        FVec tr(n);
        FVec ti(n);
        for (std::size_t k = 0; k < f; ++k) {
            const float* t = s.phases.data() + k * std::size_t(s.length);
            for (std::size_t q = 0; q < n; ++q) {
                tr[q] = t[0] * s.re[q];
                ti[q] = t[0] * s.im[q];
            }
            for (std::size_t j = 1; j < std::size_t(s.length); ++j) {
                const float c = t[j];
                for (std::size_t q = 0; q < n; ++q) {
                    tr[q] += c * s.re[q + j];
                    ti[q] += c * s.im[q + j];
                }
            }
            for (std::size_t q = 0; q < n; ++q) {
                outRe[q * f + k] = tr[q];
                outIm[q * f + k] = ti[q];
            }
        }
        // Keep the history for the next block.
        s.re.erase(s.re.begin(), s.re.end() - std::ptrdiff_t(keep));
        s.im.erase(s.im.begin(), s.im.end() - std::ptrdiff_t(keep));
        re = std::move(outRe);
        im = std::move(outIm);
    }
    // NCO: rotate; the phasor is rebuilt from cos/sin every kNcoResync values.
    const double wr = std::cos(step);
    const double wi = std::sin(step);
    double zr = 0.0;
    double zi = 0.0;
    CVec out(re.size());
    for (std::size_t i = 0; i < re.size(); ++i) {
        if (i % kNcoResync == 0) {
            const double p = phase + step * double(i);
            zr = std::cos(p);
            zi = std::sin(p);
        }
        const double xr = re[i];
        const double xi = im[i];
        out[i] = cf(float(xr * zr - xi * zi), float(xr * zi + xi * zr));
        const double nr = zr * wr - zi * wi;
        zi = zr * wi + zi * wr;
        zr = nr;
    }
    return out;
}

} // namespace styxmtr::dsp
