// Small re-implementations of numpy for the path checker (plutotrx/pathcheck, the
// Python predecessor in the AdalmPluto project): hanning, interp, gradient, unwrap,
// convolve "same", linspace, median. They compute exactly like numpy so that the
// measurements can be checked against the Python version (tests/tst_pathcheck.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dsp/npy.h"
#include "dsp/types.h"

namespace styxmtr::pathcheck {

using dsp::CDVec;
using dsp::cd;
using dsp::DVec;
using dsp::FVec;
using dsp::kPi;

// np.hanning(m).
inline DVec hanning(std::size_t m) {
    if (m == 0) {
        return {};
    }
    if (m == 1) {
        return {1.0};
    }
    DVec w(m);
    for (std::size_t i = 0; i < m; ++i) {
        w[i] = 0.5 - 0.5 * std::cos(2.0 * kPi * double(i) / double(m - 1));
    }
    return w;
}

// np.fft.rfft(x, n): zero-padded or truncated to n.
inline CDVec rfftN(const DVec& x, std::size_t n) {
    DVec in(n, 0.0);
    std::copy_n(x.begin(), std::min(n, x.size()), in.begin());
    return dsp::rfft(in);
}

// np.fft.rfftfreq(n, d).
inline DVec rfftfreq(std::size_t n, double d) {
    DVec f(n / 2 + 1);
    const double val = 1.0 / (double(n) * d);
    for (std::size_t i = 0; i < f.size(); ++i) {
        f[i] = double(i) * val;
    }
    return f;
}

// np.linspace(a, b, num).
inline DVec linspace(double a, double b, std::size_t num) {
    DVec y(num);
    if (num == 0) {
        return y;
    }
    if (num == 1) {
        y[0] = a;
        return y;
    }
    const double step = (b - a) / double(num - 1);
    for (std::size_t i = 0; i < num; ++i) {
        y[i] = double(i) * step + a;
    }
    y[num - 1] = b;
    return y;
}

// np.interp(x, xp, fp, left, right) for a single value; xp ascending.
inline double interp(double x, const DVec& xp, const DVec& fp, double left, double right) {
    const std::size_t n = xp.size();
    if (n == 0) {
        return 0.0;
    }
    if (x < xp[0]) {
        return left;
    }
    if (x > xp[n - 1]) {
        return right;
    }
    if (x == xp[n - 1]) {
        return fp[n - 1];
    }
    const auto it = std::upper_bound(xp.begin(), xp.end(), x);
    const std::size_t j = std::size_t(it - xp.begin()) - 1;
    const double slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    const double y = slope * (x - xp[j]) + fp[j];
    // numpy: with identical sample points it takes the left value
    return std::isnan(y) ? fp[j] : y;
}

inline double interp(double x, const DVec& xp, const DVec& fp) {
    return interp(x, xp, fp, fp.empty() ? 0.0 : fp.front(), fp.empty() ? 0.0 : fp.back());
}

// np.gradient(f, dx): central differences inside, one-sided first order at the edges.
inline DVec gradient(const DVec& f, double dx) {
    const std::size_t n = f.size();
    DVec g(n, 0.0);
    if (n < 2) {
        return g;
    }
    for (std::size_t i = 1; i + 1 < n; ++i) {
        g[i] = (f[i + 1] - f[i - 1]) / (2.0 * dx);
    }
    g[0] = (f[1] - f[0]) / dx;
    g[n - 1] = (f[n - 1] - f[n - 2]) / dx;
    return g;
}

// Python's modulo (sign of the divisor).
using dsp::npy::pyMod;

// np.unwrap(p) with discont = pi.
inline DVec unwrap(const DVec& p) {
    DVec out(p);
    double correction = 0.0;
    for (std::size_t i = 1; i < p.size(); ++i) {
        const double dd = p[i] - p[i - 1];
        double ddmod = pyMod(dd + kPi, 2.0 * kPi) - kPi;
        if (ddmod == -kPi && dd > 0.0) {
            ddmod = kPi;
        }
        double phCorrect = ddmod - dd;
        if (std::abs(dd) < kPi) {
            phCorrect = 0.0;
        }
        correction += phCorrect;
        out[i] = p[i] + correction;
    }
    return out;
}

// np.convolve(x, k, mode="same"): length max(n, m), centred.
inline DVec convolveSame(const DVec& x, const DVec& k) {
    const std::size_t n = x.size();
    const std::size_t m = k.size();
    if (n == 0 || m == 0) {
        return {};
    }
    const std::size_t len = std::max(n, m);
    const std::size_t start = (std::min(n, m) - 1) / 2;
    DVec out(len, 0.0);
    for (std::size_t o = 0; o < len; ++o) {
        const std::size_t full = o + start; // index into the full convolution
        double s = 0.0;
        const std::size_t jLo = full >= n - 1 ? full - (n - 1) : 0;
        const std::size_t jHi = std::min(full, m - 1);
        for (std::size_t j = jLo; j <= jHi; ++j) {
            s += x[full - j] * k[j];
        }
        out[o] = s;
    }
    return out;
}

// Moving average over n values, like np.convolve(x, ones(n)/n, "same").
inline DVec movingAverageSame(const DVec& x, std::size_t n) {
    if (n <= 1) {
        return x;
    }
    return convolveSame(x, DVec(n, 1.0 / double(n)));
}

inline double median(DVec x) {
    return dsp::npy::median(std::move(x));
}

inline double sum(const DVec& x) {
    return x.empty() ? 0.0 : dsp::npy::pairwiseSum(x.data(), x.size());
}

inline double mean(const DVec& x) {
    return x.empty() ? std::nan("") : sum(x) / double(x.size());
}

// Level in dB as an amplitude factor.
inline double dbToAmp(double db) {
    return std::pow(10.0, db / 20.0);
}

inline DVec toDouble(const FVec& x) {
    return DVec(x.begin(), x.end());
}

inline DVec slice(const DVec& x, std::size_t a, std::size_t b) {
    a = std::min(a, x.size());
    b = std::min(std::max(a, b), x.size());
    return DVec(x.begin() + std::ptrdiff_t(a), x.begin() + std::ptrdiff_t(b));
}

// 1 << ceil(log2(n)) as in the Python code (for n >= 1).
inline std::size_t pow2AtLeast(double n, int extra = 0) {
    const int e = int(std::ceil(std::log2(std::max(n, 1.0)))) + extra;
    return std::size_t(1) << std::max(e, 0);
}

} // namespace styxmtr::pathcheck
