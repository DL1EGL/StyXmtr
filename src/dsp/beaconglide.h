// Applies the beacon correction smoothly instead of in jumps. Port of
// plutotrx/dsp/beaconglide.py (the Python predecessor in the AdalmPluto project).
//
// Between two measurements the correction keeps running with the estimated drift
// and catches up the remainder to the new measurement over roughly the measuring
// time. It moves in steps of quantum_hz (the NCO computes a table per frequency);
// large jumps (from jump_hz on) pass through immediately.
#pragma once

#include <optional>

namespace styxmtr::dsp {

inline constexpr double kGlideS = 4.0;
inline constexpr double kGlideQuantumHz = 0.05;
inline constexpr double kGlideJumpHz = 30.0;
inline constexpr double kGlidePredictMaxS = 10.0;

class BeaconGlide {
public:
    explicit BeaconGlide(double glideS = kGlideS, double quantumHz = kGlideQuantumHz, double jumpHz = kGlideJumpHz);

    // A new, locked measurement.
    void measured(double offsetHz, double driftHzS, double now);
    void reset();
    // Advances to now; returns the new value if it differs from the last reported
    // one by at least quantum_hz.
    std::optional<double> step(double now);
    // What was last passed to the chain.
    std::optional<double> appliedHz() const { return told_; }

private:
    double glideS_;
    double quantumHz_;
    double jumpHz_;
    std::optional<double> offset_;
    double drift_ = 0.0;
    double measuredAt_ = 0.0;
    std::optional<double> value_;
    std::optional<double> last_;
    std::optional<double> told_;
};

} // namespace styxmtr::dsp
