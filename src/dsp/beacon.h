// Beacon correction: measures the LNB drift from a beacon and tracks it. Port of
// BeaconTracker in plutotrx/dsp/beacon.py (the Python predecessor in the AdalmPluto
// project).
//
// 1. Coarse: search the pattern of all beacons, then the verified beacon in the window.
// 2. Fine: tune to the beacon, decimate to a narrow rate, remove the modulation by
//    raising to a power (BPSK: squaring) and measure the carrier.
// 3. Smooth: track offset and drift rate. A measurement beyond the jump limit
//    counts only up to the limit; a jump is taken only after confirmation.
// 4. Apply: only to the RX NCO; the caller does that with state().offsetHz.
#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/qo100.h"
#include "dsp/beaconpll.h"
#include "dsp/beacontext.h"
#include "dsp/resample.h"
#include <memory>

namespace styxmtr::dsp {

inline const std::string kBeaconSearching = "suchend";
inline const std::string kBeaconLocked = "gelockt";
inline const std::string kBeaconHolding = "verloren";

inline constexpr double kBeaconMeasureRateHz = 4'000.0;
inline constexpr double kBeaconMeasureSeconds = 4.0;
inline constexpr double kBeaconCoarseSeconds = 0.5;
inline constexpr double kBeaconNoiseMarginDb = 6.0;
inline constexpr double kBeaconPatternAgreeHz = 1'000.0;
inline constexpr int kBeaconSearchRetries = 2;
// After this many failed searches in a row the search rests between attempts:
// without a beacon (no antenna, wrong LNB value) it cost about 24 % of a core
// (measured 18 Dec 2026, a new attempt every 2 s).
inline constexpr int kBeaconFastSearches = 5;
inline constexpr double kBeaconSearchRestS = 30.0;
inline constexpr double kBeaconCoarseFallbackHz = 30'000.0;
inline constexpr double kBeaconPinWindowHz = 5'000.0;
inline constexpr double kBeaconVerifiedCatchHz = 400.0;
inline constexpr double kBeaconPatternRefineHz = 3'000.0;
inline constexpr std::size_t kBeaconFineTrackLen = 64;
inline constexpr std::size_t kBeaconInboxMax = 8;
// The inbox holds at least this much signal time: at 2.304 and 3.072 MS/s,
// 8 blocks are only 227 and 170 ms respectively, a coarse search takes over
// 100 ms, and the beacon no longer locked on the Pluto. At 1.344 MS/s, 8 blocks
// are 390 ms; with 0.8 s everything there stays as before or gets more generous.
inline constexpr double kBeaconInboxSeconds = 0.8;
// After the receive LO moved: what the device still delivers from the old position.
inline constexpr double kBeaconRetuneSkipS = 0.25;

struct BeaconState {
    double offsetHz = 0.0;
    double driftHzS = 0.0; // estimated drift rate of the LNB
    std::optional<double> rawOffsetHz;
    std::string lock = kBeaconSearching;
    // Peak versus median in the measurement block; empty before the first block
    // and when the measurement has no value (shown as beacon S/N in the S-plot).
    std::optional<double> snrDb;
    int measurements = 0;
    int rejected = 0;
    int limited = 0; // measurements beyond the jump limit, counted only up to it
    double lastSeen = 0.0; // signal time of the last usable measurement, s
    std::string beaconKey = "middle";
    double confidence = 0.0; // beacon score (beaconcheck), middle beacon only
    bool verified = false;   // last measurement passed the verification

    bool locked() const { return lock == kBeaconLocked; }
    double ageS(double now) const;
};

struct BeaconOptions {
    double lnbLoHz = qo100::kLnbLoNominal;
    std::string beaconKey = "middle";
    double searchHz = 600'000.0;
    double timeConstantS = 7.0;
    double jumpLimitHz = 50.0;
    int confirmations = 3;
    double minSnrDb = 10.0;
    double holdS = 30.0;
    double measureSeconds = kBeaconMeasureSeconds;
    double measureRateHz = kBeaconMeasureRateHz;
    double initialOffsetHz = 0.0;
    double coarseSeconds = kBeaconCoarseSeconds;
    // The loop behind the measurement (beaconpll); 0 switches it off.
    double pllBandwidthHz = kPllDefaultBandwidthHz;
};

// What the loop currently knows: a copy taken under the tracker's lock.
struct PllStatus {
    bool present = false;
    bool running = false;
    bool locked = false;
    double quality = 0.0;
    int restarts = 0;
    std::optional<double> offsetHz;
    std::vector<std::pair<double, double>> track;
};

namespace mmbeacon {
class Receiver;
}

class BeaconTracker {
public:
    BeaconTracker(double rateHz, double loHz, BeaconOptions options = {});

    // Stores a block; runs in the reader thread and takes microseconds. index:
    // position of the first sample in the device stream (for the fine correction).
    void collect(const CVec& iq, std::optional<std::int64_t> index = std::nullopt);
    // Processes everything stored; returns the state of a completed measurement.
    std::optional<BeaconState> work();
    // collect and work in one call (tools, tests).
    std::optional<BeaconState> feed(const CVec& iq);

