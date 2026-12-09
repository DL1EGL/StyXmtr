// Protection on the satellite for the TX offset calibration. Counterpart of
// the path checker's safety rules in plutotrx (pathcheck/safety.py), adapted to
// a spread measuring signal of a few seconds.
//
// Every rule is a pure function of its own and tested on its own
// (tests/tst_txcal.cpp). What is not allowed returns the reason as a sentence.
//
// * The whole window in which the signal can land lies in a free SSB range
//   (checkFrequency).
// * Listen before transmitting on the channel the signal is meant for
//   (subbandExcessDb, listenVerdict).
// * Short transmissions (checkDuration). There is no pause between two runs.
// * Abort, beacon lost: safe state (TxWatch).
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dsp/pskcal.h"
#include "dsp/types.h"

namespace styxmtr::txcal {

// Ranges of the narrowband transponder (downlink, Hz) the measuring signal may
// use. The free SSB ranges, the same as in the path checker of plutotrx:
// AMSAT-DL band plan of 8 Oct 2022, with distance to the beacons, without the
// news broadcast (10489.855) and emergency traffic (10489.860 MHz). Before them
// the range for digital modes up to 2700 Hz bandwidth (uplink 2400.080 to
// 2400.150 MHz).
inline constexpr std::array<std::pair<double, double>, 4> kSsbRangesHz = {{
    {10'489'580'000.0, 10'489'650'000.0},
    {10'489'655'000.0, 10'489'740'000.0},
    {10'489'765'000.0, 10'489'845'000.0},
    {10'489'870'000.0, 10'489'985'000.0},
}};

// The middle beacon is compared over this width (both humps).
inline constexpr double kBeaconWidthHz = 1'600.0;
// Half the occupied width of the measuring signal plus some air.
inline constexpr double kSignalReachHz = dsp::pskcal::kOccupiedHz / 2.0 + 250.0;
// The digital range admits at most this bandwidth.
inline constexpr double kDigitalMaxBandwidthHz = 2'700.0;
static_assert(dsp::pskcal::kOccupiedHz <= kDigitalMaxBandwidthHz);
// The channel listened to before transmitting: the signal plus 250 Hz either side.
inline constexpr double kChannelWidthHz = 2.0 * kSignalReachHz;
inline constexpr double kMaxTxS = 10.0;
inline constexpr double kListenS = 2.0;
// The window never gets narrower than this, not even with an external clock.
inline constexpr double kMinUncertaintyHz = 200.0;

struct Settings {
    double uncertaintyHz = 5'000.0; // the signal can land this far off
    double listenS = kListenS;
    // Busy if a 500 Hz sub-band of the averaged spectrum stands this far above
    // the local noise (dB), as in the path checker.
    double listenThresholdDb = 2.0;
    double maxTxS = kMaxTxS;
    double beaconWaitS = 30.0; // this long the run waits for the beacon to lock
    double echoWaitS = 2.5;    // keep capturing this long after transmitting
};

// What really applies: anything that would loosen the limits is put on the
// limit and noted in `notes`.
Settings effective(const Settings& s, std::vector<std::string>* notes = nullptr);

// The window in the downlink in which the signal can land.
std::pair<double, double> signalWindow(double centreDownlinkHz, double uncertaintyHz);

std::optional<std::string> checkFrequency(double centreDownlinkHz, double uncertaintyHz);
std::optional<std::string> checkDuration(double seconds, double maxS);

// One picture from the spectrum: the bins of a window (power, linear) and the
// median of their surroundings, like band_snapshot in the rig.
struct Snapshot {
    dsp::DVec bins;
    double floor = 0.0;
};

// Highest excess of a sub-band above the local noise (dB), averaged over the
// pictures. Empty if nothing can be measured.
std::optional<double> subbandExcessDb(const std::vector<Snapshot>& snapshots, double binHz, double subHz = 500.0);
std::optional<std::string> listenVerdict(const std::vector<std::optional<double>>& levelsDb, double thresholdDb);

// For the log while listening: the highest bin of the averaged pictures, its place in
// the window and the mean floor, linear.
struct PeakDetail {
    std::size_t index = 0;
    double peak = 0.0;
    double floor = 0.0;
};
std::optional<PeakDetail> peakDetail(const std::vector<Snapshot>& snapshots);

// The watch while transmitting: abort, transmit time, beacon lost. The level
// of the own echo is not watched. check() returns the reason to switch off at
// once, or nothing; the caller switches off without asking.
class TxWatch {
public:
    TxWatch(const Settings& settings, std::function<bool()> beaconLocked, std::function<bool()> abort, double startedS);

    std::optional<std::string> check(double nowS);

private:
    Settings s_;
    std::function<bool()> locked_;
    std::function<bool()> abort_;
    double started_;
};

} // namespace styxmtr::txcal
