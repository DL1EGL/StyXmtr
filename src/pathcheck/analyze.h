// The measurements of the path checker: pure functions on arrays, without device
// or UI. Port of plutotrx/pathcheck/analyze.py (the Python predecessor in the
// AdalmPluto project).
#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "pathcheck/numeric.h"

namespace styxmtr::pathcheck {

// Transfer function from the noise signal (H1, coherence), or, with `power`,
// only the magnitude from power spectra (for a path with phase noise).
struct Transfer {
    DVec freqs;
    CDVec h;
    DVec coherence;
    int segments = 1;
    bool power = false;
    DVec powerError; // only with power: estimated error per frequency bin, dB

    // Estimated error of the magnitude per frequency bin in dB (Bendat/Piersol).
    DVec errorDb() const;
};

Transfer transferH1(const DVec& x, const DVec& y, double rateHz, std::size_t nperseg = 4096);
Transfer transferPower(const DVec& x, const DVec& y, const DVec& yNoise, double rateHz, std::size_t nperseg = 4096,
                       std::size_t smoothBins = 5);

// Below this a bin counts as stopband, not as unreliable.
inline constexpr double kStopbandDb = 20.0;

struct Response {
    DVec freqs;
    DVec levelDb;
    DVec groupDelayMs;
    std::vector<bool> valid;
    double amplitudeDevDb = 0.0;
    double groupDelayRippleMs = 0.0;
    std::optional<double> edgeLowHz;
    std::optional<double> edgeHighHz;
};

Response response(const Transfer& tr, std::array<double, 2> bandHz, double refHz = 1'000.0, double minCoherence = 0.9,
                  double maxErrorDb = 0.5);

// Shift a real signal by shiftHz (via the analytic signal).
DVec shiftFrequency(const DVec& y, double rateHz, double shiftHz);

// Harmonic distortion (THD) from the exponential sweep (Farina 2000): the largest
// value within the evaluated range, in percent. NaN if no fundamental can be evaluated.
double farinaThd(const DVec& x, const DVec& y, double rateHz, double f1, double f2, double durationS,
                 std::array<double, 2> bandHz, int orders = 3);

// Frequency (interpolated) and level (dBFS, sine peak) of the tone near nearHz.
std::pair<double, double> tonePeak(const DVec& y, double rateHz, double nearHz, double spanHz = 50.0);
// How far the strongest bin near nearHz stands above the median of its surroundings, dB.
double toneProminenceDb(const DVec& y, double rateHz, double nearHz, double spanHz = 50.0);

// IMD3: the stronger third-order product within the band, dB relative to the mean of the tones.
std::map<std::string, double> imd3(const DVec& y, double rateHz, double f1, double f2, std::array<double, 2> bandHz);

double rmsDb(const DVec& y);

struct Linearity {
    DVec inDb;
    DVec outDb;
    double deviationDb = 0.0;
    double compressionTopDb = 0.0;
};

Linearity linearity(const DVec& y, double rateHz, const DVec& levelsDb, double stepS);

} // namespace styxmtr::pathcheck
