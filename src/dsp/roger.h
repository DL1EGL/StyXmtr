// Roger peep (Quindar 2475 Hz, 250 ms) and tuning aids (1 kHz tone, two-tone
// 700/1900 Hz, pulse). Port of plutotrx/dsp/roger.py and plutotrx/dsp/tune.py
// (the Python predecessor in the AdalmPluto project). Noise and speech-shaped
// noise up to 3000 Hz exist only here.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kQuindarHz = 2'475.0;
inline constexpr double kQuindarS = 0.250;
inline constexpr double kRogerLevelMinDb = -60.0;
inline constexpr double kRogerLevelMaxDb = 0.0;
inline constexpr double kRogerLevelDefaultDb = -10.0;
const std::vector<std::string>& rogerPeeps(); // "off", "quindar"

class RogerTone {
public:
    RogerTone(double rateHz, const std::string& name = "quindar", double levelDb = 0.0);
    // The next `count` values; zeros after the end.
    FVec operator()(std::size_t count);
    bool done() const { return n_ >= total_; }
    double durationS() const { return double(total_) / rate_; }

private:
    double rate_;
    double amplitude_;
    long long total_;
    long long n_ = 0;
};

class Fir;

// "sine1000", "twotone", "pulse", "noise", "speech"
const std::vector<std::string>& tuneSignals();

class TuneTone {
public:
    TuneTone(double rateHz, const std::string& signal = "sine1000");
    // Plays `samples` once, then silence (the measuring frame of the TX offset
    // calibration); signal() names it `signal`.
    TuneTone(double rateHz, const std::string& signal, FVec samples);
    ~TuneTone();
    FVec operator()(std::size_t samples);
    void reset() { n_ = 0; }
    double elapsedS() const { return double(n_) / rate_; }
    const std::string& signal() const { return signal_; }

private:
    double rate_;
    std::string signal_;
    long long n_ = 0;
    FVec once_;                        // set: play this once instead of a signal
    std::uint64_t seed_ = 0x5eed;      // noise: splitmix64
    std::unique_ptr<Fir> lowpass_;     // noise: up to 3000 Hz
    double speechHp_ = 0.0;            // speech noise: state of the 100 Hz highpass
    double speechLp_ = 0.0;            // speech noise: state of the 500 Hz lowpass
    double noiseGain_ = 1.0;           // to kNoiseRms after all filters
    double gauss();
    FVec noiseBlock(std::size_t samples);
};

} // namespace styxmtr::dsp
