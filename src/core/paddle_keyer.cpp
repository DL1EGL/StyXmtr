#include "core/paddle_keyer.h"

#include <algorithm>
#include <climits>

#include "../../firmware/cwkeyer/src/keyer.h"

namespace styxmtr::core {

struct PaddleKeyer::Impl {
    ::Keyer keyer;
};

bool PaddleKeyer::Debounced::feed(std::int64_t nowUs, bool raw) {
    if (raw != state && nowUs >= deafUntil) {
        state = raw;
        deafUntil = nowUs + kDebounceUs;
    }
    return state;
}

PaddleKeyer::PaddleKeyer() : impl_(std::make_unique<Impl>()) {}

PaddleKeyer::~PaddleKeyer() = default;

bool PaddleKeyer::key() const {
    return down_;
}

std::vector<PaddleKeyer::Edge> PaddleKeyer::advance(std::int64_t nowUs, bool dit, bool dah, const Settings& settings) {
    ::KeyerConfig cfg;
    cfg.mode = std::uint8_t(settings.mode);
    cfg.wpm = std::uint8_t(std::clamp(settings.wpm, 0, 255));
    cfg.weight = std::uint8_t(std::clamp(settings.weight, 0, 255));
    cfg.clamp();
    bool d = dit_.feed(nowUs, dit);
    bool a = dah_.feed(nowUs, dah);
    if (settings.reverse) {
        std::swap(d, a);
    }
    // The keyer works with 32-bit microseconds (overflows after 71 minutes; it
    // works with differences). Its edge time is never after nowUs.
    const auto now32 = std::uint32_t(nowUs);
    std::vector<Edge> edges;
    // One step reports at most one change; after a long sleep several can be
    // due (end of the element, start of the next one).
    for (int guard = 0; guard < 256; ++guard) {
        const ::Keyer::Step step = impl_->keyer.step(now32, d, a, cfg);
        if (!step.changed) {
            break;
        }
        const std::int64_t at = nowUs - std::int64_t(std::uint32_t(now32 - step.at_us));
        down_ = step.key;
        lastEdgeUs_ = at;
        edges.push_back({step.key, at});
    }
    return edges;
}

bool PaddleKeyer::busy(std::int64_t nowUs, const Settings& settings) const {
    if (down_ || dit_.state || dah_.state) {
        return true;
    }
    // After the last release, at most the pause still runs (under two dot
    // lengths), then the keyer goes idle. Three dot lengths of margin.
    const std::int64_t ditUs = 1'200'000 / std::clamp(settings.wpm, 5, 60);
    return lastEdgeUs_ != INT64_MIN && nowUs - lastEdgeUs_ < 3 * ditUs;
}

std::vector<PaddleKeyer::Edge> PaddleKeyer::release(std::int64_t nowUs) {
    impl_ = std::make_unique<Impl>();
    dit_ = {};
    dah_ = {};
    lastEdgeUs_ = INT64_MIN;
    if (!down_) {
        return {};
    }
    down_ = false;
    return {{false, nowUs}};
}

} // namespace styxmtr::core
