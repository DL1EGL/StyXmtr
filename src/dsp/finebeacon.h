// Applies the beacon correction time-aligned. Port of plutotrx/dsp/finebeacon.py
// (the Python predecessor in the AdalmPluto project).
//
// A beacon measurement describes the time that has just passed; its result comes
// too late. This block holds the baseband back by delay_s until the measurement
// for exactly this moment is available, and then rotates it by the difference
// between the measurement (linear between track points) and the correction the
// NCO had already applied when computing this chunk.
// With a locked PLL this runs in every mode (hold-back 0, in USB-D, LSB-D and RADE
// 0.15 s); without one, only in RADE with the raw measurements.
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kFineDelayMarginS = 0.25;

// How long to hold back: 1.5 measuring intervals plus a margin.
double fineDelayFor(double measureSeconds);

class FineBeaconCorrector {
public:
    // ifPerOffset: how many Hz the signal position in the baseband moves when the
    // beacon offset moves by 1 Hz. lagIn: latency of the chain up to this point in
    // samples at the device rate.
    FineBeaconCorrector(double audioRateHz, double inputRateHz, double delayS, double ifPerOffset, double lagIn = 0.0);

    void reset();
    // A chunk of baseband from the device block starting at index with sizeIn
    // samples. Returns the same number of samples, delay_s older.
    CVec operator()(const CVec& z, std::int64_t index, std::int64_t sizeIn, double appliedOffsetHz,
                    const std::vector<std::pair<double, double>>& track);

    double delayS() const { return delayS_; }

private:
    double audioRate_;
    double inputPerAudio_;
    double delayS_;
    double ifPerOffset_;
    double lagIn_;
    std::size_t n_;
    CVec buf_;
    std::vector<double> pos_; // NaN: position unknown (initial fill)
    std::deque<std::pair<double, double>> applied_;
    double phase_ = 0.0;
    std::optional<double> base_;
    std::int64_t count_ = 0;
    std::optional<std::int64_t> nextIndex_;
};

} // namespace styxmtr::dsp
