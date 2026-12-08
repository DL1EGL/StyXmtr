// Clock mapping for the CW key: which sample of the envelope belongs to which
// instant of the steady_clock?
//
// Before each block the TX thread reports which sample it is computing and when
// it goes out. It never wakes up too early, only too late; that is why the
// smallest offset of the last few seconds counts (sliding minimum). This way the
// window also follows the slow drift between the PC clock and the Pluto clock.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <utility>

namespace styxmtr::dsp {

inline constexpr double kKeyClockWindowS = 4.0;

class KeyClock {
public:
    using Clock = std::chrono::steady_clock;

    explicit KeyClock(double rateHz, double windowS = kKeyClockWindowS);

    // Sample `position` goes out at instant `at` (reported at time `at` or shortly
    // before; anchors reported too late do not count in the minimum).
    void anchor(Clock::time_point at, std::int64_t position);
    void reset() { offsets_.clear(); }
    bool anchored() const { return !offsets_.empty(); }
    // The sample that goes out at instant t. Only valid when anchored().
    std::int64_t sampleFor(Clock::time_point t) const;

private:
    double rate_;
    double window_;
    std::deque<std::pair<double, double>> offsets_; // (time s, offset s), offset ascending
};

} // namespace styxmtr::dsp
