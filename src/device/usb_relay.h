// PTT via a USB relay with CH340 (LCUS-1, LCUS-2, LCUS-4 and relatives).
//
// The module presents itself as a serial port (USB 1A86:7523). A small
// microcontroller behind it switches the relay on four bytes at 9600 Bd:
// A0 <channel> <00 off|01 on> <sum>, i.e. A0 01 01 A2 to key and A0 01 00 A1
// to unkey. Nothing is read back; the module does not answer.
//
// Which relay follows the PTT and which the connection, and several modules side by
// side: relay_switch.h. One command per relay, a short pause in between.
//
// The port opens at the first switching and stays open. If the module is
// missing, only keying fails (reception continues). At the start and on closing,
// "off" is always sent.
//
// Limitation: if StyXmtr dies while the relay is pulled in, it stays pulled in
// until the module is disconnected from USB. The Pluto is then silent (no TX
// stream any more), but the power amplifier is keyed.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "device/relay_switch.h"

namespace styxmtr::device {

inline constexpr int kRelayBaud = 9600;

// The four bytes for channel 1..8, on or off.
std::vector<std::uint8_t> relayFrame(int channel, bool on);

// Serial ports with CH340 (1A86:7523) that are currently plugged in:
// Windows "COM7", Linux "/dev/ttyUSB0", macOS "/dev/cu.wchusbserial...".
std::vector<std::string> findRelayPorts();

struct UsbRelayOptions {
    std::string port = kRelayAuto; // "auto": the single CH340 port found
    // Tests only: instead of the serial port, this function receives the bytes.
    std::function<void(const std::vector<std::uint8_t>&)> sink;
};

class UsbRelayDriver final : public RelayDriver {
public:
    explicit UsbRelayDriver(UsbRelayOptions options);
    ~UsbRelayDriver() override;

    // Which port "auto" resolves to. Throws DeviceError if none or several.
    static std::string resolvePort(const std::string& wanted);

    bool ensureOpen() override;
    bool isOpen() const override;
    void drop() override;
    void command(int relay, bool on) override;
    std::string name() const override { return "USB-Relais " + (resolved_.empty() ? options_.port : resolved_); }

private:
    struct Port;
    void write(const std::vector<std::uint8_t>& bytes);

    UsbRelayOptions options_;
    std::string resolved_;
    std::unique_ptr<Port> port_;
};

} // namespace styxmtr::device
