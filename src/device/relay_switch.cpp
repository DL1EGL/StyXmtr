#include "device/relay_switch.h"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "base/log.h"
#include "base/threads.h"
#include "device/backend.h"

namespace styxmtr::device {

namespace {

constexpr std::chrono::milliseconds kCancelStep{5}; // how quickly a release cuts the lead time short

std::chrono::steady_clock::duration span(double seconds) {
    return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
}

// False if `wanted` said no before `when`.
bool waitUntil(std::chrono::steady_clock::time_point when, const std::function<bool()>& wanted) {
    while (true) {
        if (wanted && !wanted()) {
            return false;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now >= when) {
            return true;
        }
        std::this_thread::sleep_until(wanted ? std::min(when, now + kCancelStep) : when);
    }
}

std::string listed(const std::vector<int>& relays) {
    std::string out;
    for (const int relay : relays) {
        out += (out.empty() ? "" : ", ") + std::to_string(relay);
    }
    return out;
}

} // namespace

RelaySwitch::RelaySwitch(std::string name, std::vector<core::RelayChannel> channels, RelayTiming timing)
    : name_(std::move(name)), channels_(std::move(channels)), timing_(timing) {
    if (channels_.empty() || channels_.size() > std::size_t(core::kRelayChannelMax)) {
        throw std::invalid_argument(name_ + ": " + std::to_string(channels_.size()) +
                                    " Relais gibt es nicht, nur 1 bis " + std::to_string(core::kRelayChannelMax));
    }
}

std::vector<int> RelaySwitch::relaysOn(core::RelayEvent event) const {
    std::vector<int> out;
    for (int relay = 1; relay <= relayCount(); ++relay) {
        if (channels_[std::size_t(relay - 1)].event == event) {
            out.push_back(relay);
        }
    }
    return out;
}

double RelaySwitch::relayLeadS(int relay) const {
    return std::max(channels_[std::size_t(relay - 1)].delayMs / 1000.0, timing_.settleS);
}

std::vector<int> RelaySwitch::pttOrder() const {
    std::vector<int> order = relaysOn(core::RelayEvent::Ptt);
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return relayLeadS(a) > relayLeadS(b); });
    return order;
}

double RelaySwitch::leadS() const {
    const std::vector<int> order = pttOrder();
    double at = 0.0;
    double ready = 0.0;
    for (std::size_t i = 0; i < order.size(); ++i) {
        const double lead = relayLeadS(order[i]);
        at = i == 0 ? 0.0 : std::max(at + timing_.gapS, relayLeadS(order.front()) - lead);
        ready = std::max(ready, at + lead);
    }
    return ready;
}

void RelaySwitch::requireUsable() const {
    if (closed_) {
        throw DeviceError("schon geschlossen");
    }
}

// After an unplugging the module comes back with all relays at rest: those on
// CONNECT are pulled in again.
void RelaySwitch::openModule() {
    if (!ensureOpen()) {
        return;
    }
    for (const int relay : connectUp_) {
        switchRelay(relay, true);
    }
}

void RelaySwitch::switchRelay(int relay, bool on) {
    waitUntil(lastCommand_ + span(timing_.gapS), {});
    command(relay, on);
    lastCommand_ = Clock::now();
}

