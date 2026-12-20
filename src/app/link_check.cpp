#include "app/link_check.h"

#include <algorithm>
#include <utility>

namespace styxmtr::app {

bool LinkCheck::feed(double seconds, std::int64_t samples, double rateHz) {
    // Freshly opened (counter went down) or a different rate: start measuring from scratch.
    if (!points_.empty() && (samples < points_.back().second || rateHz != wantedHz_)) {
        points_.clear();
        belowSince_.reset();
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
    if (share < kSlowBelow) {
        if (!belowSince_) {
            belowSince_ = seconds;
            dipLowHz_ = measuredHz_;
        }
        dipLowHz_ = std::min(dipLowHz_, measuredHz_);
        if (!slow_ && seconds - *belowSince_ >= holdS_) {
            slow_ = true;
        }
    } else if (share > kFineAbove) {
        if (belowSince_ && !slow_) {
            briefDipHz_ = dipLowHz_;
        }
        belowSince_.reset();
        slow_ = false;
    }
    return slow_ != before;
}

std::optional<double> LinkCheck::takeBriefDip() {
    return std::exchange(briefDipHz_, std::nullopt);
}

void LinkCheck::reset() {
    points_.clear();
    slow_ = false;
    measuredHz_ = 0.0;
    wantedHz_ = 0.0;
    belowSince_.reset();
    dipLowHz_ = 0.0;
    briefDipHz_.reset();
}

} // namespace styxmtr::app