    // State and loop only read the stored copy (own small lock): the beacon
    // thread holds its lock for over 100 ms during a coarse search, and the
    // receive path must not wait for that. In the Python version the chain reads
    // a deque without a lock for this.
    BeaconState state() const;
    PllStatus pllStatus(bool withTrack = true) const;
    // The loop's track points while it is locked; empty otherwise.
    std::shared_ptr<const std::vector<std::pair<double, double>>> lockedPllTrack() const;
    std::int64_t dropped() const;
    void pin(double offsetHz, bool confirmed = true);
    void unpin();
    std::optional<double> pinnedOffsetHz() const;
    bool pinned() const;
    void reset();
    // The receive LO moved (follow-up of the LNB drift): the beacon stays where
    // it was measured, only its position in the baseband changes. Keeps offset and
    // lock; drops what is still stored or in flight for the old position.
    void setLo(double loHz);
    double loHz() const;
    // The raw measurements with their centre in the stream: (position, offset Hz).
    std::vector<std::pair<double, double>> fineTrack() const;
    // The same as a stored copy, without waiting for a coarse search (RADE).
    std::shared_ptr<const std::vector<std::pair<double, double>>> fineTrackShared() const;

    double measureRateHz() const { return measureRate_; }
    std::size_t blockLen() const { return blockLen_; }
    int power() const { return power_; }
    bool verifies() const { return verify_; }
    // The coarse search has found the beacon; only then does the narrow block measure on it.
    bool coarseFound() const { return coarseDone_; }
    // The search rests after kBeaconFastSearches failures (kBeaconSearchRestS of signal).
    bool searchResting() const;
    // The beacon text for the UI; callable from any thread.
    BeaconTextStatus textStatus() const { return text_.status(); }
    const qo100::Beacon& beacon() const { return beacon_; }
    // The multimedia beacon (dsp/mmbeacon): a separate branch on the wide
    // stream, only while locked. Empty while switched off; the rig sets it.
    void setMultimedia(std::shared_ptr<mmbeacon::Receiver> receiver);
    std::shared_ptr<mmbeacon::Receiver> multimedia() const;

private:
    double expectedBaseband() const;
    void retune();
    std::optional<BeaconState> process(const CVec& iq, std::optional<std::int64_t> index);
    void coarseSearch(const CVec& iq);
    void coarseVerified(const CVec& iq, double expected, double halfWidth);
    std::string patternSearch(const CVec& piece);
    BeaconState measure(const CVec& piece);
    void track(double deviation, double prediction, double dt);
    std::pair<std::optional<double>, std::optional<double>> carrierVerified(const CVec& piece);
    std::pair<std::optional<double>, std::optional<double>> carrierPlain(const CVec& piece);
    bool confirmed(double value);
    void beaconMissing(double now);
    bool fineUsable() const;
    void pllStop();
    void pllFeed(const CVec& narrow, std::optional<std::int64_t> index);
    void pllCheck(std::optional<double> center, double perSample);
    void textFeed(const CVec& narrow);
    void multimediaFeed(const CVec& iq, bool lost);

    double rate_;
    double lo_;
    double lnbLo_;
    qo100::Beacon beacon_;
    int power_;
    bool verify_;
    BeaconOptions options_;
    Nco nco_;
    Decimator decimator_;
    double finalCutoffHz_;
    double measureRate_;
    std::size_t blockLen_;
    BeaconTextDecoder text_; // the text of the middle beacon (beacontext)
    std::size_t coarseFft_ = 65'536;
    std::size_t coarseTarget_;
    CVec coarseBuffer_;
    std::optional<double> patternCandidate_;
    double tunedOffsetHz_ = 0.0;
    BeaconState state_;

    mutable std::mutex inboxMutex_;
    std::vector<std::pair<CVec, std::optional<std::int64_t>>> inbox_;
    std::size_t inboxSamples_ = 0;
    std::size_t inboxSkip_ = 0; // samples still to drop after setLo
    std::int64_t dropped_ = 0;

    mutable std::recursive_mutex workMutex_;
    CVec buffer_;
    std::optional<double> bufferIndex_;
    std::optional<std::int64_t> nextIndex_;
    std::deque<std::pair<double, double>> fineTrack_;
    std::optional<double> jumpCandidate_;
    int jumpCount_ = 0;
    int misses_ = 0;
    int failedSearches_ = 0;      // failed searches in a row, since the last lock
    std::size_t restSamples_ = 0; // samples still to skip before the next attempt
    double clock_ = 0.0; // signal time, not the wall clock
    bool coarseDone_ = false;
    bool pinned_ = false;
    std::optional<double> anchor_;
    std::unique_ptr<BeaconPll> pll_;
    std::optional<double> pllPos_; // position of the next narrow sample in the stream

    void publish(); // call while holding workMutex_
    // Own small lock: setting and reading do not wait for a coarse search.
    mutable std::mutex multimediaMutex_;
    std::shared_ptr<mmbeacon::Receiver> multimedia_;

    mutable std::mutex snapshotMutex_;
    BeaconState stateCopy_;
    PllStatus pllCopy_; // without the track
    bool pinnedCopy_ = false;
    std::shared_ptr<const std::vector<std::pair<double, double>>> pllTrackCopy_;
    std::shared_ptr<const std::vector<std::pair<double, double>>> fineTrackCopy_;
};

} // namespace styxmtr::dsp
