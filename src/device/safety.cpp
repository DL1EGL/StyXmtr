#include "core/numtext.h"
#include "device/safety.h"

#include <algorithm>
#include <cmath>
#include <exception>

#include "core/bands.h"
#include "core/qo100.h"
#include "core/xo_clock.h"
#include "device/joint_ptt.h"
#include "device/mio.h"
#include "core/relay_channels.h"
#include "device/hid_relay.h"
#include "device/relay_switch.h"
#include "device/usb_relay.h"
#include "base/log.h"
#include "base/threads.h"
#include "wire/json.h"

namespace styxmtr::device {

namespace {

constexpr int kGpoRegister = 0x027;
const std::string kManualModeAttr = "adi,gpo-manual-mode-enable";

std::string trim(std::string text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
        text.pop_back();
    }
    std::size_t start = 0;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    return text.substr(start);
}

std::int64_t nowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string joined(const std::map<std::string, std::string>& values, const std::vector<std::string>& order) {
    std::string out;
    for (const std::string& key : order) {
        if (auto found = values.find(key); found != values.end()) {
            out += (out.empty() ? "" : ", ") + key + "=" + found->second;
        }
    }
    return out;
}

} // namespace

// How long the oscillator keeps running after release and how long it gets to
// lock after being switched on (not measured on the device).
constexpr double kLoOffDelayS = 0.25;
constexpr double kLoSettleS = 0.02;

double dbmToHardwaregain(double dbm, double offsetDb) {
    return std::max(kHardwaregainMinDb, std::min(kHardwaregainMaxDb, dbm - offsetDb));
}

double hardwaregainToDbm(double db, double offsetDb) {
    return db + offsetDb;
}

double idleHardwaregain(const core::Config& config) {
    const double wanted = std::min(config.number("tx_idle_hardwaregain_db"),
                                   dbmToHardwaregain(config.number("ptt_off_dbm")));
    return std::max(kHardwaregainMinDb, wanted);
}

ClockEvidence readClockEvidence(Backend& backend) {
    ClockEvidence evidence;
    for (const char* attr : {"xo_correction", "dcxo_tune_coarse", "dcxo_tune_fine"}) {
        try {
            evidence.attrs[attr] = backend.readAttr(kPhy, attr);
        } catch (const DeviceError&) {
        }
    }
    for (const std::string& attr :
         {kExtRefclkAttr, std::string("adi,clk-output-mode-select"), std::string("adi,external-rx-lo-enable"),
          std::string("adi,external-tx-lo-enable")}) {
        try {
            evidence.attrs["debug:" + attr] = backend.readDebugAttr(kPhy, attr);
        } catch (const DeviceError&) {
        }
    }
    if (auto found = evidence.attrs.find("xo_correction"); found != evidence.attrs.end()) {
        try {
            evidence.expectedHz = numtext::parseDouble(found->second);
        } catch (const std::exception&) {
        }
    }
    const auto flag = evidence.attrs.find("debug:" + kExtRefclkAttr);
    if (flag == evidence.attrs.end()) {
        evidence.note = kExtRefclkAttr + " nicht lesbar (mit --iiod oder libiio geht es), die "
                                         "Taktquelle bleibt damit unbelegt";
    } else {
        const std::string value = trim(flag->second);
        if (value == "1" || value == "y" || value == "yes" || value == "true") {
            evidence.external = true;
            evidence.note = kExtRefclkAttr + " = " + value + ": interner XO aus, externer Takt aktiv";
        } else {
            evidence.external = false;
            evidence.note = kExtRefclkAttr + " = " + value +
                            ": der Pluto läuft am internen Takt. Ist das der eingebaute Quarz, kann "
                            "der Uplink um viele Kilohertz danebenliegen und mit der Temperatur wandern";
        }
    }
    return evidence;
}

// -- GPO ----------------------------------------------------------------------

