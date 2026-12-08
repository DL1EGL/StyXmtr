#include "core/send_clock.h"

namespace styxmtr::core {

std::int64_t SendClock::lateness(std::int64_t hereUs, std::int64_t sentUs) {
    const std::int64_t offset = hereUs - sentUs;
    while (!offsets_.empty() && offsets_.front().first < hereUs - window_) {
        offsets_.pop_front();
    }
    // A new smaller offset makes all larger ones before it redundant.
    while (!offsets_.empty() && offsets_.back().second >= offset) {
        offsets_.pop_back();
    }
    offsets_.emplace_back(hereUs, offset);
    return offset - offsets_.front().second;
}

} // namespace styxmtr::core
