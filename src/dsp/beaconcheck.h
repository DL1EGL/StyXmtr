// Is this the middle beacon? Verified via its Manchester coding. Port of
// plutotrx/dsp/beaconcheck.py (the Python predecessor in the AdalmPluto project);
// the reasons and measurements are documented there.
//
// The beacon sends 400 bit/s, differentially encoded and then Manchester coded:
// each bit is two chips with opposite phase. The product of a chip and the
// conjugate of the previous one is therefore about -1 within a bit, +1 for a
// tone, and around 0 for noise and speech.
#pragma once

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp::beaconcheck {

inline constexpr double kChipRateHz = 800.0;
inline constexpr double kMinScore = 0.45;
inline constexpr double kMinDataSpread = 0.2;
inline constexpr double kGroupHz = 150.0;
inline constexpr double kBeaconHalfWidthHz = 750.0;
inline constexpr double kToneRatioDb = 20.0;
inline constexpr int kParts = 4;
inline constexpr int kPartsNeeded = 3;
inline constexpr int kTimingPhases = 10;

struct Check {
    double carrierHz = 0.0; // carrier position relative to the centre, Hz
    double score = 0.0;     // median over the segments
    int passed = 0;         // segments above kMinScore
    int parts = 0;
    double lineDb = 0.0;    // line in the squared spectrum above the base level
    bool verified() const { return passed >= std::min(kPartsNeeded, parts); }
};

using Result = std::pair<std::optional<Check>, std::vector<Check>>;

double manchesterScore(const CDVec& x, double rateHz, double chipRateHz = kChipRateHz);
Check checkAt(const CDVec& x, double rateHz, double carrierHz, int parts = kParts, double lineDb = 0.0);
// The strongest lines of the squared signal as (carrier position, margin dB).
std::vector<std::pair<double, double>> linePeaks(const CDVec& x, double rateHz, double maxHz, int count = 4,
                                                 double minGapHz = 15.0);
CDVec removeTones(const CDVec& x, double rateHz, int maxTones = 3);
Result bestLine(const CDVec& x, double rateHz, double maxHz, int count = 4);
std::optional<Check> select(const std::vector<Check>& checked);
// Searches the beacon in the wide signal, within centreHz +- halfWidthHz. carrierHz
// of the result is the absolute position in the baseband of iq.
Result findVerified(const CVec& iq, double rateHz, double centreHz, double halfWidthHz, double sliceRateHz = 4000.0,
                    int maxCandidates = 16, double marginDb = 6.0);

} // namespace styxmtr::dsp::beaconcheck
