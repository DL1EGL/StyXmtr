// Modulators of the TX path. Port of plutotrx/dsp/modulator.py (the Python
// predecessor in the AdalmPluto project).
//
// SSB via an analytic filter (complex bandpass from 0 to half the rate, times 2),
// CW as keying with raised-cosine edges, AM with carrier (peak 1 at 100 %), FM
// with pre-emphasis (750 us) and a lowpass before the phase integrator.
#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "dsp/filters.h"
#include "dsp/types.h"

namespace styxmtr::dsp {

// The TX modes, and those with a carrier.
const std::vector<std::string>& txModes();
bool isTxMode(const std::string& mode);
bool isCarrierMode(const std::string& mode);

inline constexpr double kDefaultSidebandDb = 80.0;
inline constexpr double kDefaultRiseS = 0.005;
inline constexpr double kAnalyticGain = 2.0;
inline constexpr double kFmDeviationHz = 5'000.0;
// The two selectable deviations: +-2.5 kHz for the 12.5 kHz channel raster
// (DARC band plan 12K F3E), +-5 kHz for 16K0F3E.
inline constexpr double kFmDeviationNarrowHz = 2'500.0;
inline constexpr double kFmAudioHighHz = 3'000.0;
inline constexpr double kFmEmphasisTauS = 750e-6;

int sidebandTaps(double lowHz, double rateHz, double attenuationDb = kDefaultSidebandDb);

class SsbModulator {
public:
    SsbModulator(double rateHz, const std::string& mode = "USB", double lowHz = 300.0,
                 double attenuationDb = kDefaultSidebandDb);
    CVec operator()(const FVec& audio);
    void setMode(const std::string& mode);
    void reset() { tail_.clear(); }
    const std::string& mode() const { return mode_; }
    double lowHz() const { return low_; }
    int taps() const { return int(kernel_.size()); }
    double groupDelayS() const { return (double(kernel_.size()) - 1.0) / 2.0 / rate_; }

private:
    double rate_;
    double low_;
    CDVec upper_;
    CDVec kernel_;
    std::string mode_;
    CDVec tail_;
    std::map<std::size_t, CDVec> spectra_;
};

class CwKeyer {
public:
    explicit CwKeyer(double rateHz, double riseS = kDefaultRiseS);
    // The envelope for the next `samples` values.
    FVec operator()(std::size_t samples);
    // Key immediately: takes effect from the next sample.
    void key(bool on) { down_ = !on; }
    // Sample-accurate keying: the edge takes effect from sample `at`, counted
    // like position(). If `at` is already in the past, it takes effect
    // immediately and counts as late.
    void keyAt(bool on, std::int64_t at);
    // Ramp to zero, schedule emptied; the sample count keeps running.
    void reset();
    bool keyed() const { return !down_; }
    bool silent() const { return pos_ == 0; }
    double envelope() const { return curve_[std::size_t(pos_)]; }
    // How many samples the keyer has delivered so far.
    std::int64_t position() const { return produced_; }
    std::int64_t late() const { return late_; }
    std::size_t scheduled() const { return edges_.size(); }

private:
    int steps_;
    DVec curve_;
    long long pos_ = 0;
    bool down_ = true;
    std::deque<std::pair<std::int64_t, bool>> edges_; // ordered by sample, true = key down
    std::int64_t produced_ = 0;
    std::int64_t late_ = 0;
};

class AmModulator {
public:
    CVec operator()(const FVec& audio) const;
    double groupDelayS() const { return 0.0; }
    void reset() {}
};

class FmModulator {
public:
    explicit FmModulator(double rateHz, double deviationHz = kFmDeviationHz);
    CVec operator()(const FVec& audio);
    void reset();
    // Only +-2.5 or +-5 kHz; the upsampling is dimensioned for +-5 kHz.
    void setDeviation(double deviationHz);
    double deviation() const { return deviation_; }
    double occupiedBandwidthHz() const { return 2.0 * (deviation_ + kFmAudioHighHz); }
    double groupDelayS() const { return (preEmphasis_.groupDelay() + lowpass_.groupDelay()) / rate_; }
    int taps() const { return int(preEmphasis_.size() + lowpass_.size()); }

private:
    double rate_;
    double deviation_;
    Fir preEmphasis_;
    Fir lowpass_;
    double phase_ = 0.0;
};

} // namespace styxmtr::dsp