GpoPtt::GpoPtt(Backend& backend, int pin, bool activeHigh) : backend_(backend), pin_(pin), activeHigh_(activeHigh) {
    if (pin < 0 || pin > 3) {
        throw std::invalid_argument("GPO" + std::to_string(pin) + " gibt es nicht, der AD9361 hat GPO0 bis GPO3");
    }
}

std::optional<bool> GpoPtt::keyedAtDevice() {
    if (unreadable_) {
        return std::nullopt;
    }
    try {
        const bool high = ((backend_.readRegister(kGpoRegister) >> 4) >> pin_ & 1) != 0;
        return high == activeHigh_;
    } catch (const DeviceError&) {
        return std::nullopt;
    }
}

void GpoPtt::set(bool keyed) {
    const bool level = keyed == activeHigh_;
    backend_.writeDebugAttr(kPhy, kManualModeAttr, "1");
    backend_.writeDebugAttr(kPhy, "gpo_set", std::to_string(pin_) + (level ? " 1" : " 0"));
    if (unreadable_) {
        return;
    }
    bool high = false;
    try {
        high = ((backend_.readRegister(kGpoRegister) >> 4) >> pin_ & 1) != 0;
    } catch (const DeviceError& error) {
        unreadable_ = true;
        log::warning(log::kRig, "GPO" + std::to_string(pin_) + ": Register 0x027 nicht lesbar (" + error.what() +
                                    ") - Pegel ungeprüft");
        return;
    }
    if (high != level) {
        throw DeviceError("GPO" + std::to_string(pin_) + " steht nach gpo_set auf " + (high ? "hoch" : "tief") +
                          ", gewollt war " + (level ? "hoch" : "tief"));
    }
}

std::string GpoPtt::describe() const {
    return "GPO" + std::to_string(pin_) + ", getastet " + (activeHigh_ ? "hoch" : "tief");
}

// -- TxGuard ------------------------------------------------------------------

TxGuard::TxGuard(Backend& backend, core::Config config, std::function<double()> powerDbm,
                 std::shared_ptr<PttSwitch> pttSwitch)
    : backend_(backend), config_(std::move(config)), powerDbm_(std::move(powerDbm)), gpo_(std::move(pttSwitch)),
      ownSwitch_(gpo_ == nullptr || config_.pttByMio()) {
    if (gpo_ == nullptr) {
        gpo_ = pttSwitchFor(backend_, config_);
    } else if (config_.pttByMio()) {
        gpo_ = std::make_shared<JointPtt>(std::move(gpo_), true, mioSwitchFor(config_));
    }
    // StyXmtr's PTT timer (Settings > TRX-Steuerung) replaces watchdog_s; 0 switches
    // the time limit off. Without it (styxmtr-service for LogRunner) watchdog_s applies.
    const wire::Value& timer = config_.values().get("ptt_timer_s");
    setPttLimit(timer.isNumber() ? timer.asDouble() : config_.number("watchdog_s"));
}

TxGuard::~TxGuard() {
    stopWatchdog();
    cancelLoOff();
    if (loOff_.joinable()) {
        loOff_.join();
    }
    try {
        mute();
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("Stummschalten beim Beenden fehlgeschlagen: ") + error.what());
    }
    // An SSH connection for the MIO pin is closed along with it (idle level first).
    // A destructor must not throw, otherwise the program terminates here.
    if (gpo_ && ownSwitch_) {
        try {
            gpo_->close();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("PTT-Schalter liess sich nicht schliessen: ") + error.what());
        }
    }
}

std::unique_ptr<PttSwitch> pttSwitchFor(Backend& backend, const core::Config& config) {
    const std::string output = config.text("ptt_output");
    if (output == "gpo") {
        return std::make_unique<GpoPtt>(backend, static_cast<int>(config.integer("ptt_gpo_pin")),
                                        config.flag("ptt_gpo_active_high"));
    }
    std::unique_ptr<PttSwitch> relays = relaySwitchFor(config);
    if (!config.pttByMio()) {
        return relays;
    }
    std::unique_ptr<PttSwitch> pin = mioSwitchFor(config);
    if (!relays) {
        return pin;
    }
    return std::make_unique<JointPtt>(std::move(relays), false, std::move(pin));
}

