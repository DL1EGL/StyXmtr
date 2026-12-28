#include "device/relay_switch.h"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iterator>
#include <set>
#include <stdexcept>
#include <utility>

#include "base/log.h"
#include "base/threads.h"
#include "device/backend.h"
#include "device/hid_relay.h"
#include "device/serial_lines.h"
#include "device/usb_relay.h"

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

} // namespace

RelaySwitch::RelaySwitch(std::vector<RelayUnit> units, RelayTiming timing) : timing_(timing) {
    if (units.empty()) {
        throw std::invalid_argument("kein USB-Relais eingestellt");
    }
    for (RelayUnit& unit : units) {
        if (unit.channels.empty() || unit.channels.size() > std::size_t(core::kRelayChannelMax)) {
            throw std::invalid_argument(unit.driver->name() + ": " + std::to_string(unit.channels.size()) +
                                        " Relais gibt es nicht, nur 1 bis " + std::to_string(core::kRelayChannelMax));
        }
        units_.push_back({std::move(unit.key), std::move(unit.driver), std::move(unit.channels), {}, {}});
    }
    std::lock_guard lock(mutex_);
    for (std::size_t i = 0; i < units_.size(); ++i) {
        Relays own;
        for (const Relay& relay : relaysOn(std::nullopt)) {
            if (relay.unit == i) {
                own.push_back(relay);
            }
        }
        try {
            switchOff(own);
        } catch (const std::exception& error) {
            units_[i].driver->drop();
            log::warning(log::kRig, units_[i].driver->name() + ": " + error.what() + " - neuer Versuch beim Schalten");
        }
    }
}

RelaySwitch::~RelaySwitch() {
    close();
}

const core::RelayChannel& RelaySwitch::channel(const Relay& relay) const {
    return units_[relay.unit].channels[std::size_t(relay.number - 1)];
}

std::string RelaySwitch::named(const Relay& relay) const {
    return units_[relay.unit].driver->name() + ", Relais " + std::to_string(relay.number);
}

RelaySwitch::Relays RelaySwitch::relaysOn(std::optional<core::RelayEvent> event) const {
    Relays out;
    for (std::size_t unit = 0; unit < units_.size(); ++unit) {
        for (int number = 1; number <= int(units_[unit].channels.size()); ++number) {
            const Relay relay{unit, number};
            if (!event || channel(relay).event == *event) {
                out.push_back(relay);
            }
        }
    }
    return out;
}

double RelaySwitch::relayLeadS(const Relay& relay) const {
    return std::max(channel(relay).delayMs / 1000.0, timing_.settleS);
}

RelaySwitch::Relays RelaySwitch::pttOrder() const {
    Relays order = relaysOn(core::RelayEvent::Ptt);
    std::stable_sort(order.begin(), order.end(),
                     [this](const Relay& a, const Relay& b) { return relayLeadS(a) > relayLeadS(b); });
    return order;
}

double RelaySwitch::leadS() const {
    const Relays order = pttOrder();
    std::vector<double> free(units_.size(), 0.0); // when a module takes its next command
    double ready = 0.0;
    for (const Relay& relay : order) {
        const double lead = relayLeadS(relay);
        const double at = std::max(free[relay.unit], relayLeadS(order.front()) - lead);
        free[relay.unit] = at + timing_.gapS;
        ready = std::max(ready, at + lead);
    }
    return ready;
}

void RelaySwitch::requireUsable() const {
    if (closed_) {
        throw DeviceError("schon geschlossen");
    }
}

bool RelaySwitch::isHeld(const Relay& relay) const {
    const std::vector<int>& held = units_[relay.unit].held;
    return std::find(held.begin(), held.end(), relay.number) != held.end();
}

RelaySwitch::Relays RelaySwitch::present(const Relays& relays) const {
    Relays out;
    std::copy_if(relays.begin(), relays.end(), std::back_inserter(out),
                 [this](const Relay& relay) { return isHeld(relay) || units_[relay.unit].driver->isOpen(); });
    return out;
}

void RelaySwitch::letGo(const Relays& relays) {
    for (const Relay& relay : relays) {
        std::erase(units_[relay.unit].held, relay.number);
    }
}

// After an unplugging the module comes back with all relays at rest: those on
// CONNECT and on a GPO that is on are pulled in again.
void RelaySwitch::openUnit(Unit& unit) {
    if (!unit.driver->ensureOpen()) {
        return;
    }
    const std::size_t index = std::size_t(&unit - units_.data());
    for (const int number : unit.held) {
        switchRelay({index, number}, true);
    }
}

