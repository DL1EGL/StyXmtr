// Peak control on the envelope. Port of plutotrx/dsp/alc.py (the Python
// predecessor in the AdalmPluto project). Only downwards (at most 0 dB), with
// lookahead: a block waits until the following ones have been seen, so the
// reduction is in place before the peak. Attack, hold and release per block
// (1 ms), gain crossfaded linearly in dB over the block.
#pragma once

#include <cstdint>
#include <deque>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kAlcMaxGainDb = 0.0;

class Alc {
public:
    Alc(double rateHz, double targetDbfs, double lookaheadS = 0.005, double blockS = 0.001, double attackS = 0.003,
        double hangS = 0.050, double releaseS = 0.250);

    CVec operator()(const CVec& block);
    void reset();
    double gainDb() const { return gainDb_; }
    double reductionDb() const { return -gainDb_; }
    double latencyS() const { return double(lookahead_ * block_) / rate_; }
    // Largest reduction since the last reading, then reset.
    double readMeter();
    std::int64_t acted() const { return acted_; }

private:
    void follow(double peak, std::size_t untilPeak);
    void apply(const CVec& piece, double fromDb, double toDb, CVec& out) const;

    double rate_;
    double target_;
    std::size_t block_;
    std::size_t lookahead_;
    double aAttack_;
    double aRelease_;
    int hangBlocks_;
    double gainDb_ = kAlcMaxGainDb;
    int hold_ = 0;
    CVec rest_;
    std::deque<CVec> waiting_;
    std::deque<double> peaks_;
    bool primed_ = false;
    double peakReduction_ = 0.0;
    std::int64_t acted_ = 0;
};

} // namespace styxmtr::dsp
