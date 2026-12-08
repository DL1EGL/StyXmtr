#include "dsp/beaconglide.h"

#include <algorithm>
#include <cmath>

namespace styxmtr::dsp {

BeaconGlide::BeaconGlide(double glideS, double quantumHz, double jumpHz)
    : glideS_(glideS), quantumHz_(quantumHz), jumpHz_(jumpHz) {}

void BeaconGlide::measured(double offsetHz, double driftHzS, double now) {
    offset_ = offsetHz;
    drift_ = driftHzS;
    measuredAt_ = now;
}

void BeaconGlide::reset() {
    *this = BeaconGlide(glideS_, quantumHz_, jumpHz_);
}

std::optional<double> BeaconGlide::step(double now) {
    if (!offset_) {
        return std::nullopt;
    }
    const double elapsed = std::min(std::max(0.0, now - measuredAt_), kGlidePredictMaxS);
    const double target = *offset_ + drift_ * elapsed;
    if (!value_ || std::abs(target - *value_) >= jumpHz_) {
        value_ = target;
    } else {
        const double dt = std::max(0.0, now - (last_ ? *last_ : now));
        // Follow the drift and catch up the remainder with a first-order response.
        const double follow = now - measuredAt_ <= kGlidePredictMaxS ? drift_ * dt : 0.0;
        *value_ += follow;
        *value_ += (target - *value_) * std::min(1.0, dt / glideS_);
    }
    last_ = now;
    if (!told_ || std::abs(*value_ - *told_) >= quantumHz_) {
        told_ = value_;
        return told_;
    }
    return std::nullopt;
}

} // namespace styxmtr::dsp
