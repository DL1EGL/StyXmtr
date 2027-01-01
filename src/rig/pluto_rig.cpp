#include "core/numtext.h"
#include "rig/pluto_rig.h"
#include "rig/pluto_rig_util.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>

#include "core/qo100.h"
#include "device/airspyhf_backend.h"
#include "device/rtl_backend.h"
#include "device/relay_hub.h"
#include "device/relay_switch.h"
#include "device/startup.h"
#include "dsp/channel.h"
#include "dsp/detail.h"
#include "dsp/modulator.h"
#include "dsp/resample.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

const std::vector<std::string> kMethods = {
    "beacon_pin_offset",
    "beacon_status",
    "beacon_text",
    "close",
    "device_health",
    "level_vs_beacon_db",
    "band_info",
    "band_snapshot",
    "multimedia_beacon",
    "open",
    "pin_beacon",
    "pin_beacon_offset",
    "rade_status",
    "set_rade_catch",
    "read_beacon_view",
    "read_detail_view",
    "read_state",
    "read_sweep",
    "rx_settings",
    "s_meter",
    "scope_settings",
    "set_frequency",
    "set_ptt",
    "cw_key",
    "ptt_switch_test",
    "ptt_relay_ports",
    "ptt_relay_gpo",
    "set_rig_mode",
    "set_rx",
    "set_scope",
    "set_tx",
    "set_tx_offset",
    "tx_calibrate_start",
    "tx_calibrate_status",
    "tx_calibrate_abort",
    "qtoc_decode_set",
    "qtoc_decode_status",
    "set_beacon_correction",
    "set_ptt_timer",
    "set_tx_scope_interval",
    "snr_db",
    "stream_status",
    "submit_tx_audio",
    "tuning_range_hz",
    "tx_bandwidth_now",
    "tx_frequency_hz",
    "tx_meter",
    "tx_passband_now",
    "tx_power_dbm_now",
    "tx_settings",
    "unpin_beacon",
    "set_vfo",
    "set_vfo_frequency",
    "vfo_settings",
    "auto_rit_set",
    "auto_rit_status",
    "auto_vfo_cancel",
    "auto_vfo_start",
    "auto_vfo_status",
    "read_audio",
    "start_iq_recording",
    "stop_iq_recording",
    "iq_record_start",
    "iq_record_stop",
    "iq_play_start",
    "iq_play_stop",
    "iq_status",
    "aux_open",
    "aux_close",
    "aux_status",
    "aux_detail",
    "aux_read_audio",
    "iq_stream_open",
    "iq_stream_tune",
    "iq_stream_read",
    "iq_stream_close",
};
const std::vector<std::string> kAttrs = {"allow_tx", "beacon_downlink_hz", "beacon_locked",   "beacon_offset_hz",
                                         "describe", "level_dbfs",         "simplex",         "tx_audio_pending"};
// What the chain can compute here.
const std::vector<std::string> kModes = {"USB",    "LSB", "CW", "CW-R", "USB-D", "LSB-D", "CW-D",
                                         "CW-R-D", "AM",  "FM", "RADE", "RADE2", "WFM"};
const std::vector<std::string> kDataModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D", "RADE", "RADE2"};

using numtext::mhz;

constexpr std::size_t kRawBlocks = 8;   // ROH_BLOECKE
constexpr int kAudioRateHz = 48'000;    // AUDIO_RATE_HZ
constexpr int kHandoverRateHz = 16'000; // HANDOVER_RATE_HZ
constexpr double kAudioSeconds = 2.0;
constexpr double kAfGainMax = dsp::kAfGainMax;
// AF in the data modes at most 100 % (PlutoTRX DATA_AF_GAIN_MAX, 4 Nov 2026): above
// it the limiter behind the volume works, and it is not linear, it mixed the data
// signals in the passband. Not for RADE and RADE2 (requested by the author, 13 Dec
// 2026): there the voice decoder runs before volume and limiter, the limiter gets
// decoded speech as in SSB, so up to 200 % as there.
constexpr double kDataAfGainMax = 100.0;
constexpr double kDspGainMinDb = -20.0; // a signal near full scale needs less than none
constexpr double kDspGainMaxDb = 60.0;  // like agc_max_gain_db
const std::vector<std::string> kAfCappedModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D"};
constexpr double kSquelchMaxDb = 30.0;
constexpr int kScopeBaseNfft = 8192;
// The rate whose passes the speeds count in samples; other rates scale them.
constexpr double kScopeReferenceRateHz = 768'000.0;
constexpr double kScopeRefMin = -20.0;
constexpr double kScopeRefMax = 40.0; // up to +40 as in the detail view
constexpr double kScopeRangeMin = 20.0;
constexpr double kScopeRangeMax = 90.0;

const std::map<std::string, std::map<std::string, std::string>> kFilterSlots = {
    {"ssb", {{"fil0", "ssb_weit"}, {"fil1", "ssb_breit"}, {"fil2", "ssb_standard"}, {"fil3", "ssb_eng"}}},
    {"cw", {{"fil0", "cw_500"}, {"fil1", "cw_500"}, {"fil2", "cw_250"}, {"fil3", "cw_100"}}},
    {"am", {{"fil0", "am_breit"}, {"fil1", "am_breit"}, {"fil2", "am_standard"}, {"fil3", "am_eng"}}},
    {"fm", {{"fil0", "fm_breit"}, {"fil1", "fm_breit"}, {"fil2", "fm_standard"}, {"fil3", "fm_eng"}}},
};
const std::vector<std::string> kFilterKeys = {"fil0", "fil1", "fil2", "fil3"};
const std::vector<std::pair<std::string, std::string>> kGainModes = {
    {"off", "manual"}, {"slow", "slow_attack"}, {"fast", "fast_attack"}};
const std::vector<std::string> kNrModes = {"off", "omlsa"};

const std::map<std::string, int> kScopeSpeeds = {{"fast", 4}, {"mid", 8}, {"slow", 16}};
// "vfine" for the center mode with a small span: at 768 kS/s 11.7 Hz per
// point, on the Pi 5 with Pluto the DSP thread used 27 % of a core (fine 18 %), measured
// before the hop grew to a quarter of the FFT (applyClock, 18 Dec 2026). 131072 points
// cost 61 % and caused losses, so they are not offered.
const std::map<std::string, int> kScopeResolutions = {
    {"coarse", 8192}, {"mid", 16384}, {"fine", 32768}, {"vfine", 65536}};
// ±2.5 kHz (instead of the zoom in layout 3).
const std::map<std::string, double> kScopeSpans = {{"s2_5", 2500.0},
                                                   {"s5", 5000.0},
                                                   {"s10", 10000.0},
                                                   {"s25", 25000.0},
                                                   {"s50", 50000.0},
                                                   {"s100", 100000.0},
                                                   {"s250", 250000.0},
                                                   // Almost the whole window (±0.4 x 1.344 MS/s = ±537.6 kHz).
                                                   {"s500", 500000.0},
                                                   // For 2.304 and 3.072 MS/s (±921.6 / ±1228.8 kHz).
                                                   {"s750", 750000.0},
                                                   {"s1000", 1000000.0}};
// Spans ordered by width; only what fits into the window is offered.
const std::vector<std::string> kScopeSpanOrder = {"s2_5", "s5",   "s10",  "s25",  "s50",
                                                  "s100", "s250", "s500", "s750", "s1000"};
const std::vector<std::string> kScopeModes = {"center", "fixed"};
// Zoom in the large band scope: only in
// FIX, independent of the VFO. From 2x on the spectrum is computed with a zoom FFT.
const std::map<std::string, int> kScopeZooms = {{"1x", 1}, {"2x", 2}, {"4x", 4}, {"8x", 8}, {"16x", 16}};
const std::vector<std::string> kScopeZoomOrder = {"1x", "2x", "4x", "8x", "16x"};
// The section never gets narrower than the smallest span (±2.5 kHz).
constexpr double kScopeZoomMinHz = 5000.0;
const std::vector<std::string> kScopeWindows = {"hann", "blackman_harris", "youssef_touil", "kaiser_bessel"};
const std::vector<std::string> kScopePeaks = {"off", "3", "5", "7"};
const std::vector<std::string> kSquelchModes = {"level", "voice"};

using dsp::volumeFactor;

std::optional<double> squelchThresholdDb(double percent) {
    const double share = std::clamp(percent, 0.0, 100.0);
    if (share <= 0.0) {
        return std::nullopt;
    }
    return share / 100.0 * kSquelchMaxDb;
}

void putSample(std::string& pcm, std::size_t i, double value) {
    const auto sample = static_cast<std::int16_t>(std::clamp(value, -1.0, 1.0) * 32767.0); // astype: truncate
    pcm[2 * i] = static_cast<char>(sample & 0xFF);
    pcm[2 * i + 1] = static_cast<char>((sample >> 8) & 0xFF);
}

std::unique_ptr<device::Backend> iioFactory(const core::Config& config) {
    return device::openBackend(config.uri(), 5.0, config.text("libiio_dir"));
}

// Audio into the hand-over, like PlutoAudio: the chain's 48 kHz converted by an integer factor to
// the rate of audio_open, with anti-aliasing filter at 40 % of the target rate.
// `close` only gives back what this object took; the rig stays open.
class PlutoAudio : public Audio {
    // Check first, then create the buffer: a rejected reader must not leave one behind.
    static int checkedQueue(PlutoRig& rig, int rateHz, bool withoutVolume) {
        if (rateHz <= 0 || kAudioRateHz % rateHz != 0) {
            return 0; // the refusal follows right away in the constructor
        }
        return rig.openAudioQueue(withoutVolume);
    }

public:
    PlutoAudio(std::shared_ptr<PlutoRig> rig, int rateHz, bool withoutVolume)
        : rig_(std::move(rig)), queue_(checkedQueue(*rig_, rateHz, withoutVolume)) {
        if (rateHz <= 0) {
            throw valueError("die Übergaberate muss grösser als 0 sein");
        }
        if (kAudioRateHz % rateHz != 0) {
            throw valueError(std::to_string(kAudioRateHz) + " Hz lassen sich nicht ganzzahlig auf " +
                             std::to_string(rateHz) +
                             " Hz bringen, und eine gebrochene Stufe gehört nicht in die Übergabe");
        }
        if (kAudioRateHz / rateHz > 1) {
            decimator_ = std::make_unique<dsp::Decimator>(double(kAudioRateHz), double(rateHz), rateHz * 0.4);
        }
    }

    std::string readRx(double timeoutS) override {
        std::string pcm = rig_->readAudio(timeoutS, queue_);
        if (pcm.empty() || !decimator_) {
            return pcm;
        }
        const std::size_t n = pcm.size() / 2;
        dsp::CVec values(n);
        for (std::size_t i = 0; i < n; ++i) {
            const auto lo = static_cast<unsigned char>(pcm[2 * i]);
            const auto hi = static_cast<unsigned char>(pcm[2 * i + 1]);
            const auto sample = static_cast<std::int16_t>(static_cast<std::uint16_t>(lo | (hi << 8U)));
            values[i] = dsp::cf(static_cast<float>(sample) / 32768.0f, 0.0f);
        }
        std::lock_guard lock(mutex_);
        const dsp::CVec out = (*decimator_)(values);
        std::string result(out.size() * 2, '\0');
        for (std::size_t i = 0; i < out.size(); ++i) {
            putSample(result, i, double(out[i].real()));
        }
        return result;
    }

    std::int64_t writeTx(const std::string& pcm, int rateHz) override {
        // Audio is always accepted, even when not keyed (submit_tx_audio).
        return rig_->submitTxAudio(pcm, rateHz);
    }

    void close() override {
        std::lock_guard lock(mutex_);
        if (decimator_) {
            decimator_->reset();
        }
    }

    int txRate() const override { return kHandoverRateHz; }

    ~PlutoAudio() override {
        if (queue_ != 0) {
            rig_->closeAudioQueue(queue_);
        }
    }

private:
    std::shared_ptr<PlutoRig> rig_;
    const int queue_;
    std::mutex mutex_;
    std::unique_ptr<dsp::Decimator> decimator_;
};

// "qo100:1,2m:2" -> {qo100: 1, 2m: 2}; only 1 and 2 count.
std::map<std::string, int> parseAntennas(const std::string& text) {
    std::map<std::string, int> out;
    std::size_t at = 0;
    while (at <= text.size()) {
        std::size_t end = text.find(',', at);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string item = text.substr(at, end - at);
        const std::size_t colon = item.find(':');
        if (colon != std::string::npos && colon > 0) {
            const std::string port = item.substr(colon + 1);
            if (port == "1" || port == "2") {
                out[item.substr(0, colon)] = port == "1" ? 1 : 2;
            }
        }
        at = end + 1;
    }
    return out;
}

} // namespace

