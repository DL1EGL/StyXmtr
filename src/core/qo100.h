// The QO-100 narrowband transponder: band plan, beacons, LO planning.
// Port of plutotrx/qo100.py (the Python predecessor in the AdalmPluto project),
// only what the device layer needs.
#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace styxmtr::qo100 {

inline constexpr double kNbUplinkLow = 2'400'005'000.0;
inline constexpr double kNbUplinkHigh = 2'400'490'000.0;
inline constexpr double kNbDownlinkLow = 10'489'505'000.0;
inline constexpr double kNbDownlinkHigh = 10'489'990'000.0;
inline constexpr double kTransponderShift = 8'089'500'000.0;
inline constexpr double kLnbLoNominal = 9'750'000'000.0;
inline constexpr double kLoBeaconGuardHz = 10'000.0;

struct Beacon {
    std::string key;
    std::string name;
    double downlinkHz;
    double bandwidthHz;
    double allocatedLowHz;
    double allocatedHighHz;
    // How the beacon correction obtains the carrier: "carrier", "square" (BPSK)
    // or "eighth" (8APSK).
    std::string referenceMethod = "carrier";
    // Is the carrier position within the assigned range known? Not for the upper one.
    bool frequencyKnown = true;
    // Does the beacon transmit continuously? The CW beacons are keyed.
    bool continuous = true;
    std::string modulation;

    bool usableAsReference() const { return referenceMethod != "none" && frequencyKnown; }
};

const std::vector<Beacon>& beacons();
const Beacon& beaconMiddle();
// Throws std::out_of_range with the same message as qo100.beacon (KeyError).
const Beacon& beacon(const std::string& key);

// The edge pairs of the fixed display (NB_EDGES): edge1 to edge7.
// Throws std::out_of_range for an unknown name.
std::pair<double, double> nbEdges(const std::string& key);
const std::vector<std::string>& nbEdgeKeys();

double downlinkToIf(double downlinkHz, double lnbLoHz, double beaconOffsetHz = 0.0);
double downlinkToUplink(double downlinkHz);
bool inNbDownlink(double downlinkHz);
// Reason why transmitting is not allowed here; empty = allowed.
std::optional<std::string> uplinkVeto(double downlinkHz);
// While the beacon is locked: the whole allocation of the middle beacon
// (10 489,745 to 10 489,755 MHz) is closed to the dial frequency, not only the
// beacon itself (requested by the author, 16 Dec 2026). Empty = allowed.
std::optional<std::string> lockedBeaconVeto(double downlinkHz);

struct LoPlan {
    double loHz;
    double sampleRateHz;
    double spanLowHz;
    double spanHighHz;
    double guardHz;
    std::string side;
    bool covers(double hz) const { return spanLowHz - 0.5 <= hz && hz <= spanHighHz + 0.5; }
};

// Throws std::invalid_argument like plan_rx_lo / plan_tx_lo (ValueError).
LoPlan planRxLo(double sampleRateHz, double lnbLoHz = kLnbLoNominal, double beaconOffsetHz = 0.0,
                double guardHz = 50'000.0, double usableFraction = 0.8, const std::string& side = "auto",
                double beaconGuardHz = kLoBeaconGuardHz);
// Follow-up of the receive LO in operation. The LO sits guardHz below (or
// above) the transponder, planned with the LNB as configured. If the beacon shows
// the LNB elsewhere, the band slides within the sampled window: by more than the
// reserve on the far side, its end can no longer be reached; towards the LO,
// the DC spike of the Pluto moves into the band. Returns the LO planned with the
// measured offset when one of the two reserves has shrunk below marginHz and the
// new position gains at least marginHz on it; otherwise nothing. Nothing for
// the placement inside the transponder and when the rate is too low.
inline constexpr double kRxLoRecenterMarginHz = 3'000.0;
std::optional<double> rxLoRecenter(double currentLoHz, double sampleRateHz, double lnbLoHz, double beaconOffsetHz,
                                   double guardHz, const std::string& side,
                                   double marginHz = kRxLoRecenterMarginHz);

LoPlan planTxLo(double sampleRateHz, double guardHz = 50'000.0, double usableFraction = 0.8,
                const std::string& side = "auto", std::optional<double> uplinkHz = {});

// Hysteresis for the TX LO: if the LO is already on one side (below/above) and
// still reaches the uplink from there with marginHz of margin, it stays. Without
// this, at a low rate near the middle beacon the LO jumped every time the switch
// point was crossed, and each time the TX stream restarted.
inline constexpr double kTxLoKeepMarginHz = 5'000.0;
std::optional<LoPlan> keepTxLo(double sampleRateHz, double guardHz, double usableFraction, double currentLoHz,
                               double uplinkHz, double marginHz = kTxLoKeepMarginHz);

} // namespace styxmtr::qo100