std::unique_ptr<PttSwitch> mioSwitchFor(const core::Config& config) {
    MioOptions options;
    options.host = config.mqttHost();
    options.pin = static_cast<int>(config.integer("ptt_mio_pin"));
    options.activeHigh = config.flag("ptt_mio_active_high");
    options.user = config.text("ptt_ssh_user");
    options.key = config.text("ptt_ssh_key");
    return std::make_unique<MioPtt>(options);
}

namespace {
std::mutex relayProviderMutex;
RelayProvider relayProvider;
} // namespace

void setRelayProvider(RelayProvider provider) {
    std::lock_guard lock(relayProviderMutex);
    relayProvider = std::move(provider);
}

bool hasRelayProvider() {
    std::lock_guard lock(relayProviderMutex);
    return bool(relayProvider);
}

std::unique_ptr<PttSwitch> relaySwitchFor(const core::Config& config) {
    if (!config.pttByRelays()) {
        return nullptr;
    }
    const auto modules = core::parseRelayModules(config.text("ptt_relays"));
    if (!modules) {
        throw DeviceError("ptt_relays ist ungültig: " + config.text("ptt_relays"));
    }
    RelayProvider provider;
    {
        std::lock_guard lock(relayProviderMutex);
        provider = relayProvider;
    }
    if (provider) {
        if (auto shared = provider(*modules)) {
            return shared;
        }
    }
    return relaySwitchOf(*modules);
}

std::unique_ptr<RelaySwitch> relaySwitchOf(const std::vector<core::RelayModule>& modules) {
    std::vector<RelayUnit> units;
    for (const core::RelayModule& module : modules) {
        if (!module.enabled) {
            continue;
        }
        RelayUnit unit;
        unit.key = core::relayModuleKey(module);
        unit.channels = module.channels;
        if (module.kind == core::RelayKind::Ch340) {
            UsbRelayOptions options;
            options.port = module.id;
            unit.driver = std::make_unique<UsbRelayDriver>(std::move(options));
        } else {
            HidRelayOptions options;
            options.board = module.id;
            options.relays = int(module.channels.size());
            unit.driver = std::make_unique<HidRelayDriver>(std::move(options));
        }
        units.push_back(std::move(unit));
    }
    if (units.empty()) {
        throw DeviceError("Kein USB-Relais eingeschaltet (ptt_relays)");
    }
    return std::make_unique<RelaySwitch>(std::move(units));
}

void TxGuard::switchLo(bool off) {
    if (!config_.flag("tx_lo_powerdown") || loBroken_) {
        return;
    }
    try {
        backend_.setTxLoPowerdown(off);
        loDown_ = off;
    } catch (const DeviceError& error) {
        loBroken_ = true;
        log::warning(log::kRig, std::string("Sende-LO laesst sich nicht schalten (") + error.what() +
                                    ") - es geht ohne, nur mit etwas mehr Spurs im Empfang");
    }
}

void TxGuard::cancelLoOff() {
    {
        std::lock_guard lock(loMutex_);
        ++loGeneration_;
    }
    loWake_.notify_all();
}

void TxGuard::scheduleLoOff() {
    cancelLoOff();
    if (loOff_.joinable()) {
        loOff_.join();
    }
    std::uint64_t generation = 0;
    {
        std::lock_guard lock(loMutex_);
        generation = loGeneration_;
    }
    loOff_ = std::thread([this, generation] {
        threads::nameCurrentThread("plutotrx-lo-off");
        {
            std::unique_lock lock(loMutex_);
            if (loWake_.wait_for(lock, std::chrono::duration<double>(kLoOffDelayS),
                                 [&] { return loGeneration_ != generation; })) {
                return; // keyed again or shut down
            }
        }
        std::lock_guard lock(mutex_);
        std::uint64_t now = 0;
        {
            std::lock_guard g(loMutex_);
            now = loGeneration_;
        }
        if (!keyed_ && now == generation) {
            switchLo(true);
        }
    });
}

