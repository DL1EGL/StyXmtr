// Who holds the USB relays of this computer. The rig needs them for PTT and CONNECT,
// the GPO buttons also without a connection to the Pluto - and a port can only be
// open once. So the modules live here: the rig borrows them (attach), and a relay on
// a GPO stays as it is when the rig reconnects.
//
// The modules are opened when somebody needs them and closed (all relays at rest)
// once neither the rig nor a GPO that is on does.
#pragma once

#include <array>
#include <chrono>
#include <condition_variable>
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
#include "device/relay_switch.h"

namespace styxmtr::device {

class RelayHub : public std::enable_shared_from_this<RelayHub> {
public:
    using Make = std::function<std::unique_ptr<RelaySwitch>(const std::vector<core::RelayModule>&)>;
    // A GPO did not switch: it is off again. From the worker thread.
    using Failed = std::function<void(int gpo, const std::string& error)>;

    static std::shared_ptr<RelayHub> create(Make make = {}, Failed failed = {});
    ~RelayHub();

    // The modules set up (those switched off do not count). Another set switches every
    // GPO off; a rig that holds the old one keeps it until it closes.
    void configure(const std::vector<core::RelayModule>& modules);
    // Switch the relays on this GPO (1 to 8), each after its delay. Returns at once.
    void setGpo(int gpo, bool on);
    bool gpo(int gpo) const; // as set; off again after a failure
    bool gpoAssigned(int gpo) const;
    // For the rig, until it closes the switch. nullptr if these are not the modules set
    // up here. Throws DeviceError.
    std::unique_ptr<PttSwitch> attach(const std::vector<core::RelayModule>& modules);
    // RelaySwitch::test while no rig holds the relays.
    void test(double seconds, const std::string& module);
    // Everything at rest and closed; nothing works afterwards.
    void stop();

private:
    using Clock = std::chrono::steady_clock;
    class Lease;
    struct Step {
        int gpo;
        bool on;
        std::optional<int> delayMs; // only the relays with this delay
        Clock::time_point due;
        std::uint64_t press; // of which press; an older one no longer counts
        bool quiet = false;  // cleaning up after a failure that was reported
    };

    RelayHub(Make make, Failed failed);
    void loop();
    void tidy();
    bool apply(const Step& step); // false: not yet, the rig still holds the old modules
    void detach();
    bool gpoInUse() const;
    // With useMutex_ held.
    bool stale() const;
    RelaySwitch& current();
    void releaseIfIdle();

    const Make make_;
    const Failed failed_;

    // Never take useMutex_ while holding mutex_.
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::vector<core::RelayModule> modules_;
    std::array<bool, core::kGpoCount> wanted_{};
    std::array<std::uint64_t, core::kGpoCount> press_{};
    std::vector<Step> steps_;
    bool tidy_ = false;
    bool stop_ = false;
    std::thread worker_;

    std::mutex useMutex_; // opening, switching a GPO, closing
    std::shared_ptr<RelaySwitch> switch_;
    std::vector<core::RelayModule> built_; // the modules of switch_
    bool attached_ = false;
};

} // namespace styxmtr::device
