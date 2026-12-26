// What all USB relays share: which relay follows the PTT and which the connection
// to the Pluto, and in what order they switch. The drivers (usb_relay, hid_relay)
// only open the module and send it a command.
//
// PTT: each relay pulls in its own lead time before the power, never less than
// settleS. The one with the longest lead goes first; power follows once every
// relay has had its time. After the transmission they all drop at once: the Pluto
// is already silent then.
//
// CONNECT: pulls in the set delay after the connection is up and drops when it
// ends. If the module is missing at that moment, StyXmtr keeps trying.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "core/relay_channels.h"
#include "device/ptt_switch.h"

namespace styxmtr::device {

inline constexpr double kRelaySettleS = core::kRelayLeadMinMs / 1000.0;
// Pause between the commands to two relays of a module, so that its microcontroller
// has done the one before the next arrives.
inline constexpr double kRelayGapS = 0.01;
// A CONNECT relay whose module does not answer: next attempt.
inline constexpr double kRelayRetryS = 5.0;

struct RelayTiming {
    double settleS = kRelaySettleS; // the least lead time of a PTT relay
    double gapS = kRelayGapS;
    double retryS = kRelayRetryS;
};

class RelaySwitch : public PttSwitch {
public:
    void set(bool keyed) final;
    bool key(const std::function<bool()>& wanted) final;
    double leadS() const final;
    // All relays for a moment; while connected only those on PTT, the others are in use.
    void test(double seconds) final;
    void setConnected(bool connected) final;
    // Whether a PTT relay is pulled in.
    std::optional<bool> keyedAtDevice() final;
    std::string describe() const final;
    void close() final;

protected:
    using Clock = std::chrono::steady_clock;

    // Throws std::invalid_argument without or with too many relays.
    RelaySwitch(std::string name, std::vector<core::RelayChannel> channels, RelayTiming timing);

    // At the end of the driver's constructor: everything to rest. If the module is
    // missing, only a warning: it is reported when keying.
    void rest();

    // The driver. All of it is called with the lock held. relay counts from 1.
    // Opens the module if needed; true if it was opened just now. Throws DeviceError.
    virtual bool ensureOpen() = 0;
    virtual bool isOpen() const = 0;
    virtual void drop() = 0; // forget the connection, without a command
    virtual void command(int relay, bool on) = 0;
    // The state of all relays, bit 0 = relay 1; nullopt if the module does not say.
    virtual std::optional<std::uint8_t> readRelays() { return std::nullopt; }
    // Which module, for messages.
    virtual std::string where() const = 0;

    int relayCount() const { return int(channels_.size()); }

private:
    std::vector<int> relaysOn(core::RelayEvent event) const;
    double relayLeadS(int relay) const;
    std::vector<int> pttOrder() const; // longest lead first
    void openModule();
    void switchRelay(int relay, bool on);
    // Every relay gets its "off", even if one fails; then the first error is thrown.
    void switchOff(const std::vector<int>& relays);
    void switchOffAfterError(const std::vector<int>& relays);
    void verify(const std::vector<int>& relays, bool on);
    void requireUsable() const;
    void connectLoop();

    const std::string name_;
    const std::vector<core::RelayChannel> channels_;
    const RelayTiming timing_;

    mutable std::mutex mutex_; // the module and everything up to connectUp_
    bool closed_ = false;
    Clock::time_point lastCommand_{};
    std::vector<int> connectUp_; // CONNECT relays that are pulled in

    std::mutex connectControl_; // one setConnected at a time
    std::mutex connectMutex_;
    std::condition_variable connectWake_;
    bool connectStop_ = false; // under connectMutex_
    std::atomic<bool> connected_{false};
    std::thread connectThread_;
};

} // namespace styxmtr::device
