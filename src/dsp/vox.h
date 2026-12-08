// Voice control of the transmitter. Port of plutotrx/dsp/vox.py (the Python
// predecessor in the AdalmPluto project).
//
// Level per block (1 ms) as RMS, fast up, back down with 3 ms. Above the
// threshold the VOX keys and then holds for hang_s. The anti-VOX compares with
// the loudspeaker: what is only in the microphone as an echo of the other
// station does not key. The TX audio passes through delayed by the lookahead so
// the first syllable is not cut off.
#pragma once

#include <optional>
#include <utility>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kVoxDefaultThresholdDbfs = -35.0;
inline constexpr double kVoxDefaultHangS = 0.6;
inline constexpr double kVoxDefaultIsolationDb = 20.0;
inline constexpr double kVoxAntiReserveDb = 3.0;
inline constexpr double kVoxSilenceDbfs = -90.0;

struct VoxState {
    bool keyed = false;
    double levelDbfs = kVoxSilenceDbfs;
    double monitorDbfs = kVoxSilenceDbfs;
    double thresholdDbfs = kVoxDefaultThresholdDbfs;
    double hangLeftS = 0.0;
    double marginDb() const { return levelDbfs - thresholdDbfs; }
};

class Vox {
public:
    explicit Vox(double rateHz, double thresholdDbfs = kVoxDefaultThresholdDbfs, double hangS = kVoxDefaultHangS,
                 double lookaheadS = 0.3, double isolationDb = kVoxDefaultIsolationDb, double attackS = 0.003,
                 double blockS = 0.001);

    // Microphone (and optionally loudspeaker, same length) -> delayed audio and whether keyed.
    std::pair<FVec, bool> process(const FVec& audio, const FVec* monitor = nullptr);
    void reset();
    // Adjust during operation without losing the lookahead or dropping PTT.
    void setThreshold(double thresholdDbfs);
    void setHang(double hangS);
    void setIsolation(double isolationDb);
    // Anti-VOX across the propagation delay: the loudspeaker reaches the microphone
    // only after the output, air and input path (a few tens to a hundred ms).
    // The comparison curve therefore holds its peak for `holdS` and then falls
    // with `releaseDbPerS`, like LogRunner's receive meter. 0 = as in the Python
    // version (3 ms back); the Python comparison tests run this way.
    void setMonitorHold(double holdS, double releaseDbPerS);
    VoxState state() const;
    bool keyed() const { return keyed_; }
    double lookaheadS() const { return double(lookahead_) / rate_; }
    long long keyings() const { return keyings_; }

private:
    void decide(const FVec& x, const FVec* monitor);
    void hold(double seconds);

    double rate_;
    double threshold_;
    double hang_;
    double isolation_;
    std::size_t block_;
    double aAttack_;
    std::size_t lookahead_;
    FVec delay_;
    FVec rest_;
    FVec restMonitor_;
    double level_ = 0.0;
    double monitor_ = 0.0;
    double monitorHoldS_ = 0.0;
    double monitorRelease_ = 1.0; // factor per block after the hold time
    double monitorHoldLeft_ = 0.0;
    bool keyed_ = false;
    double hangLeft_ = 0.0;
    long long keyings_ = 0;
};

} // namespace styxmtr::dsp
