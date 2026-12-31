// Beacon in the rig: tracking, correction, beacon view, pinning by click and
// S-meter. Port of plutotrx/rig_parts/beacon.py and the parts of
// receive.py (s_meter, _mit_s9_bezug) and scope.py (level_vs_beacon_db) (the Python predecessor
// in the AdalmPluto project).
#include "rig/pluto_rig.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>

#include <QString>

#include "core/numtext.h"
#include "dsp/npy.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

constexpr double kBeaconMeasureMaxS = 1.0;

// The beacon view: +-25 kHz around the beacon (rig_parts/common.py uses
// 100 kHz), 4000 points, about 5 frames per second,
// and only while someone asks for it.
constexpr double kBeaconViewSpanHz = 50'000.0;
constexpr int kBeaconViewPoints = 4000;
constexpr int kBeaconViewNfft = 32'768;
constexpr double kBeaconViewFps = 5.0;
constexpr double kBeaconViewIdleS = 3.0;
constexpr int kBeaconViewAutoscaleEvery = 10;
// S-meter: beacon = S9, 6 dB per S unit; the reference in the waterfall glides over 5 s
// and only jumps from 0.5 dB on. The beacon's level is its channel power spread
// over its width (Spectrum::channelPerBinDbfs), not its strongest bin: the BPSK
// beacon keeps its channel power, but its spectrum changes shape with the data,
// and the strongest bin swung with it. Measured on two recordings of the middle
// beacon (16.12.2026): in 2-s means the peak bin spread over 1.5 dB, the channel
// power over 0.5 dB; the new S9 line lies 2 dB (8192 bins) to 4 dB (32768 bins)
// below the old one.
constexpr double kSUnitDb = 6.0;
constexpr double kS9TauS = 5.0;
constexpr double kS9HoldDb = 0.5;
// Without beacon (2 m, 70 cm, 23 cm, 13 cm): S9 per
// IARU Region 1, Technical Recommendation R.1, above 144 MHz -93 dBm (5 uV into
// 50 ohms); for 30 to 144 MHz there is no definition, so no reference there.
constexpr double kS9VhfDbm = -93.0;
constexpr double kS9VhfFromHz = 144e6;
constexpr double kS9HfDbm = -73.0; // the same recommendation, below 30 MHz
constexpr double kS9HfToHz = 30e6;
// Nominal value, UNVERIFIED: input level in dBm that the Pluto at 0 dB
// gain sees as 0 dBFS (full-scale tone). Not measured; how far
// one's own device deviates is compensated by the level correction in the settings.
constexpr double kRxFullScaleDbm = -10.0;
// Losses of the beacon measurement go to the log at most every ten seconds.
constexpr double kLossEveryS = 10.0;

double seconds(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double>(t.time_since_epoch()).count();
}

double round1(double x) {
    return std::nearbyint(x * 10.0) / 10.0;
}

double round2(double x) {
    return std::nearbyint(x * 100.0) / 100.0;
}

Value optionalNumber(std::optional<double> value) {
    return value ? Value::number(*value) : Value::null();
}

