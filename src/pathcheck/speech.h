// Speech score: how similar is the spectrogram of the received signal to that of the
// transmitted one? Port of plutotrx/pathcheck/speech.py (the Python predecessor in the
// AdalmPluto project), following the ViSQOL method (bands on the ERB scale, floor 45 dB
// below the peak, NSIM in a 3x3 Gaussian window, each patch of 20 frames time-aligned
// on its own). The score is the NSIM mean between 0 and 1, not a MOS.
#pragma once

#include <array>
#include <utility>

#include "pathcheck/numeric.h"

namespace styxmtr::pathcheck {

struct SpeechNote {
    double nsim = 0.0;
    DVec bandNsim;
    DVec bandHz;
    int patches = 0;
};

// Hard band limiting (via the FFT of the whole segment).
DVec bandLimit(const DVec& x, double rateHz, std::array<double, 2> bandHz);
SpeechNote speechNote(const DVec& ref, const DVec& deg, double rateHz, std::array<double, 2> bandHz = {300.0, 3'000.0});
// Power gain of the path within the band after subtracting the noise.
double pathGain(const DVec& x, const DVec& y, const DVec& noise, double rateHz, std::array<double, 2> bandHz);
// What an ideal path would achieve with this noise: (NSIM, speech-to-noise ratio dB).
std::pair<double, double> idealNote(const DVec& ref, const DVec& noise, double gain, double rateHz,
                                    std::array<double, 2> bandHz = {300.0, 3'000.0});

} // namespace styxmtr::pathcheck
