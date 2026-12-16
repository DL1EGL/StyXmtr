// The noise of the transponder along the downlink, from the receive calibration.
//
// The narrowband transponder gets less sensitive towards its edges, so less of
// its noise arrives there: on 12 December 2026 a recording showed the edges
// 0.5 to 0.8 dB below the mean over the transponder. The calibration keeps one
// value per 5 kHz, in dB relative to that mean; S/N adds the value at its own
// frequency to the calibrated noise reference. Otherwise a free channel near the
// edge read below 0 dB (measured on 16 December 2026: median -0.16 dB at
// 10489.982 MHz against +0.8 dB at 10489.767 MHz).
//
// Stored as text "start_hz:step_hz:v1,v2,...", in the configuration as
// noise_floor_profile and in the settings as calibration/noise_profile.
#pragma once

#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace styxmtr::core {

struct NoiseProfile {
    double startHz = 0.0; // downlink frequency of the first value
    double stepHz = 0.0;
    std::vector<double> db; // relative to the mean over the transponder

    bool empty() const { return db.empty() || stepHz <= 0.0; }

    // The value at a downlink frequency, interpolated linearly. Up to one step
    // beyond the ends the end value holds; further out (another band, the
    // wideband transponder) nothing.
    std::optional<double> at(double downlinkHz) const {
        if (empty()) {
            return std::nullopt;
        }
        const double position = (downlinkHz - startHz) / stepHz;
        const double last = double(db.size() - 1);
        if (position < -1.0 || position > last + 1.0) {
            return std::nullopt;
        }
        if (position <= 0.0) {
            return db.front();
        }
        if (position >= last) {
            return db.back();
        }
        const auto index = static_cast<std::size_t>(position);
        const double share = position - double(index);
        return db[index] + share * (db[index + 1] - db[index]);
    }

    std::string text() const {
        if (empty()) {
            return {};
        }
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::llround(startHz) << ':' << std::llround(stepHz) << ':';
        for (std::size_t i = 0; i < db.size(); ++i) {
            if (i > 0) {
                out << ',';
            }
            out << std::round(db[i] * 100.0) / 100.0;
        }
        return out.str();
    }

    // Empty for anything that does not parse: then S/N keeps the plain mean.
    static NoiseProfile parse(const std::string& text) {
        NoiseProfile out;
        std::istringstream in(text);
        in.imbue(std::locale::classic());
        char colon1 = 0;
        char colon2 = 0;
        if (!(in >> out.startHz >> colon1 >> out.stepHz >> colon2) || colon1 != ':' || colon2 != ':' ||
            out.stepHz <= 0.0) {
            return {};
        }
        double value = 0.0;
        while (in >> value) {
            if (!std::isfinite(value)) {
                return {};
            }
            out.db.push_back(value);
            char comma = 0;
            if (!(in >> comma)) {
                break;
            }
            if (comma != ',') {
                return {};
            }
        }
        return out.db.empty() ? NoiseProfile{} : out;
    }
};

} // namespace styxmtr::core
