// Speech compressor for the TX path. Port of plutotrx/dsp/compressor.py (the
// Python predecessor in the AdalmPluto project). Works block by block (1 ms) in
// the log domain, RMS detector, soft knee, two-stage release (the larger
// reduction wins), gain crossfaded linearly over each block. A remainder shorter
// than one block waits for the next call, even when the compressor is off.
#pragma once

#include "dsp/types.h"

namespace styxmtr::dsp {

struct CompSetting {
    int level = 0;
    double thresholdDbfs = 0.0;
    double ratio = 1.0;
    double makeupDb = 0.0;
    bool active() const { return level > 0; }
};

inline constexpr double kMakeupHeadroomDb = 1.0;

// Maps COMP level 0 to 10 to threshold, ratio and make-up.
CompSetting compSetting(int level, double headroomDb = kMakeupHeadroomDb);
// Distance from peak to RMS in dB.
double crestFactorDb(const FVec& x);

class Compressor {
public:
    explicit Compressor(double rateHz, int level = 0, double blockS = 0.001, double kneeDb = 6.0,
                        double attackS = 0.003, double releaseFastS = 0.080, double releaseSlowS = 0.400);

    FVec operator()(const FVec& audio);
    void setLevel(int level) { setting_ = compSetting(level); }
    int level() const { return setting_.level; }
    const CompSetting& setting() const { return setting_; }
    double gainReductionDb() const { return gr_; }
    // Largest reduction since the last call, then reset.
    double readMeter();
    void reset();
    double reductionDb(double levelDbfs) const;
    std::size_t block() const { return block_; }

private:
    [[maybe_unused]] double rate_; // stored as in Python; Clang warns otherwise
    double knee_;
    std::size_t block_;
    double aAttack_;
    double aFast_;
    double aSlow_;
    CompSetting setting_;
    FVec rest_;
    double grFast_ = 0.0;
    double grSlow_ = 0.0;
    double gr_ = 0.0;
    double grPeak_ = 0.0;
};

} // namespace styxmtr::dsp
