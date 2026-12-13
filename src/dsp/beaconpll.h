// Tracks the beacon continuously: squaring PLL on the middle beacon. Port of
// plutotrx/dsp/beaconpll.py (the Python predecessor in the AdalmPluto project);
// measurements and reasoning are documented there.
//
// The beacon measurement measures once per measuring interval and smooths; the
// LNB, however, wobbles on a scale of seconds. The loop follows the phase of the
// squared carrier sample by sample on the narrow stream of the measurement. It
// does not replace the measurement: the measurement acquires and verifies the
// beacon, the loop starts afterwards, and every measurement cross-checks it.
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>
#include <vector>

#include "dsp/types.h"

namespace styxmtr::dsp {

inline constexpr double kPllDefaultBandwidthHz = 50.0;
inline constexpr double kPllDamping = 0.707;
inline constexpr double kPllQualitySeconds = 0.5;
inline constexpr double kPllLockOn = 0.30;
inline constexpr double kPllLockOff = 0.20;
inline constexpr int kPllEmitEvery = 16;
inline constexpr std::size_t kPllTrackLen = 1024;
inline constexpr double kPllAgreeHz = 15.0;
// The cross-check compares the loop's mean over a measuring block with the block's
// single measurement. When the LNB moves within the block, that measurement is
// smeared and lands tens of hertz away from the mean although the loop follows the
// beacon closely. The tolerance therefore grows with the spread of the loop's own
// track points in the block, but never beyond kPllAgreeMaxHz: a loop on a wrong
// line (an image 800 Hz away, a tone next to the beacon) is still caught.
inline constexpr double kPllAgreeSpread = 2.0;
inline constexpr double kPllAgreeMaxHz = 150.0;
inline constexpr int kPllDisagreeLimit = 2;

// Proportional and integral gain for a loop with this noise bandwidth.
std::pair<double, double> pllLoopGains(double bandwidthHz, double rateHz, double damping = kPllDamping);

class BeaconPll {
public:
    BeaconPll(double rateHz, int power = 2, double bandwidthHz = kPllDefaultBandwidthHz, double inputPerSample = 1.0,
              double delayIn = 0.0);

    void reset();
    void start();
    // A chunk of the narrow stream: position of the first sample in the device
    // stream (before subtracting the latency) and the offset the measurement chain
    // is currently tuned to.
    void feed(const CVec& narrow, double firstPos, double tunedOffsetHz);
    // Cross-checks against a measurement; false if the loop restarted because of it.
    bool check(double center, double halfWidth, double measuredHz);

    bool running() const { return running_; }
    bool locked() const { return locked_; }
    double quality() const { return quality_; }
    int restarts() const { return restarts_; }
    // The most recent track point; empty while not locked.
    std::optional<double> offsetHz() const;
    // Track points (position in the stream, offset Hz), most recent last.
    const std::deque<std::pair<double, double>>& track() const { return track_; }

private:
    double rate_;
    int power_;
    double bandwidth_;
    double inputPerSample_;
    double delayIn_;
    double kp_;
    double ki_;
    double alpha_;
    std::deque<std::pair<double, double>> track_;
    bool running_ = false;
    bool locked_ = false;
    double quality_ = 0.0;
    double phase_ = 0.0;
    double omega_ = 0.0;
    std::optional<double> tuned_;
    std::int64_t samples_ = 0;
    int emitCount_ = 0;
    double emitPhase_ = 0.0;
    double emitPos_ = 0.0;
    int disagree_ = 0;
    int restarts_ = 0;
};

} // namespace styxmtr::dsp
