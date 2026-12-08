// The ESP32 CW keyer on USB: frames, settings, the keyer's clock and its
// heartbeat. Pure computation without serial port and without Qt, so that it
// can be tested completely (tests/tst_ptt.cpp). The connection is handled by
// app/cw_keyer_input.
//
// The protocol is defined in firmware/cwkeyer/src/protocol.h and included here
// directly, not copied. The keyer sends edges with its own microsecond clock;
// KeyerClock maps them onto the steady_clock of this computer (smallest gap
// between arrival and timestamp, like ClockMapper in LogRunner). KeyerLink
// reports each edge with this time and releases the key if no heartbeat
// arrived for 0.5 s.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace styxmtr::device::cwkeyer {

using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;

// USB ID of the native USB on the ESP32-S3.
inline const std::string kUsbVid = "303a";
inline const std::string kUsbPid = "1001";
// Without a heartbeat for this long, the keyer counts as lost (five missed).
inline constexpr double kSilenceS = 0.5;

Bytes encodeFrame(std::uint8_t type, const Bytes& payload = {});

// Assembles frames from arbitrarily split bytes. A corrupted frame only costs
// itself: the search restarts at the byte after the SOF.
class FrameDecoder {
public:
    std::vector<std::pair<std::uint8_t, Bytes>> feed(const std::uint8_t* data, std::size_t size);
    int dropped() const { return dropped_; }

private:
    Bytes buf_;
    int dropped_ = 0;
};

// The settings as the keyer keeps them in flash; limits as in keyer.h.
struct KeyerConfig {
    int mode = 2; // proto::MODE_IAMBIC_B
    int wpm = 20;
    int weight = 50;
    bool reverse = false;
    bool sidetone = true;
    int toneHz = 650;
    int volume = 60;

    KeyerConfig clamped() const;
    Bytes toBytes() const;
    static std::optional<KeyerConfig> fromBytes(const Bytes& payload);
    bool operator==(const KeyerConfig&) const = default;
};

// "straight", "iambic_a", "iambic_b", "bug", as in LogRunner.
std::string modeName(int mode);
std::optional<int> modeFromName(const std::string& name);

struct Hello {
    int version = 0;
    std::string firmware;
};

// Maps the keyer's 32-bit microseconds onto the steady_clock here.
class KeyerClock {
public:
    static constexpr std::size_t kWindow = 50; // heartbeats, i.e. five seconds

    // The 32-bit clock overflows after 71 minutes; this one does not.
    std::int64_t unwrap(std::uint32_t tUs);
    void observe(std::uint32_t tUs, Clock::time_point arrival);
    bool ready() const { return !offsets_.empty(); }
    Clock::time_point toHost(std::uint32_t tUs);
    void reset();

private:
    std::optional<std::int64_t> latest_;
    std::deque<std::int64_t> offsets_; // arrival minus timestamp, in us
};

// Turns what comes from the keyer into edges on this computer's clock.
class KeyerLink {
public:
    // down, time of the edge here.
    using EdgeSink = std::function<void(bool, Clock::time_point)>;

    explicit KeyerLink(EdgeSink sink);
    // A verified packet (type, payload), arrived at time `arrival`.
    void handle(std::uint8_t type, const Bytes& payload, Clock::time_point arrival);
    // Call regularly: if the key is down and nothing came for 0.5 s, release.
    void tick(Clock::time_point now);
    // Reconnected: forget everything; a key that is down is released.
    void reset(Clock::time_point now);

    bool alive(Clock::time_point now) const;
    bool down() const { return down_; }
    std::int64_t lostEdges() const { return lost_; }
    std::int64_t silentReleases() const { return silentReleases_; }
    const std::optional<Hello>& hello() const { return hello_; }
    const std::optional<KeyerConfig>& config() const { return config_; }

private:
    void edge(bool down, Clock::time_point t);

    EdgeSink sink_;
    KeyerClock clock_;
    bool down_ = false;
    std::optional<std::uint16_t> nextSeq_;
    std::optional<Clock::time_point> lastSeen_;
    std::int64_t lost_ = 0;
    std::int64_t silentReleases_ = 0;
    std::optional<Hello> hello_;
    std::optional<KeyerConfig> config_;
};

// The serial ports behind which an ESP32-S3 with native USB sits. macOS
// reports no ID; there all cu.usbmodem* count.
std::vector<std::string> findKeyerPorts();
// "auto": the single keyer found, otherwise DeviceError with the reason.
std::string resolveKeyerPort(const std::string& wanted);

} // namespace styxmtr::device::cwkeyer