void RelaySwitch::switchOff(const std::vector<int>& relays) {
    std::exception_ptr failure;
    for (const int relay : relays) {
        try {
            switchRelay(relay, false);
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
}

void RelaySwitch::switchOffAfterError(const std::vector<int>& relays) {
    try {
        openModule();
        switchOff(relays);
    } catch (const std::exception& error) {
        log::error(log::kRig, name_ + " nach einem Fehler nicht gelöst: " + error.what());
    }
}

// Unreadable: no check. A different answer is an error, so no power follows.
void RelaySwitch::verify(const std::vector<int>& relays, bool on) {
    const auto state = readRelays();
    if (!state) {
        return;
    }
    for (const int relay : relays) {
        if (((*state >> (relay - 1)) & 1) != (on ? 1 : 0)) {
            throw DeviceError(name_ + " " + where() + " meldet Relais " + std::to_string(relay) +
                              (on ? " nicht angezogen" : " noch angezogen"));
        }
    }
}

void RelaySwitch::rest() {
    std::lock_guard lock(mutex_);
    std::vector<int> all(channels_.size());
    for (std::size_t i = 0; i < all.size(); ++i) {
        all[i] = int(i) + 1;
    }
    try {
        openModule();
        switchOff(all);
    } catch (const std::exception& error) {
        drop();
        log::warning(log::kRig, name_ + ": " + error.what() + " - neuer Versuch beim Schalten");
    }
}

void RelaySwitch::set(bool keyed) {
    if (keyed) {
        key({});
        return;
    }
    std::lock_guard lock(mutex_);
    requireUsable();
    const std::vector<int> relays = relaysOn(core::RelayEvent::Ptt);
    if (relays.empty()) {
        return;
    }
    openModule();
    switchOff(relays);
    verify(relays, false);
}

bool RelaySwitch::key(const std::function<bool()>& wanted) {
    std::lock_guard lock(mutex_);
    requireUsable();
    const std::vector<int> order = pttOrder();
    if (order.empty()) {
        return true; // all on CONNECT: nothing to do for the PTT
    }
    openModule();
    try {
        const auto start = Clock::now();
        const double longest = relayLeadS(order.front());
        auto ready = start;
        bool on = true;
        for (const int relay : order) {
            const double lead = relayLeadS(relay);
            on = waitUntil(start + span(longest - lead), wanted);
            if (!on) {
                break;
            }
            switchRelay(relay, true);
            ready = std::max(ready, Clock::now() + span(lead));
        }
        if (!on || !waitUntil(ready, wanted)) {
            switchOff(order);
            return false;
        }
        verify(order, true);
    } catch (...) {
        switchOffAfterError(order); // some may have pulled in already: none stays so
        throw;
    }
    return true;
}

void RelaySwitch::test(double seconds) {
    std::lock_guard lock(mutex_);
    requireUsable();
    std::vector<int> relays = relaysOn(core::RelayEvent::Ptt);
    if (!connected_) {
        const std::vector<int> others = relaysOn(core::RelayEvent::Connect);
        relays.insert(relays.end(), others.begin(), others.end());
    }
    if (relays.empty()) {
        throw DeviceError("Alle Relais stehen auf CONNECT und haben beim Verbinden schon angezogen");
    }
    openModule();
    try {
        for (const int relay : relays) {
            switchRelay(relay, true);
        }
        waitUntil(Clock::now() + span(timing_.settleS), {});
        verify(relays, true);
        waitUntil(Clock::now() + span(seconds), {});
    } catch (...) {
        switchOffAfterError(relays);
        throw;
    }
    switchOff(relays);
    verify(relays, false);
}

void RelaySwitch::setConnected(bool connected) {
    std::lock_guard control(connectControl_);
    if (connected == connected_ || relaysOn(core::RelayEvent::Connect).empty()) {
        return;
    }
    if (connected) {
        {
            std::lock_guard lock(mutex_);
            if (closed_) {
                return;
            }
        }
        connectStop_ = false; // no thread is running
        connected_ = true;
        connectThread_ = std::thread([this] { connectLoop(); });
        return;
    }
    {
        std::lock_guard lock(connectMutex_);
        connectStop_ = true;
    }
    connectWake_.notify_all();
    connectThread_.join();
    connected_ = false;
    std::lock_guard lock(mutex_);
    if (std::exchange(connectUp_, {}).empty() && !isOpen()) {
        return; // the module was never there
    }
    // All of them, also one whose read-back failed: it may have pulled in after all.
    const std::vector<int> relays = relaysOn(core::RelayEvent::Connect);
    try {
        openModule();
        switchOff(relays);
        log::info(log::kRig, name_ + ": CONNECT aus, Relais " + listed(relays));
    } catch (const std::exception& error) {
        log::error(log::kRig, name_ + ": CONNECT-Relais nicht gelöst: " + error.what());
    }
}

void RelaySwitch::connectLoop() {
    threads::nameCurrentThread("styxmtr-relay");
    const auto start = Clock::now();
    // False: disconnected in the meantime.
    const auto sleepUntil = [this](Clock::time_point when) {
        std::unique_lock lock(connectMutex_);
        return !connectWake_.wait_until(lock, when, [this] { return connectStop_; });
    };
    std::vector<int> order = relaysOn(core::RelayEvent::Connect);
    const auto delayMs = [this](int relay) { return channels_[std::size_t(relay - 1)].delayMs; };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return delayMs(a) < delayMs(b); });
    bool reported = false;
    for (const int relay : order) {
        if (!sleepUntil(start + std::chrono::milliseconds(delayMs(relay)))) {
            return;
        }
        while (true) {
            try {
                std::lock_guard lock(mutex_);
                openModule();
                switchRelay(relay, true);
                if (timing_.settleS > 0.0) {
                    waitUntil(Clock::now() + span(timing_.settleS), {});
                }
                verify({relay}, true);
                connectUp_.push_back(relay);
                log::info(log::kRig, name_ + " " + where() + ": CONNECT an, Relais " + std::to_string(relay));
                reported = false;
                break;
            } catch (const std::exception& error) {
                if (!std::exchange(reported, true)) {
                    log::error(log::kRig, name_ + ": CONNECT-Relais " + std::to_string(relay) +
                                              " schaltet nicht: " + error.what() + " - StyXmtr versucht es weiter");
                }
            }
            if (!sleepUntil(Clock::now() + span(timing_.retryS))) {
                return;
            }
        }
    }
}

std::optional<bool> RelaySwitch::keyedAtDevice() {
    std::lock_guard lock(mutex_);
    const std::vector<int> relays = relaysOn(core::RelayEvent::Ptt);
    if (relays.empty()) {
        return false;
    }
    const auto state = readRelays();
    if (!state) {
        return std::nullopt;
    }
    return std::any_of(relays.begin(), relays.end(), [&](int relay) { return ((*state >> (relay - 1)) & 1) != 0; });
}

std::string RelaySwitch::describe() const {
    std::lock_guard lock(mutex_);
    std::string out = name_ + " " + where();
    const std::vector<int> ptt = relaysOn(core::RelayEvent::Ptt);
    const std::vector<int> connect = relaysOn(core::RelayEvent::Connect);
    if (!ptt.empty()) {
        out += ", PTT: Relais " + listed(ptt);
    }
    if (!connect.empty()) {
        out += ", CONNECT: Relais " + listed(connect);
    }
    return out;
}

void RelaySwitch::close() {
    setConnected(false);
    std::lock_guard lock(mutex_);
    if (closed_) {
        return;
    }
    closed_ = true;
    if (isOpen()) {
        std::vector<int> all(channels_.size());
        for (std::size_t i = 0; i < all.size(); ++i) {
            all[i] = int(i) + 1;
        }
        try {
            switchOff(all);
        } catch (const std::exception& error) {
            log::error(log::kRig, name_ + " beim Schliessen nicht gelöst: " + error.what());
        }
    }
    drop();
}

} // namespace styxmtr::device
