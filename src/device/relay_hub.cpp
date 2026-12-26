#include "device/relay_hub.h"

#include <algorithm>
#include <exception>
#include <iterator>
#include <set>
#include <utility>

#include "base/log.h"
#include "base/threads.h"
#include "device/backend.h"
#include "device/safety.h"

namespace styxmtr::device {

namespace {

constexpr std::chrono::milliseconds kReconnectPoll{100}; // until the rig has let go of the old modules

std::vector<core::RelayModule> enabledOf(const std::vector<core::RelayModule>& modules) {
    std::vector<core::RelayModule> out;
    std::copy_if(modules.begin(), modules.end(), std::back_inserter(out),
                 [](const core::RelayModule& module) { return module.enabled; });
    return out;
}

bool validGpo(int gpo) {
    return gpo >= 1 && gpo <= core::kGpoCount;
}

} // namespace

// What the rig gets: the shared relays, but closing them only ends its own part.
class RelayHub::Lease final : public PttSwitch {
public:
    Lease(std::shared_ptr<RelayHub> hub, std::shared_ptr<RelaySwitch> relays)
        : hub_(std::move(hub)), relays_(std::move(relays)) {}
    ~Lease() override { close(); }

    void set(bool keyed) override { relays_->set(keyed); }
    bool key(const std::function<bool()>& wanted) override { return relays_->key(wanted); }
    double leadS() const override { return relays_->leadS(); }
    void test(double seconds, const std::string& module) override { relays_->test(seconds, module); }
    using PttSwitch::test;
    void setConnected(bool connected) override { relays_->setConnected(connected); }
    std::optional<bool> keyedAtDevice() override { return relays_->keyedAtDevice(); }
    std::string describe() const override { return relays_->describe(); }
    void close() override {
        if (const auto hub = std::exchange(hub_, nullptr)) {
            relays_->releaseRig();
            hub->detach();
        }
    }

private:
    std::shared_ptr<RelayHub> hub_;
    const std::shared_ptr<RelaySwitch> relays_;
};

std::shared_ptr<RelayHub> RelayHub::create(Make make, Failed failed) {
    return std::shared_ptr<RelayHub>(new RelayHub(std::move(make), std::move(failed)));
}

RelayHub::RelayHub(Make make, Failed failed)
    : make_(make ? std::move(make) : Make(relaySwitchOf)), failed_(std::move(failed)) {}

RelayHub::~RelayHub() {
    stop();
}

void RelayHub::configure(const std::vector<core::RelayModule>& modules) {
    std::vector<core::RelayModule> next = enabledOf(modules);
    std::lock_guard lock(mutex_);
    if (next == modules_) {
        return;
    }
    modules_ = std::move(next);
    steps_.clear();
    for (std::size_t i = 0; i < wanted_.size(); ++i) {
        wanted_[i] = false;
        ++press_[i];
    }
    tidy_ = true;
    wake_.notify_all();
}

void RelayHub::setGpo(int gpo, bool on) {
    if (!validGpo(gpo)) {
        return;
    }
    const std::size_t index = std::size_t(gpo - 1);
    std::lock_guard lock(mutex_);
    if (stop_ || wanted_[index] == on) {
        return;
    }
    std::set<int> delays;
    for (const core::RelayModule& module : modules_) {
        for (const core::RelayChannel& channel : module.channels) {
            if (channel.event == core::relayGpoEvent(gpo)) {
                delays.insert(channel.delayMs);
            }
        }
    }
    if (delays.empty()) {
        return;
    }
    wanted_[index] = on;
    const std::uint64_t press = ++press_[index];
    std::erase_if(steps_, [&](const Step& step) { return step.gpo == gpo; });
    const auto now = Clock::now();
    if (on) {
        for (const int delay : delays) {
            steps_.push_back({gpo, true, delay, now + std::chrono::milliseconds(delay), press});
        }
    } else {
        steps_.push_back({gpo, false, std::nullopt, now, press});
    }
    if (!worker_.joinable()) {
        worker_ = std::thread([this] { loop(); });
    }
    wake_.notify_all();
}

bool RelayHub::gpo(int gpo) const {
    std::lock_guard lock(mutex_);
    return validGpo(gpo) && wanted_[std::size_t(gpo - 1)];
}

bool RelayHub::gpoAssigned(int gpo) const {
    std::lock_guard lock(mutex_);
    return validGpo(gpo) && std::any_of(modules_.begin(), modules_.end(), [&](const core::RelayModule& module) {
               return std::any_of(module.channels.begin(), module.channels.end(),
                                  [&](const core::RelayChannel& c) { return c.event == core::relayGpoEvent(gpo); });
           });
}

bool RelayHub::gpoInUse() const {
    std::lock_guard lock(mutex_);
    return std::find(wanted_.begin(), wanted_.end(), true) != wanted_.end();
}

bool RelayHub::stale() const {
    std::lock_guard lock(mutex_);
    return built_ != modules_;
}

RelaySwitch& RelayHub::current() {
    if (switch_ && stale()) {
        if (attached_) {
            throw DeviceError("USB-Relais: die Einstellungen werden gerade übernommen");
        }
        switch_->close();
        switch_.reset();
    }
    if (!switch_) {
        std::vector<core::RelayModule> modules;
        {
            std::lock_guard lock(mutex_);
            modules = modules_;
        }
        switch_ = make_(modules);
        built_ = std::move(modules);
    }
    return *switch_;
}

void RelayHub::releaseIfIdle() {
    if (switch_ && !attached_ && (stale() || !gpoInUse())) {
        switch_->close();
        switch_.reset();
    }
}

std::unique_ptr<PttSwitch> RelayHub::attach(const std::vector<core::RelayModule>& modules) {
    std::lock_guard use(useMutex_);
    {
        std::lock_guard lock(mutex_);
        if (stop_ || modules_.empty() || enabledOf(modules) != modules_) {
            return nullptr;
        }
    }
    if (attached_) {
        throw DeviceError("USB-Relais: schon in Gebrauch");
    }
    current();
    attached_ = true;
    return std::make_unique<Lease>(shared_from_this(), switch_);
}

void RelayHub::detach() {
    std::lock_guard use(useMutex_);
    attached_ = false;
    releaseIfIdle();
}

void RelayHub::test(double seconds, const std::string& module) {
    std::lock_guard use(useMutex_);
    try {
        current().test(seconds, module);
    } catch (...) {
        releaseIfIdle();
        throw;
    }
    releaseIfIdle();
}

bool RelayHub::apply(const Step& step) {
    std::lock_guard use(useMutex_);
    if (step.on && attached_ && stale()) {
        return false;
    }
    try {
        if (step.on) {
            current().setGpo(step.gpo, true, step.delayMs);
        } else if (switch_) {
            switch_->setGpo(step.gpo, false);
        }
    } catch (...) {
        releaseIfIdle();
        throw;
    }
    releaseIfIdle();
    return true;
}

// The modules were set up anew: no GPO stays on, also while the rig still holds the old ones.
void RelayHub::tidy() {
    std::lock_guard use(useMutex_);
    if (!switch_ || !stale()) {
        return;
    }
    if (!attached_) {
        releaseIfIdle();
        return;
    }
    for (int gpo = 1; gpo <= core::kGpoCount; ++gpo) {
        try {
            switch_->setGpo(gpo, false);
        } catch (const std::exception& error) {
            log::error(log::kRig, "GPO " + std::to_string(gpo) + " nicht gelöst: " + error.what());
        }
    }
}

void RelayHub::loop() {
    threads::nameCurrentThread("styxmtr-gpo");
    std::unique_lock lock(mutex_);
    while (!stop_) {
        if (std::exchange(tidy_, false)) {
            lock.unlock();
            tidy();
            lock.lock();
            continue;
        }
        if (steps_.empty()) {
            wake_.wait(lock);
            continue;
        }
        const auto next = std::min_element(steps_.begin(), steps_.end(),
                                           [](const Step& a, const Step& b) { return a.due < b.due; });
        if (const auto due = next->due; Clock::now() < due) {
            wake_.wait_until(lock, due);
            continue;
        }
        Step step = *next;
        steps_.erase(next);
        const std::size_t index = std::size_t(step.gpo - 1);
        lock.unlock();
        bool done = true;
        std::string failure;
        try {
            done = apply(step);
        } catch (const std::exception& error) {
            failure = error.what();
        }
        lock.lock();
        if (press_[index] != step.press) {
            // Pressed again (or set up anew) in the meantime: only the newer one counts, and
            // its own step is waiting. After setting up anew nothing may stay on.
            tidy_ = tidy_ || step.on;
            continue;
        }
        if (!done) {
            step.due = Clock::now() + kReconnectPoll;
            steps_.push_back(step);
            continue;
        }
        if (failure.empty()) {
            continue;
        }
        log::error(log::kRig, "GPO " + std::to_string(step.gpo) + (step.on ? " an: " : " aus: ") + failure);
        if (step.quiet) {
            continue;
        }
        if (step.on) {
            // Not half on: its other relays drop as well.
            wanted_[index] = false;
            std::erase_if(steps_, [&](const Step& other) { return other.gpo == step.gpo; });
            steps_.push_back({step.gpo, false, std::nullopt, Clock::now(), step.press, true});
        }
        lock.unlock();
        if (failed_) {
            failed_(step.gpo, failure);
        }
        lock.lock();
    }
}

void RelayHub::stop() {
    {
        std::lock_guard lock(mutex_);
        stop_ = true;
        steps_.clear();
        wanted_.fill(false);
    }
    wake_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
    std::lock_guard use(useMutex_);
    if (switch_) {
        switch_->close();
        switch_.reset();
    }
}

} // namespace styxmtr::device
