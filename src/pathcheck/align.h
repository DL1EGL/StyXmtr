// Time alignment using the two chirps. Port of plutotrx/pathcheck/align.py
// (the Python predecessor in the AdalmPluto project). The first chirp gives the
// latency, both together give the drift between the transmit and receive clocks.
#pragma once

#include <utility>

#include "pathcheck/numeric.h"

namespace styxmtr::pathcheck {

// More drift than this is not a clock error but a wrongly detected second chirp.
inline constexpr double kMaxDriftPpm = 200.0;

struct Alignment {
    double latencyS = 0.0;
    double driftPpm = 0.0; // NaN if not trusted
    DVec aligned;          // received signal on the time axis of the transmission
    double match = 0.0;    // normalized correlation peak, 0..1
    bool driftTrusted = true;
};

// Position of `tmpl` in rx[start:stop], refined to fractions of a sample with a parabola:
// (position, quality).
std::pair<double, double> locate(const DVec& rx, const DVec& tmpl, long start, long stop);
// y[n] = x[delay + n * scale], linearly interpolated; without drift integer shift plus FFT.
DVec shiftResample(const DVec& x, double delay, double scale, std::size_t length);
Alignment align(std::size_t txSize, const DVec& rx, const DVec& tmpl, std::size_t txStart, std::size_t txEnd,
                double rateHz, double maxLatencyS = 2.0);

} // namespace styxmtr::pathcheck
