// A dedicated PTT output that StyXmtr switches itself: a GPO of the AD9361
// (gpo), a MIO pin of the Zynq via SSH (mio, Pluto Plus) or a USB relay
// with CH340 (usbrelay) or an ATtiny45 (hidrelay, HID). With "power"
// the firmware keys by the power level, and there is no such output.
#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <thread>

namespace styxmtr::device {

class PttSwitch {
public:
    virtual ~PttSwitch() = default;
    // Key or unkey, with read-back. Throws DeviceError. When keying it returns once
    // power may follow.
    virtual void set(bool keyed) = 0;
    // Key, but give up as soon as `wanted` says no (the PTT was released during the
    // lead time). False: given up, the output is released again.
    virtual bool key(const std::function<bool()>& wanted) {
        (void)wanted;
        set(true);
        return true;
    }
    // How long keying takes until power may follow, in s.
    virtual double leadS() const { return 0.0; }
    // On for `seconds` and off again, to try it out. Throws DeviceError.
    virtual void test(double seconds) {
        set(true);
        std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
        set(false);
    }
    // The Pluto is connected or no longer; for the relays that follow that. Never throws.
    virtual void setConnected(bool connected) { (void)connected; }
    // What is present at the pin, as "keyed yes/no"; nullopt if unknown.
    virtual std::optional<bool> keyedAtDevice() = 0;
    virtual std::string describe() const = 0;
    // Idle level and connection closed. Never throws.
    virtual void close() {}
};

} // namespace styxmtr::device
