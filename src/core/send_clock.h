// The clock of a remote peer on the network (CW key).
//
// The CW key edges arrive with the peer's send time (its steady_clock,
// microseconds). The clocks of the two computers are unrelated; their
// difference plus the transit time is the offset "arrived here - sent there".
// The minimum of the offset over a sliding window is the fastest path. Whatever
// an edge lies above that, it spent waiting in the network: it is older than
// its age says by that amount.
//
// This puts an edge that was held up in the network back in its place. The
// network buffer of the keying session then only has to cover the waiting.
#pragma once

#include <cstdint>
#include <deque>
#include <utility>

namespace styxmtr::core {

class SendClock {
public:
    static constexpr std::int64_t kWindowUs = 30'000'000;

    explicit SendClock(std::int64_t windowUs = kWindowUs) : window_(windowUs) {}

    // An edge arrived at time hereUs, sent there at time sentUs. Returns how much
    // longer it was in transit than the fastest one in the window (>= 0).
    std::int64_t lateness(std::int64_t hereUs, std::int64_t sentUs);
    void reset() { offsets_.clear(); }

private:
    std::int64_t window_;
    // (arrival here, offset), offset ascending: the minimum at the front.
    std::deque<std::pair<std::int64_t, std::int64_t>> offsets_;
};

} // namespace styxmtr::core
