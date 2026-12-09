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
// * Short transmissions and a pause between two runs (checkDuration, checkPause).
// * Power per hertz below the beacon, hard (densityVsBeaconDb, TxWatch).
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

// Free SSB ranges of the narrowband transponder (downlink, Hz), the same as in
// the path checker of plutotrx: AMSAT-DL band plan of 8 Oct 2022, with distance
// to the beacons, without the news broadcast (10489.855) and emergency traffic
// (10489.860 MHz).
inline constexpr std::array<std::pair<double, double>, 3> kSsbRangesHz = {{
    {10'489'655'000.0, 10'489'740'000.0},
    {10'489'765'000.0, 10'489'845'000.0},
    {10'489'870'000.0, 10'489'985'000.0},
}};

// The middle beacon is compared over this width (both humps).
inline constexpr double kBeaconWidthHz = 1'600.0;
// Half the occupied width of the measuring signal plus some air.
inline constexpr double kSignalReachHz = dsp::pskcal::kOccupiedHz / 2.0 + 250.0;
// The channel listened to before transmitting: the signal plus 250 Hz either side.
inline constexpr double kChannelWidthHz = 2.0 * kSignalReachHz;
// Never above this power per hertz relative to the beacon, whatever is set.
inline constexpr double kHardLimitVsBeaconDb = -3.0;
inline constexpr double kMaxTxS = 10.0;
inline constexpr double kMinPauseS = 10.0;
inline constexpr double kListenS = 2.0;
// The window never gets narrower than this, not even with an external clock.
inline constexpr double kMinUncertaintyHz = 200.0;

struct Settings {
    double uncertaintyHz = 5'000.0; // the signal can land this far off
    double listenS = kListenS;
    // Busy if a 500 Hz sub-band of the averaged spectrum stands this far above
    // the local noise (dB), as in the path checker.
    double listenThresholdDb = 2.0;
    double maxVsBeaconDb = -10.0; // own echo to the beacon, power per hertz
    double maxTxS = kMaxTxS;
    double minPauseS = kMinPauseS;
    double settleS = 1.0;      // only then is the echo in the spectrum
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
std::optional<std::string> checkPause(std::optional<double> lastEndS, double nowS, double minPauseS);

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

// Power per hertz above the noise: the strongest stretch of `signalWidthHz` in
// the own window against the beacon over its whole width, dB. -99 if nothing of
// the own window stands above the noise.
std::optional<double> densityVsBeaconDb(const std::vector<Snapshot>& own, const std::vector<Snapshot>& beacon,
                                        double binHz, double signalWidthHz = dsp::pskcal::kOccupiedHz);

// For the watch's log: the highest bin of the averaged pictures, its place in
// the window and the mean floor, linear.
struct PeakDetail {
    std::size_t index = 0;
    double peak = 0.0;
    double floor = 0.0;
};
std::optional<PeakDetail> peakDetail(const std::vector<Snapshot>& snapshots);

// The watch while transmitting. check() returns the reason to switch off at
// once, or nothing; the caller switches off without asking.
class TxWatch {
public:
    TxWatch(const Settings& settings, std::function<std::optional<double>()> ownLevelDb,
            std::function<bool()> beaconLocked, std::function<bool()> abort, double startedS);

    std::optional<std::string> check(double nowS);
    std::optional<double> ownMaxDb() const { return ownMax_; }

private:
    Settings s_;
    std::function<std::optional<double>()> own_;
    std::function<bool()> locked_;
    std::function<bool()> abort_;
    double started_;
    std::optional<double> ownMax_;
};

} // namespace styxmtr::txcal
