#include "device/cwkeyer.h"

#include <algorithm>
#include <stdexcept>

#include "../../firmware/cwkeyer/src/protocol.h"
#include "device/backend.h"
#include "device/serial_lines.h"

namespace styxmtr::device::cwkeyer {

namespace {

std::uint16_t u16(const Bytes& p, std::size_t at) {
    return std::uint16_t(p[at] | (p[at + 1] << 8));
}

std::uint32_t u32(const Bytes& p, std::size_t at) {
    return std::uint32_t(p[at]) | (std::uint32_t(p[at + 1]) << 8) | (std::uint32_t(p[at + 2]) << 16) |
           (std::uint32_t(p[at + 3]) << 24);
}

} // namespace

Bytes encodeFrame(std::uint8_t type, const Bytes& payload) {
    if (payload.size() > proto::MAX_PAYLOAD) {
        throw std::invalid_argument("Nutzdaten zu lang");
    }
    Bytes body{type, std::uint8_t(payload.size())};
    body.insert(body.end(), payload.begin(), payload.end());
    Bytes out{proto::SOF};
    out.insert(out.end(), body.begin(), body.end());
    out.push_back(proto::crc8(body.data(), std::uint8_t(body.size())));
    return out;
}

std::vector<std::pair<std::uint8_t, Bytes>> FrameDecoder::feed(const std::uint8_t* data, std::size_t size) {
    buf_.insert(buf_.end(), data, data + size);
    std::vector<std::pair<std::uint8_t, Bytes>> frames;
    while (true) {
        const auto start = std::find(buf_.begin(), buf_.end(), proto::SOF);
        if (start == buf_.end()) {
            buf_.clear();
            return frames;
        }
        buf_.erase(buf_.begin(), start);
        if (buf_.size() < 3) {
            return frames;
        }
        const std::size_t length = buf_[2];
        if (length > proto::MAX_PAYLOAD) {
            ++dropped_;
            buf_.erase(buf_.begin());
            continue;
        }
        const std::size_t end = 4 + length;
        if (buf_.size() < end) {
            return frames;
        }
        if (proto::crc8(buf_.data() + 1, std::uint8_t(2 + length)) == buf_[3 + length]) {
            frames.emplace_back(buf_[1], Bytes(buf_.begin() + 3, buf_.begin() + std::ptrdiff_t(3 + length)));
            buf_.erase(buf_.begin(), buf_.begin() + std::ptrdiff_t(end));
        } else {
            ++dropped_;
            buf_.erase(buf_.begin());
        }
    }
}

KeyerConfig KeyerConfig::clamped() const {
    KeyerConfig c = *this;
    if (c.mode < proto::MODE_STRAIGHT || c.mode > proto::MODE_BUG) {
        c.mode = proto::MODE_IAMBIC_B;
    }
    c.wpm = std::clamp(c.wpm, int(proto::WPM_MIN), int(proto::WPM_MAX));
    c.weight = std::clamp(c.weight, int(proto::WEIGHT_MIN), int(proto::WEIGHT_MAX));
    c.toneHz = std::clamp(c.toneHz, int(proto::TONE_MIN), int(proto::TONE_MAX));
    c.volume = std::clamp(c.volume, 0, int(proto::VOLUME_MAX));
    return c;
}

Bytes KeyerConfig::toBytes() const {
    const KeyerConfig c = clamped();
    const std::uint8_t flags = std::uint8_t((c.reverse ? proto::FLAG_REVERSE : 0) |
                                            (c.sidetone ? proto::FLAG_SIDETONE : 0));
    return {std::uint8_t(c.mode),          std::uint8_t(c.wpm),         std::uint8_t(c.weight), flags,
            std::uint8_t(c.toneHz & 0xFF), std::uint8_t(c.toneHz >> 8), std::uint8_t(c.volume), 0};
}

std::optional<KeyerConfig> KeyerConfig::fromBytes(const Bytes& p) {
    if (p.size() != proto::CONFIG_SIZE) {
        return std::nullopt;
    }
    KeyerConfig c;
    c.mode = p[0];
    c.wpm = p[1];
    c.weight = p[2];
    c.reverse = (p[3] & proto::FLAG_REVERSE) != 0;
    c.sidetone = (p[3] & proto::FLAG_SIDETONE) != 0;
    c.toneHz = u16(p, 4);
    c.volume = p[6];
    return c.clamped();
}

std::string modeName(int mode) {
    switch (mode) {
    case proto::MODE_STRAIGHT:
        return "straight";
    case proto::MODE_IAMBIC_A:
        return "iambic_a";
    case proto::MODE_IAMBIC_B:
        return "iambic_b";
    case proto::MODE_BUG:
        return "bug";
    default:
        return {};
    }
}

std::optional<int> modeFromName(const std::string& name) {
    for (int mode = proto::MODE_STRAIGHT; mode <= proto::MODE_BUG; ++mode) {
        if (modeName(mode) == name) {
            return mode;
        }
    }
    return std::nullopt;
}

// -- clock ------------------------------------------------------------------------

std::int64_t KeyerClock::unwrap(std::uint32_t tUs) {
    // The wrap-around round closest to the most recent timestamp: this way a
    // slightly older edge may arrive after a newer heartbeat.
    if (!latest_) {
        latest_ = std::int64_t(tUs);
        return *latest_;
    }
    std::int64_t value = (*latest_ & ~std::int64_t(0xFFFFFFFF)) | std::int64_t(tUs);
    if (value - *latest_ > (std::int64_t(1) << 31)) {
        value -= std::int64_t(1) << 32;
    } else if (*latest_ - value > (std::int64_t(1) << 31)) {
        value += std::int64_t(1) << 32;
    }
    latest_ = std::max(*latest_, value);
    return value;
}

void KeyerClock::observe(std::uint32_t tUs, Clock::time_point arrival) {
    const std::int64_t arrivalUs =
        std::chrono::duration_cast<std::chrono::microseconds>(arrival.time_since_epoch()).count();
    offsets_.push_back(arrivalUs - unwrap(tUs));
    while (offsets_.size() > kWindow) {
        offsets_.pop_front();
    }
}

Clock::time_point KeyerClock::toHost(std::uint32_t tUs) {
    const std::int64_t offset = *std::min_element(offsets_.begin(), offsets_.end());
    return Clock::time_point(
        std::chrono::duration_cast<Clock::duration>(std::chrono::microseconds(unwrap(tUs) + offset)));
}

void KeyerClock::reset() {
    latest_.reset();
    offsets_.clear();
}

// -- link -------------------------------------------------------------------------

KeyerLink::KeyerLink(EdgeSink sink) : sink_(std::move(sink)) {}

void KeyerLink::edge(bool down, Clock::time_point t) {
    down_ = down;
    if (sink_) {
        sink_(down, t);
    }
}

void KeyerLink::handle(std::uint8_t type, const Bytes& payload, Clock::time_point arrival) {
    lastSeen_ = arrival;
    if ((type == proto::MSG_KEY || type == proto::MSG_HEARTBEAT) && payload.size() == proto::KEY_PAYLOAD) {
        const std::uint16_t seq = u16(payload, 0);
        const bool down = payload[2] != 0;
        const std::uint32_t tUs = u32(payload, 3);
        if (type == proto::MSG_HEARTBEAT) {
            clock_.observe(tUs, arrival);
            // If an edge was missing, the heartbeat tells how the key is.
            if (down != down_) {
                edge(down, arrival);
            }
            return;
        }
        if (nextSeq_ && seq != *nextSeq_) {
            lost_ += std::uint16_t(seq - *nextSeq_);
        }
        nextSeq_ = std::uint16_t(seq + 1);
        if (!clock_.ready()) {
            clock_.observe(tUs, arrival); // until the first heartbeat: the arrival
        }
        edge(down, clock_.toHost(tUs));
        return;
    }
    if (type == proto::MSG_CONFIG) {
        if (auto config = KeyerConfig::fromBytes(payload)) {
            config_ = *config;
        }
        return;
    }
    if (type == proto::MSG_HELLO && payload.size() == 3) {
        hello_ = Hello{payload[0], std::to_string(payload[1]) + "." + std::to_string(payload[2])};
    }
}

void KeyerLink::tick(Clock::time_point now) {
    if (down_ && !alive(now)) {
        ++silentReleases_;
        edge(false, now);
    }
}

void KeyerLink::reset(Clock::time_point now) {
    if (down_) {
        edge(false, now);
    }
    clock_.reset();
    nextSeq_.reset();
    lastSeen_.reset();
    hello_.reset();
    config_.reset();
}

bool KeyerLink::alive(Clock::time_point now) const {
    return lastSeen_ && std::chrono::duration<double>(now - *lastSeen_).count() < kSilenceS;
}

// -- ports ------------------------------------------------------------------------

std::vector<std::string> findKeyerPorts() {
    std::vector<std::string> out;
    for (const SerialPortEntry& entry : listSerialPorts()) {
        const bool byId = entry.vid == kUsbVid && entry.pid == kUsbPid;
        const bool macModem = entry.vid.empty() && entry.port.find("cu.usbmodem") != std::string::npos;
        if (byId || macModem) {
            out.push_back(entry.port);
        }
    }
    return out;
}

std::string resolveKeyerPort(const std::string& wanted) {
    if (wanted != "auto") {
        return wanted;
    }
    const std::vector<std::string> found = findKeyerPorts();
    if (found.empty()) {
        throw DeviceError("Kein CW-Keyer (ESP32-S3, USB 303A:1001) gefunden");
    }
    if (found.size() > 1) {
        std::string list;
        for (const std::string& port : found) {
            list += (list.empty() ? "" : ", ") + port;
        }
        throw DeviceError("Mehrere CW-Keyer gefunden (" + list + "); bitte einen wählen");
    }
    return found.front();
}

} // namespace styxmtr::device::cwkeyer
