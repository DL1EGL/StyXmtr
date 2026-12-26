// NCO, decimator and fractional-rate resampler. Port of nco.py, resample.py and the
// C decimator (native/decim/decim.c) from plutotrx (the Python predecessor in the
// AdalmPluto project).
#pragma once

#include <map>
#include <utility>

#include "dsp/filters.h"

namespace styxmtr::dsp {

inline constexpr double kAudioRateHz = 48'000.0;

class Nco {
public:
    explicit Nco(double rateHz, double shiftHz = 0.0);
    void setShift(double hz); // throws std::invalid_argument above half the sample rate
    double shift() const { return shift_; }
    double rate() const { return rate_; }
    void reset() { phase_ = 0.0; }
    // Returns (start phase, step) and advances by `size` samples.
    std::pair<double, double> advance(std::size_t size);
    CVec operator()(const CVec& block);

private:
    const CVec& rotation(double step, std::size_t size);

    double rate_;
    double phase_ = 0.0;
    double shift_ = 0.0;
    std::map<std::pair<double, std::size_t>, CVec> rotations_;
};

std::vector<int> planStages(double rateHz, double targetHz = kAudioRateHz);
// Splits n into factors of 7, 5, 4, 3, 2, largest first; empty if that is not
// possible (_zerlegen in resample.py).
std::vector<int> splitFactors(int n);

// The golden data of the contract (resample.py) were made with intermediate
// stages that cut at 80 % of their own Nyquist limit; the decimator here makes
// them only as sharp as the output band needs (Decimator::build). The contract
// tests switch the old design on for their duration, so that they still check
// everything after it to the bit. Only for tests.
class ContractStages {
public:
    ContractStages();
    ~ContractStages();
    ContractStages(const ContractStages&) = delete;
    ContractStages& operator=(const ContractStages&) = delete;
    static bool on();
};

// One output value of a FIR stage: taps (already reversed) times the real and the
// imaginary part, `size` values each, no alignment needed. x86-64 uses SSE2, four
// values at a time; elsewhere the plain loop runs. The two add up in a different
// order and so differ in the last digits of a float.
void firPoint(const float* taps, const float* re, const float* im, std::size_t size, float& outRe, float& outIm);

// Like the C decimator: direct convolution in float, stage by stage.
class Decimator {
public:
    explicit Decimator(double rateHz, double targetHz = kAudioRateHz, double finalCutoffHz = 20'000.0,
                       double transition = 0.2);
    // With given stages (WFM: down to the IF instead of down to 48 kHz).
    Decimator(double rateHz, std::vector<int> stages, double finalCutoffHz, double transition = 0.2);
    CVec operator()(const CVec& block);
    void reset();
    double rateOut() const { return rateOut_; }
    const std::vector<int>& stages() const { return stages_; }
    // Delay in input samples (for the fine correction).
    double delayIn() const;

private:
    void build(double finalCutoffHz, double transition);

    struct Stage {
        int factor;
        FVec taps; // reversed
        FVec re;
        FVec im;
        int phase = 0;
    };
    double rateIn_;
    double rateOut_;
    std::vector<int> stages_;
    std::vector<Stage> firs_;
};

class FractionalResampler {
public:
    FractionalResampler(double rateInHz, double rateOutHz = kAudioRateHz, int half = 8, int phases = 512);
    CVec operator()(const CVec& block);
    void reset();

private:
    double step_;
    int half_;
    int phases_;
    std::vector<DVec> kernel_;
    CDVec hist_;
    double pos_;
};

} // namespace styxmtr::dsp
