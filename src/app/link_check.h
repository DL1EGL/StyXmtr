// Does the full sample rate actually arrive?
//
// Measured: a Pluto behind a USB network adapter delivered only 2.456 MS/s (80 %)
// at 3.072 MS/s, and a user's LibreSDR delivered only 1.281 MS/s (95 %) at
// 1.344 MS/s. The blocks arrive on time, but samples are missing in between:
// the audio drops out once per second and the beacon does not lock. Without a
// measurement this looks like a bug in StyXmtr.
//
// The check compares, over a sliding window, the counted samples (rx_samples)
// with what the rate demands in the same time. It warns only after an 8 s
// window and below 97 %; the warning clears again above 98.5 %. The clock is
// the PC's: its jitter (under 100 ms) amounts to at most a little over 1 % at 8 s.
//
// The TX stream needs patience: iiod on the Pluto now and then holds back the
// answer to a transmit buffer for about 220 ms. That pulls a 10 s window below
// 97 %, the transmit buffer bridges it, nothing goes missing on air, and the
// stream catches up right after. A check with a hold only warns when the
// shortfall lasts that long; a shorter dip is reported by takeBriefDip().
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>

namespace styxmtr::app {

class LinkCheck {
public:
    static constexpr double kWindowS = 10.0;
    static constexpr double kMinSpanS = 8.0;
    static constexpr double kSlowBelow = 0.97;
    static constexpr double kFineAbove = 0.985;

    // holdS: how long the rate must stay below kSlowBelow before slow() turns on.
    explicit LinkCheck(double holdS = 0.0) : holdS_(holdS) {}

    // One counter reading: time in seconds (any fixed origin), samples since
    // opening, configured rate. Returns true if slow() has changed.
    bool feed(double seconds, std::int64_t samples, double rateHz);
    void reset();

    bool slow() const { return slow_; }
    // The rate last measured over the window, 0 without a measurement.
    double measuredHz() const { return measuredHz_; }
    double wantedHz() const { return wantedHz_; }
    // The lowest rate of a dip that ended before the hold ran out, once.
    std::optional<double> takeBriefDip();

private:
    double holdS_;
    std::optional<double> belowSince_;
    double dipLowHz_ = 0.0;
    std::optional<double> briefDipHz_;
    std::deque<std::pair<double, std::int64_t>> points_;
    bool slow_ = false;
    double measuredHz_ = 0.0;
    double wantedHz_ = 0.0;
};

} // namespace styxmtr::app
