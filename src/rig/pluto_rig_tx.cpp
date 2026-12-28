// Transmit: transmit branch, PTT, TX audio, tune aid, roger peep and the
// TX settings. Port of plutotrx/rig_parts/transmit.py (the Python predecessor in the
// AdalmPluto project).
//
// On a direct band (2 m to 13 cm) AM, NFM and CW also work; CW is
// a keyed carrier there with hang time (semi break-in).
#include "rig/pluto_rig.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <thread>

#include "core/numtext.h"
#include "core/qo100.h"
#include "rig/pluto_rig_util.h"
#include "core/bands.h"
#include "device/relay_hub.h"
#include "device/relay_switch.h"
#include "txcal/safety.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::rig {

namespace {

constexpr double kTuneMaxS = 90.0;
// Like Radio::kOffsetLimitHz: how far the TX offset may reach.
constexpr double kTxOffsetLimitHz = 100'000.0;
constexpr double kRogerTailS = 0.25;
constexpr double kRogerPollS = 0.02;        // how often the peep thread looks whether the tone is through
constexpr double kRogerPullReserveS = 2.0;  // the longest the tone may wait behind the speech in the chain
constexpr double kCwHangS = 0.8; // CW_HANG_S: at 12 WpM a word space is 700 ms
constexpr double kCwKeyMaxDownS = 10.0; // dead-man timer of the CW key
constexpr double kCwSessionSetupS = 0.05; // reserve for enabling and lead time on the first character
constexpr double kCwDelayMarginS = 0.02; // reserve of the CW delay beyond one TX block
constexpr double kCwRampWaitS = 0.5; // the longest pttOff waits for the CW ramp
constexpr double kClipMaxDb = 10.0;
constexpr double kClipDefaultDb = 3.0;
constexpr double kPresenceMinDb = -6.0;
constexpr double kPresenceMaxDb = 10.0;
constexpr int kCompLevelDefault = 6;
constexpr double kPttMarginDb = 3.0;
constexpr double kTxPaceAhead = 0.002;
constexpr double kUnderflowPollS = 1.0;
constexpr std::pair<double, double> kDataPassbandHz{100.0, 2'800.0};
const std::vector<std::string> kHighpassChoices = {"0", "100", "150", "200", "250", "300"};
const std::vector<std::string> kTbwChoices = {"wide", "mid", "narrow"};
const std::vector<std::string> kRogerModes = {"USB", "LSB"};
const std::vector<std::string> kNoPttModes = {"CW", "CW-R"};
const std::vector<std::string> kNoQo100TxModes = {"AM", "FM"};
const std::vector<std::string> kTxDataModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"};

// The sideband of the TX chain for the mode (_sideband_for). CW on
// QO-100 keeps the previous sideband (only TX Tune exists there); on a
// direct band CW is a keyed carrier.
std::string sidebandFor(const std::string& mode, const std::string& current, bool direct) {
    if ((mode == "CW" || mode == "CW-R") && direct) {
        return "CW";
    }
    if (mode == "LSB" || mode == "LSB-D" || mode == "CW-R-D") {
        return "LSB";
    }
    if (mode == "USB" || mode == "USB-D" || mode == "CW-D" || mode == "RADE" || mode == "RADE2") {
        return "USB";
    }
    if (mode == "AM" || mode == "FM") {
        return mode;
    }
    return current == "USB" || current == "LSB" ? current : "USB";
}

using numtext::mhz;

} // namespace

// -- Setup -------------------------------------------------------------------------

void PlutoRig::initTxSettings() {
    TxSettings s;
    s.tbw = contains(kTbwChoices, config_.text("tx_bandwidth")) ? config_.text("tx_bandwidth") : "mid";
    const auto comp = config_.integer("tx_comp_level");
    s.compressor = comp > 0;
    s.compLevel = double(comp > 0 ? comp : kCompLevelDefault);
    s.clip = config_.number("tx_clip_db") != 0.0 ? config_.number("tx_clip_db") : kClipDefaultDb;
    s.clipEnvelope = config_.flag("tx_clip_envelope");
    s.presence = config_.number("tx_presence_db");
    // The nearest of the provided highpass filters.
    const double hp = config_.number("tx_highpass_hz");
    std::string best = kHighpassChoices.front();
    for (const std::string& choice : kHighpassChoices) {
        if (std::abs(std::stod(choice) - hp) < std::abs(std::stod(best) - hp)) {
            best = choice;
        }
    }
    s.highpass = best;
    tx_ = s;
}

// TX chain, guard and plan of the TX stream; in open, under mutex_,
// before the streams start. If the chain cannot handle the rate, the
// transmit branch stays closed and reception runs.
void PlutoRig::buildTx(device::StreamPlan& plan) {
    const std::string mode = dsp::isTxMode(mode_) ? mode_ : "USB";
    try {
        txchain_ = std::make_unique<dsp::TxChain>(rateHz_, config_.effectiveTxLoHz(), mode, config_,
                                                  double(config_.integer("audio_rate_hz")));
    } catch (const std::invalid_argument& error) {
        txchain_.reset();
        replaceGuard(nullptr);
        log::warning(log::kRig, std::string("Sendezweig bleibt zu: ") + error.what() +
                                    ". Empfangen geht, Senden braucht eine glatte Rate (etwa 768000 Hz).");
        return;
    }
    txchain_->setFmDeviation(rx_.fmDeviation);
    replaceGuard(newGuard());
    guard_->mute();
    txFollow();
    txAudioApply();
    txBlock_ = config_.integer("tx_block_samples");
    // One third of the reserve waits in the hand-over, plus the allowance for audio from the network.
    const double total = std::max(0.0, config_.number("tx_buffer_ms")) / 1000.0;
    txPrefillBaseS_ = total / 3.0 + std::max(0.0, config_.number("tx_feed_reserve_ms")) / 1000.0;
    radePrefill(false);
    plan.sampleRateHz = rateHz_;
    plan.loHz = txchain_->loHz();
    plan.bandwidthHz = rateHz_;
    plan.bufferSamples = txBlock_;
    plan.kernelBuffers = kernelBuffersFor(config_.number("tx_buffer_ms"), double(txBlock_) / rateHz_);
    txPlan_ = plan;
}

// To the frequency that is transmitted on: the active VFO, with split the
// other one, with XIT plus offset (tx_frequency_hz).
void PlutoRig::txFollow() {
    std::lock_guard lock(mutex_);
    txTune(freqHz_ != 0 ? std::optional<double>(double(txFrequencyHz())) : std::nullopt);
}

// The TX offset applies immediately: only the TX NCO follows, the TX stream
// stays open. If the TX LO has to change for it, txLoCheck says so as
// for any other frequency.
void PlutoRig::setTxOffset(double hz) {
    if (!std::isfinite(hz) || std::abs(hz) > kTxOffsetLimitHz) {
        throw refused("TX-Offset " + numtext::fixed(hz, 0) + " Hz liegt nicht zwischen -" +
                      numtext::fixed(kTxOffsetLimitHz, 0) + " und +" + numtext::fixed(kTxOffsetLimitHz, 0) + " Hz.");
    }
    {
        std::lock_guard lock(mutex_);
        txOffsetHz_ = hz;
    }
    txFollow();
}

// Lenient: if it does not work, only the reason is remembered; set_ptt reports it.
void PlutoRig::txTune(std::optional<double> hz) {
    txReason_.clear();
    if (!txchain_ || !hz) {
        return;
    }
    // Tuned into the middle beacon's allocation while transmitting: the signal
    // stays where it was instead of following onto the beacon.
    {
        std::lock_guard lock(mutex_);
        txReason_ = beaconRangeVeto(*hz);
    }
    if (!txReason_.empty()) {
        return;
    }
    // CW-D/CW-R-D: the program delivers the CW tone as audio. Offset by the
    // CW tone, the carrier lies on the displayed frequency, just as the
    // receiver hears the tone there at CW pitch.
    double offset = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (mode_ == "CW-D") {
            *hz -= config_.number("cw_pitch_hz");
        } else if (mode_ == "CW-R-D") {
            *hz += config_.number("cw_pitch_hz");
        }
        // Offset compensation: the Pluto tunes tx_offset_hz away, so that the
        // signal lands on *hz; set_tx_offset replaces the value without
        // reconnecting. The beacon guard and the band limits apply at *hz.
        offset = txOffsetHz_.value_or(config_.number("tx_offset_hz"));
    }
    txReason_ = txLoCheck(*hz + offset);
    if (!txReason_.empty()) {
        return;
    }
    try {
        std::lock_guard stream(txStreamMutex_);
        txchain_->tune(*hz, offset);
    } catch (const std::invalid_argument& error) {
        txReason_ = error.what();
    }
}

