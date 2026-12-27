// Basic types and FFT of the signal processing.
//
// The FFT is pocketfft, the same one numpy uses. The results can therefore be
// checked very tightly against the Python version (contract/golden.json).
#pragma once

#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

namespace styxmtr::dsp {

using cf = std::complex<float>;
using cd = std::complex<double>;
using CVec = std::vector<cf>;
using DVec = std::vector<double>;
using FVec = std::vector<float>;
using CDVec = std::vector<cd>;

inline constexpr double kPi = 3.14159265358979323846;

// Below this |z|^2 the value is certainly not above `threshold`, whatever the
// rounding: spares the expensive std::abs (hypot) for nearly every TX sample.
inline double surelyBelow(double threshold) {
    return threshold * threshold * (1.0 - 1e-12);
}

// Like np.fft.fft(x, n): x zero-padded (or truncated) to n.
CDVec fft(const CDVec& x, std::size_t n);
// Like np.fft.fft on complex64 (numpy 2 then computes in float32).
CVec fftFloat(const CVec& x);
// The same with length n (np.fft.fft(x, n) on complex64).
CVec fftFloat(const CVec& x, std::size_t n);
// np.fft.ifft on complex64 (with 1/n, in float32).
CVec ifftFloat(const CVec& x);
// Like np.fft.ifft (with 1/n).
CDVec ifft(const CDVec& x);
// Like np.fft.rfft(x): n/2+1 values.
CDVec rfft(const DVec& x);
// Like np.fft.irfft(X, n) (with 1/n).
DVec irfft(const CDVec& spectrum, std::size_t n);

// Like Python's round(): at .5 to the even number (12.5 -> 12). std::lround
// rounds away from zero; found in OM-LSA (0.1 s / 384 samples = 12.5 frames).
inline long pyRound(double x) {
    return static_cast<long>(std::nearbyint(x));
}

// Smallest power of two >= n.
std::size_t nextPow2(std::size_t n);

} // namespace styxmtr::dsp
