// Channel filter, AGC, demodulation, limiter, output. Ports of channel.py, agc.py,
// demod.py, limiter.py and output.py from plutotrx/dsp/ (the Python predecessor in
// the AdalmPluto project).
#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <string>

#include "dsp/filters.h"
#include "dsp/limiter.h"

namespace styxmtr::dsp {

struct FilterPreset {
    std::string name;
    double transitionHz;
    double attenuationDb;
    std::optional<double> lowHz;
    std::optional<double> highHz;
    std::optional<double> bandwidthHz; // set: CW
    bool twoSided = false;
    bool isCw() const { return bandwidthHz.has_value(); }
    std::pair<double, double> passband(double pitchHz, std::optional<double> bandwidth) const;
};

const std::vector<FilterPreset>& filterPresets();
const FilterPreset& filterPreset(const std::string& name);
double noiseBandwidth(const CDVec& taps, double rateHz, std::size_t nfft = std::size_t(1) << 18);

class ChannelFilter {
public:
    ChannelFilter(double rateHz, const std::string& preset = "ssb_standard", double pitchHz = 600.0,
                  const std::string& sideband = "USB", std::optional<double> bandwidthHz = {}, double fadeS = 0.021,
                  bool alignDelay = true);
    void setSideband(const std::string& sideband);
    void setPreset(const std::string& preset, std::optional<double> bandwidthHz = {});
    void setBandwidth(double hz);
    CVec operator()(const CVec& z);
    void reset();
    std::pair<double, double> passband() const { return passband_; }
    // The passband in the complex baseband: mirrored for LSB.
    std::pair<double, double> basebandPassband() const {
        if (sideband_ == "LSB") {
            return {-passband_.second, -passband_.first};
        }
        return passband_;
    }
    double bandwidth() const { return passband_.second - passband_.first; }
    double noiseBandwidthHz() const { return noiseBandwidth_; }
    double groupDelayS() const;
    const std::string& preset() const { return preset_->name; }

private:
    void design();
    CDVec kernel(double middle, double width, int taps, double beta) const;

    double rate_;
    double pitch_;
    bool alignDelay_;
    int fadeSamples_;
    std::unique_ptr<Fir> fir_;
    std::unique_ptr<Fir> old_;
    std::string sideband_;
    const FilterPreset* preset_;
    std::optional<double> bandwidth_;
    int referenceTaps_;
    int fadeRest_ = 0;
    std::pair<double, double> passband_{0.0, 0.0};
    double noiseBandwidth_ = 0.0;
};

class Agc {
public:
    Agc(double rateHz, const std::string& mode = "ssb_mittel", double targetDbfs = -3.0, double lookaheadS = 0.005,
        double blockS = 0.001, double maxGainDb = 60.0, double thresholdDb = 20.0,
        std::optional<double> noiseFloorDbfsPerHz = {}, double bandwidthHz = 2400.0, double noiseWindowS = 3.0);
    void setMode(const std::string& mode);
    void setBandwidth(double hz);
    void setNoiseFloor(std::optional<double> v) { noiseFloor_ = v; }
    std::optional<double> noiseLevelDbfs() const;
    double maxGainDb() const;
    double gainDb() const { return gainDb_; }
    bool estimateCapsGain = true;
    // For signals without pauses (data modes, the carrier of AM): the estimated noise
    // stays where it is while a signal lies above it. Otherwise the sliding minimum
    // takes the signal itself for noise after three seconds and turns it down.
    // Only matters without a calibrated noise floor.
    void setHoldNoise(bool on);
    // The noise changes by this much from now on (another receive gain): the held value
    // moves along, a running signal stays in the way of a new estimate.
    void shiftNoise(double db);
    void forgetNoise(); // another band: estimate anew
    // A gain set by hand instead of the control; empty = the control works again and goes
    // on from there. The noise is still measured, for the S/N.
    void setManualGain(std::optional<double> db);
    CVec operator()(const CVec& block);
    void reset();

private:
    std::optional<double> estimatedNoise() const;
    void feedNoise(double rms);
    void holdNoise();
    void follow(double peak, int toPeak);