// Is the TX LO sufficient for this frequency? If not, take the other side
// and restart the TX stream. Not while transmitting.
std::string PlutoRig::txLoCheck(double hz) {
    if (!txchain_) {
        return {};
    }
    double lo = 0.0;
    std::string side = "fest";
    // The LO plans of QO-100 are in uplink frequencies, the LO is the one of the Pluto.
    const double converter = config_.txConverterLoHz();
    if (const std::optional<bands::DirectBand> band = bands::directBand(hz)) {
        // Direct band: the LO stays as long as the frequency is well
        // reachable from it, otherwise next to the frequency. A manually set
        // tx_lo_hz does not apply here; it is a position for QO-100.
        side = band->key;
        lo = bands::loFits(hz, txchain_->loHz(), rateNow(), config_.number("lo_tune_guard_hz"))
                 ? txchain_->loHz()
                 : bands::planLo(hz, *band, rateNow());
    } else if (!qo100::inNbDownlink(hz)) {
        // Outside the bands: receive only. The refusal comes from TxChain::tune.
        return {};
    } else if (config_.number("tx_lo_hz") != 0.0) {
        lo = config_.number("tx_lo_hz");
    } else if (config_.text("tx_lo_placement") == "auto" &&
               qo100::keepTxLo(config_.number("tx_sample_rate_hz"), config_.number("tx_lo_guard_hz"), 0.8,
                               txchain_->loHz() + converter, qo100::downlinkToUplink(hz))) {
        // Hysteresis: the running LO is still sufficient, so no restart of the TX stream.
        return {};
    } else {
        try {
            const qo100::LoPlan plan = qo100::planTxLo(config_.number("tx_sample_rate_hz"),
                                                       config_.number("tx_lo_guard_hz"), 0.8,
                                                       config_.text("tx_lo_placement"), qo100::downlinkToUplink(hz));
            lo = plan.loHz - converter;
            side = plan.side;
        } catch (const std::invalid_argument&) {
            return {};
        }
    }
    if (std::abs(lo - txchain_->loHz()) <= 0.5) {
        return {};
    }
    if (txOn_) {
        return mhz(hz, 6) + " MHz braucht den Sende-LO " + side + " (" + mhz(lo, 3) +
               " MHz), und dafuer muss der Sendestrom neu starten, und das geht nicht, waehrend gesendet wird";
    }
    log::info(log::kRig, "Sende-LO wechselt auf " + side + " (" + mhz(lo, 3) + " MHz) fuer " + mhz(hz, 6) +
                             " MHz - der Sendestrom wird dafuer neu gestartet");
    {
        std::lock_guard stream(txStreamMutex_);
        txchain_->setLoHz(lo, false);
    }
    if (open_ && backend_ && txPlan_) {
        txPlan_->loHz = lo;
        try {
            ++txPushWanted_;
            struct Done {
                std::atomic<int>& wanted;
                ~Done() { --wanted; }
            } done{txPushWanted_};
            std::lock_guard stream(txStreamMutex_);
            std::lock_guard push(txPushMutex_);
            backend_->stopTx();
            backend_->startTx(*txPlan_);
            txchain_->reset();
            txPrimeLeft_ = txPrimeBlocks(txPlan_->kernelBuffers);
        } catch (const device::DeviceError& error) {
            log::error(log::kRig, std::string("Sendestrom liess sich nicht neu starten: ") + error.what());
            return "Der Sendestrom liess sich nicht auf " + side + " umstellen: " + error.what();
        }
    }
    return {};
}

std::int64_t PlutoRig::submitTxAudio(const std::string& pcm, int rateHz) {
    // In RADE the speech first goes through the encoder.
    if (const std::optional<std::int64_t> viaRade = radeSubmit(pcm, rateHz)) {
        return *viaRade;
    }
    try {
        return txFeed_.submit(pcm, rateHz);
    } catch (const std::invalid_argument& error) {
        throw valueError(error.what());
    }
}

// -- Underflow thread ----------------------------------------------------------------

// Once a second: did the Pluto run out of TX samples? Kept out of the TX thread,
// because the register access sometimes waits ~220 ms in the Pluto, and the TX
// thread must not stop feeding for that long.
void PlutoRig::underflowLoop() {
    threads::nameCurrentThread("plutotrx-underflow");
    using Clock = std::chrono::steady_clock;
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(kUnderflowPollS));
    auto next = Clock::now() + period;
    while (!stopping_) {
        // Short naps, so that close() does not wait a whole period.
        if (Clock::now() < next) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        next += period;
        try {
            if (backend_->pollTxUnderflow() && txOn_) {
                ++txDeviceGaps_;
            }
        } catch (const std::exception&) {
        }
    }
}

// -- TX thread -----------------------------------------------------------------------

