// VFO-DYN for the large knob of the dialpad: the method from the Logitech
// plugin 0.48 (StepSelector, StepLadder, StepTable, DetentCounter) ported to
// C++. The step per detent follows the turning speed in counts of the device,
// in fixed levels 1, 2, 5, 10, 25, 50, 250, 500 and 1000 Hz.
//
//   1 Hz      up to 25 counts/s
//   2 Hz      from 25
//   5 Hz      from 35
//   10 Hz     from 45
//   25 Hz     from 50
//   50 Hz     from 75
//   250 Hz    from 100
//   500 Hz    from 150
//   1000 Hz   from 175
//
// Measured over 200 ms, smoothed with 100 ms upwards and 300 ms downwards.
// A change of direction drops to 1 Hz immediately. If nothing comes for 200 ms,
// the knob has been released; then the step falls at most one level per 300 ms.
// Two counts are one detent (like DetentCounter in the plugin).
//
// The plugin's counts came from Options+; whether HID++ delivers the same ones
// (180 per revolution) is shown by the log line per turn (gesture()).

#pragma once

#include <chrono>
#include <deque>
#include <string>
#include <utility>

namespace styxmtr::app::midi {

class DynSelector {
public:
    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::milliseconds kInertia{300};
    static constexpr std::chrono::milliseconds kInertiaUp{100};
    static constexpr std::chrono::milliseconds kReleaseDelay{200};
    static constexpr std::chrono::milliseconds kStageTime{300};
    static constexpr double kWindowS = 0.2;
    static constexpr int kCountsPerDetent = 2;

    // The step in Hz for this speed (counts per second).
    static int stepFor(double countsPerSecond);

    // After `counts` counts: the step they are tuned with.
    int next(int counts, Clock::time_point now);
    // From `counts` counts this many whole detents; the remainder waits.
    int detents(int counts);
    // Call regularly: once released, the step falls level by level.
    // true if the step has changed in doing so.
    bool fall(Clock::time_point now);
    // Knob at rest: 1 Hz, measurement starts over.
    void rest();

    int stepHz() const { return stages()[stage_]; }
    bool active() const { return active_; }
    double lastRate() const { return lastRate_; }
    double smoothedRate() const { return smoothed_; }
    // A completed turn as a log line, then empty; otherwise "".
    std::string gesture();

private:
    static const int* stages();
    static int stageCount();
    static int indexOf(int stepHz);
    int ladder(int targetHz, Clock::time_point now);

    std::deque<std::pair<Clock::time_point, int>> recent_;
    int direction_ = 0;
    double lastRate_ = 0.0;
    double smoothed_ = 0.0;
    Clock::time_point smoothedAt_{};
    Clock::time_point releasedAt_{};
    bool active_ = false;
    int stage_ = 0;
    Clock::time_point lastDrop_{};
    int rest_ = 0;

    // Measurement per turn as in the plugin log.
    Clock::time_point gestureStart_{};
    int gestureEvents_ = 0;
    int gestureCounts_ = 0;
    double peakRaw_ = 0.0;
    double peakSmoothed_ = 0.0;
    int peakStep_ = 0;
    bool gestureDone_ = false;
    double gestureMs_ = 0.0;
};

} // namespace styxmtr::app::midi
