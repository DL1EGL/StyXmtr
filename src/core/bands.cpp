#include "core/bands.h"

#include <cmath>
#include <map>
#include <stdexcept>

#include "core/numtext.h"
#include "core/qo100.h"

namespace styxmtr::bands {

namespace {

// Like Python's f"{x:g}" for the band edges in MHz (whole and simple numbers).
std::string gText(double value) {
    return numtext::general(value);
}

double roundKhz(double hz) {
    return std::nearbyint(hz / 1'000.0) * 1'000.0; // round(x / 1000) * 1000, to even at .5
}

} // namespace

std::string DirectBand::label() const {
    return key + " (" + gText(double(lowHz) / 1e6) + " bis " + gText(double(highHz) / 1e6) + " MHz)";
}

const std::vector<DirectBand>& directBands() {
    static const std::vector<DirectBand> list = {
        {"2m", 144'000'000, 146'000'000, 144'300'000},
        {"70cm", 430'000'000, 440'000'000, 432'200'000},
        {"23cm", 1'240'000'000, 1'300'000'000, 1'296'200'000},
        {"13cm", 2'300'000'000, 2'450'000'000, 2'320'200'000},
    };
    return list;
}

const DirectBand& generalCoverage() {
    static const DirectBand band{"general", kRxLowHz, kRxHighHz, kRxLowHz};
    return band;
}

std::optional<DirectBand> directBand(double hz) {
    for (const DirectBand& band : directBands()) {
        if (band.contains(hz)) {
            return band;
        }
    }
    return std::nullopt;
}

std::optional<DirectBand> receiveBand(double hz, long long lowHz) {
    if (auto band = directBand(hz)) {
        return band;
    }
    DirectBand general = generalCoverage();
    general.lowHz = general.startHz = lowHz;
    if (general.contains(hz)) {
        return general;
    }
    return std::nullopt;
}

std::string receiveRangeText() {
    return "direkt von " + gText(double(kRxLowHz) / 1e6) + " MHz bis " + gText(double(kRxHighHz) / 1e9) +
           " GHz (ein AD9363 ab Werk von 325 MHz bis 3,8 GHz)";
}

const DirectBand& bandByKey(const std::string& key) {
    for (const DirectBand& band : directBands()) {
        if (band.key == key) {
            return band;
        }
    }
    throw std::out_of_range("unbekanntes Band: '" + key + "'");
}

bool isQo100(double hz) {
    return double(kQo100RxLowHz) <= hz && hz <= double(kQo100RxHighHz);
}

std::string knownBandsText() {
    std::string out;
    for (const DirectBand& band : directBands()) {
        out += (out.empty() ? "" : ", ") + band.label();
    }
    return out;
}

std::pair<double, double> loChoices(double hz, const DirectBand& band, double rateHz) {
    const double first = planLo(hz, band, rateHz);
    const double other = 2.0 * hz - first;
    return {first, roundKhz(other)};
}

// Places the LO one fifth of the rate below the frequency, or above it if it
// would otherwise fall below the band edge. Rounded to whole kHz.
double planLo(double hz, const DirectBand& band, double rateHz) {
    const double offset = rateHz * kLoOffsetFraction;
    double lo = hz - offset;
    if (lo < double(band.lowHz)) {
        lo = hz + offset;
    }
    return roundKhz(lo);
}

bool loFits(double hz, double loHz, double rateHz, double guardHz) {
    const double distance = std::abs(hz - loHz);
    return guardHz <= distance && distance <= rateHz * kReachFraction - kEdgeMarginHz;
}

std::pair<double, double> occupiedHz(const std::string& mode) {
    static const std::map<std::string, std::pair<double, double>> table = {
        {"USB", {0.0, 3'000.0}},     {"USB-D", {0.0, 3'000.0}},   {"RADE", {0.0, 3'000.0}},
        {"RADE2", {0.0, 3'000.0}},   {"LSB", {-3'000.0, 0.0}},    {"LSB-D", {-3'000.0, 0.0}},
        {"CW", {-250.0, 250.0}},     {"CW-R", {-250.0, 250.0}},   {"CW-D", {-250.0, 250.0}},
        {"CW-R-D", {-250.0, 250.0}}, {"AM", {-4'000.0, 4'000.0}}, {"FM", {-8'000.0, 8'000.0}},
    };
    const auto it = table.find(mode);
    return it != table.end() ? it->second : std::pair<double, double>{-3'000.0, 3'000.0};
}

std::optional<std::string> txVeto(double hz, const std::string& mode) {
    const auto band = directBand(hz);
    if (!band) {
        return numtext::fixed(hz / 1e6, 6) + " MHz liegt auf keinem Band, auf dem StyXmtr direkt sendet (" +
               knownBandsText() + ")";
    }
    const auto [below, above] = occupiedHz(mode);
    if (hz + below < double(band->lowHz) || hz + above > double(band->highHz)) {
        return "das " + mode + "-Signal auf " + numtext::fixed(hz / 1e6, 6) + " MHz reicht über die Bandgrenze von " +
               band->label();
    }
    return std::nullopt;
}

std::optional<std::string> txConverterVeto(double loHz) {
    if (loHz == 0.0) {
        return std::nullopt;
    }
    // A named string, no temporary: GCC 13 and later warn about a dangling reference otherwise.
    for (const std::string key : {"2m", "70cm"}) {
        const DirectBand& band = bandByKey(key);
        if (band.contains(qo100::kNbUplinkLow - loHz) && band.contains(qo100::kNbUplinkHigh - loHz)) {
            return std::nullopt;
        }
    }
    return "Der TX-Konverter " + gText(loHz / 1e6) +
           " MHz passt nicht: Der Pluto muss damit auf 2 m oder 70 cm senden (üblich sind 2256 oder 1968 MHz)";
}

} // namespace styxmtr::bands
