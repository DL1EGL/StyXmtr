// Upsampling and NCO of the TX path. Port of plutotrx/dsp/resample.py
// (Interpolator, plan_interpolation; the Python predecessor in the AdalmPluto
// project) and of the C code in AdalmPluto/native/decim/upconv.c that the Python
// version transmits with.
//
// Multi-stage, in polyphase form: output q*f+k of a stage is
// f * sum_m h[k + m*f] * x[q - m], computed in float. The NCO rotates the last
// stage in the same pass with a phasor in double that is rebuilt from cos/sin
// every 4096 values. The Nco owns the phase: it must stay continuous across a
// switch between narrow (SSB) and wide (FM) upsampling.
#pragma once

#include <vector>

#include "dsp/resample.h"
#include "dsp/types.h"

namespace styxmtr::dsp {

// Stages for the upsampling, largest factor first; twos and threes merged up
// to 8 (plan_interpolation).
std::vector<int> planInterpolation(int factor);

class Interpolator {
public:
    Interpolator(double rateInHz, int factor, double signalHz = 4'000.0, double attenuationDb = 80.0);

    // Upsample and shift by nco.shift(); the Nco's phase keeps running.
    CVec shifted(const CVec& block, Nco& nco);
    // Upsample only.
    CVec operator()(const CVec& block);
    void reset();

    int total() const { return total_; }
    const std::vector<int>& stages() const { return stages_; }
    std::vector<int> taps() const;
    double latencyS() const;
    double rateOutHz() const { return rateOut_; }

private:
    struct Stage {
        int factor = 1;
        int length = 0;         // taps per phase
        int taps = 0;           // length of the filter
        FVec phases;            // factor * length, phase k reversed starting at k*length
        FVec re;                // history (length - 1), then the block
        FVec im;
    };
    CVec run(const CVec& block, double phase, double step);

    double rateIn_;
    double rateOut_;
    std::vector<int> stages_;
    std::vector<Stage> firs_;
    int total_ = 1;
};

} // namespace styxmtr::dsp
