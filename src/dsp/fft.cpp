#include "dsp/types.h"

#ifdef _MSC_VER
#pragma warning(push, 0)
#elif defined(__GNUC__) && !defined(__clang__)
// GCC 15 (Ubuntu 26.04) loses track of multi_iter when inlining and reports
// "may be used uninitialized" inside pocketfft; the iterator is set in its
// constructor. Only for this header, -Werror stays for our own code.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
// Keep the plans (factors and twiddle tables) instead of building them on every
// call: the scope alone runs up to 47 FFTs of 65536 points a second. pocketfft
// keeps the 16 most recently used lengths per plan type, guarded by a mutex;
// the results stay bit-identical.
#define POCKETFFT_CACHE_SIZE 16
#include "pocketfft_hdronly.h"
#ifdef _MSC_VER
#pragma warning(pop)
#elif defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace styxmtr::dsp {

std::size_t nextPow2(std::size_t n) {
    std::size_t p = 1;
    while (p < n) {
        p <<= 1;
    }
    return p;
}

CDVec fft(const CDVec& x, std::size_t n) {
    CDVec in(n, cd(0.0, 0.0));
    std::copy_n(x.begin(), std::min(n, x.size()), in.begin());
    CDVec out(n);
    if (n == 0) {
        return out;
    }
    pocketfft::c2c<double>({n}, {sizeof(cd)}, {sizeof(cd)}, {0}, pocketfft::FORWARD, in.data(), out.data(), 1.0);
    return out;
}

CVec fftFloat(const CVec& x) {
    const std::size_t n = x.size();
    CVec out(n);
    if (n == 0) {
        return out;
    }
    pocketfft::c2c<float>({n}, {sizeof(cf)}, {sizeof(cf)}, {0}, pocketfft::FORWARD, x.data(), out.data(), 1.0f);
    return out;
}

CVec fftFloat(const CVec& x, std::size_t n) {
    CVec in(n, cf(0.0f, 0.0f));
    std::copy_n(x.begin(), std::min(n, x.size()), in.begin());
    return fftFloat(in);
}

CVec ifftFloat(const CVec& x) {
    const std::size_t n = x.size();
    CVec out(n);
    if (n == 0) {
        return out;
    }
    pocketfft::c2c<float>({n}, {sizeof(cf)}, {sizeof(cf)}, {0}, pocketfft::BACKWARD, x.data(), out.data(),
                          static_cast<float>(1.0 / double(n)));
    return out;
}

CDVec ifft(const CDVec& x) {
    const std::size_t n = x.size();
    CDVec out(n);
    if (n == 0) {
        return out;
    }
    pocketfft::c2c<double>({n}, {sizeof(cd)}, {sizeof(cd)}, {0}, pocketfft::BACKWARD, x.data(), out.data(),
                           1.0 / double(n));
    return out;
}

CDVec rfft(const DVec& x) {
    const std::size_t n = x.size();
    CDVec out(n / 2 + 1);
    if (n == 0) {
        return out;
    }
    pocketfft::r2c<double>({n}, {sizeof(double)}, {sizeof(cd)}, 0, pocketfft::FORWARD, x.data(), out.data(), 1.0);
    return out;
}

DVec irfft(const CDVec& spectrum, std::size_t n) {
    // numpy takes n/2+1 values: pad or truncate.
    CDVec in(n / 2 + 1, cd(0.0, 0.0));
    std::copy_n(spectrum.begin(), std::min(in.size(), spectrum.size()), in.begin());
    DVec out(n);
    if (n == 0) {
        return out;
    }
    pocketfft::c2r<double>({n}, {sizeof(cd)}, {sizeof(double)}, 0, pocketfft::BACKWARD, in.data(), out.data(),
                           1.0 / double(n));
    return out;
}

} // namespace styxmtr::dsp
