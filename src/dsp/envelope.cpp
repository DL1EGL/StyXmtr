#include "dsp/envelope.h"

#include <algorithm>
#include <stdexcept>

#include "dsp/npy.h"

namespace styxmtr::dsp {

namespace {

constexpr int kRounds = 2;
constexpr double kAttenuationDb = 80.0;
constexpr double kMinTransitionHz = 50.0;
constexpr double kMaxTransitionHz = 300.0;

} // namespace

EnvelopeClipper::EnvelopeClipper(double rateHz) : rate_(rateHz) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
}

double EnvelopeClipper::groupDelayS() const {
    double sum = 0.0;
    for (const Fir& f : filters_) {
        sum += f.groupDelay();
    }
    return sum / rate_;
}

void EnvelopeClipper::configure(double lowHz, double highHz, const std::string& sideband) {
    if (sideband != "USB" && sideband != "LSB") {
        throw std::invalid_argument("'" + sideband + "' ist kein Seitenband (USB oder LSB)");
    }
    if (!(0.0 < lowHz && lowHz < highHz)) {
        throw std::invalid_argument("der Durchlass braucht 0 < unten < oben");
    }
    const auto edges = std::make_tuple(lowHz, highHz, sideband);
    if (edges_ == edges) {
        return;
    }
    edges_ = edges;
    const double transition = std::min(std::max(lowHz, kMinTransitionHz), kMaxTransitionHz);
    const int taps = kaiserTaps(transition, rate_, kAttenuationDb);
    double low = lowHz - transition / 2.0;
    double high = highHz + transition / 2.0;
    if (sideband == "LSB") {
        std::tie(low, high) = std::make_pair(-high, -low);
    }
    const CDVec kernel = bandpassComplex(low, high, rate_, taps, "kaiser", kaiserBeta(kAttenuationDb));
    filters_.clear();
    for (int i = 0; i < kRounds; ++i) {
        filters_.emplace_back(kernel);
    }
}

void EnvelopeClipper::reset() {
    for (Fir& f : filters_) {
        f.reset();
    }
}

CVec EnvelopeClipper::operator()(const CVec& z, double threshold, double driveDb) {
    if (filters_.empty()) {
        throw std::runtime_error("erst configure(), dann begrenzen");
    }
    if (z.empty()) {
        return {};
    }
    const double gain = std::pow(10.0, driveDb / 20.0);
    CDVec y(z.size());
    for (std::size_t i = 0; i < z.size(); ++i) {
        y[i] = cd(z[i]) * gain;
    }
    const double below = surelyBelow(threshold);
    for (Fir& f : filters_) {
        for (cd& v : y) {
            if (std::norm(v) < below) {
                continue;
            }
            const double size = std::abs(v);
            if (size > threshold) {
                v *= threshold / size;
            }
        }
        // The Fir in Python takes complex128 and returns complex64.
        const CDVec filtered = f.process(y);
        for (std::size_t i = 0; i < filtered.size(); ++i) {
            y[i] = cd(float(filtered[i].real()), float(filtered[i].imag()));
        }
    }
    CVec out(y.size());
    for (std::size_t i = 0; i < y.size(); ++i) {
        out[i] = cf(float(y[i].real()), float(y[i].imag()));
    }
    return out;
}

} // namespace styxmtr::dsp