void RelaySwitch::openFor(const Relays& relays) {
    for (const Relay& relay : relays) {
        openUnit(units_[relay.unit]);
    }
}

void RelaySwitch::switchRelay(const Relay& relay, bool on) {
    Unit& unit = units_[relay.unit];
    waitUntil(unit.lastCommand + span(timing_.gapS), {});
    unit.driver->command(relay.number, on);
    unit.lastCommand = Clock::now();
}

void RelaySwitch::switchOff(const Relays& relays) {
    std::exception_ptr failure;
    std::vector<bool> gone(units_.size(), false);
    for (const Relay& relay : relays) {
        if (gone[relay.unit]) {
            continue;
        }
        try {
            openUnit(units_[relay.unit]);
        } catch (...) {
            gone[relay.unit] = true;
            if (!failure) {
                failure = std::current_exception();
            }
            continue;
        }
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

void RelaySwitch::switchOffAfterError(const Relays& relays) {
    try {
        switchOff(relays);
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais nach einem Fehler nicht gelöst: ") + error.what());
    }
}

// Unreadable: no check. A different answer is an error, so no power follows.
void RelaySwitch::verify(const Relays& relays, bool on) {
    std::vector<std::optional<std::optional<std::uint8_t>>> states(units_.size());
    for (const Relay& relay : relays) {
        auto& state = states[relay.unit];
        if (!state) {
            state = units_[relay.unit].driver->readRelays();
        }
        if (*state && ((**state >> (relay.number - 1)) & 1) != (on ? 1 : 0)) {
            throw DeviceError(units_[relay.unit].driver->name() + " meldet Relais " + std::to_string(relay.number) +
                              (on ? " nicht angezogen" : " noch angezogen"));
        }
    }
}

void RelaySwitch::set(bool keyed) {
    if (keyed) {
        key({});
        return;
    }
    std::lock_guard lock(mutex_);
    requireUsable();
    const Relays relays = relaysOn(core::RelayEvent::Ptt);
    switchOff(relays);
    verify(relays, false);
}

bool RelaySwitch::key(const std::function<bool()>& wanted) {
    std::lock_guard lock(mutex_);
    requireUsable();
    const Relays order = pttOrder();
    if (order.empty()) {
        return true; // all on CONNECT: nothing to do for the PTT
    }
    // All modules first: if one is missing, no relay of the others pulls in.
    openFor(order);
    try {
        const auto start = Clock::now();
        const double longest = relayLeadS(order.front());
        auto ready = start;
        bool on = true;
        for (const Relay& relay : order) {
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

void RelaySwitch::test(double seconds, const std::string& module) {
    std::lock_guard lock(mutex_);
    requireUsable();
    if (!module.empty() &&
        std::none_of(units_.begin(), units_.end(), [&](const Unit& unit) { return unit.key == module; })) {
        throw DeviceError("USB-Relais " + module + " ist noch nicht übernommen");
    }
    Relays relays;
    for (const Relay& relay : relaysOn(std::nullopt)) {
        const bool free = !isHeld(relay) && (channel(relay).event != core::RelayEvent::Connect || !connected_);
        if (free && (module.empty() || units_[relay.unit].key == module)) {
            relays.push_back(relay);
        }
    }
    if (relays.empty()) {
        throw DeviceError("Alle Relais sind schon in Betrieb (CONNECT oder GPO)");
    }
    openFor(relays);
    try {
        for (const Relay& relay : relays) {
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
    const Relays relays = relaysOn(core::RelayEvent::Connect);
    if (connected == connected_ || relays.empty()) {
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
    // All of them, also one whose read-back failed: it may have pulled in after all.
    // Not those of a module that was never there.
    const Relays up = present(relays);
    letGo(relays);
    try {
        switchOff(up);
        for (const Relay& relay : up) {
            log::info(log::kRig, named(relay) + ": CONNECT aus");
        }
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais: CONNECT nicht gelöst: ") + error.what());
    }
}

void RelaySwitch::connectLoop() {
    threads::nameCurrentThread("styxmtr-relay");
    struct Pending {
        Relay relay;
        Clock::time_point due;
    };
    const auto start = Clock::now();
    std::vector<Pending> pending;
    for (const Relay& relay : relaysOn(core::RelayEvent::Connect)) {
        pending.push_back({relay, start + std::chrono::milliseconds(channel(relay).delayMs)});
    }
    std::vector<bool> reported(units_.size(), false);
    while (!pending.empty()) {
        const auto next = std::min_element(pending.begin(), pending.end(),
                                           [](const Pending& a, const Pending& b) { return a.due < b.due; });
        {
            std::unique_lock lock(connectMutex_);
            if (connectWake_.wait_until(lock, next->due, [this] { return connectStop_; })) {
                return; // disconnected in the meantime
            }
        }
        const Relay relay = next->relay;
        try {
            std::lock_guard lock(mutex_);
            openUnit(units_[relay.unit]);
            switchRelay(relay, true);
            if (timing_.settleS > 0.0) {
                waitUntil(Clock::now() + span(timing_.settleS), {});
            }
            verify({relay}, true);
            units_[relay.unit].held.push_back(relay.number);
            log::info(log::kRig, named(relay) + ": CONNECT an");
            reported[relay.unit] = false;
            pending.erase(next);
        } catch (const std::exception& error) {
            if (!reported[relay.unit]) {
                log::error(log::kRig, named(relay) + ": CONNECT schaltet nicht: " + error.what() +
                                          " - StyXmtr versucht es weiter");
                reported[relay.unit] = true;
            }
            next->due = Clock::now() + span(timing_.retryS);
        }
    }
}

void RelaySwitch::setGpo(int gpo, bool on, std::optional<int> delayMs) {
    std::lock_guard lock(mutex_);
    requireUsable();
    Relays relays = relaysOn(core::relayGpoEvent(gpo));
    if (!on) {
        const Relays up = present(relays);
        letGo(relays);
        switchOff(up);
        verify(up, false);
        return;
    }
    if (delayMs) {
        std::erase_if(relays, [&](const Relay& relay) { return channel(relay).delayMs != *delayMs; });
    }
    openFor(relays);
    try {
        for (const Relay& relay : relays) {
            switchRelay(relay, true);
        }
        waitUntil(Clock::now() + span(timing_.settleS), {});
        verify(relays, true);
    } catch (...) {
        letGo(relays);
        switchOffAfterError(relays);
        throw;
    }
    letGo(relays); // never twice
    for (const Relay& relay : relays) {
        units_[relay.unit].held.push_back(relay.number);
    }
}

void RelaySwitch::releaseRig() {
    setConnected(false);
    std::lock_guard lock(mutex_);
    if (closed_) {
        return;
    }
    try {
        switchOff(present(relaysOn(core::RelayEvent::Ptt)));
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais: PTT nicht gelöst: ") + error.what());
    }
}

std::optional<bool> RelaySwitch::keyedAtDevice() {
    std::lock_guard lock(mutex_);
    bool unknown = false;
    for (const Relay& relay : relaysOn(core::RelayEvent::Ptt)) {
        const auto state = units_[relay.unit].driver->readRelays();
        if (!state) {
            unknown = true;
        } else if (((*state >> (relay.number - 1)) & 1) != 0) {
            return true;
        }
    }
    return unknown ? std::nullopt : std::optional<bool>(false);
}

std::string RelaySwitch::describe() const {
    std::lock_guard lock(mutex_);
    std::string out;
    for (const Unit& unit : units_) {
        out += (out.empty() ? "" : "; ") + unit.driver->name();
        for (std::size_t i = 0; i < unit.channels.size(); ++i) {
            out += (i == 0 ? " (" : ", ") + std::to_string(i + 1) + ": " +
                   core::relayEventLabel(unit.channels[i].event);
        }
        out += ")";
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
    letGo(relaysOn(std::nullopt));
    try {
        switchOff(present(relaysOn(std::nullopt)));
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("USB-Relais beim Schliessen nicht gelöst: ") + error.what());
    }
    for (Unit& unit : units_) {
        unit.driver->drop();
    }
}

std::vector<RelayModuleFound> findRelayModules(const std::vector<std::string>& ch340Ports) {
    std::vector<RelayModuleFound> found;
    for (const std::string& port : findRelayPorts()) {
        found.push_back({core::RelayKind::Ch340, port, 0});
    }
    for (const HidRelayBoard& board : findHidRelays()) {
        found.push_back({core::RelayKind::Tiny45, board.serial, board.relays});
    }
    std::set<std::string> listed;
    for (const SerialPortEntry& entry : listSerialPorts()) {
        listed.insert(entry.port);
    }
    for (const std::string& port : ch340Ports) {
        std::error_code ignored;
        const bool there = listed.count(port) != 0 ||
                           (!port.empty() && port.front() == '/' && std::filesystem::exists(port, ignored));
        const bool known = std::any_of(found.begin(), found.end(), [&](const RelayModuleFound& f) {
            return f.kind == core::RelayKind::Ch340 && f.id == port;
        });
        if (there && !known) {
            found.push_back({core::RelayKind::Ch340, port, 0});
        }
    }
    return found;
}

} // namespace styxmtr::device
