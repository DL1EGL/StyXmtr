// Level and noise floor of an I/Q block. Port of the part of plutotrx/iq/measure.py (the Python
// predecessor in the AdalmPluto project) that calibration needs.
#pragma once

#include <string>
#include <vector>

#include "core/noise_profile.h"
#include "dsp/types.h"
#include "iq/recording.h"

namespace styxmtr::iq {

inline constexpr std::size_t kDefaultNfft = 65'536;
inline constexpr double kClipLimit = 1e-4;

struct LevelReport {
    std::int64_t samples = 0;
    double rmsDbfs = -300.0;
    double peakDbfs = -300.0;
    double clippedFraction = 0.0;
    double dcDbfs = -300.0;
    double headroomDb() const { return -peakDbfs; }
};

// Throws std::invalid_argument for an empty block.
LevelReport measureLevels(const dsp::CVec& block);

struct NoiseFloor {
    double dbfsPerHz = -300.0;
    double rejected = 1.0;
    double gainDb = 0.0;
    double seconds = 0.0;
    std::string region = "Transponder";
    // Only when measured inside the transponder: the noise per 5 kHz along the
    // downlink, relative to dbfsPerHz (see core/noise_profile.h).
    core::NoiseProfile profile;
};

inline constexpr double kNoiseProfileStepHz = 5'000.0;

// Noise floor as power density, with signals removed iteratively;
// measured inside the transponder if enough of it lies within the window.
NoiseFloor measureNoiseFloor(const dsp::CVec& block, const IqMeta& meta, double gainDb = 0.0,
                             std::size_t nfft = kDefaultNfft, double rejectFactor = 8.0, int rounds = 6,
                             bool inBandOnly = true);

} // namespace styxmtr::iq
