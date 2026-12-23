// PTT via a USB relay with CH340 (LCUS-1, LCUS-2, LCUS-4 and relatives).
//
// The module presents itself as a serial port (USB 1A86:7523). A small
// microcontroller behind it switches the relay on four bytes at 9600 Bd:
// A0 <channel> <00 off|01 on> <sum>, i.e. A0 01 01 A2 to key and A0 01 00 A1
// to unkey. Nothing is read back; the module does not answer.
//
// A module with several relays switches all of them together (requested by the
// author, 23 Dec 2026): one command per relay, a short pause in between.
//
// The connection opens at the first keying and stays open. If the module is
// missing, only keying fails (reception continues). On opening and on closing,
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

#include "device/ptt_switch.h"

namespace styxmtr::device {

inline constexpr int kRelayBaud = 9600;
inline constexpr int kRelayChannelMax = 8;
// Pull-in time of the relay (SRD-05VDC: up to 10 ms) plus USB and the module's
// microcontroller, counted from the last relay. Only after that does power come, so
// no contact ever closes under RF.
inline constexpr double kRelaySettleS = 0.03;
// Pause between the commands to two relays of a module, so that its microcontroller
// has done the one before the next arrives.
inline constexpr double kRelayGapS = 0.01;
inline const std::string kRelayAuto = "auto";

// The four bytes for channel 1..8, on or off.
std::vector<std::uint8_t> relayFrame(int channel, bool on);

// Serial ports with CH340 (1A86:7523) that are currently plugged in:
// Windows "COM7", Linux "/dev/ttyUSB0", macOS "/dev/cu.wchusbserial...".
std::vector<std::string> findRelayPorts();

struct UsbRelayOptions {
    std::string port = kRelayAuto; // "auto": the single CH340 port found
    int count = 1; // relays on the module, all switched together
    double settleS = kRelaySettleS;
    double gapS = kRelayGapS;
    // Tests only: instead of the serial port, this function receives the bytes.
    std::function<void(const std::vector<std::uint8_t>&)> sink;
};

class UsbRelayPtt : public PttSwitch {
public:
    explicit UsbRelayPtt(UsbRelayOptions options);
    ~UsbRelayPtt() override;

    void set(bool keyed) override;
    std::optional<bool> keyedAtDevice() override { return std::nullopt; }
    std::string describe() const override;
    void close() override;

    // For the UI: which port "auto" resolves to, or why none.
    static std::string resolvePort(const std::string& wanted);

private:
    struct Port;
    void ensureOpen();
    void write(const std::vector<std::uint8_t>& bytes);
    void writeAll(bool on); // the command to every relay

    UsbRelayOptions options_;
    std::string resolved_;
    std::unique_ptr<Port> port_;
    bool closed_ = false;
};

} // namespace styxmtr::device
