// The MIO pin of the Pluto Plus and the USB relays as one PTT switch: the pin keys the
// amplifier, the relays may switch an antenna or follow the connection.
//
// Keying: the relays first, with their lead time, then the pin. Releasing: the pin first.
// If one of the two fails, both are released and nothing is transmitted.
#pragma once

#include <memory>

#include "device/ptt_switch.h"

namespace styxmtr::device {

class JointPtt final : public PttSwitch {
public:
    // borrowed: the relays belong to somebody else and are not closed here.
    JointPtt(std::shared_ptr<PttSwitch> relays, bool borrowed, std::unique_ptr<PttSwitch> pin);
    ~JointPtt() override;

    void set(bool keyed) override;
    bool key(const std::function<bool()>& wanted) override;
    double leadS() const override;
    void test(double seconds, const std::string& module) override; // the pin has no part in it
    using PttSwitch::test;
    void setConnected(bool connected) override;
    std::optional<bool> keyedAtDevice() override; // on as soon as one of them is
    std::string describe() const override;
    void close() override;

private:
    void release(); // both, then the first error

    const std::shared_ptr<PttSwitch> relays_;
    const bool borrowed_;
    const std::unique_ptr<PttSwitch> pin_;
};

} // namespace styxmtr::device
