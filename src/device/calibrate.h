// Calibrates gain and noise floor. Port of plutotrx/calibrate.py (the Python
// predecessor in the AdalmPluto project).
//
// 1. The gain by the peak: stepped; among those that do not clip, the one
//    whose headroom to full scale is closest to 10 dB is taken.
// 2. The noise floor at exactly this gain, over several runs; the spread is
//    the verdict on the measurement itself.
//
// Measurement is done against the occupied transponder: the dish must be
// aligned and the beacons must be visible. It never transmits.
#pragma once

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/noise_profile.h"
#include "device/backend.h"
#include "wire/value.h"

namespace styxmtr::device {

inline constexpr double kPeakHeadroomDb = 10.0;
inline const std::vector<double> kCalibrationGainsDb = {30.0, 34.0, 38.0, 42.0, 46.0, 50.0};
inline constexpr int kCalibrationRuns = 4;
inline constexpr double kScatterLimitDb = 0.3;
inline constexpr double kCalibrationSeconds = 2.0;

struct GainStep {
    double gainDb = 0.0;
    double peakDbfs = 0.0;
    double headroomDb = 0.0;
    double rmsDbfs = 0.0;
    double clippedFraction = 0.0;
    double noiseDbfsPerHz = 0.0;
    bool clipping() const { return clippedFraction > 0.0; }
};

struct Calibration {
    double gainDb = 0.0;
    double noiseDbfsPerHz = 0.0;
    double rateHz = 0.0;
    double headroomDb = 0.0;
    std::vector<GainStep> steps;
    std::vector<double> runs;
    double scatterDb = 0.0;
    bool usable = true;
    // "weak" if even the strongest gain leaves too much headroom, "strong" if even
    // the weakest leaves too little; empty when the stepping met the target.
    std::string headroomMiss;
    double chosenHeadroomDb = 0.0;
    std::vector<std::string> notes;
    // Noise along the transponder relative to noiseDbfsPerHz, mean of the runs;
    // empty if the runs did not measure inside the transponder.
    core::NoiseProfile profile;
    wire::Value asValue() const; // like Calibration.as_dict()
};

class CalibrationFailed : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct CalibrationOptions {
    std::vector<double> gainsDb = kCalibrationGainsDb;
    std::optional<double> gainDb; // fixed instead of stepped
    int runs = kCalibrationRuns;
    double seconds = kCalibrationSeconds;
    std::function<void(const std::string&)> progress;
};

// An open device; the receive stream is started and stopped here.
Calibration calibrate(Backend& backend, const core::Config& config, const CalibrationOptions& options = {});

// The same with the device the configuration names: opens it, silences it first, brings it
// up, measures and closes it again. `synth`: on the simulated transponder, as with "synth:".
Calibration calibrateDevice(const core::Config& config, const CalibrationOptions& options = {}, bool synth = false);

// Transfers the result into the configuration values (rx_gain_db,
// rx_gain_mode, noise_floor_*), without saving.
wire::Value applyCalibration(const wire::Value& values, const Calibration& result);

} // namespace styxmtr::device
