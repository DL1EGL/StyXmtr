// PTT via a USB relay with an ATtiny45 (requested by the author, 21 Dec 2026).
//
// The boards present themselves as a USB HID device (16C0:05DF, V-USB) with the
// product name "USBRelay1", "USBRelay2", "USBRelay4" or "USBRelay8": the digit
// is the number of relays. Each board carries a serial of five characters,
// which tells several boards apart. Protocol as in the open-source tool
// usbrelay (libusbrelay.c):
// - switch: 9 bytes, report ID 0, then FF (on) or FD (off) and the relay
//   number 1..8, the rest zeros;
// - read: feature report, 9 bytes; serial in the first five data bytes, the
//   state of the relays in data byte 7 (bit 0 = relay 1).
// Unlike the CH340 board, this one reports its state: after keying, StyXmtr
// reads it back and refuses to transmit if a relay did not pull in. Which relay
// follows the PTT and which the connection: relay_switch.h.
//
// The device opens at the first switching and stays open; at the start and on
// closing, "off" is sent. Limitation as with the CH340: if StyXmtr dies while
// the relay is pulled in, it stays pulled in until the board is unplugged.
// Linux: the user needs access to /dev/hidraw* (udev rule, install.sh).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/relay_channels.h"
#include "device/relay_switch.h"
#include "device/usb_relay.h"

namespace styxmtr::device {

inline constexpr std::uint16_t kHidRelayVendor = 0x16C0;
inline constexpr std::uint16_t kHidRelayProduct = 0x05DF;
inline constexpr std::size_t kHidRelayReportSize = 9; // report ID + 8 data bytes
inline constexpr std::size_t kHidRelaySerialLength = 5;

// The 9 bytes that switch relay 1..8 on or off.
std::vector<std::uint8_t> hidRelayCommand(int channel, bool on);

struct HidRelayState {
    std::string serial;
    std::uint8_t relays = 0; // bit 0 = relay 1
};

// A feature report as hidapi returns it. The data start at byte 0 or, with the
// report ID in front, at byte 1, depending on the system: the serial (five
// printable characters) tells which. nullopt if neither fits.
std::optional<HidRelayState> parseHidRelayReport(const std::vector<std::uint8_t>& report);

struct HidRelayBoard {
    std::string serial; // "" if it could not be read
    int relays = 0;     // from the product name
    std::string path;   // hidapi path
};

// The boards plugged in now. Empty without hidapi (Linux without libudev).
std::vector<HidRelayBoard> findHidRelays();

struct HidRelayOptions {
    std::string board = kRelayAuto; // "auto": the single board found; otherwise its serial
    std::vector<core::RelayChannel> channels{core::RelayChannel{}}; // one entry per relay
    RelayTiming timing;
    // Tests only: instead of the board, send receives each command and state
    // returns the feature report.
    std::function<void(const std::vector<std::uint8_t>&)> send;
    std::function<std::vector<std::uint8_t>()> state;
};

class HidRelayPtt : public RelaySwitch {
public:
    explicit HidRelayPtt(HidRelayOptions options);
    ~HidRelayPtt() override;

    // For the UI: which board "auto" or a serial resolves to (its serial), or why none.
    static std::string resolveBoard(const std::string& wanted);

protected:
    bool ensureOpen() override;
    bool isOpen() const override;
    void drop() override;
    void command(int relay, bool on) override;
    std::optional<std::uint8_t> readRelays() override;
    std::string where() const override { return resolved_.empty() ? options_.board : resolved_; }

private:
    struct Handle;
    void send(const std::vector<std::uint8_t>& command);
    std::optional<HidRelayState> readState();

    HidRelayOptions options_;
    std::string resolved_;
    std::unique_ptr<Handle> handle_;
};

} // namespace styxmtr::device
