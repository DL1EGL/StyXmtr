// Paddles or straight key on the PC (CW key): pure computation.
//
// The keyer itself is the one from the ESP32 firmware (firmware/cwkeyer/src/keyer.h),
// included, not copied: Iambic A/B, bug and straight key compute on the PC
// exactly as in the ESP32. It schedules from the end of the previous element,
// not from the moment of the call. The edges therefore carry the scheduled time,
// and a thread that wakes up late does not distort any character; the TX chain
// plays them back with a fixed delay.
//
// Debouncing without latency as in the ESP32: the first change of an input
// applies immediately, after that the input is deaf for kDebounceUs. Whatever
// it shows then applies.
//
// Times in microseconds, monotonic (steady_clock), 64 bit.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace styxmtr::core {

class PaddleKeyer {
public:
    static constexpr std::int64_t kDebounceUs = 3'000;

    // As in device::cwkeyer::KeyerConfig: mode 0 straight key, 1 Iambic A,
    // 2 Iambic B, 3 bug; wpm 5..60; weight 25..75 (50 = 1:1).
    struct Settings {
        int mode = 2;
        int wpm = 20;
        int weight = 50;
        bool reverse = false; // dot and dash swapped
        bool operator==(const Settings&) const = default;
    };
    struct Edge {
        bool down;
        std::int64_t atUs;
    };

    PaddleKeyer();
    ~PaddleKeyer();
    PaddleKeyer(const PaddleKeyer&) = delete;
    PaddleKeyer& operator=(const PaddleKeyer&) = delete;

    // The inputs as they are at nowUs (raw, not debounced): dit = dot paddle
    // or straight key, dah = dash paddle. Returns the edges that were due up
    // to nowUs, in chronological order.
    std::vector<Edge> advance(std::int64_t nowUs, bool dit, bool dah, const Settings& settings);

    bool key() const;
    // Does the caller have to compute again soon? As long as a paddle is down,
    // the key is down or an element with its pause is still running; otherwise
    // it is enough to compute at the next change of an input.
    bool busy(std::int64_t nowUs, const Settings& settings) const;
    // Release everything (adapter gone): the edge, if the key was down.
    std::vector<Edge> release(std::int64_t nowUs);

private:
    struct Debounced {
        bool state = false;
        std::int64_t deafUntil = INT64_MIN;
        bool feed(std::int64_t nowUs, bool raw);
    };
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Debounced dit_;
    Debounced dah_;
    std::int64_t lastEdgeUs_ = INT64_MIN;
    bool down_ = false;
};

} // namespace styxmtr::core
