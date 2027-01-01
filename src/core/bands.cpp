#include "core/bands.h"

#include <algorithm>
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

const std::vector<DirectBand>& receiveOnlyBands() {
    static const std::vector<DirectBand> list = {
        {"2200m", 135'700, 137'800, 136'000},
        {"630m", 472'000, 479'000, 474'200},
        {"160m", 1'810'000, 2'000'000, 1'840'000},
        {"80m", 3'500'000, 3'800'000, 3'700'000},
        {"60m", 5'351'500, 5'366'500, 5'354'000},
        {"40m", 7'000'000, 7'200'000, 7'100'000},
        {"30m", 10'100'000, 10'150'000, 10'120'000},
        {"20m", 14'000'000, 14'350'000, 14'200'000},
        {"17m", 18'068'000, 18'168'000, 18'130'000},
        {"15m", 21'000'000, 21'450'000, 21'250'000},
        {"12m", 24'890'000, 24'990'000, 24'950'000},
        {"10m", 28'000'000, 29'700'000, 28'500'000},
        {"6m", 50'000'000, 52'000'000, 50'150'000},
        {"4m", 70'000'000, 70'500'000, 70'200'000},
        {"9cm", 3'400'000'000, 3'475'000'000, 3'400'100'000},
        {"6cm", 5'650'000'000, 5'850'000'000, 5'760'200'000},
    };
    return list;
}

bool Reach::contains(double hz) const {
    return double(lowHz) <= hz && hz <= double(highHz) && !(double(gapLowHz) < hz && hz < double(gapHighHz));
}

bool Reach::touches(double fromHz, double toHz) const {
    return fromHz <= double(highHz) && toHz >= double(lowHz) &&
           !(fromHz > double(gapLowHz) && toHz < double(gapHighHz));
}

double Reach::startHz(double fromHz) const {
    const double hz = std::max(fromHz, double(lowHz));
    return double(gapLowHz) < hz && hz < double(gapHighHz) ? double(gapHighHz) : hz;
}

double Reach::turnedHz(double fromHz, double toHz) const {
    if (!(double(gapLowHz) < toHz && toHz < double(gapHighHz))) {
        return toHz;
    }
    return toHz > fromHz ? double(gapHighHz) : double(gapLowHz);
}

std::string Reach::text() const {
    const auto one = [](long long hz) {
        return hz < 1'000'000 ? gText(double(hz) / 1e3) + " kHz" : gText(double(hz) / 1e6) + " MHz";
    };
    if (gapHighHz == 0) {
        return "von " + one(lowHz) + " bis " + one(highHz);
    }
    return "von " + one(lowHz) + " bis " + one(gapLowHz) + " und von " + one(gapHighHz) + " bis " + one(highHz);
}

Reach reachOf(const std::string& uri) {
    Reach reach;
    if (uri.rfind("rtl:", 0) == 0) {
        reach.lowHz = 24'000'000; // the lowest tuner in use
    } else if (uri.rfind("airspyhf:", 0) == 0) {
        // Discovery: HF 0.5 kHz to 31 MHz, VHF 60 to 260 MHz. libairspyhf holds its LO at
        // 180 kHz or above.
        reach = {500, 260'000'000, 31'000'000, 60'000'000, 200'000.0};
    } else if (uri.rfind("web:", 0) == 0) {
        reach = {10'000, 12'000'000'000}; // what it really has, the receiver says when connected
    }
    return reach;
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

std::optional<DirectBand> receiveBand(double hz, const Reach& reach) {
    if (auto band = directBand(hz)) {
        return band;
    }
    if (!reach.contains(hz)) {
        return std::nullopt;
    }
    for (const DirectBand& band : receiveOnlyBands()) {
        if (band.contains(hz)) {
            return band;
        }
    }
    DirectBand general = generalCoverage();
    general.lowHz = general.startHz = reach.lowHz;
    general.highHz = reach.highHz;
    return general;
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
