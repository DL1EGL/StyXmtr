#include "dsp/keyclock.h"

#include <cmath>
#include <stdexcept>

namespace styxmtr::dsp {

namespace {

double seconds(KeyClock::Clock::time_point t) {
    return std::chrono::duration<double>(t.time_since_epoch()).count();
}

} // namespace

KeyClock::KeyClock(double rateHz, double windowS) : rate_(rateHz), window_(windowS) {
    if (rateHz <= 0) {
        throw std::invalid_argument("die Abtastrate muss grösser als 0 sein");
    }
}

void KeyClock::anchor(Clock::time_point at, std::int64_t position) {
    const double now = seconds(at);
    const double offset = now - double(position) / rate_;
    // Sliding minimum: a newer entry evicts the older ones that are not smaller than it.
    while (!offsets_.empty() && offsets_.back().second >= offset) {
        offsets_.pop_back();
    }
    offsets_.emplace_back(now, offset);
    while (offsets_.front().first < now - window_) {
        offsets_.pop_front();
    }
}

std::int64_t KeyClock::sampleFor(Clock::time_point t) const {
    if (offsets_.empty()) {
        throw std::logic_error("KeyClock ohne Anker");
    }
    return std::int64_t(std::llround((seconds(t) - offsets_.front().second) * rate_));
}

} // namespace styxmtr::dsp
