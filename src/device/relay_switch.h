// The USB relays, of one or several modules: which relay follows the PTT, which the
// connection to the Pluto and which a GPO button, and in what order they switch. The drivers
// (usb_relay, hid_relay) only open their module and send it a command.
//
// PTT: each relay pulls in its own lead time before the power, never less than
// settleS. Across all modules the one with the longest lead goes first; power
// follows once every relay has had its time. If one module is missing, nothing is
// transmitted. After the transmission they all drop at once: the Pluto is already
// silent then.
//
// CONNECT: pulls in the set delay after the connection is up and drops when it
// ends. If a module is missing at that moment, StyXmtr keeps trying; the others do
// not wait for it.
//
// GPO: as setGpo says, independent of the PTT and the connection. The delay from the
// button to the relay is up to the caller (relay_hub).
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "core/relay_channels.h"
#include "device/ptt_switch.h"

namespace styxmtr::device {

inline const std::string kRelayAuto = "auto"; // the only module of its kind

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

// The driver of one module. Not locked: only its RelaySwitch talks to it. The
// connection closes with the object, without a command.
class RelayDriver {
public:
    virtual ~RelayDriver() = default;
    // Opens the module if needed; true if it was opened just now. Throws DeviceError.
    virtual bool ensureOpen() = 0;
    virtual bool isOpen() const = 0;
    virtual void drop() = 0; // forget the connection, without a command
    virtual void command(int relay, bool on) = 0; // relay counts from 1
    // The state of all relays, bit 0 = relay 1; nullopt if the module does not say.
    virtual std::optional<std::uint8_t> readRelays() { return std::nullopt; }
    // Which module, for messages: "USB-Relais COM7".
    virtual std::string name() const = 0;
};

struct RelayUnit {
    std::string key; // core::relayModuleKey
    std::unique_ptr<RelayDriver> driver;
    std::vector<core::RelayChannel> channels; // one entry per relay
};

class RelaySwitch final : public PttSwitch {
public:
    // Brings every relay to rest. If a module is missing, only a warning: it is
    // reported when keying. Throws std::invalid_argument without a module or if one
    // has no or too many relays.
    explicit RelaySwitch(std::vector<RelayUnit> units, RelayTiming timing = {});
    ~RelaySwitch() override;

    void set(bool keyed) override;
    bool key(const std::function<bool()>& wanted) override;
    double leadS() const override;
    // The relays of a module (its key; empty: of all) for a moment; while connected
    // only those on PTT, the others are in use; one on a GPO that is on never.
    void test(double seconds, const std::string& module) override;
    using PttSwitch::test;
    void setConnected(bool connected) override;
    // The relays on a GPO (1 to 8), when switching on optionally only those with this
    // delay. Throws DeviceError; those of a failed "on" are released again.
    void setGpo(int gpo, bool on, std::optional<int> delayMs = std::nullopt);
    // PTT and CONNECT relays at rest, the GPOs stay. Never throws.
    void releaseRig();
    // Whether a PTT relay is pulled in.
    std::optional<bool> keyedAtDevice() override;
    std::string describe() const override;
    void close() override;

private:
    using Clock = std::chrono::steady_clock;

    struct Unit {
        std::string key;
        std::unique_ptr<RelayDriver> driver;
        std::vector<core::RelayChannel> channels;
        Clock::time_point lastCommand;
        std::vector<int> held; // CONNECT and GPO relays that are pulled in
    };
    struct Relay {
        std::size_t unit;
        int number; // from 1
    };
    using Relays = std::vector<Relay>;

    const core::RelayChannel& channel(const Relay& relay) const;
    std::string named(const Relay& relay) const;
    Relays relaysOn(std::optional<core::RelayEvent> event) const; // nullopt: all
    double relayLeadS(const Relay& relay) const;
    Relays pttOrder() const; // longest lead first
    void openUnit(Unit& unit);
    void openFor(const Relays& relays);
    void switchRelay(const Relay& relay, bool on);
    // Every relay gets its "off", even if one or a whole module fails; then the first
    // error is thrown.
    void switchOff(const Relays& relays);
    void switchOffAfterError(const Relays& relays);
    void verify(const Relays& relays, bool on);
    void requireUsable() const;
    bool isHeld(const Relay& relay) const;
    // Those that may be pulled in: held, or on a module that is open.
    Relays present(const Relays& relays) const;
    void letGo(const Relays& relays); // no longer held
    void connectLoop();

    const RelayTiming timing_;

    mutable std::mutex mutex_; // the modules and everything up to closed_
    std::vector<Unit> units_;  // their number, keys and channels never change
    bool closed_ = false;

    std::mutex connectControl_; // one setConnected at a time
    std::mutex connectMutex_;
    std::condition_variable connectWake_;
    bool connectStop_ = false; // under connectMutex_
    std::atomic<bool> connected_{false};
    std::thread connectThread_;
};

// A module plugged into this computer, as the IO settings list it.
struct RelayModuleFound {
    core::RelayKind kind = core::RelayKind::Ch340;
    std::string id;
    int relays = 0; // 0: the module does not say
};

// The CH340 and TINY45 modules plugged in now, and each of `ch340Ports` that exists
// here as well: a port entered by hand, for another chip or a fixed name such as
// /dev/serial/by-path/... The service answers the same question for its own
// computer (rig command ptt_relay_ports).
std::vector<RelayModuleFound> findRelayModules(const std::vector<std::string>& ch340Ports);

} // namespace styxmtr::device
