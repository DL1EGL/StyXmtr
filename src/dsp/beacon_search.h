// The beacons in the wide spectrum: averaged spectrum and pattern search across
// all beacons. Port of averaged_spectrum and find_lnb_offset in
// plutotrx/iq/measure.py (the Python predecessor in the AdalmPluto project).
#pragma once

#include <optional>
#include <utility>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

// Averaged squared magnitude over segments with half overlap, like numpy on
// complex64 (FFT in float32). Returns (fftfreq(nfft), power).
std::pair<std::vector<double>, std::vector<double>> averagedSpectrum(const CVec& block, std::size_t nfft = 65'536,
                                                                     double overlap = 0.5);

struct PatternMatch {
    std::optional<double> lnbErrorHz; // found if set
    double marginDb = 0.0;
    int hits = 0;
    double searchedHz = 0.0;
    int teeth = 0;
    bool found() const { return lnbErrorHz.has_value(); }
};

// Finds the coarse LNB error from the pattern of all beacons with a known position.
PatternMatch findLnbOffset(const CVec& block, double sampleRateHz, double loHz, double lnbLoHz,
                           double maxOffsetHz = 600'000.0, std::size_t nfft = 65'536, int minHits = 2,
                           double minMarginDb = 3.0, double hitDb = 6.0);

// How far the strongest line of pure noise lies above the median, in dB.
double noisePeakDb(std::size_t bins);

} // namespace styxmtr::dsp