void TxGuard::releaseSwitch() {
    if (!gpo_) {
        return;
    }
    try {
        gpo_->set(false);
    } catch (const std::exception& error) {
        log::error(log::kRig, "PTT-" + gpo_->describe() + " liess sich nicht lösen: " + error.what());
    }
}

void TxGuard::switchPort(int port) {
    std::lock_guard lock(mutex_);
    if (keyed_) {
        throw SafetyError("Der Sender wird nur ohne PTT umgeschaltet.");
    }
    try {
        backend_.switchTxPort(port);
    } catch (const DeviceError&) {
        mute(); // whatever happened: the active transmitter to the idle value
        backend_.holdOtherTxClosed();
        throw;
    }
    mute();
    if (!backend_.holdOtherTxClosed()) {
        throw SafetyError("TX" + std::to_string(2 - backend_.txPort()) + " liess sich nicht zudrehen.");
    }
}

void TxGuard::mute() {
    std::lock_guard lock(mutex_);
    keyed_ = false;
    const double gain = idleHardwaregain(config_);
    // First the power down, then release the power amplifier, the oscillator last
    // (after the power amplifier, not before it). On a normal release keyOff still waits
    // before switching it off; here (TX guard, shutdown) it goes off immediately.
    // If writing the power fails (Pluto gone), the switch and the oscillator are
    // switched off anyway; a relay on the PC does not depend on the Pluto and
    // must not stay pulled in. The error comes afterwards.
    std::exception_ptr failure;
    try {
        backend_.setTxHardwaregainDb(gain);
    } catch (...) {
        failure = std::current_exception();
    }
    releaseSwitch();
    switchLo(true);
    if (failure) {
        log::error(log::kRig, "TX stumm: Leistung liess sich nicht senken, PTT-Schalter und Oszillator sind aus");
        std::rethrow_exception(failure);
    }
    log::info(log::kRig, "TX stumm: hardwaregain " + fixed(gain, 2) + " dB, " +
                             fixed(dbmToHardwaregain(config_.number("ptt_off_dbm")) - gain, 1) +
                             " dB unter der PTT-Schwelle");
}

bool TxGuard::isMuted() {
    double now = 0.0;
    try {
        now = backend_.txHardwaregainDb();
    } catch (const DeviceError&) {
        return false;
    }
    if (now > dbmToHardwaregain(config_.number("ptt_off_dbm")) + 0.01) {
        return false;
    }
    return !gpo_ || gpo_->keyedAtDevice() != std::optional<bool>(true);
}

