// The I/Q stream before demodulation: carrier residue, opposite sideband, image.
// Port of plutotrx/pathcheck/iqtap.py (the Python predecessor in the AdalmPluto
// project). The tap runs along with the stream: each block is mixed down around
// every position of interest and averaged down to roughly 8 kHz.
#pragma once

#include <cstdint>
#include <map>
#include <string>

#include "dsp/types.h"
#include "pathcheck/numeric.h"

namespace styxmtr::pathcheck {

inline constexpr double kTapRateHz = 8'000.0;

class IqTap {
public:
    IqTap(double rateHz, std::map<std::string, double> centresHz);
    void feed(const dsp::CVec& iq);
    CDVec stream(const std::string& name) const;
    double outRateHz() const { return outRate_; }

private:
    double rate_;
    std::size_t factor_;
    double outRate_;
    std::map<std::string, double> centres_;
    std::int64_t n_ = 0;
    CDVec rest_;
    std::map<std::string, CDVec> chunks_;
};

struct IqMeasure {
    double wantedDb = 0.0;
    double carrierDb = 0.0;
    double sidebandDb = 0.0;
    double imageDb = 0.0;
};

double lineDb(const CDVec& x, double rateHz, double atHz, double spanHz = 5.0);
std::pair<std::size_t, std::size_t> findToneWindow(const CDVec& x, double rateHz, double atHz, double seconds);
IqMeasure measureIq(const IqTap& tap, const std::string& mode, double pilotHz, double pilotS);
// The positions for IqTap: the carrier and the image of the wanted tone.
std::map<std::string, double> tapCentres(double carrierBbHz, const std::string& mode, double pilotHz);

} // namespace styxmtr::pathcheck
