#include "app/link_check.h"

namespace styxmtr::app {

bool LinkCheck::feed(double seconds, std::int64_t samples, double rateHz) {
    // Freshly opened (counter went down) or a different rate: start measuring from scratch.
    if (!points_.empty() && (samples < points_.back().second || rateHz != wantedHz_)) {
        points_.clear();
    }
    wantedHz_ = rateHz;
    points_.emplace_back(seconds, samples);
    while (points_.size() > 2 && seconds - points_[1].first >= kWindowS) {
        points_.pop_front();
    }
    const double span = seconds - points_.front().first;
    if (span < kMinSpanS || rateHz <= 0.0) {
        return false;
    }
    measuredHz_ = double(samples - points_.front().second) / span;
    const double share = measuredHz_ / rateHz;
    const bool before = slow_;
    if (!slow_ && share < kSlowBelow) {
        slow_ = true;
    } else if (slow_ && share > kFineAbove) {
        slow_ = false;
    }
    return slow_ != before;
}

void LinkCheck::reset() {
    points_.clear();
    slow_ = false;
    measuredHz_ = 0.0;
    wantedHz_ = 0.0;
}

} // namespace styxmtr::app