// time.time(): the frames of the multimedia beacon carry the wall clock.
double wallSeconds() {
    return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace

// Creates tracking and beacon view; in open, under mutex_, after chain and waterfall.
void PlutoRig::buildBeacon() {
    std::lock_guard chainLock(chainMutex_);
    dsp::BeaconOptions options;
    options.lnbLoHz = qo100LnbHz();
    options.beaconKey = config_.text("reference_beacon");
    options.searchHz = config_.number("beacon_search_span_hz") / 2.0;
    options.timeConstantS = config_.number("beacon_time_constant_s");
    // At most 1 s (like BEACON_MEASURE_MAX_S in PlutoTRX): older
    // AdalmPluto.json files still carry 4 s. Then the simultaneous beacon correction
    // holds RADE back by about 6.5 s and corrects the LNB wobble too coarsely; on the Mac
    // RADE locked 12 s too late and sounded unintelligible.
    options.measureSeconds = std::min(config_.number("beacon_measure_seconds"), kBeaconMeasureMaxS);
    options.pllBandwidthHz = config_.number("beacon_pll_bandwidth_hz");
    tracker_ = std::make_shared<dsp::BeaconTracker>(rateHz_, rxLoHz_, options);
    if (pin_) {
        tracker_->pin(pin_->first, pin_->second);
    }
    // As long as the loop is locked, the chain tunes after it.
    // On a direct band it rests together with the measurement; the check for the
    // band is therefore in the query, not here.
    pllSource_ = [this, tracker = tracker_]() -> std::shared_ptr<const std::vector<std::pair<double, double>>> {
        if (directNow_ || !beaconCorrection_) {
            return nullptr;
        }
        return tracker->lockedPllTrack();
    };
    chain_->setPllSource(pllSource_);
    attachFineSource();
    iqIndex_ = 0;
    beaconView_ = std::make_unique<dsp::Spectrum>(
        rateHz_, rxLoHz_, qo100LnbHz(), kBeaconViewPoints, kBeaconViewSpanHz, tracker_->beacon().downlinkHz,
        kBeaconViewNfft, int(std::max(1L, dsp::pyRound(rateHz_ / kBeaconViewNfft / kBeaconViewFps))));
    beaconSweep_.reset();
    beaconViewCount_ = 0;
    glide_.reset();
    rxLoFollowSince_.reset();
    resetS9();
    // The multimedia beacon always runs along on QO-100.
    attachMultimedia();
}

// Simultaneous beacon correction in RADE: the raw measurements with their position in the
// stream, the audio held back until the matching measurement is there.
// On a direct band there is no beacon and therefore no source.
void PlutoRig::attachFineSource() {
    std::lock_guard chainLock(chainMutex_);
    if (!chain_ || !tracker_) {
        return;
    }
    const std::optional<double> delay = dsp::fineDelayFor(double(tracker_->blockLen()) / tracker_->measureRateHz());
    if (direct_ || !beaconCorrection_) {
        chain_->setFineSource({}, delay);
        return;
    }
    chain_->setFineSource([tracker = tracker_] { return tracker->fineTrackShared(); }, delay);
}

// Beacon correction on or off, without reconnecting. Off: chain and waterfall
// go to offset 0 right away, the fine tracking (PLL, RADE) is detached. The
// measurement continues; it provides beacon view, S9 reference and MM beacon. On: the
// gliding starts over and leads to the next locked measurement.
void PlutoRig::setBeaconCorrection(bool on) {
    {
        std::lock_guard lock(mutex_);
        if (beaconCorrection_ == on) {
            return;
        }
        beaconCorrection_ = on;
        glide_.reset();
        std::lock_guard chainLock(chainMutex_);
        pendingChainBeaconOffset_.reset();
        pendingViewBeaconOffset_.reset();
        if (!on) {
            if (chain_) {
                chain_->setBeaconOffset(0.0);
            }
            if (spectrum_) {
                spectrum_->setBeaconOffset(0.0);
            }
        }
    }
    attachFineSource();
    log::info(log::kRig, on ? "Bakenkorrektur an" : "Bakenkorrektur aus");
}

// Attaches the receiver to the new tracker; the content persists across
// device changes and lies in the same folder as with Python.
void PlutoRig::attachMultimedia() {
    if (!tracker_ || mmReceiver_) {
        return;
    }
    if (!mmContent_) {
        mmContent_ = std::make_shared<dsp::mmcontent::BeaconContent>(
            std::filesystem::path(QString::fromStdString(core::configDir()).toStdWString()) / "mmbeacon");
    }
    mmReceiver_ = std::make_shared<dsp::mmbeacon::Receiver>(
        rateHz_, [content = mmContent_](const dsp::hsframe::Frame& frame) { content->add(frame, wallSeconds()); });
    tracker_->setMultimedia(mmReceiver_);
}

// Ends the multimedia beacon's processing thread (on close) and
// stores partial files right away, not only after ten seconds.
void PlutoRig::detachMultimedia() {
    if (tracker_) {
        tracker_->setMultimedia(nullptr);
    }
    std::shared_ptr<dsp::mmbeacon::Receiver> receiver;
    receiver.swap(mmReceiver_);
    if (receiver) {
        receiver->stop();
    }
    if (mmContent_) {
        mmContent_->flush();
    }
}

// The multimedia beacon (multimedia_beacon): qo100 while a device is open,
// plus the receiver's state and the content: spots, skimmer,
// spectra, files. What has been read stays after closing.
Value PlutoRig::multimediaBeacon() {
    std::shared_ptr<dsp::mmbeacon::Receiver> receiver;
    std::shared_ptr<dsp::mmcontent::BeaconContent> content;
    bool qo100 = false;
    {
        std::lock_guard lock(mutex_);
        qo100 = open_ && tracker_ != nullptr && !direct_;
        receiver = mmReceiver_;
        content = mmContent_;
    }
    Value out = Value::map();
    out.set("qo100", Value::boolean(qo100));
    if (receiver && qo100) {
        const dsp::mmbeacon::ReceiverStatus st = receiver->status();
        out.set("in_band", Value::boolean(st.inBand));
        out.set("active", Value::boolean(st.active));
        out.set("synced", Value::boolean(st.synced));
        out.set("last_frame_age_s", optionalNumber(st.lastFrameAgeS));
        out.set("mer_db", optionalNumber(st.merDb));
        out.set("freq_hz", optionalNumber(st.freqHz));
        out.set("blocks", Value::integer(st.blocks));
        out.set("dropped_blocks", Value::integer(st.droppedBlocks));
        out.set("candidates", Value::integer(st.candidates));
        out.set("compute_s", Value::number(st.computeS));
    }
    if (content) {
        const Value inner = content->status();
        for (std::size_t i = 0; i < inner.keys().size(); ++i) {
            out.set(inner.keys()[i], inner.items()[i]);
        }
    }
    return out;
}

// The beacon thread: computes what the processing thread has stored. The correction
// only acts on reception (display and audio), never on the uplink.
void PlutoRig::beaconLoop() {
    threads::nameCurrentThread("plutotrx-bake");
    std::shared_ptr<dsp::BeaconTracker> tracker;
    {
        std::lock_guard lock(mutex_);
        tracker = tracker_;
        glide_.reset();
    }
    if (!tracker) {
        return;
    }
    const dsp::RxChain* served = nullptr;
    std::int64_t dropped = tracker->dropped();
    int restarts = tracker->pllStatus(false).restarts;
    int limited = tracker->state().limited;
    bool wasLocked = tracker->pllStatus(false).locked;
    int lostLocks = 0;
    double lastReport = 0.0;
    while (!stopping_) {
        std::optional<dsp::BeaconState> state;
        try {
            state = tracker->work();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Bakenmessung beendet: ") + error.what());
            return;
        }
        const double now = seconds(std::chrono::steady_clock::now());
        std::optional<double> newLo;
        bool recording = false;
        {
            std::lock_guard lock(iqMutex_); // not under mutex_
            recording = iqWriter_ != nullptr;
        }
        {
            std::lock_guard lock(mutex_);
            // Beacon correction off: measurement continues, but nothing glides.
            if (state && state->locked() && beaconCorrection_) {
                // Gliding into the reception, the waterfall takes the measurement as it comes.
                glide_.measured(state->offsetHz, state->driftHzS, now);
                // On a direct band no beacon correction applies.
                // Pending for the next block: under mutex_ nobody
                // waits for the computation (every 20 ms).
                if (spectrum_ && !direct_ && beaconCorrection_) {
                    pendingViewBeaconOffset_ = state->offsetHz;
                }
            }
            std::optional<double> value = glide_.step(now);
            dsp::RxChain* current = chain_.get();
            if (current != nullptr && current != served && glide_.appliedHz()) {
                // A newly built chain gets the state immediately.
                value = glide_.appliedHz();
            }
            if (current != nullptr && value && !direct_ && beaconCorrection_) {
                pendingChainBeaconOffset_ = *value;
                served = current;
            }
            applyPendingIfFree();
            if (state && state->locked()) {
                newLo = rxLoFollow(state->offsetHz, now, recording);
            }
        }
        if (newLo) {
            tracker->setLo(*newLo); // outside of mutex_, like pin
            newLo.reset();
        }
        beaconViewFollow();
        // Measurement losses and loop dropouts, at most every 10 s.
        const dsp::PllStatus pll = tracker->pllStatus(false);
        if (wasLocked && !pll.locked) {
            ++lostLocks;
        }
        wasLocked = pll.locked;
        if (now - lastReport >= kLossEveryS) {
            const std::int64_t droppedNow = tracker->dropped();
            const std::int64_t newDrops = droppedNow - dropped;
            const int newRestarts = pll.restarts - restarts;
            const int limitedNow = tracker->state().limited;
            const int newLimited = limitedNow - limited;
            if (newDrops != 0 || newRestarts != 0 || lostLocks != 0 || newLimited != 0) {
                log::info(log::kRig, "Bake: " + std::to_string(newDrops) + " Blöcke entgangen, Feinnachführung " +
                                         std::to_string(lostLocks) + "-mal ausgesetzt, " + std::to_string(newRestarts) +
                                         "-mal neu angelaufen, " + std::to_string(newLimited) +
                                         " Messungen nur begrenzt gewertet");
            }
            dropped = droppedNow;
            restarts = pll.restarts;
            limited = limitedNow;
            lostLocks = 0;
            lastReport = now;
        }
        // The processing thread stores every 31 to 49 ms; waiting 20 ms is enough.
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}

// Feeds the beacon waterfall, only while someone asks for it.
void PlutoRig::feedBeaconView(const dsp::CVec& block) {
    if (!beaconView_ ||
        std::chrono::duration<double>(std::chrono::steady_clock::now() - beaconViewAsked_).count() > kBeaconViewIdleS) {
        return;
    }
    const std::optional<dsp::Sweep> picture = beaconView_->feed(block);
    if (!picture) {
        return;
    }
    ++beaconViewCount_;
    if (beaconViewCount_ % kBeaconViewAutoscaleEvery == 1) {
        // For the next frame: the beacon should be in it.
        beaconView_->autoscale(*picture);
    }
    beaconSweep_ = std::pair(*picture, beaconView_->beaconOffsetHz());
}

// Sets the beacon view's axis to the search's current offset, even
// when unlocked, because the view is there to check where the search currently is.
void PlutoRig::beaconViewFollow() {
    std::lock_guard lock(mutex_);
    if (!tracker_ || !beaconView_) {
        return;
    }
    const double offset = tracker_->state().offsetHz;
    if (beaconView_->beaconOffsetHz() != offset) {
        beaconView_->setBeaconOffset(offset);
    }
}

std::string PlutoRig::beaconRangeVeto(double dialHz) const {
    if (tracker_ && tracker_->state().locked()) {
        if (const auto veto = qo100::lockedBeaconVeto(dialHz)) {
            return *veto;
        }
    }
    return {};
}

bool PlutoRig::beaconLocked() {
    std::lock_guard lock(mutex_);
    return tracker_ && tracker_->state().locked();
}

void PlutoRig::resetS9() {
    s9Smooth_.reset();
    s9Held_.reset();
}

// Attaches the S9 reference point to the pass: the beacon's channel power per
// bin, smoothed. No reference without a locked beacon.
// S9 in dBFS on a direct band: dBm = dBFS - gain + nominal value +
// correction, so conversely dBFS = dBm + gain - nominal value - correction.
std::optional<double> PlutoRig::directS9Dbfs() const {
    const bool hf = double(freqHz_) <= kS9HfToHz;
    if (!direct_ || (!hf && double(freqHz_) < kS9VhfFromHz)) {
        return std::nullopt;
    }
    return (hf ? kS9HfDbm : kS9VhfDbm) + levelGainDb_.load() - kRxFullScaleDbm - rx_.levelOffsetDb;
}

dsp::Sweep PlutoRig::withS9(dsp::Sweep sweep) {
    if (direct_) {
        resetS9();
        if (const std::optional<double> s9 = directS9Dbfs(); s9 && spectrum_) {
            sweep.s9BelowRefDb = round2(spectrum_->refDbfs() - *s9);
        }
        return sweep;
    }
    if (!tracker_ || !spectrum_ || !tracker_->state().locked()) {
        resetS9();
        return sweep;
    }
    const qo100::Beacon& beacon = tracker_->beacon();
    const double width = beacon.bandwidthHz != 0.0 ? beacon.bandwidthHz : 1'000.0;
    const std::optional<double> level = spectrum_->channelPerBinDbfs(beacon.downlinkHz, width);
    if (!level) {
        return sweep;
    }
    const auto now = std::chrono::steady_clock::now();
    if (!s9Smooth_ || !s9Held_) {
        s9Smooth_ = *level;
        s9Held_ = *level;
    } else {
        const double dt = std::max(0.0, std::chrono::duration<double>(now - s9Time_).count());
        const double share = dt > 0.0 ? 1.0 - std::exp(-dt / kS9TauS) : 0.0;
        *s9Smooth_ += share * (*level - *s9Smooth_);
        if (std::abs(*s9Smooth_ - *s9Held_) > kS9HoldDb) {
            s9Held_ = s9Smooth_;
        }
    }
    s9Time_ = now;
    sweep.s9BelowRefDb = round2(spectrum_->refDbfs() - *s9Held_);
    return sweep;
}

Value PlutoRig::beaconStatus() {
    std::lock_guard lock(mutex_);
    Value status = Value::map();
    // On a direct band there is no beacon: empty as without a device.
    if (!tracker_ || direct_) {
        return status;
    }
    const dsp::BeaconState state = tracker_->state();
    const dsp::PllStatus pll = tracker_->pllStatus(false);
    status.set("lock", Value::string(state.lock));
    status.set("locked", Value::boolean(state.locked()));
    status.set("offset_hz", Value::number(state.offsetHz));
    status.set("drift_hz_s", Value::number(state.driftHzS));
    // Beacon S/N for the S plot: only once the coarse search has found the beacon;
    // before that the narrow block measures somewhere in the noise.
    const bool onBeacon = state.locked() || tracker_->coarseFound();
    status.set("snr_db", onBeacon && state.snrDb ? Value::number(round1(*state.snrDb)) : Value::null());
    status.set("measurements", Value::integer(state.measurements));
    status.set("rejected", Value::integer(state.rejected));
    status.set("beacon", Value::string(tracker_->beacon().name));
    status.set("beacon_key", Value::string(tracker_->beacon().key));
    status.set("pinned", Value::boolean(tracker_->pinned()));
    status.set("checked", Value::boolean(tracker_->verifies()));
    status.set("confidence", Value::number(state.confidence));
    status.set("verified", Value::boolean(state.verified));
    status.set("raw_offset_hz", optionalNumber(state.rawOffsetHz));
    status.set("applied_offset_hz", optionalNumber(glide_.appliedHz()));
    status.set("correction", Value::boolean(beaconCorrection_));
    status.set("pll", Value::boolean(pll.present));
    status.set("pll_locked", Value::boolean(pll.locked));
    status.set("pll_quality", Value::number(pll.quality));
    status.set("pll_offset_hz", optionalNumber(pll.offsetHz));
    status.set("pll_restarts", Value::integer(pll.restarts));
    return status;
}

namespace {

Value messageValue(const dsp::BeaconMessage& m) {
    Value msg = Value::map();
    msg.set("kind", Value::string(m.kind));
    msg.set("block", Value::string(m.block));
    Value lines = Value::list();
    for (const std::string& line : m.lines) {
        lines.append(Value::string(line));
    }
    msg.set("lines", lines);
    msg.set("corrected", Value::integer(m.corrected));
    msg.set("received_at", Value::number(m.receivedAt));
    return msg;
}

} // namespace

// The text of the middle beacon (beacon_text): per block the most recently read
// frame, plus the newest one and the counters. Empty without a device.
Value PlutoRig::beaconText() {
    std::shared_ptr<dsp::BeaconTracker> tracker;
    {
        std::lock_guard lock(mutex_);
        if (!direct_) {
            tracker = tracker_;
        }
    }
    Value out = Value::map();
    if (!tracker) {
        return out;
    }
    const dsp::BeaconTextStatus st = tracker->textStatus();
    out.set("timing", Value::boolean(st.timing));
    out.set("frames_uncoded", Value::integer(st.framesUncoded));
    out.set("frames_fec", Value::integer(st.framesFec));
    out.set("failed", Value::integer(st.failed));
    out.set("latest", st.latest ? messageValue(*st.latest) : Value::null());
    Value blocks = Value::map();
    for (const auto& [key, msg] : st.blocks) {
        blocks.set(key, messageValue(msg));
    }
    out.set("blocks", blocks);
    return out;
}

Value PlutoRig::readBeaconView() {
    std::lock_guard lock(mutex_);
    beaconViewAsked_ = std::chrono::steady_clock::now(); // only the request wakes the view
    if (!beaconSweep_ || !tracker_ || direct_) {
        return Value::null();
    }
    const auto& [picture, offset] = *beaconSweep_;
    Value view = Value::map();
    view.set("low_hz", Value::number(picture.lowHz()));
    view.set("high_hz", Value::number(picture.highHz()));
    view.set("points", Value::bytes(picture.points));
    view.set("offset_hz", Value::number(offset));
    view.set("beacon_hz", Value::number(tracker_->beacon().downlinkHz));
    view.set("pinned", Value::boolean(tracker_->pinned()));
    view.set("lock", Value::string(tracker_->state().lock));
    return view;
}

// The beacon is where the operator clicked. If a view with
// offset O shows the beacon at d, it lies in the IF at d - LNB - O; the
// reference N belongs there, so the new offset is N - d + O.
double PlutoRig::pinBeacon(double downlinkHz, std::optional<double> frameOffsetHz) {
    std::shared_ptr<dsp::BeaconTracker> tracker;
    double offset = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (!tracker_ || !beaconView_) {
            throw rigError("Rig ist nicht offen");
        }
        refuseOnDirectBand("Bake festlegen");
        tracker = tracker_;
        const double frame = frameOffsetHz ? *frameOffsetHz : beaconView_->beaconOffsetHz();
        const double half = beaconView_->spanHz() / 2.0;
        const double center = beaconView_->centerHz();
        if (std::abs(downlinkHz - center) > half) {
            throw valueError(numtext::fixed(downlinkHz / 1e6, 6) + " MHz liegt nicht im Bakenbild (" +
                             numtext::fixed((center - half) / 1e6, 6) + " bis " +
                             numtext::fixed((center + half) / 1e6, 6) + " MHz)");
        }
        offset = tracker->beacon().downlinkHz - downlinkHz + frame;
    }
    // Outside of mutex_: pin waits for the beacon thread.
    tracker->pin(offset, true);
    {
        std::lock_guard lock(mutex_);
        // For reconnecting, the value no longer counts as freshly clicked.
        pin_ = std::pair(offset, false);
    }
    beaconViewFollow();
    return offset;
}

void PlutoRig::pinBeaconOffset(double offsetHz) {
    std::shared_ptr<dsp::BeaconTracker> tracker;
    {
        std::lock_guard lock(mutex_);
        pin_ = std::pair(offsetHz, false);
        tracker = tracker_;
    }
    if (tracker) {
        tracker->pin(offsetHz, false); // search narrowly first, the LNB may have drifted
    }
}

void PlutoRig::unpinBeacon() {
    std::shared_ptr<dsp::BeaconTracker> tracker;
    {
        std::lock_guard lock(mutex_);
        pin_.reset();
        tracker = tracker_;
    }
    if (tracker) {
        tracker->unpin();
    }
}

std::optional<double> PlutoRig::beaconPinOffset() {
    std::shared_ptr<dsp::BeaconTracker> tracker;
    {
        std::lock_guard lock(mutex_);
        tracker = tracker_;
        if (!tracker) {
            return pin_ ? std::optional<double>(pin_->first) : std::nullopt;
        }
    }
    return tracker->pinnedOffsetHz();
}

// The S-meter reads the same quantity as the waterfall's S scale: the
// strongest point in the passband, against the same S9 line (QO-100: the
// smoothed channel power per bin of the beacon; direct bands from 144 MHz: -93 dBm), 6 dB per
// S unit. A carrier reads as before; free noise shows in the meter
// where it shows in the waterfall. Summing over the whole
// channel width instead (on 2 m including noise) put a free channel at S7 with a
// 3.5 kHz filter, while the waterfall showed S4.
// "db_vs_beacon" means dB above S9, as the S-meter plot and the display read it.
Value PlutoRig::sMeter() {
    std::lock_guard lock(mutex_);
    if (!chain_ || !spectrum_ || freqHz_ == 0) {
        return Value::null();
    }
    // If the chain is busy computing, the last value (asked five times per second).
    const std::string key = sMeterKey();
    std::unique_lock chainLock(chainMutex_, std::try_to_lock);
    if (!chainLock.owns_lock()) {
        if (sMeterCache_.usable(key)) {
            return sMeterCache_.value;
        }
        chainLock.lock(); // changed or too old: wait once
    }
    sMeterCache_.store(sMeterNow(), key);
    return sMeterCache_.value;
}

std::string PlutoRig::sMeterKey() {
    const bool locked = tracker_ && tracker_->state().locked();
    return std::to_string(freqHz_) + "|" + mode_ + "|" + std::to_string(rx_.levelOffsetDb) + "|" +
           std::to_string(scope_.ref) + "|" + std::to_string(scope_.range) + "|" + std::to_string(levelGainDb_.load()) +
           "|" + bandKey() + "|" + (locked ? "1" : "0") + "|" + std::to_string(rx_.filterWidth) + "|" + rx_.filter;
}

Value PlutoRig::sMeterNow() {
    if (!chain_) {
        return Value::null();
    }
    // The passband in downlink Hz: for USB above the display frequency, for LSB
    // below it, for CW, AM and FM centered on it.
    const auto [low, high] = chain_->channel().passband();
    const std::string& mode = chain_->mode();
    const double dial = double(freqHz_);
    const bool upper = mode == "USB" || mode == "USB-D" || mode == "RADE" || mode == "RADE2";
    const bool lower = mode == "LSB" || mode == "LSB-D";
    const double middle = upper ? dial + (low + high) / 2.0 : lower ? dial - (low + high) / 2.0 : dial;
    return sMeterIn(middle - (high - low) / 2.0, middle + (high - low) / 2.0);
}

Value PlutoRig::sMeterIn(double lowHz, double highHz) {
    if (!spectrum_ || highHz <= lowHz) {
        return Value::null();
    }
    std::optional<double> s9;
    if (direct_) {
        s9 = directS9Dbfs();
    } else if (tracker_ && tracker_->state().locked()) {
        const qo100::Beacon& beacon = tracker_->beacon();
        s9 = s9Held_ ? s9Held_
                     : spectrum_->channelPerBinDbfs(beacon.downlinkHz,
                                                    beacon.bandwidthHz != 0.0 ? beacon.bandwidthHz : 1'000.0);
    }
    if (!s9) {
        return Value::null(); // no reference: beacon not locked or below 144 MHz
    }
    const std::optional<double> peak = spectrum_->peakDbfs((lowHz + highHz) / 2.0, highHz - lowHz);
    if (!peak) {
        return Value::null();
    }
    const double above = *peak - *s9;
    const double units = 9.0 + above / kSUnitDb;
    Value meter = Value::map();
    meter.set("db_vs_beacon", Value::number(round1(above)));
    meter.set("s", Value::number(round1(std::min(std::max(units, 1.0), 9.0))));
    meter.set("plus_db", Value::integer(units > 9.0 ? dsp::pyRound(std::max(above, 0.0)) : 0));
    if (direct_) {
        meter.set("dbm", Value::number(round1(kS9VhfDbm + above)));
        meter.set("reference", Value::string("iaru_r1_vhf"));
    } else {
        meter.set("beacon", Value::string(tracker_->beacon().key));
    }
    return meter;
}

// Power above the local floor in a window, relative to the beacon.
std::optional<double> PlutoRig::levelVsBeaconDb(double downlinkHz, double widthHz) {
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    if (!spectrum_ || !tracker_ || !tracker_->state().locked()) {
        return std::nullopt;
    }
    const qo100::Beacon& beacon = tracker_->beacon();
    const auto signal = spectrum_->bandPowerLocal(downlinkHz, widthHz);
    const auto reference = spectrum_->bandPowerLocal(beacon.downlinkHz,
                                                     beacon.bandwidthHz != 0.0 ? beacon.bandwidthHz : 1'000.0);
    if (!signal || !reference) {
        return std::nullopt;
    }
    return 10.0 * std::log10(*signal / *reference);
}

// The bins of a window and the median of its surroundings, raw, for
// measurements that average over time (band_snapshot, path checker). Nothing
// without a spectrum or outside the sampled range.
std::optional<std::pair<dsp::DVec, double>> PlutoRig::bandSnapshotRaw(double downlinkHz, double widthHz,
                                                                      double aroundHz) {
    std::lock_guard lock(mutex_);
    std::lock_guard chainLock(chainMutex_);
    if (!spectrum_ || spectrum_->lastPower().empty()) {
        return std::nullopt;
    }
    const dsp::DVec& power = spectrum_->lastPower();
    const double middle = spectrum_->basebandOf(downlinkHz);
    const double bin = spectrum_->binHz();
    const int nfft = spectrum_->nfft();
    const auto places = [&](double width) -> std::optional<std::pair<int, int>> {
        int a = int((middle - width / 2.0) / bin + nfft / 2.0);
        int b = int((middle + width / 2.0) / bin + nfft / 2.0) + 1;
        a = std::max(a, 0);
        b = std::min(b, nfft);
        if (b - a < 1) {
            return std::nullopt;
        }
        return std::make_pair(a, b);
    };
    const auto window = places(widthHz);
    const auto around = places(aroundHz);
    if (!window || !around) {
        return std::nullopt;
    }
    dsp::DVec bins(power.begin() + window->first, power.begin() + window->second);
    const double med = dsp::npy::median(
        std::vector<double>(power.begin() + around->first, power.begin() + around->second));
    return std::make_pair(std::move(bins), med);
}

Value PlutoRig::bandSnapshot(double downlinkHz, double widthHz, double aroundHz) {
    const auto raw = bandSnapshotRaw(downlinkHz, widthHz, aroundHz);
    if (!raw) {
        return Value::null();
    }
    std::string data(raw->first.size() * sizeof(double), char(0));
    std::memcpy(data.data(), raw->first.data(), data.size());
    return Value::tuple(
        {Value::ndarray("<f8", {std::int64_t(raw->first.size())}, std::move(data)), Value::number(raw->second)});
}

} // namespace styxmtr::rig
