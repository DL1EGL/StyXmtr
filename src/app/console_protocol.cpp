#include "app/console_protocol.h"

#include <algorithm>

namespace styxmtr::app::console {

namespace {

constexpr std::size_t kLongLength = 20;
constexpr std::uint8_t kLong = 0x11;
constexpr std::uint8_t kKeys = 0x13;
constexpr std::uint8_t kDeviceIndex = 0xff;
constexpr std::uint8_t kError = 0xff;

// ReprogControlsV4: functions and bits.
constexpr std::uint8_t kGetCount = 0;
constexpr std::uint8_t kGetCidInfo = 1;
constexpr std::uint8_t kSetCidReporting = 3;
constexpr std::uint8_t kDivertable = 0x20; // bit in the flags of getCidInfo
constexpr std::uint8_t kDivertOn = 0x03;   // divert valid + divert
constexpr std::uint8_t kDivertOff = 0x02;  // divert valid, without divert
// MultiRoller: functions and mode.
constexpr std::uint8_t kGetCapabilities = 0;
constexpr std::uint8_t kSetMode = 3;
constexpr std::uint8_t kModeDiverted = 1; // measured on the Dialpad; it rejects 2
constexpr std::uint8_t kModeNative = 0;
// More keys than this means the device reported something unexpected.
constexpr int kMaxCids = 16;

std::optional<std::uint8_t> featureIndex(std::uint16_t feature, const Ask& ask) {
    const std::optional<Params> r = ask(0x00, 0, {std::uint8_t(feature >> 8), std::uint8_t(feature & 0xff)});
    if (!r) {
        return std::nullopt;
    }
    return (*r)[0];
}

int rollerElement(int roller) {
    // Measured on the Dialpad: roller 1 counts 180 per revolution (large knob),
    // roller 0 counts 40 (small roller).
    return roller == 1 ? kKnob : kRoller;
}

} // namespace

bool isEncoder(int element) {
    return element == kKnob || element == kRoller;
}

bool isImageKey(int element) {
    return element >= kKey1 && element < kKey1 + kKeyCount;
}

std::vector<Report> imagePackets(int key, const std::vector<std::uint8_t>& jpeg) {
    // Measured on the Pi: the keys lie on a 158-pixel grid on the Keypad's
    // screen, the first one at 23/6.
    constexpr std::uint8_t kHead[] = {0x14, 0xff, 0x02, 0x2b};
    constexpr std::size_t kFirstHead = 20;
    constexpr std::size_t kNextHead = 5;
    const int row = key / 3;
    const int col = key % 3;
    const int x = 23 + col * (kImageSize + 40);
    const int y = 6 + row * (kImageSize + 40);
    const auto packetByte = [](int index, bool first, bool last) {
        return std::uint8_t(index | 0x20 | (first ? 0x80 : 0) | (last ? 0x40 : 0));
    };
    const auto be16 = [](Report& r, std::size_t at, int value) {
        r[at] = std::uint8_t((value >> 8) & 0xff);
        r[at + 1] = std::uint8_t(value & 0xff);
    };
    std::vector<Report> out;
    std::size_t done = 0;
    int index = 1;
    do {
        Report r(kImageReportLength, 0);
        std::copy(std::begin(kHead), std::end(kHead), r.begin());
        const std::size_t head = index == 1 ? kFirstHead : kNextHead;
        const std::size_t room = kImageReportLength - head;
        const std::size_t take = std::min(room, jpeg.size() - done);
        r[4] = packetByte(index, index == 1, done + take == jpeg.size());
        if (index == 1) {
            r[5] = 0x01;
            r[7] = 0x01;
            be16(r, 9, x);
            be16(r, 11, y);
            be16(r, 13, kImageSize);
            be16(r, 15, kImageSize);
            be16(r, 18, int(jpeg.size()));
        }
        std::copy_n(jpeg.begin() + std::ptrdiff_t(done), take, r.begin() + std::ptrdiff_t(head));
        done += take;
        out.push_back(std::move(r));
        ++index;
    } while (done < jpeg.size());
    return out;
}

std::string elementName(int element) {
    if (element >= kKey1 && element < kKey1 + kKeyCount) {
        return "Bildtaste " + std::to_string(element - kKey1 + 1);
    }
    if (element >= kDialKey1 && element < kDialKey1 + kDialKeyCount) {
        return "Dialpad-Taste " + std::to_string(element - kDialKey1 + 1);
    }
    switch (element) {
    case kPageLeft:
        return "Blättertaste links";
    case kPageRight:
        return "Blättertaste rechts";
    case kKnob:
        return "Großer Knopf";
    case kRoller:
        return "Roller";
    default:
        return "Konsole " + std::to_string(element);
    }
}

Report request(std::uint8_t feature, std::uint8_t function, const std::vector<std::uint8_t>& params) {
    Report r(kLongLength, 0);
    r[0] = kLong;
    r[1] = kDeviceIndex;
    r[2] = feature;
    r[3] = std::uint8_t((function << 4) | kSoftwareId);
    std::copy_n(params.begin(), std::min(params.size(), kLongLength - 4), r.begin() + 4);
    return r;
}

std::optional<Reply> replyOf(const Report& report) {
    if (report.size() < 7 || (report[0] != kLong && report[0] != 0x10) || report[1] != kDeviceIndex) {
        return std::nullopt;
    }
    Reply reply;
    std::size_t from = 4;
    if (report[2] == kError) {
        // 11 ff ff <feature> <function|sender> <error>
        if ((report[4] & 0x0f) != kSoftwareId) {
            return std::nullopt;
        }
        reply.error = true;
        reply.feature = report[3];
        reply.function = report[4] >> 4;
        from = 5;
    } else {
        if ((report[3] & 0x0f) != kSoftwareId) {
            return std::nullopt;
        }
        reply.feature = report[2];
        reply.function = report[3] >> 4;
    }
    for (std::size_t i = 0; i < reply.params.size() && from + i < report.size(); ++i) {
        reply.params[i] = report[from + i];
    }
    return reply;
}

std::optional<Setup> setUp(Device device, const Ask& ask) {
    Setup setup;
    const std::optional<std::uint8_t> reprog = featureIndex(kFeatureReprog, ask);
    if (!reprog) {
        return std::nullopt; // does not answer
    }
    setup.reprog = *reprog;
    if (setup.reprog != 0) {
        const std::optional<Params> count = ask(setup.reprog, kGetCount, {});
        const int n = count ? std::min<int>((*count)[0], kMaxCids) : 0;
        for (int i = 0; i < n; ++i) {
            const std::optional<Params> info = ask(setup.reprog, kGetCidInfo, {std::uint8_t(i)});
            if (info && ((*info)[4] & kDivertable) != 0) {
                setup.cids.push_back(std::uint16_t(((*info)[0] << 8) | (*info)[1]));
            }
        }
        for (std::uint16_t cid : setup.cids) {
            ask(setup.reprog, kSetCidReporting, {std::uint8_t(cid >> 8), std::uint8_t(cid & 0xff), kDivertOn});
        }
    }
    if (device == Device::Dialpad) {
        const std::optional<std::uint8_t> roller = featureIndex(kFeatureMultiRoller, ask);
        setup.multiRoller = roller.value_or(0);
        if (setup.multiRoller != 0) {
            const std::optional<Params> caps = ask(setup.multiRoller, kGetCapabilities, {});
            setup.rollers = caps ? std::min<int>((*caps)[0] & 0x0f, 4) : 0;
            for (int r = 0; r < setup.rollers; ++r) {
                ask(setup.multiRoller, kSetMode, {std::uint8_t(r), kModeDiverted});
            }
        }
    }
    return setup;
}

void restore(const Setup& setup, const Ask& ask) {
    for (std::uint16_t cid : setup.cids) {
        ask(setup.reprog, kSetCidReporting, {std::uint8_t(cid >> 8), std::uint8_t(cid & 0xff), kDivertOff});
    }
    for (int r = 0; r < setup.rollers; ++r) {
        ask(setup.multiRoller, kSetMode, {std::uint8_t(r), kModeNative});
    }
}

int Parser::elementOfCid(std::uint16_t cid) const {
    const auto it = std::find(setup_.cids.begin(), setup_.cids.end(), cid);
    if (it == setup_.cids.end()) {
        return 0;
    }
    const int at = int(it - setup_.cids.begin());
    return device_ == Device::Keypad ? kPageLeft + at : kDialKey1 + at;
}

void Parser::diff(std::set<int> now, std::vector<Event>& out, std::set<int>& held) {
    for (int e : now) {
        if (held.count(e) == 0) {
            out.push_back({e, true, 0, 0});
        }
    }
    for (int e : held) {
        if (now.count(e) == 0) {
            out.push_back({e, false, 0, 0});
        }
    }
    held = std::move(now);
}

std::vector<Event> Parser::feed(const Report& report) {
    std::vector<Event> out;
    if (report.size() < 6 || report[1] != kDeviceIndex) {
        return out;
    }
    if (device_ == Device::Keypad && report[0] == kKeys && report[2] == 0x02 && report[3] == 0x00 &&
        report[5] == 0x01) {
        std::set<int> now;
        for (std::size_t i = 6; i < report.size() && report[i] != 0; ++i) {
            if (report[i] >= 1 && report[i] <= kKeyCount) {
                now.insert(kKey1 + report[i] - 1);
            }
        }
        diff(std::move(now), out, keys_);
        return out;
    }
    if (report[0] != kLong || report[3] != 0x00 || report[2] == 0) {
        return out; // replies (sender != 0) and anything foreign
    }
    if (report[2] == setup_.reprog) {
        std::set<int> now;
        for (std::size_t i = 4; i + 1 < report.size(); i += 2) {
            const std::uint16_t cid = std::uint16_t((report[i] << 8) | report[i + 1]);
            if (cid == 0) {
                break;
            }
            if (const int e = elementOfCid(cid); e != 0) {
                now.insert(e);
            }
        }
        diff(std::move(now), out, diverted_);
        return out;
    }
    if (device_ == Device::Dialpad && report[2] == setup_.multiRoller && report.size() >= 10) {
        const int delta = static_cast<std::int8_t>(report[5]);
        if (delta != 0) {
            const std::uint32_t ms = (std::uint32_t(report[7]) << 16) | (std::uint32_t(report[8]) << 8) | report[9];
            out.push_back({rollerElement(report[4]), false, delta, ms});
        }
    }
    return out;
}

std::vector<Event> Parser::releaseAll() {
    std::vector<Event> out;
    diff({}, out, keys_);
    diff({}, out, diverted_);
    return out;
}

} // namespace styxmtr::app::console
