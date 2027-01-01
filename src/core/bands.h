// The Pluto's direct bands (2 m to 13 cm) and reception outside of QO-100.
// Port of plutotrx/bands.py (the Python predecessor in the AdalmPluto project).
//
// On QO-100, reception runs through the LNB and the LO sits fixed next to the
// transponder. On a direct band, the displayed frequency is the one at the
// antenna; the LO follows when the frequency leaves its window, and the band
// edges apply instead of the transponder band plan.
#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace styxmtr::bands {

inline constexpr double kLoOffsetFraction = 0.2;
inline constexpr double kReachFraction = 0.4;
inline constexpr double kEdgeMarginHz = 15'000.0;
inline constexpr long long kRxLowHz = 70'000'000;
inline constexpr long long kRxHighHz = 6'000'000'000;
inline constexpr long long kQo100RxLowHz = 10'000'000'000;
inline constexpr long long kQo100RxHighHz = 10'500'000'000;

struct DirectBand {
    std::string key;
    long long lowHz = 0;
    long long highHz = 0;
    long long startHz = 0;
    bool contains(double hz) const { return double(lowHz) <= hz && hz <= double(highHz); }
    std::string label() const;
    bool operator==(const DirectBand& other) const { return key == other.key; }
};

// What a device receives by itself, without a converter.
struct Reach {
    long long lowHz = kRxLowHz;
    long long highHz = kRxHighHz;
    long long gapLowHz = 0; // in between nothing
    long long gapHighHz = 0;
    double lowestLoHz = 0.0; // the receive LO goes no lower
    bool contains(double hz) const;
    // Whether anything from fromHz to toHz is within it.
    bool touches(double fromHz, double toHz) const;
    // The first frequency from fromHz on that is received.
    double startHz(double fromHz) const;
    // Turning the VFO from fromHz to toHz: into the gap means to its other side.
    double turnedHz(double fromHz, double toHz) const;
    std::string text() const; // "von 0,5 kHz bis 31 MHz und von 60 bis 260 MHz"
};
// By the address: rtl:, airspyhf:, web:, otherwise a Pluto.
Reach reachOf(const std::string& uri);

const std::vector<DirectBand>& directBands();
// The other amateur bands of IARU Region 1, to receive only. Not in directBands(): that
// list says where the transmitter may go.
const std::vector<DirectBand>& receiveOnlyBands();
const DirectBand& generalCoverage();

// The band on which the Pluto transmits directly, or nothing.
std::optional<DirectBand> directBand(double hz);
// The band for receiving: a direct one, one to receive only, otherwise general coverage
// as far as the device reaches.
std::optional<DirectBand> receiveBand(double hz, const Reach& reach = {});
std::string receiveRangeText();
// Throws std::out_of_range for an unknown key.
const DirectBand& bandByKey(const std::string& key);
bool isQo100(double hz);
std::string knownBandsText();
// Two LO positions: below the frequency (preferred) and mirrored above it.
std::pair<double, double> loChoices(double hz, const DirectBand& band, double rateHz);
double planLo(double hz, const DirectBand& band, double rateHz);
bool loFits(double hz, double loHz, double rateHz, double guardHz);
std::pair<double, double> occupiedHz(const std::string& mode);
// Reason why transmitting is not allowed here; empty = allowed.
std::optional<std::string> txVeto(double hz, const std::string& mode = "USB");
// QO-100 through an external up-converter: the Pluto transmits on the uplink minus
// the oscillator of the converter. Reason why this oscillator does not work, empty =
// fine. The whole uplink has to land on 2 m or 70 cm, the usual inputs of such
// converters; an oscillator above the uplink would invert the sideband.
// 0 = no converter.
std::optional<std::string> txConverterVeto(double loHz);

} // namespace styxmtr::bands