// Always push a buffer, keyed or not: if the stream breaks off, the
// device reports underruns, and every block is a heartbeat for the guard.
void PlutoRig::txLoop() {
    threads::nameCurrentThread("plutotrx-tx");
    threads::setPriority(threads::Priority::Stream);
    if (!txchain_ || !guard_ || !txPlan_) {
        // Without chain: only zeros, so that the guard has its heartbeat.
        const device::Samples zeros(static_cast<std::size_t>(txBlock_ > 0 ? txBlock_ : 16'384));
        while (!stopping_) {
            try {
                backend_->writeTx(zeros);
                if (guard_) {
                    guard_->heartbeat();
                }
            } catch (const device::DeviceError& error) {
                if (!stopping_) {
                    log::warning(log::kRig, std::string("Sendestrom: ") + error.what());
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
            }
        }
        return;
    }
    const auto buffer = static_cast<std::size_t>(txPlan_->bufferSamples);
    const device::Samples silence(buffer);
    const std::size_t perBuffer = std::size_t(
        std::max(1L, dsp::pyRound(double(buffer) / txchain_->interpolator().total())));
    const std::size_t quantum = std::max<std::size_t>(1, txchain_->audio().compressor().block());
    const double beat = double(buffer) / rateHz_;
    // Slightly faster than the computer clock: the Pluto sets the pace.
    const auto step = std::chrono::duration<double>(beat * (1.0 - kTxPaceAhead));
    const auto catchUp = std::chrono::duration<double>(beat *
                                                       double(txPlan_->kernelBuffers > 0 ? txPlan_->kernelBuffers : 4));
    using Clock = std::chrono::steady_clock;
    auto next = Clock::now();
    txPrimeLeft_ = txPrimeBlocks(txPlan_->kernelBuffers);
    while (!stopping_) {
        // Fill the kernel buffers right away. Paced at kTxPaceAhead alone they
        // filled by only 2 ms per second: measured 11.12.2026, 90 ms in the Pluto
        // 37 s after opening although 340 ms were set, and a 220 ms stall on the
        // network ran it empty. Only unkeyed: keyed, silence would delay the speech.
        if (txPrimeLeft_ > 0 && !txOn_ && txPushWanted_ == 0) {
            --txPrimeLeft_;
            try {
                guard_->heartbeat();
                txFeed_.pull(perBuffer, false); // unkeyed it is pulled anyway, see below
                std::lock_guard push(txPushMutex_);
                backend_->writeTx(silence);
                ++txWrites_;
            } catch (const std::exception& error) {
                if (stopping_) {
                    return;
                }
                log::warning(log::kRig, std::string("Sendestrom vorfuellen: ") + error.what());
                txPrimeLeft_ = 0;
            }
            next = Clock::now();
            continue;
        }
        const auto now = Clock::now();
        if (next > now) {
            std::this_thread::sleep_until(next);
        } else if (now - next > catchUp) {
            next = now - std::chrono::duration_cast<Clock::duration>(catchUp);
        }
        next += std::chrono::duration_cast<Clock::duration>(step);
        try {
            guard_->heartbeat();
            tuneCheck();
            // Always pull, even when not keyed; otherwise the source overflows.
            const std::size_t amount = txDemand(buffer, perBuffer, quantum);
            dsp::FVec audio = txFeed_.pull(amount, txOn_);
            const std::optional<dsp::CVec> block = txBlock(std::move(audio), buffer, perBuffer, quantum);
            // Give way to a restart of the stream (txLoCheck).
            while (txPushWanted_ > 0 && !stopping_) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (block) {
                countTxLevel(*block);
            }
            std::lock_guard push(txPushMutex_);
            backend_->writeTx(block ? *block : silence);
            ++txWrites_;
        } catch (const std::exception& error) {
            // Not only DeviceError: any exception that leaves the thread
            // ends the program via std::terminate, and the power would stay
            // on at the Pluto. This way only the thread ends; without its heartbeat
            // the guard mutes the transmitter.
            if (stopping_) {
                return;
            }
            log::error(log::kRig, std::string("Sendefaden abgebrochen: ") + error.what());
            std::lock_guard lock(mutex_);
            failure_ = error.what();
            return;
        }
    }
}

// Not keyed: the nominal value; keyed: exactly what is missing up to the next buffer,
// rounded up to the compressor's grid.
std::size_t PlutoRig::txDemand(std::size_t buffer, std::size_t perBuffer, std::size_t quantum) {
    if (!txOn_) {
        return perBuffer;
    }
    std::size_t pending = 0;
    std::size_t total = 1;
    {
        std::lock_guard stream(txStreamMutex_);
        pending = txchain_->pending();
        total = std::size_t(txchain_->interpolator().total());
    }
    const std::size_t missing = buffer > pending ? buffer - pending : 0;
    if (missing == 0) {
        return 0;
    }
    const std::size_t needed = (missing + total - 1) / total;
    return (needed + quantum - 1) / quantum * quantum;
}

// Computes the next buffer; nothing when not keyed (then zeros go out).
// The tune aid and the roger peep replace the speech audio, but it is pulled anyway.
std::optional<dsp::CVec> PlutoRig::txBlock(dsp::FVec audio, std::size_t buffer, std::size_t perBuffer,
                                           std::size_t quantum) {
    if (!txOn_) {
        return std::nullopt;
    }
    for (int round = 0; round < 2; ++round) {
        bool tone = false;
        {
            std::lock_guard lock(toneMutex_);
            if (tune_) {
                audio = (*tune_)(audio.size());
                tone = true;
            } else if (roger_) {
                audio = (*roger_)(audio.size());
                tone = true;
            }
        }
        if (!audio.empty()) {
            std::lock_guard stream(txStreamMutex_);
            txchain_->cwAnchor(std::chrono::steady_clock::now());
            txchain_->feed(audio, tone);
        }
        // Top-up in case the amount was too small (PTT came between demand and computation).
        const std::size_t more = txDemand(buffer, perBuffer, quantum);
        if (more == 0) {
            break;
        }
        audio = txFeed_.pull(more);
    }
    std::lock_guard stream(txStreamMutex_);
    return txchain_->fill(buffer);
}

// -- PTT -----------------------------------------------------------------------------

bool PlutoRig::transmitting() {
    const std::shared_ptr<device::TxGuard> guard = currentGuard();
    return guard && guard->keyed();
}

std::shared_ptr<device::TxGuard> PlutoRig::newGuard() {
    auto guard = std::make_shared<device::TxGuard>(*backend_, config_, [this] { return txPowerDbmNow(); },
                                                   currentRelay());
    if (const double seconds = pttTimerS_.load(); seconds >= 0.0) {
        guard->setPttLimit(seconds);
    }
    return guard;
}

// The PTT timer from the settings, without reconnecting: the guard's watchdog
// reads the limit on every round, so a running transmission is measured
// against the new value at once (its start stays where it was).
void PlutoRig::setPttTimer(double seconds) {
    pttTimerS_ = std::max(seconds, 0.0);
    if (const auto guard = currentGuard()) {
        guard->setPttLimit(seconds);
    }
    log::info(log::kRig,
              seconds > 0.0 ? "PTT-Timer: " + std::to_string(int(seconds)) + " s" : std::string("PTT-Timer aus"));
}

std::shared_ptr<device::TxGuard> PlutoRig::currentGuard() const {
    std::lock_guard lock(guardMutex_);
    return guard_;
}

std::shared_ptr<device::PttSwitch> PlutoRig::currentRelay() const {
    std::lock_guard lock(guardMutex_);
    return relay_;
}

// After the guard, which still releases its relays. A test that is running finishes first.
void PlutoRig::closeRelay() {
    std::shared_ptr<device::PttSwitch> relay;
    std::shared_ptr<device::RelayHub> hub;
    {
        std::lock_guard lock(guardMutex_);
        relay = std::move(relay_);
        relay_.reset();
        hub = std::move(gpoHub_);
        gpoHub_.reset();
    }
    if (relay) {
        relay->close();
    }
    if (hub) {
        hub->stop(); // the GPOs as well: nobody is left to switch them off
    }
}

// The app on this computer holds the modules itself (relay provider) and switches the
// GPOs there. Without it the rig takes them into a hub of its own.
std::shared_ptr<device::PttSwitch> PlutoRig::makeRelay() {
    if (!ownRelays_ || config_.text("ptt_output") != "usbrelay" || device::hasRelayProvider()) {
        return relayFactory_(config_);
    }
    const auto modules = core::parseRelayModules(config_.text("ptt_relays"));
    if (!modules) {
        return relayFactory_(config_); // says what is wrong with them
    }
    auto hub = device::RelayHub::create();
    hub->configure(*modules);
    std::shared_ptr<device::PttSwitch> lease = hub->attach(*modules);
    if (!lease) {
        return relayFactory_(config_); // none switched on: it says so
    }
    std::lock_guard lock(guardMutex_);
    gpoHub_ = std::move(hub);
    return lease;
}

// A GPO button at the other end: gpo 0 only asks. The answer is the eight GPOs as
// wanted (one that did not switch is off again); empty when the rig holds no hub.
Value PlutoRig::relayGpo(int gpo, bool on) {
    std::shared_ptr<device::RelayHub> hub;
    {
        std::lock_guard lock(guardMutex_);
        hub = gpoHub_;
    }
    Value out = Value::list();
    if (!hub) {
        return out;
    }
    if (gpo != 0) {
        if (gpo < 1 || gpo > core::kGpoCount) {
            throw RigException("ValueError", "GPO " + std::to_string(gpo) + " gibt es nicht (1 bis 8)");
        }
        log::info(log::kRig, "GPO " + std::to_string(gpo) + (on ? " an" : " aus") + " (Taste im Netz)");
        hub->setGpo(gpo, on);
    }
    for (int number = 1; number <= core::kGpoCount; ++number) {
        out.append(Value::boolean(hub->gpo(number)));
    }
    return out;
}

// An old guard is only destroyed when nobody holds a copy any more
// (a running switch test takes up to 2 s): its destructor mutes
// via backend_, and close() tears that down right afterwards.
void PlutoRig::replaceGuard(std::shared_ptr<device::TxGuard> next) {
    std::shared_ptr<device::TxGuard> old;
    {
        std::lock_guard lock(guardMutex_);
        old = std::move(guard_);
        guard_ = std::move(next);
    }
    while (old && old.use_count() > 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

// When connected, the guard holds the PTT switch (the USB relay on the COM port):
// the test therefore goes through it. The lock mutex_ stays free meanwhile, and
// reception keeps running.
bool PlutoRig::pttSwitchTest(double seconds, const std::string& module) {
    check();
    // A copy of our own: close() waits until the test gives it back.
    const std::shared_ptr<device::TxGuard> guard = currentGuard();
    if (guard == nullptr) {
        // No transmit branch, but the relays are ours all the same (CONNECT).
        const std::shared_ptr<device::PttSwitch> relay = currentRelay();
        if (relay == nullptr) {
            return false;
        }
        relay->test(std::clamp(seconds, 0.05, 2.0), module);
        return true;
    }
    {
        std::lock_guard lock(pttMutex_);
        if (pttWanted_) {
            throw refused("Während des Sendens wird nicht geprüft.");
        }
    }
    try {
        guard->testSwitch(std::clamp(seconds, 0.05, 2.0), module);
    } catch (const device::SafetyError& error) {
        throw refused(error.what());
    }
    return true;
}

void PlutoRig::releasePtt() {
    try {
        pttOff();
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("PTT loslassen: ") + error.what());
    }
}

// Only the request is set; keying happens in the PTT thread. "Off" always works.
void PlutoRig::setPtt(bool on, bool roger) {
    bool session = false;
    {
        std::lock_guard cw(cwMutex_);
        session = cwSession_;
    }
    if (session) {
        // The CW key holds the PTT: releasing ends immediately (with ramp), keying does not.
        if (on) {
            throw refused("Die CW-Taste sendet gerade; die PTT tastet erst, wenn sie ruht.");
        }
        pttOff();
        return;
    }
    if (!on) {
        // RADE ends the over itself: remainder and end-of-over frame still go
        // out, then the PTT drops.
        if (radeEndOver()) {
            return;
        }
        if (cwHangBegin()) {
            return;
        }
        if (roger && rogerBegin()) {
            return;
        }
        pttOff();
        return;
    }
    if (cwHangResume()) {
        return;
    }
    radeCancelEnd();
    rogerCancel();
    checkPttAllowed();
    {
        std::lock_guard lock(pttMutex_);
        pttWanted_ = true;
    }
    pttWake_.notify_all();
}

// The PTT thread: power up, wait for the lead time, then let the chain start empty.
void PlutoRig::pttLoop() {
    threads::nameCurrentThread("plutotrx-ptt");
    threads::setPriority(threads::Priority::Stream);
    std::uint64_t generation = 0;
    while (!stopping_) {
        {
            std::unique_lock lock(pttMutex_);
            pttWake_.wait_for(lock, std::chrono::milliseconds(100), [this] { return pttWanted_ || stopping_; });
            if (!pttWanted_ || stopping_) {
                continue;
            }
            generation = pttGeneration_;
        }
        if (txOn_ || !guard_ || !txchain_) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        try {
            double txHz = 0.0;
            std::string refusal;
            {
                std::lock_guard lock(mutex_);
                txFollow();
                refusal = txReason_;
                txHz = double(txFrequencyHz());
                // The beacon may have locked after the last tuning step.
                if (const std::string veto = beaconRangeVeto(txHz); !veto.empty()) {
                    throw device::SafetyError("Senden abgelehnt: " + veto);
                }
            }
            if (!refusal.empty()) {
                throw device::SafetyError("Der Sendezweig erreicht diese Frequenz nicht: " + refusal);
            }
            txAudioApply();
            // The transmitter of the band (antenna selection), not keyed and without mutex_.
            applyTxAntenna();
            guard_->allowTransmit(txHz);
            // The lead time stays outside the lock. A release cuts it short.
            const auto wanted = [this, generation] {
                std::lock_guard lock(pttMutex_);
                return !stopping_ && pttWanted_ && pttGeneration_ == generation;
            };
            guard_->keyOn(wanted);
            const bool still = wanted();
            if (!still) {
                guard_->keyOff(); // released during the lead time
                continue;
            }
            // Start empty: whatever was last in the chain would otherwise go out first.
            flushTxChain(true);
            radeNewOver();
            {
                // With the CW key its edges do the keying, otherwise the PTT itself.
                std::lock_guard cw(cwMutex_);
                std::lock_guard stream(txStreamMutex_);
                if (cwSession_) {
                    for (const auto& [down, t] : cwPending_) {
                        txchain_->keyAt(down, t, cwDelay_);
                    }
                    cwPending_.clear();
                    cwChainReady_ = true;
                } else {
                    txchain_->key(true);
                }
            }
            bool released = false;
            {
                // pttOff() may have run between the check above and here, even
                // followed by a new press. Then txOn_ must not go to true any more,
                // otherwise it would get stuck and every new PTT would be skipped;
                // the new press is keyed afresh in the next round.
                // Lock order as in close(): mutex_ before pttMutex_.
                std::lock_guard lock(mutex_);
                {
                    std::lock_guard ptt(pttMutex_);
                    released = !pttWanted_ || pttGeneration_ != generation;
                }
                if (released) {
                    std::lock_guard stream(txStreamMutex_);
                    txchain_->key(false);
                } else {
                    {
                        std::lock_guard level(txLevelMutex_);
                        txLevel_ = TxLevel();
                    }
                    txOn_ = true;
                    txMuted_ = true;
                    applyOutput();
                }
            }
            if (released) {
                guard_->keyOff();
            } else {
                pttDiagnose();
            }
        } catch (const std::exception& error) {
            // A refused keying is not a broken-off reception.
            log::error(log::kRig, std::string("Tasten abgelehnt: ") + error.what());
            {
                std::lock_guard lock(pttMutex_);
                pttWanted_ = false;
            }
            cwEndSession();
            // Already keyed? Then mute again immediately: otherwise full
            // power without a signal would stay on until the guard steps in after watchdog_s.
            if (guard_->keyed()) {
                try {
                    guard_->mute();
                } catch (const std::exception& muteError) {
                    log::error(log::kRig, std::string("Stummschalten nach Fehler beim Tasten: ") + muteError.what());
                }
            }
            std::lock_guard lock(mutex_);
            txOn_ = false;
            txMuted_ = false;
            txReason_ = error.what();
        }
    }
}

// "Off": always, even without an open transmit branch.
void PlutoRig::pttOff() {
    const bool wasOn = txOn_;
    {
        std::lock_guard lock(pttMutex_);
        pttWanted_ = false;
        ++pttGeneration_;
    }
    rogerCancel();
    radeCancelEnd();
    {
        std::lock_guard lock(cwHangMutex_);
        ++cwHangGeneration_;
    }
    cwHangWake_.notify_all();
    cwEndSession();
    cwRampOut();
    {
        std::lock_guard lock(mutex_);
        cwHang_ = false;
        if (txOn_ && direct_) {
            simplexHoldUntil_ = std::chrono::steady_clock::now() +
                                std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                    std::chrono::duration<double>(simplexTailS()));
        }
        txOn_ = false;
        txMuted_ = false;
        if (txchain_) {
            std::lock_guard stream(txStreamMutex_);
            txchain_->key(false);
        }
        // The tune aid goes off too.
        {
            std::lock_guard tone(toneMutex_);
            tune_.reset();
        }
        tx_.tune = false;
        applyOutput();
    }
    if (guard_) {
        try {
            guard_->keyOff();
        } catch (const device::DeviceError& error) {
            throw rigError(std::string("Senden liess sich nicht abschalten: ") + error.what());
        }
    }
    if (wasOn) {
        log::info(log::kRig, "PTT-Bilanz: " + txLevelText());
    }
}

// -- PTT diagnosis ---------------------------------------------------------------------
// TX silent after a restart (Hans DL2MDQ, December 2026): the Pluto state and the log
// look the same whether the carrier goes out or not. These lines show where the
// signal gets lost: no level in the blocks (program), the DAC core of the FPGA not on
// DMA or reporting a fault, or neither (behind the DAC).

void PlutoRig::countTxLevel(const dsp::CVec& block) {
    double sum = 0.0;
    double peak = 0.0;
    for (const dsp::cf& value : block) {
        const double power = double(std::norm(value));
        sum += power;
        peak = std::max(peak, power);
    }
    std::lock_guard lock(txLevelMutex_);
    ++txLevel_.blocks;
    if (peak == 0.0) {
        ++txLevel_.silent;
    }
    txLevel_.samples += block.size();
    txLevel_.sumSquares += sum;
    txLevel_.peak = std::max(txLevel_.peak, peak);
}

std::string PlutoRig::txLevelText() {
    TxLevel level;
    {
        std::lock_guard lock(txLevelMutex_);
        level = txLevel_;
    }
    const auto dbfs = [](double power) {
        return power > 0.0 ? numtext::fixed(10.0 * std::log10(power), 1) + " dBFS" : std::string("nichts");
    };
    const double mean = level.samples > 0 ? level.sumSquares / double(level.samples) : 0.0;
    return std::to_string(level.blocks) + " Blöcke gesendet, " + std::to_string(level.silent) +
           " davon ganz still, Pegel im Mittel " + dbfs(mean) + ", Spitze " + dbfs(level.peak);
}

// Once per over, shortly after keying, from the PTT thread and without any lock held.
void PlutoRig::pttDiagnose() {
    constexpr auto kDelay = std::chrono::milliseconds(400);
    const auto until = std::chrono::steady_clock::now() + kDelay;
    while (std::chrono::steady_clock::now() < until) {
        if (!txOn_ || stopping_) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    if (!txOn_ || stopping_ || !backend_) {
        return;
    }
    const auto reg = [this](int address, const std::string& device) {
        char text[40];
        try {
            std::snprintf(text, sizeof text, "0x%04x=0x%02x", address, backend_->readRegister(address, device));
        } catch (const std::exception&) {
            std::snprintf(text, sizeof text, "0x%04x=?", address);
        }
        return std::string(text);
    };
    std::string loDown = "?";
    try {
        loDown = backend_->txLoPowerdown() ? "1" : "0";
    } catch (const std::exception&) {
    }
    // DAC core (axi_dac): 0x0418/0x0458 data source of TX1 I/Q (0 = DDS, 2 = DMA),
    // 0x005c and 0x0088 status. AD9361: 0x0284/0x0287 TX synthesizer.
    log::info(log::kRig, "PTT-Diagnose nach 0,4 s: DAC " + reg(0x0418, device::kTxDev) + " " +
                             reg(0x0458, device::kTxDev) + " " + reg(0x005c, device::kTxDev) + " " +
                             reg(0x0088, device::kTxDev) + ", Synthesizer " + reg(0x0284, device::kPhy) + " " +
                             reg(0x0287, device::kPhy) + ", TX-LO aus=" + loDown + ", " + txLevelText());
}

// CW: if the carrier is still on when the PTT drops (TX Tune, a
// client drops away), it should fade out with the ramp and not be cut off hard;
// otherwise a key click at full power. So: release the key, wait until the keyer
// is down and everything the chain computed until then has reached the Pluto.
// Only then does pttOff close the transmit branch. If the TX thread dies, the
// wait ends after kCwRampWaitS.
void PlutoRig::cwRampOut() {
    {
        std::lock_guard lock(mutex_);
        if (!txchain_ || !txOn_ || txchain_->mode() != "CW") {
            return;
        }
        std::lock_guard stream(txStreamMutex_);
        if (txchain_->silent()) {
            return;
        }
        txchain_->key(false);
    }
    // From the TX thread itself (expiry of the tune aid) no further block would go out.
    if (std::this_thread::get_id() == txThread_.get_id()) {
        return;
    }
    const auto buffer = txPlan_ ? std::max<std::int64_t>(1, txPlan_->bufferSamples) : std::int64_t(1);
    const auto until = std::chrono::steady_clock::now() +
                       std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                           std::chrono::duration<double>(kCwRampWaitS));
    std::optional<std::uint64_t> doneAt; // this many blocks, then the ramp is out
    while (!stopping_ && std::chrono::steady_clock::now() < until) {
        if (!doneAt) {
            std::lock_guard stream(txStreamMutex_);
            if (txchain_->silent()) {
                // What is still in the store, plus one block that may be in flight.
                const auto pending = std::int64_t(txchain_->pending());
                doneAt = txWrites_.load() + std::uint64_t((pending + buffer - 1) / buffer) + 1;
            }
        }
        if (doneAt && txWrites_.load() >= *doneAt) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (!stopping_) {
        log::warning(log::kRig, "CW: Die Rampe kam nicht rechtzeitig hinaus, der Träger endet hart");
    }
}

// -- CW key ---------------------------------------------------------------------------

double PlutoRig::cwSessionDelayS() const {
    // The reserve covers a relay with the minimum lead time; what the user set beyond comes on top.
    const std::shared_ptr<device::PttSwitch> relay = currentRelay();
    const double relayS = relay ? std::max(0.0, relay->leadS() - device::kRelaySettleS) : 0.0;
    return cwDelayS() + std::max(0.0, config_.number("ptt_lead_s")) + relayS + kCwSessionSetupS;
}

bool PlutoRig::cwKeying() {
    std::lock_guard cw(cwMutex_);
    return cwSession_;
}

void PlutoRig::cwKey(bool down, std::chrono::steady_clock::time_point t, double netBufferS) {
    std::unique_lock lock(cwMutex_);
    if (!down) {
        cwArmed_ = true;
        if (!cwSession_ || !cwDown_) {
            cwDown_ = false;
            return;
        }
        cwDown_ = false;
        cwUpAt_ = t;
        cwEdge(false, t);
        lock.unlock();
        cwSessionWake_.notify_all();
        return;
    }
    if (!cwArmed_ || cwDown_) {
        return; // after the dead-man timer only again after a release; reported twice
    }
    if (!cwSession_) {
        lock.unlock();
        checkPttAllowed();
        {
            std::lock_guard state(mutex_);
            if (mode_ != "CW" && mode_ != "CW-R") {
                throw refused("Die CW-Taste tastet nur in CW und CW-R; in " + mode_ + " sendet die PTT.");
            }
        }
        {
            std::lock_guard ptt(pttMutex_);
            if (pttWanted_) {
                throw refused("Die PTT steht schon; die CW-Taste tastet erst, wenn sie losgelassen ist.");
            }
            pttWanted_ = true;
        }
        lock.lock();
        if (!cwSession_) {
            std::lock_guard stream(txStreamMutex_);
            cwSession_ = true;
            cwChainReady_ = false;
            cwPending_.clear();
            cwDelay_ = cwSessionDelayS() + std::clamp(netBufferS, 0.0, kCwNetBufferMaxS);
        }
        pttWake_.notify_all();
    }
    cwDown_ = true;
    cwDownSince_ = t;
    cwEdge(true, t);
    lock.unlock();
    cwSessionWake_.notify_all();
}

// Under cwMutex_.
void PlutoRig::cwEdge(bool down, std::chrono::steady_clock::time_point t) {
    std::lock_guard stream(txStreamMutex_);
    if (cwChainReady_ && txchain_) {
        txchain_->keyAt(down, t, cwDelay_);
    } else {
        cwPending_.emplace_back(down, t);
    }
}

void PlutoRig::cwEndSession() {
    {
        std::lock_guard cw(cwMutex_);
        std::lock_guard stream(txStreamMutex_);
        cwSession_ = false;
        cwChainReady_ = false;
        cwPending_.clear();
        cwDown_ = false;
    }
    cwSessionWake_.notify_all();
}

// Hang time and dead-man timer of the CW key.
void PlutoRig::cwSessionLoop() {
    threads::nameCurrentThread("plutotrx-cw-key");
    threads::setPriority(threads::Priority::Stream);
    using Clock = std::chrono::steady_clock;
    const auto span = [](double s) {
        return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
    };
    std::unique_lock lock(cwMutex_);
    while (!stopping_) {
        if (!cwSession_) {
            cwSessionWake_.wait_for(lock, std::chrono::milliseconds(200));
            continue;
        }
        const auto now = Clock::now();
        if (cwDown_) {
            const auto limit = cwDownSince_ + span(kCwKeyMaxDownS);
            if (now < limit) {
                cwSessionWake_.wait_until(lock, limit);
                continue;
            }
            cwDown_ = false;
            cwArmed_ = false;
            cwUpAt_ = now;
            cwEdge(false, now);
            log::warning(log::kRig, "CW-Taste " + numtext::fixed(kCwKeyMaxDownS, 0) +
                                        " s am Stück unten: freigegeben, sie tastet erst nach dem Loslassen wieder");
            continue;
        }
        // The last edge goes out cwDelay_ later; only after that does the hang time run.
        const auto end = cwUpAt_ + span(cwDelay_ + kCwHangS);
        if (now < end) {
            cwSessionWake_.wait_until(lock, end);
            continue;
        }
        lock.unlock();
        try {
            pttOff();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("CW-Taste, Haltezeit: ") + error.what());
        }
        lock.lock();
    }
}

void PlutoRig::cwKeyAt(bool down, std::chrono::steady_clock::time_point t) {
    const double delay = cwDelayS();
    std::lock_guard stream(txStreamMutex_);
    if (txchain_) {
        txchain_->keyAt(down, t, delay);
    }
}

double PlutoRig::txInFlightS() const {
    double inFlight = kRogerTailS;
    if (txPlan_ && txPlan_->sampleRateHz > 0) {
        inFlight += double(txPlan_->kernelBuffers + 2) * double(txPlan_->bufferSamples) / txPlan_->sampleRateHz;
    }
    return inFlight;
}

double PlutoRig::cwDelayS() const {
    double block = 0.0;
    if (txPlan_ && txPlan_->sampleRateHz > 0) {
        block = double(txPlan_->bufferSamples) / txPlan_->sampleRateHz;
    }
    return block + kCwDelayMarginS;
}

std::int64_t PlutoRig::cwLateEdges() {
    std::lock_guard stream(txStreamMutex_);
    return txchain_ ? txchain_->cwLate() : 0;
}

void PlutoRig::checkPttAllowed() {
    check();
    if (!allowTx_) {
        throw refused("Senden ist für dieses Rig nicht freigegeben (allow_tx).");
    }
    std::lock_guard lock(mutex_);
    if (!txchain_ || !guard_) {
        throw refused("Der Sendezweig ist nicht offen. Entweder laeuft das Rig noch nicht, oder die Abtastrate "
                      "traegt ihn nicht: Die Sendekette braucht ein ganzes Vielfaches der Audiorate (etwa 768000 Hz), "
                      "eingestellt sind " +
                      numtext::fixed(config_.number("rx_sample_rate_hz"), 0) + " Hz.");
    }
    if (playback_) {
        throw refused("Während der I/Q-Wiedergabe sendet StyXmtr nicht.");
    }
    if (dsp::receiveOnlyMode(mode_)) {
        throw refused("In " + mode_ +
                      " sendet der Pluto nicht: Breitband-FM ist hier nur zum Hören da, "
                      "etwa für UKW-Rundfunk.");
    }
    bool tuning = false;
    {
        std::lock_guard tone(toneMutex_);
        tuning = tune_ != nullptr;
    }
    // On a direct band AM, NFM and CW work; the two blocks apply only on QO-100.
    const bool direct = txDirect();
    if (contains(kNoQo100TxModes, mode_) && !direct) {
        throw refused("In " + std::string(mode_ == "FM" ? "NFM" : mode_) +
                      " sendet der Pluto nicht auf QO-100: Der Schmalbandtransponder erlaubt höchstens 2,7 kHz "
                      "Bandbreite. Empfangen geht.");
    }
    if (contains(kNoPttModes, mode_) && !tuning && !direct) {
        throw refused("In CW sendet der Pluto auf QO-100 nicht: Es gibt dort keine CW-Tastung, und die PTT allein "
                      "wäre ein Dauerträger. Zum Abstimmen gibt es TX-Tune. Auf 2 m, 70 cm, 23 cm und 13 cm tastet "
                      "die PTT den Träger.");
    }
    if (freqHz_ != 0) {
        if (const std::string veto = beaconRangeVeto(double(txFrequencyHz())); !veto.empty()) {
            throw refused(veto);
        }
    }
    if (!txReason_.empty()) {
        throw refused("Der Sendezweig erreicht diese Frequenz nicht: " + txReason_);
    }
}

// -- CW hang time ----------------------------------------------------------------------

// CW on a direct band: key released, the PTT stays on for a while (semi break-in).
// Whoever sends with the PTT key would otherwise key the power amplifier's
// relay on every character. True if the hang time is running and the PTT drops by itself later.
bool PlutoRig::cwHangBegin() {
    std::uint64_t generation = 0;
    {
        std::lock_guard lock(mutex_);
        bool tuning = false;
        {
            std::lock_guard tone(toneMutex_);
            tuning = tune_ != nullptr;
        }
        if (!txchain_ || !txOn_ || tuning || txchain_->mode() != "CW") {
            return false;
        }
        {
            std::lock_guard stream(txStreamMutex_);
            txchain_->key(false);
        }
        cwHang_ = true;
        std::lock_guard hang(cwHangMutex_);
        generation = ++cwHangGeneration_;
    }
    cwHangWake_.notify_all();
    if (cwHangThread_.joinable()) {
        cwHangThread_.join(); // the previous one ends shortly: its generation is over
    }
    cwHangThread_ = std::thread([this, generation] {
        threads::nameCurrentThread("plutotrx-cw-hang");
        threads::setPriority(threads::Priority::Stream);
        {
            std::unique_lock lock(cwHangMutex_);
            if (cwHangWake_.wait_for(lock, std::chrono::duration<double>(kCwHangS),
                                     [&] { return cwHangGeneration_ != generation || stopping_; })) {
                return; // cancelled or new character
            }
        }
        {
            // Check under both locks: a new release increments the
            // generation under mutex_, and then this thread no longer applies.
            std::lock_guard lock(mutex_);
            std::lock_guard hang(cwHangMutex_);
            if (!cwHang_ || cwHangGeneration_ != generation) {
                return;
            }
            cwHang_ = false;
        }
        try {
            pttOff();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("CW-Haltezeit: ") + error.what());
        }
    });
    return true;
}

// A new character during the hang time: key again immediately. The PTT
// is still on, so there is no lead time to wait for.
bool PlutoRig::cwHangResume() {
    {
        std::lock_guard lock(mutex_);
        if (!cwHang_ || !txOn_ || !txchain_) {
            return false;
        }
        cwHang_ = false;
        {
            std::lock_guard hang(cwHangMutex_);
            ++cwHangGeneration_;
        }
        std::lock_guard stream(txStreamMutex_);
        txchain_->key(true);
    }
    cwHangWake_.notify_all();
    return true;
}

// -- Roger peep ----------------------------------------------------------------------

// True if the tone is running and the PTT drops by itself afterwards.
bool PlutoRig::rogerBegin() {
    std::shared_ptr<dsp::RogerTone> tone;
    {
        std::lock_guard lock(mutex_);
        {
            std::lock_guard t(toneMutex_);
            if (roger_) {
                return true; // already running
            }
            if (tx_.rogerPeep == "off" || !txOn_ || tune_ || !contains(kRogerModes, mode_) || !txchain_) {
                return false;
            }
            const bool cw = tx_.rogerPeep == "cw_id";
            tone = std::make_shared<dsp::RogerTone>(double(config_.integer("audio_rate_hz")), tx_.rogerPeep,
                                                    cw ? tx_.cwIdLevel : tx_.rogerLevel, tx_.cwIdText, tx_.cwIdWpm);
            if (tone->done()) {
                return false; // CW ID without a callsign
            }
            roger_ = tone;
        }
    }
    std::uint64_t generation = 0;
    {
        std::lock_guard lock(rogerMutex_);
        generation = ++rogerGeneration_;
    }
    if (rogerThread_.joinable()) {
        rogerThread_.join();
    }
    // The PTT drops only when the last sample is on air: first the tone has to be
    // pulled completely into the chain (behind the speech still waiting there), then
    // it still passes the Pluto's buffers. A fixed time from now cut the CW ID's
    // last character (21 Dec 2026).
    const double inFlight = txInFlightS();
    const double longest = tone->durationS() + kRogerPullReserveS;
    rogerThread_ = std::thread([this, generation, inFlight, longest, tone] {
        threads::nameCurrentThread("plutotrx-roger");
        {
            std::unique_lock lock(rogerMutex_);
            const auto cancelled = [&] { return rogerGeneration_ != generation || stopping_; };
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(longest);
            for (;;) {
                {
                    std::lock_guard t(toneMutex_);
                    if (tone->done() || roger_ != tone) {
                        break;
                    }
                }
                if (std::chrono::steady_clock::now() >= deadline) {
                    break;
                }
                if (rogerWake_.wait_for(lock, std::chrono::duration<double>(kRogerPollS), cancelled)) {
                    return; // cancelled
                }
            }
            if (rogerWake_.wait_for(lock, std::chrono::duration<double>(inFlight), cancelled)) {
                return; // cancelled
            }
        }
        {
            std::lock_guard t(toneMutex_);
            if (roger_ != tone) {
                return;
            }
        }
        try {
            pttOff();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Roger-Peep: ") + error.what());
        }
    });
    return true;
}

void PlutoRig::rogerCancel() {
    {
        std::lock_guard t(toneMutex_);
        roger_.reset();
    }
    {
        std::lock_guard lock(rogerMutex_);
        ++rogerGeneration_;
    }
    rogerWake_.notify_all();
}

// -- Settings ------------------------------------------------------------------------

// Discards output buffers and filter states; with `source` also the audio from
// outside. The key stays as it was.
void PlutoRig::flushTxChain(bool source) {
    if (!txchain_) {
        return;
    }
    {
        std::lock_guard stream(txStreamMutex_);
        const bool keyed = txchain_->keyed();
        txchain_->reset();
        if (keyed) {
            txchain_->key(true);
        }
    }
    if (source) {
        txFeed_.reset();
    }
}

// TBW, COMP, clipper, presence, highpass and sideband into the running chain;
// only what changes is rebuilt. In the data modes without COMP and presence.
void PlutoRig::txAudioApply() {
    if (!txchain_) {
        return;
    }
    const auto [low, high] = txPassbandNow();
    std::string tbw;
    int comp = 0;
    double clip = 0.0;
    bool envelope = true;
    double presence = 0.0;
    double highpass = 0.0;
    std::string side;
    {
        std::lock_guard lock(mutex_);
        tbw = tx_.tbw;
        const bool speech = !contains(kTxDataModes, mode_) && (mode_ == "USB" || mode_ == "LSB");
        const bool withComp = tx_.compressor && speech;
        presence = speech ? tx_.presence : 0.0;
        // In all data modes without highpass (DATA_TX_MEMO in PlutoTRX), also in RADE:
        // the modem tone goes out unchanged (V1 with 300 Hz: 0.966 instead of 0.989).
        highpass = contains(kTxDataModes, mode_) ? 0.0 : std::stod(tx_.highpass);
        comp = withComp ? int(tx_.compLevel) : 0;
        clip = withComp ? tx_.clip : 0.0;
        envelope = tx_.clipEnvelope;
        side = sidebandFor(mode_, txchain_->mode(), txDirect());
    }
    std::lock_guard stream(txStreamMutex_);
    dsp::TxAudioChain& audio = txchain_->audio();
    if (audio.bandwidth() != tbw) {
        txchain_->setBandwidth(tbw);
    }
    if (audio.passbandHz() != std::make_pair(low, high)) {
        txchain_->setPassband(low, high, tbw);
    }
    if (audio.compressor().level() != comp) {
        audio.setCompLevel(comp);
    }
    if (audio.clipDb() != clip) {
        audio.setClip(clip);
    }
    if (audio.clipOnEnvelope != envelope) {
        audio.clipOnEnvelope = envelope;
    }
    if (audio.presenceDb() != presence) {
        audio.setPresence(presence);
    }
    if (audio.highpassHz() != highpass) {
        audio.setHighpass(highpass);
    }
    if (txchain_->mode() != side) {
        txchain_->setMode(side);
    }
}

Value PlutoRig::txSettings() {
    std::lock_guard lock(mutex_);
    Value out = Value::map();
    out.set("rf_power", Value::number(tx_.rfPower));
    out.set("tx_rx_mute", Value::boolean(tx_.rxMute));
    out.set("tx_rx_mute_depth", Value::number(tx_.rxMuteDepth));
    // The measuring frame of the TX offset calibration runs on the tune path,
    // but it is not the tune aid: reported as off, so no signal button and no
    // countdown show the last chosen signal as on air.
    const bool measuring = txCalRunning_.load();
    // While a test signal listens it already counts as on: the second press aborts.
    out.set("tx_tune", Value::boolean((tx_.tune && !measuring) || tuneListening_));
    out.set("tx_tune_listening", Value::boolean(tuneListening_.load()));
    out.set("tx_tune_note", Value::string(tuneNote_));
    out.set("tx_tune_power", Value::number(tx_.tunePower));
    out.set("tx_tune_signal", Value::string(tx_.tuneSignal));
    out.set("tbw", Value::string(tx_.tbw));
    out.set("compressor", Value::boolean(tx_.compressor));
    out.set("comp_level", Value::number(tx_.compLevel));
    out.set("tx_clip", Value::number(tx_.clip));
    out.set("tx_clip_envelope", Value::boolean(tx_.clipEnvelope));
    out.set("tx_presence", Value::number(tx_.presence));
    out.set("tx_highpass", Value::string(tx_.highpass));
    out.set("roger_peep", Value::string(tx_.rogerPeep));
    out.set("roger_level", Value::number(tx_.rogerLevel));
    out.set("cw_id_level", Value::number(tx_.cwIdLevel));
    out.set("cw_id_text", Value::string(tx_.cwIdText));
    out.set("cw_id_wpm", Value::integer(tx_.cwIdWpm));
    out.set("tx_tune_left_s", Value::number(measuring ? 0.0 : std::nearbyint(tuneLeftS() * 10.0) / 10.0));
    // Only with TX2 (2r2t): the transmitter that applies to this band on the next keying.
    if (tx2_) {
        out.set("antenna", Value::integer(txAntennaFor(bandKey())));
    }
    out.set("antennas", Value::string(txAntennaText()));
    return out;
}

void PlutoRig::setTx(const std::string& key, const Value& value) {
    if (key == "antenna") {
        const double number = finiteNumber(value, "Antenne");
        if (number != 1.0 && number != 2.0) {
            throw refused("Antenne nur 1 (TX1) oder 2 (TX2), nicht " + numtext::general(number));
        }
        int before = 1;
        std::string band;
        {
            std::lock_guard lock(mutex_);
            if (number == 2.0 && open_ && !tx2_) {
                throw refused("TX2 gibt es nur im 2R2T-Modus (Einstellungen > TRX-Steuerung), wenn die Firmware "
                              "des Pluto auf 2r2t steht (fw_setenv mode 2r2t, dann Neustart) und Senden "
                              "freigegeben ist.");
            }
            band = bandKey();
            before = txAntennaFor(band);
            txAntenna_[band] = int(number);
        }
        try {
            applyTxAntenna();
        } catch (const std::exception& error) {
            {
                std::lock_guard lock(mutex_);
                txAntenna_[band] = before;
            }
            throw refused(std::string("Sender ließ sich nicht umschalten: ") + error.what());
        }
        return;
    }
    if (key == "rf_power" || key == "tx_rx_mute_depth" || key == "tx_tune_power") {
        const double number = std::clamp(finiteNumber(value, key), 0.0, 100.0);
        {
            std::lock_guard lock(mutex_);
            (key == "rf_power" ? tx_.rfPower : key == "tx_tune_power" ? tx_.tunePower : tx_.rxMuteDepth) = number;
            if (key == "tx_rx_mute_depth") {
                applyOutput();
            }
        }
        // Immediately, not only on the next key press.
        if (key != "tx_rx_mute_depth" && guard_) {
            guard_->refreshPower();
        }
        return;
    }
    if (key == "tx_rx_mute") {
        std::lock_guard lock(mutex_);
        tx_.rxMute = truthy(value);
        applyOutput();
        return;
    }
    if (key == "compressor" || key == "tx_clip_envelope") {
        {
            std::lock_guard lock(mutex_);
            (key == "compressor" ? tx_.compressor : tx_.clipEnvelope) = truthy(value);
        }
        txAudioApply();
        return;
    }
    if (key == "tx_presence") {
        const double db = finiteNumber(value, "Präsenz");
        {
            std::lock_guard lock(mutex_);
            tx_.presence = std::clamp(db, kPresenceMinDb, kPresenceMaxDb);
        }
        txAudioApply();
        return;
    }
    if (key == "tx_highpass") {
        const std::string step = textOf(value);
        if (!contains(kHighpassChoices, step)) {
            throw refused("Hochpass " + value.debugString() + " gibt es nicht (möglich: " + join(kHighpassChoices) +
                          " Hz)");
        }
        {
            std::lock_guard lock(mutex_);
            tx_.highpass = step;
        }
        txAudioApply();
        return;
    }
    if (key == "tx_clip") {
        const double db = finiteNumber(value, "Clipping");
        {
            std::lock_guard lock(mutex_);
            tx_.clip = std::clamp(db, 0.0, kClipMaxDb);
        }
        txAudioApply();
        return;
    }
    if (key == "comp_level") {
        const double level = finiteNumber(value, "COMP-Stufe");
        {
            std::lock_guard lock(mutex_);
            tx_.compLevel = std::clamp(double(dsp::pyRound(level)), 1.0, 10.0);
        }
        txAudioApply();
        return;
    }
    if (key == "tbw") {
        const std::string step = oneOf(value, kTbwChoices, "Sendebandbreite");
        const auto [low, high] = tbwEdges(step);
        {
            std::lock_guard lock(mutex_);
            tx_.tbw = step;
        }
        txAudioApply();
        if (high - low > dsp::kBandplanLimitHz) {
            log::warning(log::kRig, "Sendebandbreite " + step + " ist " + numtext::fixed(high - low, 0) +
                                        " Hz breit (" + numtext::fixed(low, 0) + " bis " + numtext::fixed(high, 0) +
                                        " Hz) - der Bandplan des QO-100-Schmalbandtransponders erlaubt höchstens " +
                                        numtext::fixed(dsp::kBandplanLimitHz, 0) + " Hz");
        }
        return;
    }
    if (key == "tx_tune_signal") {
        txCalRefuseWhileRunning("Ein anderes Tune-Signal");
        const std::string name = oneOf(value, dsp::tuneSignals(), "Abstimmhilfe");
        bool running = false;
        {
            std::lock_guard lock(mutex_);
            tx_.tuneSignal = name;
            std::lock_guard tone(toneMutex_);
            running = tune_ != nullptr;
            if (running) {
                tune_ = std::make_shared<dsp::TuneTone>(double(config_.integer("audio_rate_hz")), name);
            }
        }
        if (running) {
            flushTxChain(false); // otherwise a piece of the old signal would still come
        }
        return;
    }
    if (key == "tx_tune") {
        txCalRefuseWhileRunning("Tune");
        if (truthy(value)) {
            tuneListenStart();
        } else if (tuneListening_) {
            tuneListenAbort_ = true;
            tuneListening_ = false; // off at once; the thread ends within 250 ms
        } else {
            tuneOff();
        }
        return;
    }
    if (key == "roger_peep") {
        const std::string peep = oneOf(value, dsp::rogerPeeps(), "Roger-Peep");
        std::lock_guard lock(mutex_);
        tx_.rogerPeep = peep;
        return;
    }
    if (key == "roger_level") {
        const double db = finiteNumber(value, "Roger-Peep-Pegel");
        std::lock_guard lock(mutex_);
        tx_.rogerLevel = std::clamp(db, dsp::kRogerLevelMinDb, dsp::kRogerLevelMaxDb);
        return;
    }
    if (key == "cw_id_level") {
        const double db = finiteNumber(value, "CW-ID-Pegel");
        std::lock_guard lock(mutex_);
        tx_.cwIdLevel = std::clamp(db, dsp::kRogerLevelMinDb, dsp::kRogerLevelMaxDb);
        return;
    }
    if (key == "cw_id_text") {
        if (value.kind() != Value::Kind::String) {
            throw refused("CW-ID-Text: Text erwartet");
        }
        std::string text = value.asString();
        for (char& c : text) {
            c = char(std::toupper((unsigned char)c));
        }
        if (text.size() > dsp::kCwIdTextMax) {
            throw refused("CW-ID-Text: höchstens " + std::to_string(dsp::kCwIdTextMax) + " Zeichen");
        }
        std::lock_guard lock(mutex_);
        tx_.cwIdText = text;
        return;
    }
    if (key == "cw_id_wpm") {
        const double wpm = finiteNumber(value, "CW-ID-Tempo");
        std::lock_guard lock(mutex_);
        tx_.cwIdWpm = std::clamp(int(std::lround(wpm)), dsp::kCwIdWpmMin, dsp::kCwIdWpmMax);
        return;
    }
    throw refused("unbekannte Sendestellung: '" + key + "'");
}

std::pair<double, double> PlutoRig::tbwEdges(const std::string& tbw) const {
    const std::map<std::string, dsp::Passband> own = dsp::txAudioSettings(config_).passbands;
    const auto it = own.find(tbw);
    if (it != own.end()) {
        return it->second;
    }
    return dsp::txBandwidths().at(tbw);
}

std::string PlutoRig::txBandwidthNow() {
    std::lock_guard lock(mutex_);
    return tx_.tbw;
}

// In a data mode the TBW level does not apply; the full band plan width is transmitted.
std::pair<double, double> PlutoRig::txPassbandNow() {
    {
        std::lock_guard lock(mutex_);
        if (contains(kTxDataModes, mode_)) {
            return kDataPassbandHz;
        }
    }
    return tbwEdges(txBandwidthNow());
}

// Percent on the slider -> dBm, linear in dB; the slider can only go down.
double PlutoRig::txPowerDbmNow() {
    double percent = 100.0;
    {
        std::lock_guard lock(mutex_);
        bool tuning = false;
        {
            std::lock_guard tone(toneMutex_);
            tuning = tune_ != nullptr;
        }
        percent = tuning ? tx_.tunePower : tx_.rfPower;
    }
    const double top = config_.clampedTxPowerDbm();
    const double bottom = txPowerFloorDbm();
    return bottom + (top - bottom) * std::clamp(percent, 0.0, 100.0) / 100.0;
}

// Simplex tail: what is still in the Pluto for transmission after release
// (kernel buffers and two in progress, as at the RADE end of over), plus the
// receive blocks already captured but not yet computed
// (the library's kernel buffers, 4, and one in the queue), and 50 ms margin.
double PlutoRig::simplexTailS() const {
    constexpr int kRxBuffersInFlight = 5;
    constexpr std::int64_t kRxBufferSamples = 65'536;
    constexpr double kMarginS = 0.05;
    double tail = kMarginS;
    if (rateHz_ > 0.0) {
        tail += kRxBuffersInFlight * double(kRxBufferSamples) / rateHz_;
    }
    if (txPlan_ && txPlan_->sampleRateHz > 0) {
        tail += double(txPlan_->kernelBuffers + 2) * double(txPlan_->bufferSamples) / txPlan_->sampleRateHz;
    }
    return tail;
}

bool PlutoRig::simplexHolding() const {
    return std::chrono::steady_clock::now() < simplexHoldUntil_;
}

// 0 % on the slider: just above the PTT threshold, at most the maximum power.
double PlutoRig::txPowerFloorDbm() const {
    return std::min(config_.number("ptt_off_dbm") + kPttMarginDb, config_.clampedTxPowerDbm());
}

// Peak after the limiter and ALC reduction since the last query;
// when not keyed zero (then zeros go out) and the peak value cleared.
Value PlutoRig::txMeter() {
    Value out = Value::map();
    if (!txchain_) {
        return out;
    }
    std::pair<double, double> meter;
    {
        std::lock_guard stream(txStreamMutex_);
        meter = txchain_->readMeter();
    }
    if (!txOn_) {
        meter = {0.0, 0.0};
    }
    out.set("peak", Value::number(meter.first));
    out.set("alc_db", Value::number(meter.second));
    out.set("drive_dbfs", Value::number(config_.number("tx_drive_dbfs")));
    out.set("power_dbm", Value::number(txPowerDbmNow()));
    out.set("power_max_dbm", Value::number(config_.clampedTxPowerDbm()));
    // Lower end of the percent scale (0 %), so that the UI can show dBm.
    out.set("power_min_dbm", Value::number(txPowerFloorDbm()));
    return out;
}

// -- Tune aid ------------------------------------------------------------------------

// Tone first, then the PTT: the guard asks for the power when keying,
// and that depends on whether the tune aid is running.
void PlutoRig::tuneOn(std::shared_ptr<dsp::TuneTone> source) {
    {
        std::lock_guard lock(mutex_);
        std::lock_guard tone(toneMutex_);
        tune_ = source ? std::move(source)
                       : std::make_shared<dsp::TuneTone>(double(config_.integer("audio_rate_hz")), tx_.tuneSignal);
        tx_.tune = true;
    }
    try {
        setPtt(true);
    } catch (...) {
        std::lock_guard lock(mutex_);
        std::lock_guard tone(toneMutex_);
        tune_.reset();
        tx_.tune = false;
        throw;
    }
}

void PlutoRig::tuneOff() {
    {
        std::lock_guard lock(mutex_);
        std::lock_guard tone(toneMutex_);
        tune_.reset();
        tx_.tune = false;
    }
    setPtt(false);
}

void PlutoRig::tuneYield() {
    if (tuneListening_) {
        tuneListenAbort_ = true;
        tuneListening_ = false;
        log::info(log::kRig, "Tune: Hören abgebrochen, die PTT übernimmt");
    }
    bool running = false;
    {
        std::lock_guard lock(mutex_);
        running = tx_.tune;
    }
    if (running) {
        tuneOff(); // drops the PTT; it keys again at once with the power for speech
        log::info(log::kRig, "Tune beendet, die PTT übernimmt");
    }
}

// Like QTOC: before a test signal goes out, StyXmtr listens 2 s on the channel
// it would occupy (the mode's width around the transmit frequency, 250 Hz of
// air either side) and keys only if no 500 Hz piece stands 2 dB above the
// noise. Already transmitting or already tuning: no listening, the channel is ours.
void PlutoRig::tuneListenStart() {
    if (tuneListening_) {
        return;
    }
    bool direct = false;
    {
        std::lock_guard lock(mutex_);
        tuneNote_.clear();
        direct = tx_.tune || pttWanted_ || txOn_;
    }
    if (direct) {
        tuneOn();
        return;
    }
    const double hz = double(txFrequencyHz());
    std::string mode;
    {
        std::lock_guard lock(mutex_);
        mode = mode_;
    }
    const auto [below, above] = bands::occupiedHz(mode);
    const double centre = hz + (below + above) / 2.0;
    const double width = (above - below) + 500.0;
    if (tuneListenThread_.joinable()) {
        tuneListenThread_.join(); // the previous one has ended
    }
    tuneListenAbort_ = false;
    tuneListening_ = true;
    tuneListenThread_ = std::thread([this, centre, width] { tuneListenRun(centre, width); });
}

void PlutoRig::tuneListenRun(double centreHz, double widthHz) {
    threads::nameCurrentThread("plutotrx-tunehoert");
    const txcal::Settings settings;
    std::vector<txcal::Snapshot> heard;
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
    while (elapsed() < settings.listenS) {
        if (tuneListenAbort_ || stopping_) {
            return; // whoever aborted already reports it as off
        }
        if (auto raw = bandSnapshotRaw(centreHz, widthHz, widthHz + 20'000.0)) {
            heard.push_back(txcal::Snapshot{std::move(raw->first), raw->second});
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    double bin = 1.0;
    {
        std::lock_guard lock(mutex_);
        std::lock_guard chain(chainMutex_);
        bin = spectrum_ ? spectrum_->binHz() : 1.0;
    }
    const std::optional<double> excess = txcal::subbandExcessDb(heard, bin);
    std::optional<std::string> refusal = txcal::listenVerdict({excess}, settings.listenThresholdDb);
    if (!refusal && !tuneListenAbort_ && !stopping_) {
        try {
            tuneOn();
            if (tuneListenAbort_) {
                tuneOff(); // the second press came just while keying
            }
        } catch (const std::exception& error) {
            refusal = error.what();
        }
    }
    if (refusal) {
        log::info(log::kRig, "Testsignal nicht gesendet: " + *refusal);
        std::lock_guard lock(mutex_);
        tuneNote_ = *refusal;
    }
    tuneListening_ = false;
}

void PlutoRig::tuneListenJoin() {
    tuneListenAbort_ = true;
    tuneListening_ = false;
    if (tuneListenThread_.joinable() && tuneListenThread_.get_id() != std::this_thread::get_id()) {
        tuneListenThread_.join();
    }
}

double PlutoRig::tuneLeftS() {
    std::lock_guard tone(toneMutex_);
    return tune_ ? std::max(0.0, kTuneMaxS - tune_->elapsedS()) : 0.0;
}

void PlutoRig::tuneCheck() {
    bool due = false;
    {
        std::lock_guard tone(toneMutex_);
        due = tune_ && tune_->elapsedS() >= kTuneMaxS;
    }
    if (due) {
        log::info(log::kRig, "Abstimmhilfe nach " + numtext::fixed(kTuneMaxS, 0) + " s selbsttätig abgeschaltet");
        tuneOff();
    }
}

} // namespace styxmtr::rig
