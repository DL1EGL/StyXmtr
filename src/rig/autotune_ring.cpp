#include "rig/autotune_ring.h"

#include "dsp/autotune.h"

namespace styxmtr::rig {

bool autotuneMode(const std::string& mode) {
    return mode == "USB" || mode == "LSB";
}

AutotuneRing::AutotuneRing(double rateHz, std::function<AutotuneStamp()> stamp, double seconds)
    : decimator_(rateHz, dsp::autotune::kRateHz, 3600.0), rate_(decimator_.rateOut()),
      limit_(static_cast<std::size_t>(seconds * rate_)), stamp_(std::move(stamp)) {}

void AutotuneRing::reset() {
    chunks_.clear();
    size_ = 0;
    decimator_.reset();
}

void AutotuneRing::feed(const dsp::CVec& baseband) {
    const AutotuneStamp stamp = stamp_();
    if (!last_ || !(*last_ == stamp)) {
        last_ = stamp;
        reset();
    }
    if (stamp.tx || !autotuneMode(stamp.mode)) {
        return;
    }
    dsp::CVec narrow = decimator_(baseband);
    if (narrow.empty()) {
        return;
    }
    size_ += narrow.size();
    chunks_.push_back(narrow);
    while (!chunks_.empty() && size_ - chunks_.front().size() >= limit_) {
        size_ -= chunks_.front().size();
        chunks_.pop_front();
    }
    if (listener) {
        listener(narrow);
    }
}

double AutotuneRing::seconds() const {
    return double(std::min(size_, limit_)) / rate_;
}

dsp::CVec AutotuneRing::snapshot() const {
    dsp::CVec all;
    all.reserve(size_);
    for (const dsp::CVec& chunk : chunks_) {
        all.insert(all.end(), chunk.begin(), chunk.end());
    }
    if (all.size() > limit_) {
        all.erase(all.begin(), all.end() - std::ptrdiff_t(limit_));
    }
    return all;
}

} // namespace styxmtr::rig
