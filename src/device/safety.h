// TX safety: silent idle state, PTT sequence, TX guard.
// Port of plutotrx/device/safety.py and gpo.py (the Python predecessor in the
// AdalmPluto project).
//
// **This is the only place where the Pluto's power is raised.** Two locks,
// independent of each other: the power (the PlutoDVB2 firmware keys the power
// amplifier from -40 dBm upwards) and zeros in the TX buffer, as long as there
// is no explicit transmission.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "core/config.h"
#include "core/relay_channels.h"
#include "device/backend.h"
#include "device/ptt_switch.h"

namespace styxmtr::device {

inline constexpr double kHardwaregainMinDb = -89.75;
inline constexpr double kHardwaregainMaxDb = 0.0;
inline constexpr double kDbmOffsetDb = 0.0;
inline const std::string kExtRefclkAttr = "adi,xo-disable-use-ext-refclk-enable";

class SafetyError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

double dbmToHardwaregain(double dbm, double offsetDb = kDbmOffsetDb);
double hardwaregainToDbm(double db, double offsetDb = kDbmOffsetDb);
// Idle value: full attenuation up to the threshold; if the configured idle
// value is accidentally above it, the threshold wins.
double idleHardwaregain(const core::Config& config);

struct ClockEvidence {
    std::map<std::string, std::string> attrs;
    double expectedHz = 40e6;
    std::optional<bool> external;
    std::string note;
    bool proven() const { return external.value_or(false); }
};
ClockEvidence readClockEvidence(Backend& backend);

// A GPO of the AD9361 as PTT (ptt_output = "gpo"), verified at the register.
class GpoPtt : public PttSwitch {
public:
    GpoPtt(Backend& backend, int pin, bool activeHigh);
    void set(bool keyed) override;
    std::optional<bool> keyedAtDevice() override;
    std::string describe() const override;

private:
    Backend& backend_;
    int pin_;
    bool activeHigh_;
    bool unreadable_ = false;
};

class TxGuard {
public:
    // `powerDbm`: where the power for keying comes from (front panel
    // control); if not given, tx_power_dbm. It is capped here.
    // `pttSwitch`: the USB relays if someone else already holds them (the rig: one may
    // also follow the connection); they are then not closed here. Everything else that
    // is configured the guard opens itself.
    TxGuard(Backend& backend, core::Config config, std::function<double()> powerDbm = {},
            std::shared_ptr<PttSwitch> pttSwitch = {});
    ~TxGuard(); // silent and TX guard off

    void mute();
    bool isMuted();
    // Throws SafetyError with the reason.
    void allowTransmit(double downlinkHz);
    // Returns the wait time (lead time) in s. `wanted`: asked during the lead time of
    // the PTT switch; if it says no, everything stays off and keyed() is false.
    double keyOn(const std::function<bool()>& wanted = {});
    void keyOff();
    void refreshPower();
    // Only the PTT switch (such as the USB relays; `module`: only that one of them) on
    // for `seconds` and off again; power and oscillator stay idle. Throws SafetyError if currently
    // transmitting or if no switch is configured.
    void testSwitch(double seconds, const std::string& module = {});
    // Switches to the other transmitter (0 = TX1, 1 = TX2). Only while not keyed,
    // otherwise SafetyError. Afterwards the new one is at the idle value, the old
    // one fully closed.
    void switchPort(int port);
    bool keyed() const { return keyed_.load(); }
    void heartbeat();
    // The longest transmission in one go, in s; 0 switches the time limit off.
    // Takes effect at once, also on a running transmission (PTT timer).
    void setPttLimit(double seconds) { limitS_ = (std::max)(seconds, 0.0); }
    double pttLimit() const { return limitS_.load(); }

private:
    void switchLo(bool off);
    void releaseSwitch();
    // Switch the TX oscillator off only once the power amplifier is certainly no
    // longer keyed (otherwise there is a beep at the end of every transmission): the
    // PlutoDVB2 firmware does not release it at the same instant the power drops,
    // and the oscillator briefly sweeps through the band when switched off.
    void scheduleLoOff();
    void cancelLoOff();
    double wantedPower() const;
    void startWatchdog();
    void stopWatchdog();
    void watch();

    Backend& backend_;
    const core::Config config_;
    std::function<double()> powerDbm_;
    std::shared_ptr<PttSwitch> gpo_;
    const bool ownSwitch_; // close it at the end; a JointPtt leaves borrowed relays open
    std::recursive_mutex mutex_;
    std::atomic<bool> keyed_{false};
    std::atomic<bool> leading_{false}; // the PTT switch is in its lead time, power not read yet
    std::optional<double> allowedDownlinkHz_;
    std::chrono::steady_clock::time_point keyT0_{};
    std::atomic<std::int64_t> lastHeartbeatNs_{0};
    std::atomic<double> limitS_{0.0};
    bool loBroken_ = false;
    bool loDown_ = false;

    std::mutex loMutex_;
    std::condition_variable loWake_;
    std::uint64_t loGeneration_ = 0;
    std::thread loOff_;

    std::mutex watchMutex_;
    std::condition_variable watchWake_;
    bool watchStop_ = false;
    std::thread watchdog_;
};

class RelaySwitch;
// The USB relays that are switched on, as one switch. Throws DeviceError if none is.
std::unique_ptr<RelaySwitch> relaySwitchOf(const std::vector<core::RelayModule>& modules);
// Who holds the relays of this computer besides the rig (the app: relay_hub, a port can
// only be open once). Asked first by relaySwitchFor; nullptr: not its modules. Empty
// takes it back.
using RelayProvider = std::function<std::unique_ptr<PttSwitch>(const std::vector<core::RelayModule>&)>;
void setRelayProvider(RelayProvider provider);
bool hasRelayProvider(); // the app's relay_hub: it also switches the GPOs
// The same from the configuration; nullptr if ptt_output is something else.
std::unique_ptr<PttSwitch> relaySwitchFor(const core::Config& config);
// The MIO pin of the Pluto Plus as configured. It connects when it is first switched.
std::unique_ptr<PttSwitch> mioSwitchFor(const core::Config& config);
// The dedicated PTT output according to the configuration; nullptr if the
// firmware keys by itself (ptt_output = "power").
std::unique_ptr<PttSwitch> pttSwitchFor(Backend& backend, const core::Config& config);

// Records the TX state as found, before it is changed.
std::map<std::string, std::string> snapshotTxState(Backend& backend);
// Makes sure the Pluto is silent, before anything else.
void assertQuiet(Backend& backend, const core::Config& config);

} // namespace styxmtr::device
