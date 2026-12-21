// A dedicated PTT output that StyXmtr switches itself: a GPO of the AD9361
// (gpo), a MIO pin of the Zynq via SSH (mio, Pluto Plus) or a USB relay
// with CH340 (usbrelay) or an ATtiny45 (hidrelay, HID). With "power"
// the firmware keys by the power level, and there is no such output.
#pragma once

#include <optional>
#include <string>

namespace styxmtr::device {

class PttSwitch {
public:
    virtual ~PttSwitch() = default;
    // Key or unkey, with read-back. Throws DeviceError.
    virtual void set(bool keyed) = 0;
    // What is present at the pin, as "keyed yes/no"; nullopt if unknown.
    virtual std::optional<bool> keyedAtDevice() = 0;
    virtual std::string describe() const = 0;
    // Idle level and connection closed. Never throws.
    virtual void close() {}
};

} // namespace styxmtr::device
