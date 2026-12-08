// Envelope clipper after the sideband filter. Port of plutotrx/dsp/envelope.py
// (the Python predecessor in the AdalmPluto project). Two rounds: push |z| above
// the threshold down to the threshold, then filter back to the sideband with a
// complex bandpass. This raises talk power without harmonics leaving the
// sideband.
#pragma once

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "dsp/filters.h"
#include "dsp/types.h"

namespace styxmtr::dsp {

class EnvelopeClipper {
public:
    explicit EnvelopeClipper(double rateHz);

    void configure(double lowHz, double highHz, const std::string& sideband);
    CVec operator()(const CVec& z, double threshold, double driveDb);
    void reset();
    double groupDelayS() const;

private:
    double rate_;
    std::optional<std::tuple<double, double, std::string>> edges_;
    std::vector<Fir> filters_;
};

} // namespace styxmtr::dsp
