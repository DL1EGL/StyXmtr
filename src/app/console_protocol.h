// MX Creative Console without Logitech software: HID++ 2.0 for Keypad and
// Dialpad, without hidapi and without Qt, so that tst_app can test everything
// with recorded reports. Measured on the Pi (both HID++ 4.5).
//
// Reports start with the report ID, as hidapi delivers and expects them:
//   0x11  HID++ long, 20 bytes: 11 ff <feature> <function<<4 | sender> <16 bytes>
//   0x13  Keypad: display keys  13 ff 02 00 <counter> 01 <pressed keys 1..9, 0 = end>
//   0x14  Keypad: key images, 4095 bytes per packet:
//         14 ff 02 2b <packet> ... ; the first packet carries a header with
//         position, size and length of the JPEG (imagePackets).
// Diverted keys (ReprogControlsV4, 0x1b04, event 0):
//   11 ff <idx> 00 <cid1 hi lo> <cid2 hi lo> ...   pressed CIDs, 0 = end
// Diverted rotary encoders (MultiRoller, 0x4610, event 0):
//   11 ff <idx> 00 <roller> <steps s8> 00 <device time ms, 24 bit>
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace styxmtr::app::console {

constexpr std::uint16_t kVendor = 0x046d;
constexpr std::uint16_t kKeypadProduct = 0xc354;
constexpr std::uint16_t kDialpadProduct = 0xbc00;
// The HID++ collection of both devices (Logitech vendor-specific usage page).
constexpr std::uint16_t kUsagePage = 0xff43;

enum class Device { Keypad, Dialpad };

// The elements as the engine sees them (midi::Kind::Console, number).
constexpr int kKey1 = 1;        // display keys 1..9, top left to bottom right
constexpr int kKeyCount = 9;
constexpr int kPageLeft = 10;   // page keys below the display keys
constexpr int kPageRight = 11;
constexpr int kKnob = 20;       // large knob of the Dialpad
constexpr int kRoller = 21;     // small roller
constexpr int kDialKey1 = 31;   // Dialpad keys 1..4
constexpr int kDialKeyCount = 4;

bool isEncoder(int element);
bool isImageKey(int element);
std::string elementName(int element); // German: "Bildtaste 3", "Grosser Knopf" ...

// HID++ features that StyXmtr needs.
constexpr std::uint16_t kFeatureRoot = 0x0000;
constexpr std::uint16_t kFeatureReprog = 0x1b04;
constexpr std::uint16_t kFeatureMultiRoller = 0x4610;
// Our software ID in HID++ (Logitech uses its own; 0x0a is free).
constexpr std::uint8_t kSoftwareId = 0x0a;

using Report = std::vector<std::uint8_t>;
using Params = std::array<std::uint8_t, 16>;

// A request as a long report (20 bytes).
Report request(std::uint8_t feature, std::uint8_t function, const std::vector<std::uint8_t>& params = {});

// The reply to one of our own requests (sender kSoftwareId), otherwise nothing.
struct Reply {
    std::uint8_t feature = 0;
    std::uint8_t function = 0;
    bool error = false; // HID++ error (report with 0xff in place of the feature)
    Params params{};
};
std::optional<Reply> replyOf(const Report& report);

// What is configured on connect and what reading needs afterwards.
struct Setup {
    std::uint8_t reprog = 0;      // index of ReprogControlsV4, 0 = missing
    std::uint8_t multiRoller = 0; // index of MultiRoller (Dialpad only), 0 = missing
    int rollers = 0;
    // Diverted keys in the device's order; the position gives the element
    // (Keypad: kPageLeft + position, Dialpad: kDialKey1 + position).
    std::vector<std::uint16_t> cids;
};

// A request and its reply; nothing if the device does not answer or answers
// with an error. hidapi on the real device, a fake in tst_app.
using Ask = std::function<std::optional<Params>(std::uint8_t feature, std::uint8_t function,
                                                const std::vector<std::uint8_t>& params)>;

// Looks up the features, diverts all divertable keys and (Dialpad) both rotary
// encoders: afterwards the operating system sees none of them, no scrolling, no
// mouse buttons. Nothing if the device does not answer.
std::optional<Setup> setUp(Device device, const Ask& ask);
// Back to factory behaviour (program exit, console switched off).
void restore(const Setup& setup, const Ask& ask);

// Key images: JPEG with kImageSize x kImageSize pixels per display key.
constexpr int kImageSize = 118;
constexpr std::size_t kImageReportLength = 4095;
// The packets for an image on display key `key` (0..8, top left to bottom
// right), each kImageReportLength bytes long, padded with zeros.
std::vector<Report> imagePackets(int key, const std::vector<std::uint8_t>& jpeg);

// An event for the engine.
struct Event {
    int element = 0;
    bool pressed = false; // keys
    int delta = 0;        // rotary encoder: signed steps
    std::uint32_t deviceMs = 0; // rotary encoder: device timestamp (24 bit)
};

// Reads a device's reports and turns them into events: press and release per
// key, steps per rotary encoder. Keeps track of what is pressed.
class Parser {
public:
    explicit Parser(Device device) : device_(device) {}
    void setSetup(const Setup& setup) { setup_ = setup; }
    const Setup& setup() const { return setup_; }
    std::vector<Event> feed(const Report& report);
    // Releases whatever is currently pressed (device gone): events for that.
    std::vector<Event> releaseAll();

private:
    int elementOfCid(std::uint16_t cid) const;
    void diff(std::set<int> now, std::vector<Event>& out, std::set<int>& held);

    Device device_;
    Setup setup_;
    std::set<int> keys_;  // pressed display keys (elements)
    std::set<int> diverted_; // pressed diverted keys (elements)
};

} // namespace styxmtr::app::console