void TxGuard::allowTransmit(double downlinkHz) {
    // On a direct band its edges apply. The signal width per mode is checked by
    // the TX chain; this is the second guard and only requires the frequency to
    // be inside the band.
    const auto veto = bands::isQo100(downlinkHz) ? qo100::uplinkVeto(downlinkHz) : bands::txVeto(downlinkHz, "CW");
    if (veto) {
        throw SafetyError("Senden abgelehnt: " + *veto);
    }
    const std::vector<std::string> problems = config_.problems();
    if (!problems.empty()) {
        std::string text;
        for (const std::string& problem : problems) {
            text += (text.empty() ? "" : "; ") + problem;
        }
        throw SafetyError("Konfiguration unbrauchbar: " + text);
    }
    for (const std::string& warning : config_.warningsTxPower()) {
        log::warning(log::kRig, warning);
    }
    const ClockEvidence clock = readClockEvidence(backend_);
    // Only for the internal crystal: an external reference may run at another
    // frequency, and an unreadable flag proves nothing either way.
    if (clock.external == std::optional<bool>(false) && clock.attrs.count("xo_correction") != 0) {
        const double ppm = core::xo::ppmOf(clock.expectedHz, core::xo::kPlutoXoHz);
        if (!core::xo::ppmAllowed(ppm)) {
            throw SafetyError("Senden abgelehnt: Der Referenztakt im Pluto steht auf " + fixed(clock.expectedHz, 0) +
                              " Hz, " + fixed(ppm, 1) +
                              " ppm neben 40 MHz. Damit läge die Sendefrequenz weit daneben, womöglich außerhalb "
                              "des Bandes. Taktkorrektur unter Einstellungen > TRX-Steuerung prüfen.");
        }
    }
    if (!clock.proven()) {
        log::warning(log::kRig, "Takt: " + clock.note);
    }
    std::lock_guard lock(mutex_);
    allowedDownlinkHz_ = downlinkHz;
    log::info(log::kRig, "Senden freigegeben: Downlink " + fixed(downlinkHz / 1e6, 6) + " MHz");
}

double TxGuard::wantedPower() const {
    const double limit = config_.clampedTxPowerDbm();
    return powerDbm_ ? std::min(powerDbm_(), limit) : limit;
}

void TxGuard::refreshPower() {
    if (leading_) {
        return; // keyOn reads the power afterwards; waiting for the lock would stall the caller
    }
    std::lock_guard lock(mutex_);
    if (keyed_) {
        backend_.setTxHardwaregainDb(dbmToHardwaregain(wantedPower()));
    }
}

// Under the lock: a keyOn during the test waits until the switch is released
// again, and then keys quite normally.
void TxGuard::testSwitch(double seconds, const std::string& module) {
    std::lock_guard lock(mutex_);
    if (keyed_) {
        throw SafetyError("Während des Sendens wird nicht geprüft.");
    }
    if (!gpo_) {
        throw SafetyError("Kein PTT-Schalter eingestellt.");
    }
    log::info(log::kRig, "PTT-" + gpo_->describe() + ": Prüfung, " + fixed(seconds * 1e3, 0) + " ms an");
    try {
        gpo_->test(seconds, module);
    } catch (...) {
        releaseSwitch();
        throw;
    }
}

double TxGuard::keyOn(const std::function<bool()>& wanted) {
    const double lead = config_.number("ptt_lead_s");
    double power = 0.0;
    double gain = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (!allowedDownlinkHz_) {
            throw SafetyError("key_on ohne allow_transmit");
        }
        if (keyed_) {
            return 0.0;
        }
        if (gpo_) {
            bool on = false;
            leading_ = true;
            try {
                on = gpo_->key(wanted);
                leading_ = false;
            } catch (const std::exception& error) {
                leading_ = false;
                mute();
                throw SafetyError("PTT-" + gpo_->describe() + " liess sich nicht tasten: " + error.what());
            }
            if (!on) {
                return 0.0; // released during its lead time, no power has flowed
            }
        }
        // From here on the switch may be pulled in: whatever fails now switches
        // everything off again, otherwise the relay would stay on without a TX guard.
        try {
            // First the oscillator, then the power, and in between wait until it has
            // locked: otherwise, while starting up, it already sweeps through the
            // band with power.
            cancelLoOff();
            const bool wasDown = loDown_;
            switchLo(false);
            if (wasDown && !loDown_) {
                std::this_thread::sleep_for(std::chrono::duration<double>(kLoSettleS));
            }
            power = wantedPower();
            gain = dbmToHardwaregain(power);
            backend_.setTxHardwaregainDb(gain);
            // Start time and heartbeat before keyed_: the TX guard only reads them
            // once it sees keyed_, and otherwise it would see the values from last time.
            keyT0_ = std::chrono::steady_clock::now();
            lastHeartbeatNs_ = nowNs();
            keyed_ = true;
            startWatchdog();
        } catch (...) {
            try {
                mute();
            } catch (const std::exception& error) {
                log::error(log::kRig, std::string("Stummschalten nach Fehler beim Tasten: ") + error.what());
            }
            throw;
        }
    }
    std::this_thread::sleep_for(std::chrono::duration<double>(lead));
    log::info(log::kRig, "PTT ein: " + fixed(power, 2) + " dBm (hardwaregain " + fixed(gain, 2) + " dB), " +
                             fixed(lead * 1e3, 0) + " ms Vorlauf" + (gpo_ ? ", " + gpo_->describe() : std::string()));
    return lead;
}