PlutoRig::PlutoRig(core::Config config, bool allowTx, SweepSink onSweep, BackendFactory factory,
                   RelayFactory relays)
    : config_(std::move(config)), allowTx_(allowTx), onSweep_(std::move(onSweep)),
      factory_(factory ? std::move(factory) : BackendFactory(iioFactory)),
      relayFactory_(relays ? std::move(relays) : RelayFactory(device::relaySwitchFor)), ownRelays_(!relays),
      aux_(std::make_unique<AuxReceivers>(config_)) {
    rx_.rfGain = config_.number("rx_gain_db");
    // "qo100:1,2m:2": antenna per band; unknown and broken entries do not count.
    rxAntenna_ = parseAntennas(config_.text("rx_antenna"));
    txAntenna_ = parseAntennas(config_.text("tx_antenna"));
    beaconCorrection_ = config_.flag("beacon_correction");
    radeCatch_ = config_.flag("rade_catch");
    levelGainDb_ = rx_.rfGain;
    initTxSettings();
    const std::string mode = config_.text("rx_gain_mode");
    for (const auto& [key, art] : kGainModes) {
        if (art == mode) {
            rx_.agc = key;
            break;
        }
    }
}

PlutoRig::~PlutoRig() {
    // A destructor must not throw, otherwise the program ends here.
    try {
        close();
    } catch (const std::exception& error) {
        log::error(log::kRig, std::string("Schliessen beim Abbau: ") + error.what());
    }
    tuneListenJoin(); // also when close() had nothing to do
}

Names PlutoRig::names() const {
    return {kMethods, kAttrs};
}

// -- Open and close ----------------------------------------------------------

