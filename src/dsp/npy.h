// Small replicas of numpy functions, used where the beacon tracking decides at
// thresholds and must therefore compute exactly like the Python version:
// pairwise sum (np.sum, np.mean), median, standard deviation, fftfreq.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::npy {

// Python's float % (math: the result has the sign of m). A zero result keeps
// the sign fmod gives it; np.mod would return +0.0 / -0.0 by the sign of m.
inline double pyMod(double x, double m) {
    double r = std::fmod(x, m);
    if (r != 0.0 && ((m < 0) != (r < 0))) {
        r += m;
    }
    return r;
}

// np.interp(x, xp, fp) for a single value; xp ascending, not empty.
inline double interp(double x, const std::vector<double>& xp, const std::vector<double>& fp) {
    if (x < xp.front()) {
        return fp.front();
    }
    if (x >= xp.back()) {
        return fp.back();
    }
    const auto j = std::size_t(std::upper_bound(xp.begin(), xp.end(), x) - xp.begin()) - 1;
    if (xp[j] == x) {
        return fp[j];
    }
    const double slope = (fp[j + 1] - fp[j]) / (xp[j + 1] - xp[j]);
    return slope * (x - xp[j]) + fp[j];
}

// np.add.reduce on float64: pairwise in blocks of 8, halved above 128
// (pairwise_sum in numpy/_core/src/umath/loops_utils.h.src).
inline double pairwiseSum(const double* a, std::size_t n, std::size_t stride = 1) {
    if (n < 8) {
        double res = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            res += a[i * stride];
        }
        return res;
    }
    if (n <= 128) {
        double r[8];
        for (int j = 0; j < 8; ++j) {
            r[j] = a[std::size_t(j) * stride];
        }
        std::size_t i = 8;
        for (; i < n - (n % 8); i += 8) {
            for (int j = 0; j < 8; ++j) {
                r[j] += a[(i + std::size_t(j)) * stride];
            }
        }
        double res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; ++i) {
            res += a[i * stride];
        }
        return res;
    }
    std::size_t n2 = n / 2;
    n2 -= n2 % 8;
    return pairwiseSum(a, n2, stride) + pairwiseSum(a + n2 * stride, n - n2, stride);
}

// The same for complex128: numpy counts scalars there (real and imaginary part).
inline cd pairwiseSum(const cd* a, std::size_t count) {
    const auto* s = reinterpret_cast<const double*>(a);
    const std::size_t n = 2 * count;
    if (n < 8) {
        double rr = 0.0;
        double ri = 0.0;
        for (std::size_t i = 0; i < n; i += 2) {
            rr += s[i];
            ri += s[i + 1];
        }
        return {rr, ri};
    }
    if (n <= 128) {
        double r[8];
        for (int j = 0; j < 8; ++j) {
            r[j] = s[j];
        }
        std::size_t i = 8;
        for (; i < n - (n % 8); i += 8) {
            for (int j = 0; j < 8; ++j) {
                r[j] += s[i + std::size_t(j)];
            }
        }
        double rr = (r[0] + r[2]) + (r[4] + r[6]);
        double ri = (r[1] + r[3]) + (r[5] + r[7]);
        for (; i < n; i += 2) {
            rr += s[i];
            ri += s[i + 1];
        }
        return {rr, ri};
    }
    std::size_t n2 = n / 2;
    n2 -= n2 % 8;
    return pairwiseSum(a, n2 / 2) + pairwiseSum(a + n2 / 2, count - n2 / 2);
}

// Complex divided by real, like numpy (Smith): multiplied by the reciprocal,
// not divided; that can differ in the last digit.
inline cd divide(const cd& a, double b) {
    const double scale = 1.0 / b;
    return {a.real() * scale, a.imag() * scale};
}

// np.add.reduce on float32: the same pairing, computed in float32.
inline float pairwiseSumF(const float* a, std::size_t n) {
    if (n < 8) {
        float res = 0.0f;
        for (std::size_t i = 0; i < n; ++i) {
            res += a[i];
        }
        return res;
    }
    if (n <= 128) {
        float r[8];
        for (int j = 0; j < 8; ++j) {
            r[j] = a[j];
        }
        std::size_t i = 8;
        for (; i < n - (n % 8); i += 8) {
            for (int j = 0; j < 8; ++j) {
                r[j] += a[i + std::size_t(j)];
            }
        }
        float res = ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
        for (; i < n; ++i) {
            res += a[i];
        }
        return res;
    }
    std::size_t n2 = n / 2;
    n2 -= n2 % 8;
    return pairwiseSumF(a, n2) + pairwiseSumF(a + n2, n - n2);
}

// np.mean on float32: sum in float32, divided in float32.
inline float meanF(const std::vector<float>& x) {
    return x.empty() ? 0.0f : pairwiseSumF(x.data(), x.size()) / static_cast<float>(x.size());
}

inline double mean(const std::vector<double>& x) {
    return x.empty() ? 0.0 : pairwiseSum(x.data(), x.size()) / double(x.size());
}

inline cd mean(const std::vector<cd>& x) {
    return x.empty() ? cd(0.0, 0.0) : divide(pairwiseSum(x.data(), x.size()), double(x.size()));
}

// np.std (ddof 0): subtract the mean, square, average, square root.
inline double stdPop(const std::vector<double>& x) {
    if (x.empty()) {
        return 0.0;
    }
    const double m = mean(x);
    std::vector<double> d(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double v = x[i] - m;
        d[i] = v * v;
    }
    return std::sqrt(pairwiseSum(d.data(), d.size()) / double(d.size()));
}

// np.median: for an even count, the mean of the two middle values.
inline double median(std::vector<double> x) {
    if (x.empty()) {
        return 0.0;
    }
    const std::size_t mid = x.size() / 2;
    std::nth_element(x.begin(), x.begin() + std::ptrdiff_t(mid), x.end());
    const double upper = x[mid];
    if (x.size() % 2 == 1) {
        return upper;
    }
    const double lower = *std::max_element(x.begin(), x.begin() + std::ptrdiff_t(mid));
    return (lower + upper) / 2.0;
}

// np.fft.fftfreq(n, d): k * (1 / (n * d)), first the positive, then the negative ones.
inline std::vector<double> fftfreq(std::size_t n, double d = 1.0) {
    std::vector<double> out(n);
    const double val = 1.0 / (double(n) * d);
    const std::size_t positive = (n - 1) / 2 + 1;
    for (std::size_t k = 0; k < positive; ++k) {
        out[k] = double(k) * val;
    }
    for (std::size_t k = positive; k < n; ++k) {
        out[k] = -double(n / 2 - (k - positive)) * val;
    }
    return out;
}

// Index of the first largest value (np.argmax).
inline std::size_t argmax(const std::vector<double>& x) {
    return std::size_t(std::max_element(x.begin(), x.end()) - x.begin());
}

// int(np.ceil(np.log2(n))) for n >= 1.
inline int ceilLog2(double n) {
    return int(std::ceil(std::log2(n)));
}

} // namespace styxmtr::dsp::npy