void TxGuard::keyOff() {
    if (!keyed_) {
        return;
    }
    std::this_thread::sleep_for(std::chrono::duration<double>(config_.number("ptt_tail_s")));
    std::exception_ptr failure;
    {
        std::lock_guard lock(mutex_);
        if (!keyed_) {
            return;
        }
        keyed_ = false;
        const double gain = idleHardwaregain(config_);
        try {
            backend_.setTxHardwaregainDb(gain);
        } catch (...) {
            // As in mute(): switch and oscillator off immediately, then the error.
            releaseSwitch();
            switchLo(true);
            log::error(log::kRig, "TX stumm: Leistung liess sich nicht senken, PTT-Schalter und Oszillator sind aus");
            failure = std::current_exception();
        }
        if (!failure) {
            releaseSwitch();
            log::info(log::kRig, "TX stumm: hardwaregain " + fixed(gain, 2) + " dB, Oszillator folgt in " +
                                     fixed(kLoOffDelayS * 1e3, 0) + " ms");
        }
    }
    if (failure) {
        stopWatchdog();
        std::rethrow_exception(failure);
    }
    // Outside the lock: the TX guard could be muting by itself right now and
    // be waiting for the lock.
    stopWatchdog();
    scheduleLoOff();
    log::info(log::kRig,
              "PTT aus nach " +
                  fixed(std::chrono::duration<double>(std::chrono::steady_clock::now() - keyT0_).count(), 1) + " s");
}

void TxGuard::heartbeat() {
    lastHeartbeatNs_ = nowNs();
}

void TxGuard::startWatchdog() {
    if (watchdog_.joinable()) {
        return;
    }
    {
        std::lock_guard lock(watchMutex_);
        watchStop_ = false;
    }
    watchdog_ = std::thread([this] { watch(); });
}

void TxGuard::stopWatchdog() {
    {
        std::lock_guard lock(watchMutex_);
        watchStop_ = true;
    }
    watchWake_.notify_all();
    if (watchdog_.joinable() && watchdog_.get_id() != std::this_thread::get_id()) {
        watchdog_.join();
    } else if (watchdog_.joinable()) {
        watchdog_.detach();
    }
}

void TxGuard::watch() {
    threads::nameCurrentThread("plutotrx-watchdog");
    threads::setPriority(threads::Priority::Stream);
    const double heartbeatS = config_.number("heartbeat_timeout_s");
    std::unique_lock lock(watchMutex_);
    while (!watchWake_.wait_for(lock, std::chrono::milliseconds(100), [this] { return watchStop_; })) {
        if (!keyed_) {
            continue;
        }
        const double since = std::chrono::duration<double>(std::chrono::steady_clock::now() - keyT0_).count();
        const double silent = double(nowNs() - lastHeartbeatNs_) / 1e9;
        const double limitS = limitS_.load(); // read each round: setPttLimit() acts at once
        std::string why;
        if (limitS > 0.0 && since > limitS) {
            why = "PTT-Timer: " + fixed(limitS, 0) + " s Sendedauer überschritten - PTT aus";
        } else if (silent > heartbeatS) {
            why = "Wächter: kein Herzschlag seit " + fixed(silent, 1) + " s - PTT aus";
        }
        if (!why.empty()) {
            lock.unlock();
            log::error(log::kRig, why);
            try {
                mute();
            } catch (const std::exception& error) {
                log::error(log::kRig, std::string("Wächter: Stummschalten fehlgeschlagen: ") + error.what());
            }
            lock.lock();
        }
    }
}