void PlutoRig::open() {
    threads::fineTimer(); // CW edges, TX pacing and key clock need 1 ms waits
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    if (open_) {
        return;
    }
    pendingTuneHz_.reset();
    pendingEdges_.reset();
    pendingZoom_.reset();
    pendingChainBeaconOffset_.reset();
    pendingViewBeaconOffset_.reset();
    detailCache_.clear();
    sMeterCache_.clear();
    snrCache_.reset();
    levelCache_ = -300.0;
    try {
        backend_ = factory_(config_);
        const device::StartupReport report = device::bringUp(*backend_, config_);
        for (const device::ItemResult& item : report.results) {
            if (item.changed()) {
                log::warning(log::kRig, "Ausgangszustand: " + item.where + " stand auf '" + item.found.value_or("") +
                                            "', jetzt '" + item.wanted + "'");
            }
        }
        {
            // Only now: bringUp briefly opens the same port to bring the relays to rest.
            std::shared_ptr<device::PttSwitch> relay = makeRelay();
            std::lock_guard guard(guardMutex_);
            relay_ = std::move(relay);
        }
        // Before rate and LOs: the driver derives both from the reference clock.
        log::info(log::kRig, device::applyClockCorrection(*backend_, config_));
        // Ask first, then build: the device snaps to its own steps.
        const double wanted = config_.number("rx_sample_rate_hz");
        try {
            rateHz_ = backend_->negotiateRate(wanted);
        } catch (const device::DeviceError& error) {
            log::info(log::kRig,
                      std::string("Rate nicht aushandelbar (") + error.what() + ") - es gilt die eingetragene");
            rateHz_ = wanted;
        }
        if (std::abs(rateHz_ - wanted) > 1.0) {
            log::warning(log::kRig, "RX-Rate: " + device::fixed(wanted, 0) + " Hz gewuenscht, " +
                                        device::fixed(rateHz_, 0) +
                                        " Hz eingerastet - die Kette rechnet mit der eingerasteten");
        }
        // The LO position for QO-100 stays remembered, even if a direct band
        // applies right away: beacon and beacon view always compute with it.
        rxLoHz_ = config_.effectiveRxLoHz(0.0, rateHz_);
        if (freqHz_ == 0) {
            freqHz_ = static_cast<std::int64_t>(qo100::beaconMiddle().downlinkHz + 50'000.0);
            // A plain receiver may not reach that behind the LNB: then where its range begins.
            if (!backend_->isPluto() && !atDeviceReached(qo100::downlinkToIf(double(freqHz_), qo100LnbHz(), 0.0))) {
                freqHz_ = std::llround(bands::reachOf(config_.uri()).startHz(config_.number("rx_range_low_hz")));
            }
        }
        setDirect(receiveBandOf(double(freqHz_)));
        double lo = direct_ ? bands::planLo(double(freqHz_), *direct_, rateHz_) : rxLoHz_;
        if (direct_ && !backend_->isPluto()) {
            lo = rxTarget(double(freqHz_)).second.front();
        }
        device::StreamPlan rx;
        rx.sampleRateHz = rateHz_;
        rx.loHz = lo;
        rx.bandwidthHz = std::min(rateHz_ * 0.9, 20e6);
        rx.bufferSamples = 65'536;
        rx.gainMode = config_.text("rx_gain_mode");
        rx.gainDb = config_.number("rx_gain_db");
        // 2R2T mode (Settings > Radio): only when it is on
        // is there an antenna selection. Off means RX1 and TX1, regardless of what is stored per band.
        const bool dual = config_.flag("mode_2r2t");
        rx2_ = dual && backend_->hasRx2();
        rxAntennaNow_ = rx2_ ? rxAntennaFor(bandKey()) : 1;
        rx.rxPort = rxAntennaNow_ - 1;
        if (dual && !rx2_ && rxAntennaFor(bandKey()) == 2) {
            log::warning(log::kRig,
                         "Für " + bandKey() +
                             " ist RX2 gewählt, der Pluto hat aber keinen (Firmware nicht 2r2t) - Empfang über RX1");
        }

        // The chain begins on QO-100 and only computes there with the LO that belongs to it.
        chain_ = std::make_unique<dsp::RxChain>(rateHz_, rxLoHz_, config_, mode_);
        chain_->retarget(lo, rxLnbHz()); // on a direct band without LNB
        // The calibrated noise reference of the S/N follows the gain set now
        // (slider, or what deviceHealth() reads from the Pluto's AGC).
        chain_->setGainSource([this] { return levelGainDb_.load(); });
        chainLoHz_ = lo;
        spectrum_ = std::make_unique<dsp::Spectrum>(rateHz_, lo, rxLnbHz());
        sweep_.reset();
        buildAutotune();
        ritApply();
        scope_.moving = false; // a drag that was cut off does not outlive the connection
        applyScopeAll();
        applyFilter();
        applyOutput();
        applyNr();
        applyNotch();
        applyDspGain();
        applyFmDeviation();
        buildBeacon();

        device::StreamPlan tx;
        if (allowTx_) {
            buildTx(tx);
            if (!txchain_) {
                // The chain cannot handle the rate: guard and zeros anyway.
                replaceGuard(newGuard());
                guard_->mute();
                txBlock_ = config_.integer("tx_block_samples");
                tx.sampleRateHz = rateHz_;
                tx.loHz = config_.effectiveTxLoHz(qo100::downlinkToUplink(double(freqHz_)));
                tx.bandwidthHz = rateHz_;
                tx.bufferSamples = txBlock_;
                tx.kernelBuffers = kernelBuffersFor(config_.number("tx_buffer_ms"), double(txBlock_) / rateHz_);
                txPlan_ = tx;
            }
            txLoHz_ = tx.loHz;
            // Antenna selection for transmitting: before the TX stream, still without PTT thread.
            tx2_ = dual && guard_ != nullptr && backend_->hasTx2();
            if (tx2_ && txAntennaFor(bandKey()) == 2) {
                guard_->switchPort(1);
            } else if (dual && !tx2_ && txAntennaFor(bandKey()) == 2) {
                log::warning(log::kRig,
                             "Für " + bandKey() +
                                 " ist TX2 gewählt, der Pluto hat aber keinen (Firmware nicht 2r2t) - Senden über TX1");
            }
            tx.txPort = backend_->txPort();
            if (txPlan_) {
                txPlan_->txPort = tx.txPort;
            }
        }
        backend_->startRx(rx);
        if (allowTx_) {
            // Only here, before the threads run: the slot check reads RX itself.
            device::StreamPlan first = tx;
            first.checkTxSlot = true;
            backend_->startTx(first);
        }
    } catch (const std::exception& error) {
        replaceGuard(nullptr);
        closeRelay();
        txchain_.reset();
        txPlan_.reset();
        chain_.reset();
        autotuneRing_.reset();
        spectrum_.reset();
        detachMultimedia();
        tracker_.reset();
        beaconView_.reset();
        const std::string deviceLabel = device::isRtlUri(config_.uri())        ? "RTL-SDR"
                                        : device::isAirspyHfUri(config_.uri()) ? "Airspy HF+"
                                                                               : "Pluto";
        if (backend_) {
            backend_->close();
            backend_.reset();
        }
        if (dynamic_cast<const device::DeviceError*>(&error) != nullptr) {
            throw rigError(deviceLabel + " nicht betriebsbereit: " + error.what());
        }
        if (dynamic_cast<const device::SafetyError*>(&error) != nullptr) {
            throw refused(error.what());
        }
        throw;
    }
    describe_ = (backend_->isPluto() ? "ADALM-Pluto " + config_.redactedUri() : backend_->describe()) + ", " +
                bandKey() + " (C++)";
    levelGainDb_ = manualGainDb();
    stopping_ = false;
    failure_.clear();
    {
        std::lock_guard rawLock(rawMutex_);
        raw_.clear();
        rawLost_ = 0;
    }
    {
        std::lock_guard audioLock(audioMutex_);
        for (auto& [id, queue] : audioQueues_) {
            queue = {};
        }
        audioLost_ = 0;
    }
    rxThread_ = std::thread([this] { rxLoop(); });
    dspThread_ = std::thread([this] { dspLoop(); });
    aux_->start();
    iqStreams_.start();
    beaconThread_ = std::thread([this] { beaconLoop(); });
    txOn_ = false;
    txMuted_ = false;
    txFeed_.reset();
    radeApply();
    if (allowTx_) {
        txThread_ = std::thread([this] { txLoop(); });
        underflowThread_ = std::thread([this] { underflowLoop(); });
        pttThread_ = std::thread([this] { pttLoop(); });
        cwSessionThread_ = std::thread([this] { cwSessionLoop(); });
    }
    open_ = true;
    if (const auto relay = currentRelay()) {
        relay->setConnected(true);
    }
    log::info(log::kRig, "Rig offen: " + describe_);
}

void PlutoRig::check() {
    std::lock_guard lock(mutex_);
    if (!failure_.empty()) {
        throw rigError("Empfang abgebrochen: " + failure_);
    }
    if (!open_) {
        throw rigError("Rig ist nicht offen");
    }
}

void PlutoRig::close() {
    {
        std::lock_guard lock(mutex_);
        if (!open_ && !backend_) {
            return;
        }
        open_ = false;
        stopping_ = true;
    }
    txCalibrateJoin(); // before anything else: the calibration releases the transmitter
    tuneListenJoin();
    qtocDecodeJoin();
    stopAutotune();
    stopIqRecording();
    iqRecordStop();
    {
        std::lock_guard recording(iqMutex_);
        player_.reset();
    }
    {
        std::lock_guard lock(mutex_);
        playback_.reset();
    }
    if (guard_) {
        try {
            guard_->mute(); // mute first, then everything else
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Stummschalten beim Schliessen: ") + error.what());
        }
    }
    if (const auto relay = currentRelay()) {
        relay->setConnected(false); // after the transmitter is silent
    }
    if (backend_) {
        backend_->stopRx(); // wakes the reader thread
        backend_->stopTx();
    }
    rawReady_.notify_all();
    audioReady_.notify_all();
    pttWake_.notify_all();
    rogerWake_.notify_all();
    radeWake_.notify_all();
    cwHangWake_.notify_all();
    cwSessionWake_.notify_all();
    for (std::thread* worker : {&rxThread_, &dspThread_, &beaconThread_, &txThread_, &underflowThread_, &pttThread_,
                                &rogerThread_,
                                &radeEndThread_, &cwHangThread_, &cwSessionThread_}) {
        if (worker->joinable()) {
            worker->join();
        }
    }
    aux_->stop(); // after the processing thread: nothing feeds it any more
    iqStreams_.stop();
    std::lock_guard lock(mutex_);
    replaceGuard(nullptr);
    closeRelay();
    if (backend_) {
        backend_->close();
        backend_.reset();
    }
    txOn_ = false;
    txMuted_ = false;
    {
        std::lock_guard tone(toneMutex_);
        tune_.reset();
        roger_.reset();
    }
    tx_.tune = false;
    {
        std::lock_guard ptt(pttMutex_);
        pttWanted_ = false;
    }
    {
        std::lock_guard stream(txStreamMutex_);
        txchain_.reset();
    }
    txPlan_.reset();
    std::lock_guard chainLock(chainMutex_);
    radeClose();
    chain_.reset();
    autotuneRing_.reset(); // after the chain: it depends on it
    spectrum_.reset();
    sweep_.reset();
    detachMultimedia();
    tracker_.reset();
    beaconView_.reset();
    beaconSweep_.reset();
    {
        std::lock_guard rawLock(rawMutex_);
        raw_.clear();
    }
    {
        std::lock_guard audioLock(audioMutex_);
        for (auto& [id, queue] : audioQueues_) {
            queue = {};
        }
    }
    log::info(log::kRig, "Rig geschlossen");
}

// -- Threads -----------------------------------------------------------------

void PlutoRig::rxLoop() {
    threads::nameCurrentThread("plutotrx-rx");
    threads::setPriority(threads::Priority::Stream);
    while (!stopping_) {
        device::Samples block;
        try {
            block = backend_->readRx();
        } catch (const device::DeviceError& error) {
            if (!stopping_) {
                log::error(log::kRig, std::string("Lesefaden beendet: ") + error.what());
                {
                    std::lock_guard lock(mutex_);
                    failure_ = error.what();
                }
                if (const auto relay = currentRelay()) {
                    relay->setConnected(false); // the Pluto is gone
                }
            }
            return;
        }
        {
            std::lock_guard lock(rawMutex_);
            if (raw_.size() >= kRawBlocks) {
                raw_.pop_front(); // the oldest one drops, like deque(maxlen)
                ++rawLost_;
            }
            raw_.push_back(std::move(block));
        }
        rawReady_.notify_one();
    }
}

void PlutoRig::dspLoop() {
    threads::nameCurrentThread("plutotrx-dsp");
    threads::setPriority(threads::Priority::Processing);
    while (!stopping_) {
        device::Samples block;
        {
            std::unique_lock lock(rawMutex_);
            rawReady_.wait_for(lock, std::chrono::milliseconds(100), [this] { return !raw_.empty() || stopping_; });
            if (raw_.empty()) {
                continue;
            }
            block = std::move(raw_.front());
            raw_.pop_front();
        }
        try {
            process(block);
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Verarbeitung beendet: ") + error.what());
            std::lock_guard lock(mutex_);
            failure_ = error.what();
            return;
        }
    }
}

void PlutoRig::process(const device::Samples& deviceBlock) {
    // I/Q playback: the file replaces the Pluto's block, same length;
    // this way the Pluto provides the clock, and everything after it computes as if live.
    device::Samples fileBlock;
    const device::Samples* use = &deviceBlock;
    bool ended = false;
    {
        std::lock_guard recording(iqMutex_);
        if (player_) {
            fileBlock.resize(deviceBlock.size());
            ended = player_->read(fileBlock) < fileBlock.size();
            use = &fileBlock;
        }
        if (iqWriter_) {
            iqWriter_->write(*use);
        }
        if (wavRecorder_) {
            wavRecorder_->push(*use);
        }
    }
    if (ended) {
        iqPlayStop(true);
    }
    const device::Samples& block = *use;
    dsp::FVec audio;
    std::vector<dsp::Sweep> sweeps;
    SweepSink sink;
    std::int64_t index = 0;
    bool simplexTx = false;
    std::optional<double> calShiftHz; // TX offset calibration: mix the signal centre to 0 Hz
    std::optional<double> qtocShiftHz; // QTOC-Decode: dial plus subcarrier to 0 Hz
    std::optional<AuxContext> auxContext; // only while an auxiliary receiver is open
    std::optional<IqContext> iqContext;   // only while a program fetches I/Q
    // Computation happens only under chainMutex_: whoever asks under mutex_ thus
    // does not wait for the whole block (see chainMutex_).
    std::unique_lock chainLock(chainMutex_, std::defer_lock);
    {
        std::lock_guard lock(mutex_);
        if (!chain_ || !spectrum_) {
            return;
        }
        // The position of this block in the stream: chain and beacon use it to compute on
        // the same time axis (simultaneous beacon correction).
        index = iqIndex_;
        iqIndex_ += std::int64_t(block.size());
        // A direct band is simplex: while transmitting the receiver hears
        // only its own signal. The chain then rests, the same amount of
        // silence goes out, and the waterfall stands still. A radio set to simplex
        // does the same on QO-100; there the beacon is still followed, it also
        // holds the transmit frequency.
        // The chain rests instead of receiving zeros: on zeros its AGC turns
        // all the way up, and after release the reception came back too loud.
        // After release it keeps resting until the TX buffers are out and the
        // receive blocks from the transmit time have passed; otherwise one's own
        // signal briefly echoed, with Tune as a tone.
        simplexTx = deafWhileTransmitting() && (txOn_ || simplexHolding());
        if (simplexTx) {
            simplexAudioRest_ += double(block.size()) * kAudioRateHz / rateHz_;
            const auto samples = static_cast<std::size_t>(simplexAudioRest_);
            simplexAudioRest_ -= double(samples);
            audio.assign(samples, 0.0f);
        }
        chainLock.lock();
        applyPending();
        blockStamp_ = autotuneStamp();
        if (aux_->anyOpen()) {
            AuxContext context;
            context.rateHz = rateHz_;
            context.loHz = chain_->loHz();
            context.lnbLoHz = chain_->lnbLoHz();
            context.beaconOffsetHz = chain_->beaconOffsetHz();
            context.rxGainDb = levelGainDb_.load();
            context.resting = simplexTx;
            context.pll = pllSource_;
            auxContext = std::move(context);
        }
        if (iqStreams_.anyOpen()) {
            iqContext = IqContext{rateHz_, chain_->loHz(), chain_->lnbLoHz(), chain_->beaconOffsetHz(), simplexTx};
        }
        if (txCalCapturing_) {
            std::lock_guard cal(txCalMutex_);
            calShiftHz = -spectrum_->basebandOf(txCalCentreHz_);
        }
        if (qtocDecode_) {
            std::lock_guard q(qtocMutex_);
            if (qtocCentreHz_ != 0.0) {
                qtocShiftHz = -spectrum_->basebandOf(qtocCentreHz_);
            }
        }
    }
    if (!simplexTx) {
        audio = (*chain_)(block, index);
        // Every finished frame, not only the last one of the block: otherwise
        // the block rate caps the frame rate, and speed fast looks like mid.
        sweeps = spectrum_->feedAll(block);
    }
    chainLock.unlock();
    if (auxContext) {
        aux_->feed(block, index, *auxContext);
    }
    if (iqContext) {
        iqStreams_.feed(block, *iqContext);
    }
    if (calShiftHz) {
        txCalCapture(block, *calShiftHz);
    }
    if (qtocShiftHz) {
        qtocCapture(block, *qtocShiftHz);
    }
    {
        std::lock_guard lock(mutex_);
        std::lock_guard chainAgain(chainMutex_);
        if (!chain_ || !spectrum_) {
            return;
        }
        if (scope_.hold) {
            sweeps.clear();
        }
        for (dsp::Sweep& one : sweeps) {
            one = withS9(std::move(one));
        }
        if (!sweeps.empty()) {
            sweep_ = sweeps.back();
            sink = onSweep_;
        }
        // On a direct band there is no beacon: view and measurement rest
        // until QO-100 applies again.
        if (!direct_) {
            feedBeaconView(block);
        }
        if (tracker_ && !direct_) {
            // Only store it: the computation happens in the beacon thread (the coarse search costs
            // more than one block of real time).
            tracker_->collect(block, index);
        }
    }
    if (!audio.empty()) {
        queueAudio(audio);
    }
    if (!sweeps.empty() && sink) {
        try {
            for (const dsp::Sweep& one : sweeps) {
                sink(one.toRecord());
            }
        } catch (const std::exception& error) {
            std::lock_guard lock(mutex_);
            if (!sweepSinkFailed_) {
                sweepSinkFailed_ = true;
                log::warning(log::kRig,
                             std::string("Sweep-Zuhörer wirft (") + error.what() + ") - er wird nicht mehr gerufen");
            }
            onSweep_ = nullptr;
        }
    }
}

// Readers that ask without volume (StyXmtr itself, also via the service)
// get the reception as it arrives: their audio output applies AF gain after the
// tap for Recording. The others (LogRunner guests,
// read_audio) get it with AF gain applied.
void PlutoRig::queueAudio(const dsp::FVec& audio) {
    const auto toPcm = [](const dsp::FVec& values) {
        std::string pcm(values.size() * 2, '\0');
        for (std::size_t i = 0; i < values.size(); ++i) {
            putSample(pcm, i, double(values[i]));
        }
        return pcm;
    };
    const std::string pcm = toPcm(audio);
    // Always compute (one block, little effort), so that the stage's ramp stays correct.
    const std::string loud = toPcm(guestVolume_(audio));
    const auto maxBytes = static_cast<std::size_t>(kAudioSeconds * kAudioRateHz) * 2;
    {
        std::lock_guard lock(audioMutex_);
        for (auto& [id, queue] : audioQueues_) {
            const std::string& part = queue.withoutVolume ? pcm : loud;
            queue.bytes += part.size();
            queue.parts.push_back(part);
            while (queue.parts.size() > 1 && queue.bytes > maxBytes) {
                queue.bytes -= queue.parts.front().size();
                queue.parts.pop_front();
                ++audioLost_;
            }
        }
    }
    audioReady_.notify_all();
}

int PlutoRig::openAudioQueue(bool withoutVolume) {
    std::lock_guard lock(audioMutex_);
    const int id = nextAudioQueue_++;
    audioQueues_[id].withoutVolume = withoutVolume;
    return id;
}

void PlutoRig::closeAudioQueue(int queue) {
    {
        std::lock_guard lock(audioMutex_);
        audioQueues_.erase(queue);
    }
    audioReady_.notify_all();
}

std::string PlutoRig::readAudio(double timeoutS, int queue) {
    std::unique_lock lock(audioMutex_);
    AudioQueue* q = &audioQueues_[queue]; // 0 is created here, on the first read_audio
    if (q->parts.empty()) {
        audioReady_.wait_for(lock, std::chrono::duration<double>(std::max(0.0, timeoutS)), [&] {
            const auto it = audioQueues_.find(queue);
            return it == audioQueues_.end() || !it->second.parts.empty() || stopping_;
        });
        const auto it = audioQueues_.find(queue);
        if (it == audioQueues_.end()) {
            return {};
        }
        q = &it->second;
    }
    std::string out;
    out.reserve(q->bytes);
    for (const std::string& part : q->parts) {
        out += part;
    }
    q->parts.clear();
    q->bytes = 0;
    return out;
}

// -- I/Q recording -------------------------------------------------------------

// For the path checker: what one's own receiver really sees while transmitting
// can only be verified from the I/Q stream.
std::string PlutoRig::startIqRecording(const std::string& path, const std::string& note) {
    iq::IqMeta meta;
    {
        std::lock_guard lock(mutex_);
        if (!chain_) {
            throw rigError("Rig ist nicht offen");
        }
        meta.sampleRateHz = rateHz_;
        meta.loHz = chainLoHz_;
        meta.lnbLoHz = direct_ ? 0.0 : rxLnbHz(); // 0 means: direct band
        meta.rxGainDb = rx_.rfGain;
        meta.note = note;
    }
    std::unique_ptr<iq::IqWriter> writer;
    try {
        writer = std::make_unique<iq::IqWriter>(path, std::move(meta));
    } catch (const std::exception& error) {
        throw rigError(error.what());
    }
    const std::string dataPath = writer->dataPath();
    std::unique_ptr<iq::IqWriter> previous;
    {
        std::lock_guard recording(iqMutex_);
        previous = std::move(iqWriter_);
        iqWriter_ = std::move(writer);
    }
    if (previous) {
        previous->close();
    }
    return dataPath;
}

// -- I/Q in layout 2 (Recording) -------------------------------------------------

std::string PlutoRig::iqRecordStart(const std::string& base, int bits, std::int64_t splitBytes) {
    check();
    if (bits != 16 && bits != 32) {
        throw refused("I/Q-Aufnahme mit 16 oder 32 Bit, nicht mit " + std::to_string(bits) + ".");
    }
    iq::IqMeta meta;
    {
        std::lock_guard lock(mutex_);
        if (!chain_) {
            throw rigError("Rig ist nicht offen");
        }
        if (playback_) {
            throw refused("Während der I/Q-Wiedergabe nimmt StyXmtr nicht auf.");
        }
        meta.sampleRateHz = rateHz_;
        meta.loHz = chainLoHz_;
        meta.lnbLoHz = direct_ ? 0.0 : rxLnbHz(); // 0 means: direct band
        meta.rxGainDb = rx_.rfGain;
        meta.note = "StyXmtr " + mode_;
    }
    std::unique_ptr<iq::WavIqRecorder> recorder;
    try {
        recorder = std::make_unique<iq::WavIqRecorder>(base, bits, std::uint64_t(std::max<std::int64_t>(0, splitBytes)),
                                                       std::move(meta));
    } catch (const std::exception& error) {
        throw refused(std::string("I/Q-Aufnahme: ") + error.what());
    }
    const std::string path = recorder->firstPath();
    std::unique_ptr<iq::WavIqRecorder> previous;
    {
        std::lock_guard recording(iqMutex_);
        previous = std::move(wavRecorder_);
        wavRecorder_ = std::move(recorder);
        iqNote_.clear();
    }
    previous.reset();
    log::info(log::kRig, "I/Q-Aufnahme: " + path);
    return path;
}

void PlutoRig::iqRecordStop() {
    std::unique_ptr<iq::WavIqRecorder> recorder;
    {
        std::lock_guard recording(iqMutex_);
        recorder = std::move(wavRecorder_);
    }
    if (recorder) {
        recorder->stop();
        const iq::WavIqRecorder::Status st = recorder->status();
        std::lock_guard recording(iqMutex_);
        iqNote_ = st.error.empty() ? "Gespeichert: " + st.firstPath : "Abgebrochen: " + st.error;
    }
}

void PlutoRig::iqPlayStart(const std::string& path) {
    check();
    auto reader = std::make_unique<iq::WavIqReader>();
    if (const std::string error = reader->open(path); !error.empty()) {
        throw refused(error);
    }
    {
        std::lock_guard recording(iqMutex_);
        if (wavRecorder_) {
            throw refused("Während der I/Q-Aufnahme spielt StyXmtr nichts ab.");
        }
    }
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    if (!chain_ || !spectrum_) {
        throw rigError("Rig ist nicht offen");
    }
    if (txOn_) {
        throw refused("Während des Sendens spielt StyXmtr keine I/Q-Aufnahme ab.");
    }
    if (std::abs(reader->sampleRateHz() - rateHz_) > 1.0) {
        throw refused("Die Aufnahme hat " + numtext::fixed(reader->sampleRateHz() / 1e3, 1) +
                      " kS/s, der " + backend_->label() + " läuft mit " + numtext::fixed(rateHz_ / 1e3, 1) +
                      " kS/s. Abspielen geht nur mit derselben Rate.");
    }
    // Position of the recording: from the styx chunk, otherwise from the center in the file name.
    double center = reader->centerHz();
    if (center <= 0.0) {
        throw refused("Die Mittenfrequenz der Aufnahme ist unbekannt: Sie steht weder in der Datei noch im "
                      "Dateinamen (etwa \"..._10489750kHz.wav\").");
    }
    const bool qo100 = reader->meta() ? reader->meta()->lnbLoHz > 0.0 : !receiveBandOf(center).has_value();
    const double lnb = qo100 ? qo100LnbHz() : 0.0;
    const double lo = reader->meta() ? reader->meta()->loHz : center - lnb;
    center = lo + lnb;
    if (!playback_) {
        Playback memo;
        memo.freqHz = freqHz_;
        memo.direct = direct_;
        memo.chainLoHz = chainLoHz_;
        memo.rxLoHz = rxLoHz_;
        playback_ = memo;
    }
    playback_->centerHz = center;
    playback_->reachHz = rateHz_ * 0.4;
    setDirect(qo100 ? std::nullopt : receiveBandOf(center));
    double chainOffset = 0.0;
    double viewOffset = 0.0;
    if (qo100) {
        rxLoHz_ = lo; // reachability and beacon compute with the recording's position
        std::tie(chainOffset, viewOffset) = qo100OffsetNow();
    }
    chain_->retarget(lo, lnb, chainOffset);
    spectrum_->retarget(lo, lnb, viewOffset);
    chainLoHz_ = lo;
    if (std::abs(double(freqHz_) - center) > playback_->reachHz) {
        freqHz_ = static_cast<std::int64_t>(std::llround(center));
        vfoSlot(vfo_.vfo) = freqHz_;
    }
    ritApply();
    applyScopeView();
    {
        std::lock_guard recording(iqMutex_);
        player_ = std::move(reader);
        iqNote_.clear();
    }
    log::info(log::kRig, "I/Q-Wiedergabe: " + path + " (Mitte " + mhz(center, 6) + " MHz)");
}

void PlutoRig::iqPlayStop(bool ended) {
    {
        std::lock_guard recording(iqMutex_);
        player_.reset();
        iqNote_ = ended ? "Wiedergabe zu Ende" : "";
    }
    std::lock_guard lock(mutex_);
    if (!playback_) {
        return;
    }
    std::lock_guard chainLock(chainMutex_);
    const Playback memo = *playback_;
    playback_.reset();
    setDirect(memo.direct);
    rxLoHz_ = memo.rxLoHz;
    if (!chain_ || !spectrum_) {
        return;
    }
    const double lnb = rxLnbHz();
    double chainOffset = 0.0;
    double viewOffset = 0.0;
    if (!direct_) {
        std::tie(chainOffset, viewOffset) = qo100OffsetNow();
    }
    chain_->retarget(memo.chainLoHz, lnb, chainOffset);
    spectrum_->retarget(memo.chainLoHz, lnb, viewOffset);
    chainLoHz_ = memo.chainLoHz;
    freqHz_ = memo.freqHz;
    vfoSlot(vfo_.vfo) = memo.freqHz;
    ritApply();
    applyScopeView();
    log::info(log::kRig, "I/Q-Wiedergabe beendet, zurück auf den Pluto");
}

Value PlutoRig::iqStatus() {
    Value out = Value::map();
    {
        std::lock_guard lock(mutex_);
        out.set("center_hz", Value::number(chain_ ? chainLoHz_ + rxLnbHz() : 0.0));
        out.set("rate_hz", Value::number(rateHz_));
    }
    std::lock_guard recording(iqMutex_);
    if (wavRecorder_) {
        const iq::WavIqRecorder::Status st = wavRecorder_->status();
        Value rec = Value::map();
        rec.set("path", Value::string(st.firstPath));
        rec.set("current", Value::string(st.currentPath));
        rec.set("files", Value::integer(st.files));
        rec.set("bytes", Value::number(double(st.bytes)));
        rec.set("seconds", Value::number(st.seconds));
        rec.set("dropped", Value::integer(st.dropped));
        rec.set("error", Value::string(st.error));
        out.set("recording", rec);
    } else {
        out.set("recording", Value::null());
    }
    if (player_) {
        Value play = Value::map();
        const double rate = player_->sampleRateHz() > 0 ? player_->sampleRateHz() : 1.0;
        play.set("path", Value::string(player_->path()));
        play.set("position_s", Value::number(double(player_->position()) / rate));
        play.set("length_s", Value::number(double(player_->lengthSamples()) / rate));
        play.set("center_hz", Value::number(player_->centerHz()));
        out.set("playing", play);
    } else {
        out.set("playing", Value::null());
    }
    out.set("note", Value::string(iqNote_));
    return out;
}

void PlutoRig::stopIqRecording() {
    std::unique_ptr<iq::IqWriter> writer;
    {
        std::lock_guard recording(iqMutex_);
        writer = std::move(iqWriter_);
    }
    if (writer) {
        writer->close();
    }
}

// -- Frequency and mode ------------------------------------------------------

// What is reachable with the current LO: on QO-100 the downlink, on
// a direct band the frequency at the antenna.
std::pair<double, double> PlutoRig::tuningRange() const {
    const double lo = chain_ ? chainLoHz_ : config_.effectiveRxLoHz(0.0, 0.0);
    const double limit = config_.number("rx_sample_rate_hz") * 0.4;
    const double center = lo + rxLnbHz();
    return {center - limit, center + limit};
}

// Tuning: on QO-100 the downlink, on a direct band the frequency
// at the antenna. The frequency decides the band.
void PlutoRig::setFrequency(double hzIn) {
    check();
    const auto hz = static_cast<std::int64_t>(hzIn);
    bool bandChanged = false;
    {
        std::lock_guard lock(mutex_);
        if (vfo_.lock) {
            throw refused("Die VFO-Sperre ist gesetzt. Zu lösen ist sie im Reiter VFO. Die Abstimmung bleibt auf " +
                          device::fixed(double(freqHz_) / 1e6, 3) + " MHz.");
        }
        if (!chain_) {
            freqHz_ = hz;
            vfoSlot(vfo_.vfo) = hz;
            setDirect(receiveBandOf(double(hz)));
            return;
        }
        if (playback_) {
            // During I/Q playback: only within the recording, the LO stays.
            if (std::abs(double(hz) - playback_->centerHz) > playback_->reachHz) {
                throw refused(mhz(double(hz), 3) + " MHz liegt außerhalb der I/Q-Aufnahme (" +
                              mhz(playback_->centerHz - playback_->reachHz, 3) + " bis " +
                              mhz(playback_->centerHz + playback_->reachHz, 3) + " MHz).");
            }
            freqHz_ = hz;
            vfoSlot(vfo_.vfo) = hz;
            ritApply();
            if (scope_.mode == "center") {
                applyScopeView();
            }
            return;
        }
        checkReachable(double(hz));
        const bool directBefore = direct_.has_value();
        followBand(double(hz));
        bandChanged = directBefore != direct_.has_value();
        if (radeRx_) {
            radeRx_->retuned(double(hz - freqHz_));
        }
        freqHz_ = hz;
        vfoSlot(vfo_.vfo) = hz;
        // The transmit branch follows, and if it cannot get there, it remembers that.
        txFollow();
        ritApply();
        if (scope_.mode == "center" || bandChanged) {
            applyScopeView();
        }
    }
    if (bandChanged) {
        // On a direct band CW is a keyed carrier, on QO-100 only TX Tune.
        txAudioApply();
    }
}

void PlutoRig::setRigMode(const std::string& modeIn) {
    check();
    std::string mode = modeIn;
    if (mode == "NFM") {
        mode = "FM";
    }
    if (!contains(kModes, mode)) {
        throw refused("Betriebsart '" + modeIn + "' kennt StyXmtr noch nicht (möglich: " + join(kModes) + ")");
    }
    radeCheck(mode);
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    const bool wasData = contains(kDataModes, mode_);
    const bool isData = contains(kDataModes, mode);
    const std::string agcBefore = rx_.agc;
    if (isData && !wasData) {
        // DATA_MEMO: wide, without noise reduction, squelch, notch and AGC.
        // Wide also means: without a manually adjusted width. Otherwise
        // 400 Hz carried over from CW, and RADE never locked.
        dataMemo_ = rx_;
        rx_.filter = "fil0";
        rx_.filterWidth = 0.0;
        rx_.nrMode = "off";
        rx_.squelchOn = false;
        rx_.autoNotch = false;
        rx_.agc = "off";
        rx_.dspAgc = true;
    } else if (wasData && !isData && dataMemo_) {
        const RxSettings memo = *dataMemo_;
        rx_.filter = memo.filter;
        rx_.filterWidth = memo.filterWidth;
        rx_.nrMode = memo.nrMode;
        rx_.squelch = memo.squelch;
        rx_.squelchOn = memo.squelchOn;
        rx_.autoNotch = memo.autoNotch;
        rx_.agc = memo.agc;
        rx_.dspAgc = memo.dspAgc;
        rx_.dspGain = memo.dspGain;
        rx_.afGain = memo.afGain;
        dataMemo_.reset();
    }
    // Also from RADE into USB-D: the volume set there may lie above 100 %.
    if (contains(kAfCappedModes, mode)) {
        rx_.afGain = std::min(rx_.afGain, kDataAfGainMax);
    }
    const auto dsb = [](const std::string& m) { return m == "AM" || m == "FM"; };
    if (dsb(mode) != dsb(mode_)) {
        rx_.filterWidth = 0.0;
    }
    mode_ = mode;
    detailCache_.clear(); // the view belonged to the old mode
    sMeterCache_.clear();
    if (chain_) {
        chain_->setMode(mode);
        applyFilter();
        applyNr();
        applyNotch();
        applyDspGain();
    }
    if (rx_.agc != agcBefore) {
        applyGain();
    }
    applyOutput(); // USB-D/LSB-D/CW-D/CW-R-D: without AF Mute and RX Mute
    txAudioApply(); // sideband and kind of TX chain according to the mode
    txFollow(); // CW-D/CW-R-D transmit offset by the CW tone
    radeApply();
}

// -- Receive settings ---------------------------------------------------------

std::string PlutoRig::family() const {
    return dsp::modeFamily(mode_);
}

Value PlutoRig::rxSettings() {
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    double width = 0.0;
    if (chain_) {
        width = chain_->channel().bandwidth();
    } else {
        const dsp::FilterPreset& preset = dsp::filterPreset(kFilterSlots.at(family()).at(rx_.filter));
        if (preset.bandwidthHz) {
            width = *preset.bandwidthHz;
        } else if (preset.twoSided) {
            width = 2.0 * preset.highHz.value_or(0.0);
        } else {
            width = preset.highHz.value_or(0.0) - preset.lowHz.value_or(0.0);
        }
    }
    // Start and end of the filter around the VFO (for the detail view).
    std::pair<double, double> edges{0.0, 0.0};
    if (chain_) {
        edges = chain_->passbandAroundVfoHz();
    } else {
        const dsp::FilterPreset& preset = dsp::filterPreset(kFilterSlots.at(family()).at(rx_.filter));
        const double pitch = config_.number("cw_pitch_hz");
        std::optional<double> own;
        if (rx_.filterWidth != 0.0) {
            own = rx_.filterWidth;
        }
        auto [low, high] = preset.passband(pitch, own);
        if (preset.isCw()) {
            edges = {low - pitch, high - pitch};
        } else if (!preset.twoSided && mode_.rfind("LSB", 0) == 0) {
            edges = {-high, -low};
        } else {
            edges = {low, high};
        }
    }
    Value out = Value::map();
    out.set("filter", Value::string(rx_.filter));
    out.set("filter_width", Value::integer(pyRoundInt(width)));
    out.set("filter_low", Value::integer(pyRoundInt(edges.first)));
    out.set("filter_high", Value::integer(pyRoundInt(edges.second)));
    out.set("nr_mode", Value::string(rx_.nrMode));
    out.set("nr_level", Value::integer(pyRoundInt(rx_.nrLevel)));
    out.set("auto_notch", Value::boolean(rx_.autoNotch));
    out.set("rf_gain", Value::integer(pyRoundInt(gainNow())));
    out.set("agc", Value::string(rx_.agc));
    // With the AGC the gain it uses now. In a mode that has no choice it is always on.
    const bool byHand = !rx_.dspAgc && dspGainCounts();
    out.set("dsp_agc_fixed", Value::boolean(!dspGainCounts()));
    out.set("dsp_agc", Value::string(byHand ? "off" : "auto"));
    out.set("dsp_gain", Value::integer(pyRoundInt(byHand || !chain_ ? rx_.dspGain : dspGainNow())));
    out.set("af_gain", Value::integer(pyRoundInt(rx_.afGain)));
    // Upper end of the AF slider in the current mode: the slider stops there
    // instead of jumping back (13 Dec 2026).
    out.set("af_gain_max", Value::integer(pyRoundInt(contains(kAfCappedModes, mode_) ? kDataAfGainMax : kAfGainMax)));
    out.set("squelch", Value::integer(pyRoundInt(rx_.squelch)));
    out.set("squelch_on", Value::boolean(rx_.squelchOn));
    out.set("squelch_mode", Value::string(rx_.squelchMode));
    out.set("af_mute", Value::boolean(rx_.afMute));
    out.set("fm_deviation", Value::integer(pyRoundInt(rx_.fmDeviation)));
    out.set("level_offset_db", Value::number(rx_.levelOffsetDb));
    // Only with RX2 (2r2t): without it there is nothing to choose, the selection is omitted.
    if (rx2_) {
        out.set("antenna", Value::integer(rxAntennaNow_));
    }
    out.set("antennas", Value::string(rxAntennaText()));
    return out;
}

void PlutoRig::setRx(const std::string& key, const Value& value) {
    if (key == "filter") {
        const std::string slot = oneOf(value, kFilterKeys, "Filterplatz");
        std::lock_guard lock(mutex_);
        rx_.filter = slot;
        rx_.filterWidth = 0.0;
        applyFilter();
    } else if (key == "filter_width") {
        double number = finiteNumber(value, "Bandbreite");
        std::lock_guard lock(mutex_);
        const dsp::FilterPreset& preset = dsp::filterPreset(kFilterSlots.at(family()).at(rx_.filter));
        // bandwidth_limits
        const double low = preset.twoSided ? 2000.0 : 100.0;
        const double high = preset.twoSided ? 20000.0 : 3500.0;
        rx_.filterWidth = std::clamp(number, low, high);
        applyFilter();
    } else if (key == "rf_gain") {
        const double number = finiteNumber(value, "Verstärkung");
        std::lock_guard lock(mutex_);
        rx_.rfGain = number;
        applyGain();
    } else if (key == "agc") {
        std::vector<std::string> keys;
        for (const auto& entry : kGainModes) {
            keys.push_back(entry.first);
        }
        const std::string mode = oneOf(value, keys, "Regelungsart");
        std::lock_guard lock(mutex_);
        rx_.agc = mode;
        applyGain();
    } else if (key == "dsp_agc") {
        const bool on = oneOf(value, {"auto", "off"}, "DSP-Regelung") == "auto";
        std::lock_guard lock(mutex_);
        if (!on && rx_.dspAgc && dspGainCounts()) {
            // Goes on with the gain of the AGC, so that nothing jumps.
            std::lock_guard chainLock(chainMutex_);
            if (chain_) {
                rx_.dspGain = std::round(dspGainNow());
            }
        }
        rx_.dspAgc = on;
        applyDspGain();
    } else if (key == "dsp_gain") {
        const double number = finiteNumber(value, "DSP-Verstärkung");
        std::lock_guard lock(mutex_);
        rx_.dspGain = std::clamp(number, kDspGainMinDb, kDspGainMaxDb);
        applyDspGain();
    } else if (key == "nr_mode") {
        const std::string mode = oneOf(value, kNrModes, "Rauschminderung");
        std::lock_guard lock(mutex_);
        rx_.nrMode = mode;
        applyNr();
    } else if (key == "nr_level") {
        const double number = finiteNumber(value, "NR-Staerke");
        std::lock_guard lock(mutex_);
        rx_.nrLevel = std::clamp(number, 0.0, 100.0);
        applyNr();
    } else if (key == "auto_notch") {
        std::lock_guard lock(mutex_);
        rx_.autoNotch = truthy(value);
        applyNotch();
    } else if (key == "af_gain" || key == "squelch") {
        double top = key == "af_gain" ? kAfGainMax : 100.0;
        std::lock_guard lock(mutex_);
        if (key == "af_gain" && contains(kAfCappedModes, mode_)) {
            top = kDataAfGainMax;
        }
        const double number = std::clamp(finiteNumber(value, key), 0.0, top);
        (key == "af_gain" ? rx_.afGain : rx_.squelch) = number;
        applyOutput();
    } else if (key == "squelch_mode") {
        const std::string mode = oneOf(value, kSquelchModes, "Squelch-Art");
        std::lock_guard lock(mutex_);
        rx_.squelchMode = mode;
        applyOutput();
    } else if (key == "squelch_on") {
        std::lock_guard lock(mutex_);
        rx_.squelchOn = truthy(value);
        applyOutput();
    } else if (key == "af_mute") {
        std::lock_guard lock(mutex_);
        rx_.afMute = truthy(value);
        applyOutput();
    } else if (key == "fm_deviation") {
        const double number = finiteNumber(value, "FM-Hub");
        if (number != dsp::kFmDeviationHz && number != dsp::kFmDeviationNarrowHz) {
            throw refused("FM-Hub nur 2500 oder 5000 Hz, nicht " + numtext::general(number));
        }
        std::lock_guard lock(mutex_);
        rx_.fmDeviation = number;
        applyFmDeviation();
    } else if (key == "antenna") {
        const double number = finiteNumber(value, "Antenne");
        if (number != 1.0 && number != 2.0) {
            throw refused("Antenne nur 1 (RX1) oder 2 (RX2), nicht " + numtext::general(number));
        }
        std::lock_guard lock(mutex_);
        if (number == 2.0 && open_ && !rx2_) {
            throw refused("RX2 gibt es nur im 2R2T-Modus (Einstellungen > Radio) und wenn die Firmware "
                          "des Pluto auf 2r2t steht (fw_setenv mode 2r2t, dann Neustart).");
        }
        const int before = rxAntennaFor(bandKey());
        rxAntenna_[bandKey()] = int(number);
        if (open_ && backend_ && !playback_) {
            try {
                applyRxAntenna(true);
                std::lock_guard chainLock(chainMutex_);
                if (chain_ && before != int(number)) {
                    chain_->forgetNoise();
                }
            } catch (...) {
                rxAntenna_[bandKey()] = before;
                throw;
            }
        }
    } else if (key == "level_offset_db") {
        const double number = finiteNumber(value, "Pegelkorrektur");
        std::lock_guard lock(mutex_);
        rx_.levelOffsetDb = std::clamp(std::round(number * 2.0) / 2.0, -30.0, 30.0);
    } else {
        throw refused("unbekannte Empfangsstellung: '" + key + "'");
    }
}

double PlutoRig::gainNow() {
    if (backend_ && open_ && rx_.agc != "off") {
        try {
            const double gain = backend_->rxHardwaregainDb();
            levelGainDb_ = gain;
            return gain;
        } catch (const device::DeviceError&) {
        }
    }
    levelGainDb_ = manualGainDb();
    return levelGainDb_;
}

// The gain that applies without AGC. The Pluto takes whole dB, as set; a stick
// has a coarse table of its own, so there only the device knows.
double PlutoRig::manualGainDb() {
    if (backend_ && !backend_->isPluto()) {
        try {
            return backend_->rxHardwaregainDb();
        } catch (const device::DeviceError&) {
        }
    }
    return rx_.rfGain;
}

void PlutoRig::applyFilter() {
    std::lock_guard chainLock(chainMutex_);
    if (!chain_) {
        return;
    }
    const std::string& preset = kFilterSlots.at(family()).at(rx_.filter);
    std::optional<double> own;
    if (rx_.filterWidth != 0.0) {
        own = rx_.filterWidth;
    }
    chain_->setFilterPreset(preset, own);
}

// One deviation for both directions: whoever transmits with +-2.5 kHz expects the
// other station the same way and thus hears it at full volume.
void PlutoRig::applyFmDeviation() {
    std::lock_guard chainLock(chainMutex_);
    if (chain_) {
        chain_->setFmDeviation(rx_.fmDeviation);
    }
    if (txchain_) {
        txchain_->setFmDeviation(rx_.fmDeviation);
    }
}

void PlutoRig::applyGain() {
    // For the level reference without beacon use the set gain right away; with
    // AGC in the Pluto, gainNow() reads the actual one later.
    levelGainDb_ = rx_.rfGain;
    if (!backend_ || !open_) {
        return;
    }
    std::string art = "manual";
    for (const auto& [key, value] : kGainModes) {
        if (key == rx_.agc) {
            art = value;
        }
    }
    try {
        backend_->writeAttr(device::kPhy, "gain_control_mode", art, backend_->rxGainChannel(), false);
        if (art == "manual") {
            backend_->setRxHardwaregainDb(rx_.rfGain);
            levelGainDb_ = manualGainDb();
        }
    } catch (const device::DeviceError& error) {
        throw refused(std::string("Verstärkung liess sich nicht setzen: ") + error.what());
    }
}

// FM does not hear the gain, WFM goes past it, and the decoder of RADE needs the AGC.
bool PlutoRig::dspGainCounts() const {
    return mode_ != "FM" && mode_ != "WFM" && mode_ != "RADE" && mode_ != "RADE2";
}

// Under chainMutex_ and only with a chain.
double PlutoRig::dspGainNow() const {
    return std::clamp(chain_->gainDb(), kDspGainMinDb, kDspGainMaxDb);
}

void PlutoRig::applyDspGain() {
    std::lock_guard chainLock(chainMutex_);
    if (chain_) {
        chain_->setManualGain(rx_.dspAgc || !dspGainCounts() ? std::nullopt : std::optional(rx_.dspGain));
    }
}

void PlutoRig::applyNr() {
    std::lock_guard chainLock(chainMutex_);
    if (chain_) {
        chain_->setNr(rx_.nrMode != "off" ? rx_.nrLevel : 0.0);
    }
}

void PlutoRig::applyNotch() {
    std::lock_guard chainLock(chainMutex_);
    if (chain_) {
        chain_->setAutoNotch(rx_.autoNotch);
    }
}

void PlutoRig::applyOutput() {
    std::lock_guard chainLock(chainMutex_);
    if (!chain_) {
        return;
    }
    // AF gain acts after the chain (audio output, guests), so that
    // Recording records the reception as it arrives. Only RX Mute remains here.
    guestVolume_.setFactor(volumeFactor(rx_.afGain));
    double factor = 1.0;
    // USB-D/LSB-D bypass muting:
    // the data program always gets the reception, AF gain stays its level.
    // The same for CW-D and CW-R-D.
    const bool dataPath = mode_ == "USB-D" || mode_ == "LSB-D" || mode_ == "CW-D" || mode_ == "CW-R-D";
    // AF Mute does not switch here but in the UI's audio output:
    // Recording taps the reception before it and otherwise recorded silence
    // (reported bug). The state rx_.afMute stays remembered here.
    if (txMuted_ && tx_.rxMute && !dataPath) {
        factor *= 1.0 - std::clamp(tx_.rxMuteDepth, 0.0, 100.0) / 100.0;
    }
    chain_->setVolume(factor);
    chain_->setSquelchDb(rx_.squelchOn ? squelchThresholdDb(rx_.squelch) : std::nullopt);
    chain_->setSquelchVoice(rx_.squelchOn && rx_.squelchMode == "voice");
}

// -- Auxiliary receivers -------------------------------------------------------

// aux_status with the S-meter of each receiving slot: measured like the main
// receiver's (peak in the passband against the S9 line), in the slot's filter.
// The slots are read first, then the spectrum: never a slot lock under chainMutex_.
Value PlutoRig::auxStatus() {
    Value out = aux_->status();
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    for (Value& entry : out.items()) {
        Value meter;
        if (entry.get("state").asString() == "receiving" && entry.get("filter_low").isNumber() &&
            entry.get("filter_high").isNumber()) {
            const double dial = double(entry.get("freq_hz").asInt());
            meter = sMeterIn(dial + entry.get("filter_low").asDouble(), dial + entry.get("filter_high").asDouble());
        }
        entry.set("s_meter", std::move(meter));
    }
    return out;
}

Value PlutoRig::auxCall(const std::string& name, const Args& args) {
    const auto slotOf = [&args] {
        const double slot = finiteNumber(args.at(0, "slot"), "slot");
        if (slot != std::floor(slot) || slot < 0.0 || slot >= double(AuxReceivers::kSlots)) {
            throw refused("slot " + args.at(0, "slot").debugString() + " gibt es nicht (0 bis " +
                          std::to_string(AuxReceivers::kSlots - 1) + ")");
        }
        return static_cast<int>(slot);
    };
    if (name == "aux_status") {
        return auxStatus();
    }
    if (name == "aux_close") {
        aux_->close(slotOf());
        return {};
    }
    if (name == "aux_open") {
        const int slot = slotOf();
        AuxSetup setup;
        const double hz = finiteNumber(args.at(1, "freq_hz"), "freq_hz");
        if (hz <= 0.0) {
            throw refused("freq_hz muss grösser als 0 sein");
        }
        setup.freqHz = static_cast<std::int64_t>(hz);
        setup.mode = oneOf(args.at(2, "mode"), kModes, "mode");
        const Value filter = args.orDefault(3, "filter", Value::null());
        if (!filter.isNull()) {
            const std::string key = oneOf(filter, kFilterKeys, "filter");
            const auto family = kFilterSlots.find(dsp::modeFamily(setup.mode));
            if (family != kFilterSlots.end()) {
                setup.filterPreset = family->second.at(key);
            }
            const Value width = args.orDefault(4, "filter_width", Value::null());
            if (!width.isNull() && finiteNumber(width, "filter_width") > 0.0) {
                setup.filterWidthHz = finiteNumber(width, "filter_width");
            }
        }
        const Value nrMode = args.orDefault(5, "nr_mode", Value::null());
        if (!nrMode.isNull() && oneOf(nrMode, kNrModes, "nr_mode") != "off") {
            const Value level = args.orDefault(6, "nr_level", Value::number(50.0));
            setup.nrPercent = std::clamp(finiteNumber(level, "nr_level"), 0.0, 100.0);
        }
        // Squelch as set_rx takes it: on/off, threshold 0-100 %, kind.
        const Value squelchOn = args.orDefault(7, "squelch_on", Value::null());
        if (!squelchOn.isNull() && truthy(squelchOn)) {
            const Value percent = args.orDefault(8, "squelch", Value::number(0.0));
            setup.squelchDb = squelchThresholdDb(finiteNumber(percent, "squelch"));
            const Value kind = args.orDefault(9, "squelch_mode", Value::string("level"));
            setup.squelchVoice = oneOf(kind, kSquelchModes, "Squelch-Art") == "voice";
        }
        {
            std::lock_guard lock(mutex_);
            setup.fmDeviationHz = rx_.fmDeviation;
            setup.ifWindow = scope_.window;
        }
        aux_->open(slot, setup);
        if (setup.mode != "WFM") {
            // Switched on next to the VFO: the window may have to move for it.
            std::lock_guard lock(mutex_);
            if (chain_ && direct_ && !playback_) {
                try {
                    followBand(double(freqHz_));
                } catch (const RigException& error) {
                    log::warning(log::kRig, std::string("Empfangs-LO bleibt: ") + error.what());
                }
            }
        }
        return auxStatus().items().at(std::size_t(slot));
    }
    if (name == "aux_detail") {
        const int slot = slotOf();
        const double view = finiteNumber(args.orDefault(1, "if_view_hz", Value::number(0.0)), "if_view_hz");
        return aux_->readDetail(slot, view);
    }
    if (name == "aux_read_audio") {
        const int slot = slotOf();
        const double timeout = finiteNumber(args.orDefault(1, "timeout", Value::number(0.0)), "timeout");
        return Value::bytes(aux_->readAudio(slot, std::clamp(timeout, 0.0, 5.0)));
    }
    throw refused(name + " gibt es nicht");
}

Value PlutoRig::iqStreamCall(const std::string& name, const Args& args) {
    const auto id = [&args] { return static_cast<int>(finiteNumber(args.at(0, "id"), "id")); };
    const auto centre = [&args] {
        const double hz = finiteNumber(args.at(1, "centre_hz"), "centre_hz");
        if (hz <= 0.0) {
            throw refused("centre_hz muss grösser als 0 sein");
        }
        return hz;
    };
    try {
        if (name == "iq_stream_open") {
            {
                std::lock_guard lock(mutex_);
                if (!chain_) {
                    throw rigError("Rig ist nicht offen");
                }
            }
            return Value::integer(
                iqStreams_.open(static_cast<int>(finiteNumber(args.at(0, "rate_hz"), "rate_hz")), centre()));
        }
        if (name == "iq_stream_tune") {
            iqStreams_.tune(id(), centre());
            return {};
        }
        if (name == "iq_stream_close") {
            iqStreams_.close(id());
            return {};
        }
        if (name == "iq_stream_read") {
            const double timeout = finiteNumber(args.orDefault(1, "timeout", Value::number(0.0)), "timeout");
            return iqStreams_.read(id(), std::clamp(timeout, 0.0, 5.0));
        }
    } catch (const RigException&) {
        throw;
    } catch (const std::exception& error) {
        throw refused(error.what());
    }
    throw refused(name + " gibt es nicht");
}

Value PlutoRig::readDetailView(int waveDivMs, double ifViewHz, double audioViewHz) {
    std::lock_guard lock(mutex_);
    if (!chain_) {
        return Value::null();
    }
    // If the chain is busy computing, the last view (asked ten times per second).
    // Without a valid last view (just opened, mode or window
    // changed, older than 300 ms) it waits once; otherwise a
    // view of the old position would come.
    const std::string key = mode_ + "|" + scope_.window + "|" + std::to_string(waveDivMs) + "|" +
                            std::to_string(std::lround(ifViewHz)) + "|" + std::to_string(std::lround(audioViewHz));
    std::unique_lock chainLock(chainMutex_, std::try_to_lock);
    if (!chainLock.owns_lock()) {
        if (detailCache_.usable(key)) {
            return detailCache_.value;
        }
        chainLock.lock();
    }
    if (chain_->detail() == nullptr) {
        chain_->setDetail(std::make_shared<dsp::DetailView>(double(kAudioRateHz), scope_.window));
    }
    chain_->detail()->setViews(ifViewHz, audioViewHz);
    Value view = chain_->detail()->read(waveDivMs);
    if (!view.isNull()) {
        view.set("s9_db", Value::null()); // no S9 reference without beacon
    }
    detailCache_.store(view, key);
    return view;
}

// -- Display -----------------------------------------------------------------

Value PlutoRig::scopeSettings() {
    std::lock_guard lock(mutex_);
    Value out = Value::map();
    out.set("scope_mode", Value::string(scope_.mode));
    out.set("scope_edge", Value::string(scope_.edge));
    out.set("scope_span", Value::string(effectiveSpan()));
    Value spans = Value::list();
    for (const std::string& span : fittingSpans()) {
        spans.append(Value::string(span));
    }
    out.set("scope_spans", spans);
    out.set("scope_ref", Value::number(scope_.ref));
    out.set("scope_resolution", Value::string(scope_.resolution));
    out.set("scope_window", Value::string(scope_.window));
    out.set("scope_peaks", Value::string(scope_.peaks));
    out.set("scope_range", Value::number(scope_.range));
    out.set("scope_speed", Value::string(scope_.speed));
    out.set("scope_hold", Value::boolean(scope_.hold));
    // In CENT the zoom does not apply; the requested zoom is reported then, so that the
    // selection keeps showing it, disabled.
    out.set("scope_zoom", Value::string(scope_.mode == "fixed" ? effectiveZoom() : scope_.zoom));
    Value zooms = Value::list();
    for (const std::string& zoom : fittingZooms()) {
        zooms.append(Value::string(zoom));
    }
    out.set("scope_zooms", zooms);
    out.set("scope_zoom_pos", Value::number(scope_.zoomPos));
    return out;
}

void PlutoRig::setScope(const std::string& key, const Value& value) {
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    if (key == "scope_mode") {
        scope_.mode = oneOf(value, kScopeModes, "Anzeigemodus");
        applyScopeView();
    } else if (key == "scope_span") {
        scope_.span = oneOf(value, keysOf(kScopeSpans), "Spanne");
        applyScopeView();
    } else if (key == "scope_edge") {
        const std::string edge = textOf(value);
        if (!contains(qo100::nbEdgeKeys(), edge)) {
            throw refused("Kantenpaar " + value.debugString() + " gibt es nicht");
        }
        scope_.edge = edge;
        aimZoomAtVfo();
        applyScopeView();
    } else if (key == "scope_zoom") {
        scope_.zoom = oneOf(value, kScopeZoomOrder, "Zoomstufe");
        aimZoomAtVfo();
        applyScopeView();
    } else if (key == "scope_zoom_pos") {
        scope_.zoomPos = std::clamp(finiteNumber(value, "Lage des Ausschnitts"), 0.0, 1.0);
        applyScopeView();
    } else if (key == "scope_zoom_vfo") {
        // Double click on the zoom bar: center the section on the VFO;
        // if the VFO is outside the edge pair, at the nearer edge. Nothing to remember.
        const auto [low, high] = fixedRange();
        if (freqHz_ != 0 && high > low) {
            scope_.zoomPos = std::clamp((double(freqHz_) - low) / (high - low), 0.0, 1.0);
        }
        applyScopeView();
    } else if (key == "scope_moving") {
        scope_.moving = truthy(value);
        applyClock();
    } else if (key == "scope_speed") {
        scope_.speed = oneOf(value, keysOf(kScopeSpeeds), "Geschwindigkeit");
        applyClock();
    } else if (key == "scope_resolution") {
        scope_.resolution = oneOf(value, keysOf(kScopeResolutions), "Auflösung");
        applyClock();
    } else if (key == "scope_window") {
        scope_.window = oneOf(value, kScopeWindows, "Fensterfunktion");
        detailCache_.clear();
        if (spectrum_) {
            spectrum_->setWindow(scope_.window);
        }
        if (chain_ && chain_->detail() != nullptr) {
            chain_->detail()->setIfWindow(scope_.window);
        }
    } else if (key == "scope_peaks") {
        scope_.peaks = oneOf(value, kScopePeaks, "Peak");
        if (spectrum_) {
            spectrum_->setPeaks(scope_.peaks == "off" ? 0 : std::stoi(scope_.peaks));
        }
    } else if (key == "scope_ref") {
        scope_.ref = std::clamp(finiteNumber(value, "Bezugspegel"), kScopeRefMin, kScopeRefMax);
        if (spectrum_) {
            spectrum_->setRef(dsp::kDefaultRefDbfs - scope_.ref);
        }
    } else if (key == "scope_range") {
        scope_.range = std::clamp(finiteNumber(value, "Umfang"), kScopeRangeMin, kScopeRangeMax);
        if (spectrum_) {
            spectrum_->setRange(scope_.range);
        }
    } else if (key == "scope_hold") {
        scope_.hold = truthy(value);
    } else {
        throw refused("unbekannte Stellung der Anzeige: '" + key + "'");
    }
}

void PlutoRig::applyScopeAll() {
    std::lock_guard chainLock(chainMutex_);
    if (!spectrum_) {
        return;
    }
    spectrum_->setRef(dsp::kDefaultRefDbfs - scope_.ref);
    spectrum_->setRange(scope_.range);
    spectrum_->setWindow(scope_.window);
    spectrum_->setPeaks(scope_.peaks == "off" ? 0 : std::stoi(scope_.peaks));
    applyClock();
    applyScopeView();
}

void PlutoRig::applyClock() {
    std::lock_guard chainLock(chainMutex_);
    if (!spectrum_) {
        return;
    }
    const int nfft = kScopeResolutions.at(scope_.moving ? std::string("coarse") : scope_.resolution);
    // A fixed number of passes per second at every sample rate (requested by the
    // author, 20 Dec 2026): the samples of a pass as at 0.768 MS/s, scaled with the
    // rate; a higher rate averages more FFTs per pass instead of sending more passes
    // (before, 1.344 MS/s sent 1.75 times as many, the curve was more restless and
    // the waterfall ran faster).
    const double perRate = spectrum_->rateHz() / kScopeReferenceRateHz;
    const int blocks = static_cast<int>(
        std::lround(double(kScopeSpeeds.at(scope_.speed) * kScopeBaseNfft) * std::max(perRate, 0.0)));
    // A quarter of the FFT, at least the base: 75 % overlap is enough for the
    // Blackman-Harris window. Measured 18 Dec 2026 (768 kS/s, slow): vfine with
    // hop 8192 (87.5 %) 9.3 % of a core, with 16384 5.1 %, the picture just as
    // calm (frame-to-frame change 3.05 against 3.09 levels); with 32768 a third
    // more restless. Coarse, mid and fine keep hop 8192.
    const int hop = std::min(nfft, std::max(kScopeBaseNfft, nfft / 4));
    spectrum_->setNfft(nfft);
    spectrum_->setHop(hop);
    spectrum_->setAverages(std::max(1, static_cast<int>(pyRoundInt(double(blocks) / hop))));
}

// The spans whose half width fits into the sampled window (±40 % of the
// sample rate): 0.768 MS/s up to ±250 kHz, 1.344 up to ±500, 2.304 up to ±750,
// 3.072 up to ±1 MHz.
std::vector<std::string> PlutoRig::fittingSpans() const {
    const double limit = config_.number("rx_sample_rate_hz") * 0.4;
    std::vector<std::string> out;
    for (const std::string& span : kScopeSpanOrder) {
        if (kScopeSpans.at(span) <= limit) {
            out.push_back(span);
        }
    }
    if (out.empty()) {
        out.push_back(kScopeSpanOrder.front());
    }
    return out;
}

// The stored span stays the requested one. If it does not fit at this sample rate,
// the widest one that fits applies; with a higher rate the requested span returns.
std::string PlutoRig::effectiveSpan() const {
    const std::vector<std::string> fitting = fittingSpans();
    return contains(fitting, scope_.span) ? scope_.span : fitting.back();
}

// The edge pairs are sections of the QO-100 band plan. On a direct
// band, fixed shows the whole sampled window.
std::pair<double, double> PlutoRig::fixedRange() const {
    return direct_ ? tuningRange() : qo100::nbEdges(scope_.edge);
}

// The zoom levels at which the section does not get narrower than 5 kHz.
std::vector<std::string> PlutoRig::fittingZooms() const {
    const auto [low, high] = fixedRange();
    std::vector<std::string> out;
    for (const std::string& zoom : kScopeZoomOrder) {
        if (zoom == kScopeZoomOrder.front() || (high - low) / kScopeZooms.at(zoom) >= kScopeZoomMinHz - 1e-6) {
            out.push_back(zoom);
        }
    }
    return out;
}

// As with the span: the requested value stays, but only applies where it fits.
std::string PlutoRig::effectiveZoom() const {
    const std::vector<std::string> fitting = fittingZooms();
    return contains(fitting, scope_.zoom) ? scope_.zoom : fitting.back();
}

void PlutoRig::aimZoomAtVfo() {
    const auto [low, high] = fixedRange();
    const double hz = double(freqHz_);
    scope_.zoomPos = freqHz_ != 0 && low <= hz && hz <= high ? (hz - low) / (high - low) : 0.5;
}

// Tuning may still run out of the section (7 Dec 2026); a VFO button is a jump,
// and then the section follows, as far as the edge pair allows (8 Dec 2026).
void PlutoRig::followZoomAfterVfoJump() {
    if (!chain_ || scope_.mode != "fixed" || freqHz_ == 0) {
        return;
    }
    const int zoom = kScopeZooms.at(effectiveZoom());
    const auto [low, high] = fixedRange();
    const double full = high - low;
    if (zoom <= 1 || full <= 0.0) {
        return;
    }
    const double width = full / zoom;
    const double middle = std::clamp(low + scope_.zoomPos * full, low + width / 2.0, high - width / 2.0);
    const double hz = double(freqHz_);
    if (hz >= middle - width / 2.0 && hz <= middle + width / 2.0) {
        return;
    }
    scope_.zoomPos = std::clamp((hz - low) / full, 0.0, 1.0);
    applyScopeView();
}

void PlutoRig::applyScopeView() {
    if (!spectrum_) {
        return;
    }
    const auto [windowLow, windowHigh] = tuningRange();
    double low = 0.0;
    double high = 0.0;
    int zoom = 1;
    if (scope_.mode == "fixed") {
        std::tie(low, high) = fixedRange();
        zoom = kScopeZooms.at(effectiveZoom());
        if (zoom > 1) {
            // The section is not tied to the VFO: the VFO may run outside it, tuning
            // is done by click.
            const double full = high - low;
            const double width = full / zoom;
            const double middle = std::clamp(low + scope_.zoomPos * full, low + width / 2.0, high - width / 2.0);
            scope_.zoomPos = (middle - low) / full;
            low = middle - width / 2.0;
            high = middle + width / 2.0;
        }
    } else {
        const double half = kScopeSpans.at(effectiveSpan());
        const double middle = freqHz_ != 0 ? double(freqHz_) : (windowLow + windowHigh) / 2.0;
        low = middle - half;
        high = middle + half;
    }
    const double width = std::min(high - low, windowHigh - windowLow);
    double middle = (low + high) / 2.0;
    middle = std::min(std::max(middle, windowLow + width / 2.0), windowHigh - width / 2.0);
    pendingEdges_ = std::pair(middle - width / 2.0, middle + width / 2.0);
    pendingZoom_ = zoom;
    applyPendingIfFree();
}

// Runs in the read and in the beacon thread: an exception here ended StyXmtr
// (17 Dec 2026, LNB entered 324 kHz off: after the beacon locked, the corrected
// frequency lay 489 kHz from the LO at 768 kS/s, the NCO refused it). What the
// chain or display refuses stays as it was, the log says why, once.
void PlutoRig::applyPending() {
    // last: what was refused before; logged when it is new, cleared when a step works.
    const auto attempt = [](std::string& last, const std::string& what, const auto& step) {
        try {
            step();
            last.clear();
        } catch (const std::invalid_argument& error) {
            if (error.what() != last) {
                last = error.what();
                log::warning(log::kRig, what + " folgt nicht: " + last +
                                            ". Die Frequenz liegt nach der Bakenkorrektur außerhalb des "
                                            "Empfangsfensters. Meist stimmt der LNB-Wert nicht.");
            }
        }
    };
    if (chain_ && pendingTuneHz_) {
        attempt(chainRefused_, "Empfang", [&] { chain_->tune(*pendingTuneHz_); });
    }
    if (chain_ && pendingChainBeaconOffset_) {
        attempt(chainRefused_, "Empfang", [&] { chain_->setBeaconOffset(*pendingChainBeaconOffset_); });
    }
    if (spectrum_ && pendingEdges_) {
        attempt(viewRefused_, "Spektrum", [&] {
            spectrum_->setEdges(pendingEdges_->first, pendingEdges_->second, pendingZoom_.value_or(spectrum_->zoom()));
        });
    } else if (spectrum_ && pendingZoom_) {
        attempt(viewRefused_, "Spektrum", [&] { spectrum_->setZoom(*pendingZoom_); });
    }
    if (spectrum_ && pendingViewBeaconOffset_) {
        attempt(viewRefused_, "Spektrum", [&] { spectrum_->setBeaconOffset(*pendingViewBeaconOffset_); });
    }
    pendingTuneHz_.reset();
    pendingChainBeaconOffset_.reset();
    pendingEdges_.reset();
    pendingZoom_.reset();
    pendingViewBeaconOffset_.reset();
}

void PlutoRig::applyPendingIfFree() {
    std::unique_lock chainLock(chainMutex_, std::try_to_lock);
    if (chainLock.owns_lock()) {
        applyPending();
    }
}

// -- State -------------------------------------------------------------------

Value PlutoRig::readState() {
    check();
    std::lock_guard lock(mutex_);
    Value state = Value::record();
    state.set("freq_hz", freqHz_ != 0 ? Value::integer(freqHz_) : Value::null());
    state.set("rig_mode", Value::string(mode_));
    state.set("tx", Value::boolean(transmitting()));
    state.set("rig_filter", Value::null());
    return state;
}

Value PlutoRig::streamStatus() {
    Value status = Value::map();
    if (!backend_ || !open_) {
        return status;
    }
    const device::StreamStats rx = backend_->rxStats();
    status.set("rate_hz", Value::number(rateHz_));
    status.set("rate_wanted_hz", Value::number(config_.number("rx_sample_rate_hz")));
    status.set("rate_measured_hz", Value::number(std::nearbyint(rx.rateHz() * 10.0) / 10.0));
    status.set("buffers", Value::integer(rx.buffers));
    // For checking whether the rate arrives completely (app/link_check.h).
    status.set("rx_samples", Value::integer(rx.samples));
    status.set("late_buffers", Value::integer(rx.lateBuffers));
    status.set("overflows", Value::integer(rx.overflows));
    {
        std::lock_guard lock(audioMutex_);
        status.set("audio_lost", Value::integer(audioLost_));
    }
    {
        // For the slider that follows the AGC of the chain.
        std::lock_guard chainLock(chainMutex_);
        if (chain_) {
            status.set("dsp_gain", Value::integer(pyRoundInt(dspGainNow())));
        }
    }
    {
        std::lock_guard lock(rawMutex_);
        status.set("dsp_dropped", Value::integer(rawLost_));
        status.set("dsp_backlog", Value::integer(static_cast<std::int64_t>(raw_.size())));
    }
    if (allowTx_) {
        const device::StreamStats tx = backend_->txStats();
        status.set("tx_buffer_ms", Value::number(config_.number("tx_buffer_ms")));
        status.set("tx_buffers", Value::integer(tx.buffers));
        // Does the TX rate arrive completely? Counts what the device has taken
        // (report by IT9JVF: transmitting stalled at 25 Mbit/s).
        status.set("tx_samples", Value::integer(tx.samples));
        status.set("tx_late_buffers", Value::integer(tx.lateBuffers));
        status.set("tx_underflows", Value::integer(tx.underflows));
        status.set("tx_feed_underruns", Value::integer(txFeed_.underruns()));
        {
            std::lock_guard stream(txStreamMutex_);
            status.set("tx_chain_underruns", Value::integer(txchain_ ? txchain_->underruns() : 0));
        }
        status.set("tx_gaps_device", Value::integer(txDeviceGaps_.load()));
        status.set("tx_gaps_feed", Value::integer(txFeed_.gaps()));
    }
    status.set("beacon_dropped", Value::integer(tracker_ ? tracker_->dropped() : 0));
    Value errors = Value::list();
    const std::size_t from = rx.errors.size() > 3 ? rx.errors.size() - 3 : 0;
    for (std::size_t i = from; i < rx.errors.size(); ++i) {
        errors.append(Value::string(rx.errors[i]));
    }
    status.set("errors", errors);
    return status;
}

Value PlutoRig::deviceHealth() {
    Value health = Value::map();
    if (!backend_ || !open_) {
        return health;
    }
    // With AGC in the Pluto the gain wanders: read it along here for the level reference
    // without beacon and for the calibrated S/N reference (the instruments ask regularly).
    if (direct_.has_value() || rx_.agc != "off") {
        gainNow();
    }
    try {
        health.set("rf_temp_c", Value::number(std::nearbyint(backend_->rfTemperatureC() * 10.0) / 10.0));
    } catch (const device::DeviceError&) {
    }
    try {
        health.set("fpga_temp_c", Value::number(std::nearbyint(backend_->fpgaTemperatureC() * 10.0) / 10.0));
    } catch (const device::DeviceError&) {
    }
    try {
        const auto external = backend_->externalReference();
        if (external) {
            health.set("external_reference", Value::boolean(*external));
        }
    } catch (const device::DeviceError&) {
    }
    try {
        // The clock correction in the Pluto, whoever wrote it (Settings > Radio).
        std::string raw = backend_->readAttr(device::kPhy, "xo_correction");
        raw.erase(raw.find_last_not_of(" \t\r\n") + 1);
        health.set("xo_correction_hz", Value::number(numtext::parseDouble(raw)));
    } catch (const std::exception&) {
    }
    return health;
}

// -- Wire protocol -----------------------------------------------------------

Value PlutoRig::call(const std::string& name, const Args& args) {
    if (name == "open") {
        open();
        return {};
    }
    if (name == "close") {
        close();
        return {};
    }
    if (name == "read_state") {
        return readState();
    }
    if (name.rfind("aux_", 0) == 0) {
        return auxCall(name, args);
    }
    if (name.rfind("iq_stream_", 0) == 0) {
        return iqStreamCall(name, args);
    }
    if (name == "tx_calibrate_start") {
        return txCalibrateStart(args.orDefault(0, "options", Value::map()));
    }
    if (name == "tx_calibrate_status") {
        return txCalibrateStatus();
    }
    if (name == "qtoc_decode_set") {
        return qtocDecodeSet(args.at(0, "on").asBool());
    }
    if (name == "qtoc_decode_status") {
        return qtocDecodeStatus();
    }
    if (name == "tx_calibrate_abort") {
        txCalibrateAbort();
        return {};
    }
    if (name == "set_ptt") {
        txCalRefuseWhileRunning("Senden");
        if (truthy(args.at(0, "on"))) {
            tuneYield(); // never tone and speech at once
        }
        setPtt(truthy(args.at(0, "on")), truthy(args.orDefault(1, "roger", Value::boolean(false))));
        return {};
    }
    if (name == "cw_key") {
        // age_us: how long ago the edge happened (the source measures, the network adds to it).
        // buffer_us: the remote side's network buffer; the session goes out that much later.
        const double age = finiteNumber(args.orDefault(1, "age_us", Value::number(0.0)), "age_us");
        const double buffer = finiteNumber(args.orDefault(2, "buffer_us", Value::number(0.0)), "buffer_us");
        const auto t = std::chrono::steady_clock::now() -
                       std::chrono::microseconds(std::int64_t(std::clamp(age, 0.0, 1e6)));
        if (truthy(args.at(0, "down"))) {
            tuneYield();
        }
        cwKey(truthy(args.at(0, "down")), t, std::clamp(buffer, 0.0, kCwNetBufferMaxS * 1e6) / 1e6);
        return {};
    }
    if (name == "ptt_relay_ports") {
        // The modules on the computer of this rig: on the network the PC lists those of
        // the service's computer, where the rig switches them.
        std::vector<std::string> ports;
        for (const Value& port : args.orDefault(0, "ports", Value::list()).items()) {
            if (port.kind() == Value::Kind::String) {
                ports.push_back(port.asString());
            }
        }
        std::vector<Value> out;
        for (const device::RelayModuleFound& found : device::findRelayModules(ports)) {
            Value entry = Value::map();
            entry.set("kind", Value::string(core::relayKindName(found.kind)));
            entry.set("id", Value::string(found.id));
            entry.set("relays", Value::integer(found.relays));
            out.push_back(std::move(entry));
        }
        return Value::list(std::move(out));
    }
    if (name == "ptt_relay_gpo") {
        const Value gpo = args.orDefault(0, "gpo", Value::integer(0));
        return relayGpo(gpo.isNumber() ? int(gpo.asDouble()) : 0,
                        truthy(args.orDefault(1, "on", Value::boolean(false))));
    }
    if (name == "ptt_switch_test") {
        return Value::boolean(pttSwitchTest(finiteNumber(args.orDefault(0, "seconds", Value::number(0.5)), "seconds"),
                                            args.orDefault(1, "module", Value::string("")).asString()));
    }
    if (name == "set_frequency") {
        txCalRefuseWhileRunning("Frequenzwechsel");
        setFrequency(finiteNumber(args.at(0, "hz"), "Frequenz"));
        // jump: a memory recall, the zoom section follows like after a VFO button.
        if (truthy(args.orDefault(1, "jump", Value::boolean(false)))) {
            std::lock_guard lock(mutex_);
            followZoomAfterVfoJump();
        }
        return {};
    }
    if (name == "set_rig_mode") {
        setRigMode(textOf(args.at(0, "rig_mode")));
        return {};
    }
    if (name == "read_sweep") {
        std::lock_guard lock(mutex_);
        std::optional<dsp::Sweep> sweep;
        sweep.swap(sweep_);
        return sweep ? sweep->toRecord() : Value::null();
    }
    if (name == "rx_settings") {
        return rxSettings();
    }
    if (name == "set_rx") {
        setRx(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "scope_settings") {
        return scopeSettings();
    }
    if (name == "set_scope") {
        setScope(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "read_detail_view") {
        const double div = finiteNumber(args.orDefault(0, "wave_div_ms", Value::integer(300)), "wave_div_ms");
        const double ifView = finiteNumber(args.orDefault(1, "if_view_hz", Value::number(0.0)), "if_view_hz");
        const double audioView = finiteNumber(args.orDefault(2, "audio_view_hz", Value::number(0.0)), "audio_view_hz");
        return readDetailView(static_cast<int>(div), ifView, audioView);
    }
    if (name == "snr_db") {
        std::lock_guard lock(mutex_);
        if (!chain_) {
            return Value::null();
        }
        // If the chain is busy computing, the last value (asked five times per second).
        std::unique_lock chainLock(chainMutex_, std::try_to_lock);
        if (chainLock.owns_lock()) {
            snrCache_ = chain_->snrShownDb(); // the display value
        }
        return snrCache_ ? Value::number(*snrCache_) : Value::null();
    }
    if (name == "stream_status") {
        return streamStatus();
    }
    if (name == "device_health") {
        return deviceHealth();
    }
    if (name == "tuning_range_hz") {
        const auto [low, high] = tuningRange();
        return Value::tuple({Value::number(low), Value::number(high)});
    }
    if (name == "tx_frequency_hz") {
        // In the display's scale (downlink); the uplink is computed only by the transmit branch.
        return Value::integer(txFrequencyHz());
    }
    if (name == "vfo_settings") {
        return vfoSettings();
    }
    if (name == "set_vfo") {
        setVfo(textOf(args.at(0, "key")), args.orDefault(1, "value", Value::null()));
        return {};
    }
    if (name == "set_vfo_frequency") {
        setVfoFrequency(textOf(args.at(0, "vfo")), finiteNumber(args.at(1, "hz"), "Frequenz"));
        return {};
    }
    if (name == "band_info") {
        return bandInfo();
    }
    if (name == "read_audio") {
        const double timeout = finiteNumber(args.orDefault(0, "timeout", Value::number(0.1)), "timeout");
        return Value::bytes(readAudio(timeout));
    }
    if (name == "start_iq_recording") {
        const std::string path = textOf(args.at(0, "path"));
        const std::string note = textOf(args.orDefault(1, "note", Value::string("")));
        return Value::string(startIqRecording(path, note));
    }
    if (name == "stop_iq_recording") {
        stopIqRecording();
        return {};
    }
    if (name == "iq_record_start") {
        const std::string base = textOf(args.at(0, "base"));
        const auto bits = static_cast<int>(finiteNumber(args.orDefault(1, "bits", Value::integer(16)), "bits"));
        const auto split = static_cast<std::int64_t>(
            finiteNumber(args.orDefault(2, "split_bytes", Value::integer(0)), "split_bytes"));
        return Value::string(iqRecordStart(base, bits, split));
    }
    if (name == "iq_record_stop") {
        iqRecordStop();
        return {};
    }
    if (name == "iq_play_start") {
        iqPlayStart(textOf(args.at(0, "path")));
        return iqStatus();
    }
    if (name == "iq_play_stop") {
        iqPlayStop();
        return {};
    }
    if (name == "iq_status") {
        return iqStatus();
    }
    if (name == "auto_vfo_start") {
        autoVfoStart();
        return {};
    }
    if (name == "auto_vfo_cancel") {
        autoVfoCancel();
        return {};
    }
    if (name == "auto_vfo_status") {
        return autoVfoStatus();
    }
    if (name == "auto_rit_set") {
        autoRitSet(truthy(args.at(0, "on")));
        return {};
    }
    if (name == "auto_rit_status") {
        return autoRitStatus();
    }
    if (name == "tx_power_dbm_now") {
        return Value::number(txPowerDbmNow());
    }
    if (name == "tx_settings") {
        return txSettings();
    }
    if (name == "set_tx") {
        setTx(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "tx_meter") {
        return txMeter();
    }
    if (name == "tx_bandwidth_now") {
        return Value::string(txBandwidthNow());
    }
    if (name == "tx_passband_now") {
        const auto [low, high] = txPassbandNow();
        return Value::tuple({Value::number(low), Value::number(high)});
    }
    if (name == "submit_tx_audio") {
        const Value rate = args.orDefault(1, "rate_hz", Value::integer(kHandoverRateHz));
        return Value::integer(submitTxAudio(args.at(0, "pcm").asString(), int(rate.asInt())));
    }
    if (name == "set_tx_offset") {
        setTxOffset(finiteNumber(args.at(0, "hz"), "hz"));
        return {};
    }
    if (name == "set_beacon_correction") {
        setBeaconCorrection(args.at(0, "on").asBool());
        return {};
    }
    if (name == "set_ptt_timer") {
        setPttTimer(finiteNumber(args.at(0, "seconds"), "seconds"));
        return {};
    }
    if (name == "set_tx_scope_interval") {
        // A load brake for the waterfall while transmitting (Python, Pi). The
        // C++ core computes the waterfall while transmitting without throttling; the
        // value is accepted so that LogRunner can set it.
        finiteNumber(args.at(0, "seconds"), "seconds");
        return {};
    }
    if (name == "beacon_status") {
        return beaconStatus();
    }
    if (name == "beacon_text") {
        return beaconText();
    }
    if (name == "multimedia_beacon") {
        return multimediaBeacon();
    }
    if (name == "rade_status") {
        return radeStatus();
    }
    if (name == "set_rade_catch") {
        setRadeCatch(args.at(0, "on").asBool());
        return {};
    }
    if (name == "read_beacon_view") {
        return readBeaconView();
    }
    if (name == "pin_beacon") {
        const Value frame = args.orDefault(1, "frame_offset_hz", Value::null()); // copy: the fallback is a temporary
        const std::optional<double> frameOffset = frame.isNull()
                                                      ? std::nullopt
                                                      : std::optional<double>(finiteNumber(frame, "frame_offset_hz"));
        return Value::number(pinBeacon(finiteNumber(args.at(0, "downlink_hz"), "downlink_hz"), frameOffset));
    }
    if (name == "pin_beacon_offset") {
        pinBeaconOffset(finiteNumber(args.at(0, "offset_hz"), "offset_hz"));
        return {};
    }
    if (name == "unpin_beacon") {
        unpinBeacon();
        return {};
    }
    if (name == "beacon_pin_offset") {
        const std::optional<double> offset = beaconPinOffset();
        return offset ? Value::number(*offset) : Value::null();
    }
    if (name == "s_meter") {
        return sMeter();
    }
    if (name == "band_snapshot") {
        return bandSnapshot(finiteNumber(args.at(0, "downlink_hz"), "downlink_hz"),
                            finiteNumber(args.at(1, "width_hz"), "width_hz"),
                            finiteNumber(args.orDefault(2, "around_hz", Value::number(40'000.0)), "around_hz"));
    }
    if (name == "level_vs_beacon_db") {
        const std::optional<double> db = levelVsBeaconDb(finiteNumber(args.at(0, "downlink_hz"), "downlink_hz"),
                                                         finiteNumber(args.at(1, "width_hz"), "width_hz"));
        return db ? Value::number(*db) : Value::null();
    }
    throw attributeError("'PlutoRig' object has no attribute '" + name + "'");
}

Value PlutoRig::get(const std::string& name) {
    if (name == "allow_tx") {
        return Value::boolean(allowTx_);
    }
    if (name == "simplex") {
        return Value::boolean(config_.flag("simplex"));
    }
    if (name == "describe") {
        return Value::string(describe_);
    }
    if (name == "level_dbfs") {
        std::lock_guard lock(mutex_);
        if (!chain_) {
            return Value::number(-300.0);
        }
        std::unique_lock chainLock(chainMutex_, std::try_to_lock);
        if (chainLock.owns_lock()) {
            levelCache_ = chain_->levelDbfs();
        }
        return Value::number(levelCache_);
    }
    if (name == "beacon_downlink_hz") {
        std::lock_guard lock(mutex_);
        return tracker_ ? Value::number(tracker_->beacon().downlinkHz) : Value::null();
    }
    if (name == "beacon_offset_hz") {
        std::lock_guard lock(mutex_);
        return Value::number(tracker_ ? tracker_->state().offsetHz : 0.0);
    }
    if (name == "beacon_locked") {
        return Value::boolean(beaconLocked());
    }
    if (name == "tx_audio_pending") {
        return Value::integer(std::int64_t(txFeed_.pending()));
    }
    throw attributeError("'PlutoRig' object has no attribute '" + name + "'");
}

std::shared_ptr<Audio> PlutoRig::openAudio(int rateHz, bool withoutVolume) {
    return std::make_shared<PlutoAudio>(shared_from_this(), rateHz, withoutVolume);
}

} // namespace styxmtr::rig
