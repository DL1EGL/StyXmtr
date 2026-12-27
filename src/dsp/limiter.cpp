#include "dsp/limiter.h"

#include <stdexcept>

#include "dsp/npy.h"

namespace styxmtr::dsp {

Limiter::Limiter(double thresholdDbfs)
    : thresholdDbfs_(thresholdDbfs), threshold_(std::pow(10.0, thresholdDbfs / 20.0)) {
    if (thresholdDbfs >= 0.0) {
        throw std::invalid_argument("die Schwelle muss unter 0 dBFS liegen");
    }
}

FVec Limiter::operator()(const FVec& block) {
    const double reserve = 1.0 - threshold_;
    FVec out = block;
    for (std::size_t i = 0; i < block.size(); ++i) {
        const double x = block[i];
        const double size = std::abs(x);
        if (size > threshold_) {
            ++limited_;
            const double sign = x > 0.0 ? 1.0 : (x < 0.0 ? -1.0 : 0.0);
            out[i] = float(sign * (threshold_ + reserve * std::tanh((size - threshold_) / reserve)));
        }
    }
    return out;
}

CVec Limiter::operator()(const CVec& block) {
    const double reserve = 1.0 - threshold_;
    const double below = surelyBelow(threshold_);
    CVec out = block;
    for (std::size_t i = 0; i < block.size(); ++i) {
        const cd x(block[i]);
        if (std::norm(x) < below) {
            continue;
        }
        const double size = std::abs(x);
        if (size > threshold_) {
            ++limited_;
            const cd direction = npy::divide(x, size); // as numpy does (reciprocal)
            const cd y = direction * (threshold_ + reserve * std::tanh((size - threshold_) / reserve));
            out[i] = cf(float(y.real()), float(y.imag()));
        }
    }
    return out;
}

} // namespace styxmtr::dsp