// -- idle state -----------------------------------------------------------------

std::map<std::string, std::string> snapshotTxState(Backend& backend) {
    std::map<std::string, std::string> state;
    std::vector<std::string> order = {"tx_hardwaregain_db", "ptt_laut_schwelle"};
    try {
        const double gain = backend.txHardwaregainDb();
        state["tx_hardwaregain_db"] = fixed(gain, 2);
        state["ptt_laut_schwelle"] = gain > core::kPttOffDbm + 0.01 ? "EIN" : "aus";
    } catch (const DeviceError& error) {
        state["tx_hardwaregain_db"] = std::string("<nicht lesbar: ") + error.what() + ">";
    }
    for (const std::string& attr : {std::string("gpo_set"), kManualModeAttr}) {
        order.push_back(attr);
        try {
            state[attr] = trim(backend.readDebugAttr(kPhy, attr));
        } catch (const DeviceError&) {
        }
    }
    order.push_back("register_0x027");
    try {
        char hex[16];
        std::snprintf(hex, sizeof hex, "0x%02x", backend.readRegister(kGpoRegister));
        state["register_0x027"] = hex;
    } catch (const DeviceError&) {
    }
    order.push_back("ensm_mode");
    try {
        state["ensm_mode"] = trim(backend.readAttr(kPhy, "ensm_mode"));
    } catch (const DeviceError&) {
    }
    // A previous run leaves the TX LO powered down; worth seeing when TX stays silent.
    order.push_back("tx_lo_powerdown");
    try {
        state["tx_lo_powerdown"] = backend.txLoPowerdown() ? "1" : "0";
    } catch (const DeviceError&) {
    }
    if (state["ptt_laut_schwelle"] == "EIN") {
        log::warning(log::kRig, "TX war beim Verbinden ÜBER der PTT-Schwelle: " + joined(state, order) +
                                    ". Die Endstufe war nach der Hypothese aus 8.1 damit eingeschaltet.");
    } else {
        log::info(log::kRig, "TX wie angetroffen: " + joined(state, order));
    }
    return state;
}

void assertQuiet(Backend& backend, const core::Config& config) {
    backend.holdOtherTxClosed();
    const double want = idleHardwaregain(config);
    std::optional<double> now;
    try {
        now = backend.txHardwaregainDb();
    } catch (const DeviceError& error) {
        log::warning(log::kRig,
                     std::string("TX-Leistung nicht lesbar (") + error.what() + ") - setze trotzdem den Ruhewert");
    }
    if (!now || *now > want + 0.01) {
        if (now) {
            log::warning(log::kRig, "TX stand auf " + fixed(*now, 2) + " dB (" + fixed(hardwaregainToDbm(*now), 2) +
                                        " dBm) - wird auf den Ruhewert gesetzt");
        }
        backend.setTxHardwaregainDb(want);
    }
    std::unique_ptr<PttSwitch> pin;
    try {
        pin = pttSwitchFor(backend, config);
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("PTT-Pin nicht erreichbar: ") + error.what());
        return;
    }
    if (!pin) {
        return; // "power": the firmware keys by the power level
    }
    // The dedicated PTT pin is part of the idle state. An error does not block
    // reception; transmitting only happens after keyOn, and that checks the pin.
    try {
        pin->set(false);
    } catch (const std::exception& error) {
        log::error(log::kRig, "PTT-" + pin->describe() + " liess sich beim Verbinden nicht lösen: " + error.what());
    }
    pin->close();
}

} // namespace styxmtr::device