    double rate_;
    double targetDbfs_;
    double target_;
    double thresholdDb_;
    double absoluteMaxGainDb_;
    double bandwidth_;
    std::optional<double> noiseFloor_;
    int block_;
    int lookaheadBlocks_;
    int smoothCount_;
    DVec smoothRing_;
    int smoothIndex_ = 0;
    double smoothSum_ = 0.0;
    int smoothFull_ = 0;
    int subWindows_ = 8;
    int windowLength_;
    std::deque<double> minima_;
    double windowMin_;
    int windowRest_;
    bool holdNoise_ = false;
    std::optional<double> heldNoise_; // rms, like minima_
    std::optional<double> manualGainDb_;
    std::string mode_;
    double aAttack_ = 0.0;
    double aDecay_ = 0.0;
    int hangBlocks_ = 0;
    CVec rest_;
    std::deque<CVec> waiting_;
    std::deque<double> peaks_;
    double gainDb_ = 0.0;
    int hold_ = 0;
    bool primed_ = false;
};

class AmDemodulator {
public:
    FVec operator()(const CVec& z);
    void reset() { carrier_.reset(); }

private:
    double gain_ = 2.0;
    double smoothing_ = 0.2;
    std::optional<double> carrier_;
};

// FIR kernel of the receiver de-emphasis (inverse of the transmitter
// pre-emphasis, 0 dB at 1 kHz); emphasis_taps(rise=False) in demod.py.
// NFM 750 us, WFM 50 us.
DVec emphasisFallTaps(double rateHz, double tauS, int numtaps = 511);
// The same with rise=true: the transmitter pre-emphasis (FM modulator).
DVec emphasisTaps(double rateHz, bool rise, double tauS, int numtaps = 511);

class FmDemodulator {
public:
    FmDemodulator(double rateHz, double deviationHz = 5000.0, double peak = 0.31622776601683794);
    FVec operator()(const CVec& z);
    void reset();
    // Deviation of the other station: +-5 kHz (16K0F3E) or +-2.5 kHz on the 12.5 kHz raster.
    void setDeviation(double deviationHz);
    double deviation() const { return deviation_; }

private:
    double rate_;
    double deviation_;
    double peak_;
    Fir audio_;
    cd last_{0.0, 0.0};
};

class Output {
public:
    explicit Output(double rateHz) : rate_(rateHz) {}
    // speech: the speech measure of the noise reduction (0..1), only for the voice squelch.
    FVec operator()(const FVec& audio, std::optional<double> snrDb, double speech = 0.0);
    void setVolume(double factor);
    void setThresholdDb(std::optional<double> db);
    // Voice squelch: opens only on speech, plus the level threshold if one is set.
    void setVoice(bool on);
    bool voice() const { return voice_; }
    // The speech measure at which it opens and down to which it stays open.
    // Measured (tst_dsp sprachSquelch): noise 0.18 on average, at most 0.25;
    // syllables at 10 dB S/N 0.4 to 0.65; a steady tone after 2 s 0.15.
    static constexpr double kSpeechOpen = 0.38;
    static constexpr double kSpeechHold = 0.28;
    double volume() const { return volume_; }
    void reset();

private:
    void decide(std::optional<double> snrDb, double speech, std::size_t samples);
    double rate_;
    double fadeS_ = 0.01;
    double hangS_ = 0.35;
    // Stays open longer with speech, so it does not close between two words.
    double voiceHangS_ = 1.0;
    bool voice_ = false;
    double hysteresisDb_ = 3.0;
    double volume_ = 1.0;
    std::optional<double> thresholdDb_;
    double gain_ = 1.0;
    bool open_ = true;
    long long sinceOk_ = 0;
};

} // namespace styxmtr::dsp
