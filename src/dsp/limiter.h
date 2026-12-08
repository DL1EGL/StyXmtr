// Soft limiting to full scale. Port of plutotrx/dsp/limiter.py (the Python
// predecessor in the AdalmPluto project). Below the threshold everything stays
// as it is; above it the excess runs through tanh and ends asymptotically at
// 1.0. For complex signals the envelope |z| is limited and the phase is kept:
// the Pluto's DAC clips I and Q separately.
#pragma once

#include <cstdint>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kDefaultLimitDbfs = -1.0;

class Limiter {
public:
    explicit Limiter(double thresholdDbfs = kDefaultLimitDbfs);

    FVec operator()(const FVec& block);
    CVec operator()(const CVec& block);
    void reset() { limited_ = 0; }
    double thresholdDbfs() const { return thresholdDbfs_; }
    // How many values were limited. If it keeps growing, the level control is set too high.
    std::int64_t limited() const { return limited_; }

private:
    double thresholdDbfs_;
    double threshold_;
    std::int64_t limited_ = 0;
};

} // namespace styxmtr::dsp
