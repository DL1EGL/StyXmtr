#include "dsp/txchain.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/bands.h"
#include "core/numtext.h"
#include "core/qo100.h"
#include "base/log.h"

namespace styxmtr::dsp {

namespace {

std::string ssbSide(const std::string& mode) {
    return mode == "USB" || mode == "LSB" ? mode : "USB";
}

std::string modeList() {
    std::string out;
    for (const std::string& m : txModes()) {
        out += (out.empty() ? "" : ", ") + m;
    }
    return out;
}

void checkMode(const std::string& mode) {
    if (!isTxMode(mode)) {
        throw std::invalid_argument("unbekannte Betriebsart '" + mode + "', bekannt: " + modeList());
    }
}

int smoothFactor(double deviceRateHz, double audioRateHz) {
    const double ratio = deviceRateHz / audioRateHz;
    const auto factor = static_cast<int>(pyRound(ratio));
    const double off = std::abs(deviceRateHz - factor * audioRateHz);
    if (factor < 1 || off > kRateToleranceHz) {
        const double proposal = std::ceil(ratio) * audioRateHz;
        throw std::invalid_argument(
            "Geraeterate " + numtext::fixed(deviceRateHz, 0) + " Hz ist kein ganzzahliges Vielfaches der Audiorate " +
            numtext::fixed(audioRateHz, 0) + " Hz (Verhaeltnis " + numtext::fixed(ratio, 6) + ", erlaubt sind " +
            numtext::fixed(kRateToleranceHz, 0) + " Hz daneben). Bitte eine glatte Rate waehlen, etwa " +
            numtext::fixed(proposal, 0) + " Hz");
    }
    if (off > 0.0) {
        log::info(log::kRig, "Geraeterate " + numtext::fixed(deviceRateHz, 0) + " Hz liegt " + numtext::fixed(off, 0) +
                                 " Hz neben " + std::to_string(factor) + " x " + numtext::fixed(audioRateHz, 0) +
                                 " Hz (" + numtext::fixed(off / deviceRateHz * 1e6, 1) +
                                 " ppm) - die Aufwaertsstufe nimmt den glatten Faktor, der NCO die gemessene Rate");
    }
    return factor;
}

} // namespace

TxAudioSettings txAudioSettings(const core::Config& config) {
    TxAudioSettings s;
    s.compLevel = int(config.integer("tx_comp_level"));
    s.bandwidth = config.text("tx_bandwidth");
    s.highpassHz = config.number("tx_highpass_hz");
    s.presenceDb = config.number("tx_presence_db");
    s.clipDb = config.number("tx_clip_db");
    s.limitDbfs = config.number("limiter_dbfs");
    const wire::Value& bands = config.values().get("tx_passbands");
    if (bands.isKeyed()) {
        for (std::size_t i = 0; i < bands.keys().size(); ++i) {
            const wire::Value& edges = bands.items()[i];
            // Like tx_passband_edges: anything unreadable is skipped.
            if (edges.items().size() >= 2 && edges.items()[0].isNumber() && edges.items()[1].isNumber()) {
                s.passbands[bands.keys()[i]] = {edges.items()[0].asDouble(), edges.items()[1].asDouble()};
            }
        }
    }
    return s;
}

TxChain::TxChain(double deviceRateHz, double loHz, const std::string& mode, const core::Config& config,
                 double audioRateHz)
    : config_(config), audioRate_(audioRateHz), deviceRate_(deviceRateHz), lo_(loHz),
      factor_((checkMode(mode), smoothFactor(deviceRateHz, audioRateHz))), audio_(audioRateHz, txAudioSettings(config)),
      envelope_(audioRateHz), fm_(audioRateHz), keyer_(audioRateHz), keyClock_(audioRateHz), nco_(deviceRateHz, 0.0),
      limiter_(config.number("limiter_dbfs")), drive_(std::pow(10.0, config.number("tx_drive_dbfs") / 20.0)),
      compensation_(std::pow(10.0, kBandpassHeadroomDb / 20.0)), mode_(mode) {
    audio_.clipOnEnvelope = config.flag("tx_clip_envelope");
    // Designed for the lowest edge that can be selected, so switching the level
    // never swaps a filter.
    modulator_ = std::make_unique<SsbModulator>(audioRateHz, ssbSide(mode), audio_.lowestLowHz());
    double top = 0.0;
    for (const auto& entry : audio_.passbands()) {
        top = std::max(top, entry.second.second);
    }
    narrow_ = std::make_unique<Interpolator>(audioRateHz, factor_, top + kSignalMarginHz);
    interpolator_ = narrow_.get();
    if (config.flag("tx_alc_enabled")) {
        alc_ = std::make_unique<Alc>(audioRateHz, config.number("tx_drive_dbfs"), 0.005, 0.001, 0.003, 0.050,
                                     config.number("tx_alc_release_s"));
    }
    selectInterpolator();
}

double TxChain::rfHz(double downlinkHz) const {
    if (!bands::isQo100(downlinkHz)) {
        return downlinkHz;
    }
    return qo100::downlinkToUplink(downlinkHz) - config_.txConverterLoHz();
}

void TxChain::setMode(const std::string& mode) {
    checkMode(mode);
    if (mode != mode_) {
        keyClock_.reset(); // outside CW the keyer's sample count stands still
        lastEdge_.reset();
    }
    mode_ = mode;
    if (mode == "USB" || mode == "LSB") {
        modulator_->setMode(mode);
    }
    selectInterpolator();
}

// FM is wider than any TX audio (Carson: +-8 kHz); the wide upsampler is only built
// when FM is selected.
void TxChain::selectInterpolator() {
    if (mode_ != "FM") {
        interpolator_ = narrow_.get();
        return;
    }
    if (!wide_) {
        // Sized for the larger deviation, since the deviation can be switched later.
        wide_ = std::make_unique<Interpolator>(audioRate_, factor_, kFmDeviationHz + kFmAudioHighHz + kSignalMarginHz);
    }
    interpolator_ = wide_.get();
}

void TxChain::setBandwidth(const std::string& bandwidth) {
    audio_.setBandwidth(bandwidth);
    checkModulator();
}

void TxChain::setPassband(double lowHz, double highHz, const std::string& bandwidth) {
    audio_.setPassband(lowHz, highHz, bandwidth);
    checkModulator();
}

// Rebuild the sideband filter only if an edge has moved lower.
void TxChain::checkModulator() {
    const double needed = audio_.lowestLowHz();
    if (needed >= modulator_->lowHz() - 1e-9) {
        return;
    }
    log::info(log::kRig, "Seitenbandfilter neu entworfen: untere Kante " + numtext::fixed(modulator_->lowHz(), 0) +
                             " -> " + numtext::fixed(needed, 0) + " Hz");
    modulator_ = std::make_unique<SsbModulator>(audioRate_, ssbSide(mode_), needed);
}

double TxChain::tune(double downlinkHz, double offsetHz) {
    // On a direct band the displayed frequency is the transmit frequency and the band
    // limits apply; outside the bands tx_veto says why transmitting is not allowed.
    // Both where the signal lands, without the offset compensation: it only
    // corrects the Pluto's clock.
    const bool direct = !bands::isQo100(downlinkHz);
    const auto veto = direct ? bands::txVeto(downlinkHz, mode_) : qo100::uplinkVeto(downlinkHz);
    if (veto) {
        throw std::invalid_argument("Senden auf " + numtext::fixed(downlinkHz / 1e6, 6) + " MHz: " + *veto);
    }
    const double tunedHz = downlinkHz + offsetHz;
    const double shift = (direct ? tunedHz : qo100::downlinkToUplink(tunedHz) - config_.txConverterLoHz()) - lo_;
    const double limit = deviceRate_ / 2.0 * kNcoUsableFraction;
    if (std::abs(shift) > limit) {
        std::string way;
        // On a direct band the rig moves the LO along; there is no side switch
        // there as on QO-100.
        if (!direct)
            try {
                const qo100::LoPlan other = qo100::planTxLo(deviceRate_, config_.number("tx_lo_guard_hz"), 0.8, "auto",
                                                            qo100::downlinkToUplink(tunedHz));
                const double otherLo = other.loHz - config_.txConverterLoHz();
                if (std::abs(otherLo - lo_) > 0.5) {
                    way = ". Mit dem LO " + other.side + " (" + numtext::fixed(otherLo / 1e6, 3) +
                          " MHz) waere sie erreichbar; dafuer ist der Sendestrom neu zu starten (set_lo_hz)";
                }
            } catch (const std::invalid_argument&) {
            }
        throw std::invalid_argument("NCO-Verschiebung " + std::string(shift >= 0 ? "+" : "") +
                                    numtext::fixed(shift / 1e3, 1) + " kHz liegt ausserhalb der nutzbaren +-" +
                                    numtext::fixed(limit / 1e3, 1) + " kHz. Sende-LO oder Abtastrate passen nicht" +
                                    way);
    }
    nco_.setShift(shift);
    downlinkHz_ = downlinkHz;
    offsetHz_ = offsetHz;
    return shift;
}

double TxChain::setLoHz(double loHz, bool retune) {
    lo_ = loHz;
    if (retune && downlinkHz_ != 0.0) {
        return tune(downlinkHz_, offsetHz_);
    }
    return nco_.shift();
}

void TxChain::reset() {
    audio_.reset();
    modulator_->reset();
    envelope_.reset();
    am_.reset();
    fm_.reset();
    if (alc_) {
        alc_->reset();
    }
    keyer_.reset();
    keyClock_.reset();
    timedEdges_.clear();
    lastEdge_.reset();
    narrow_->reset();
    if (wide_) {
        wide_->reset();
    }
    nco_.reset();
    limiter_.reset();
    buffer_.clear();
    underruns_ = 0;
    peak_ = 0.0;
}

void TxChain::keyAt(bool on, KeyClock::Clock::time_point t, double delayS) {
    const auto delay = std::chrono::duration_cast<KeyClock::Clock::duration>(std::chrono::duration<double>(delayS));
    // Sorted by time so that placeEdges can work from the front.
    const auto due = t + delay;
    const auto at = std::find_if(timedEdges_.begin(), timedEdges_.end(),
                                 [due](const auto& e) { return e.first > due; });
    timedEdges_.emplace(at, due, on);
    placeEdges();
}

void TxChain::cwAnchor(KeyClock::Clock::time_point now) {
    if (mode_ != "CW") {
        return;
    }
    const auto ahead = std::chrono::duration_cast<KeyClock::Clock::duration>(
        std::chrono::duration<double>(double(buffer_.size()) / deviceRate_));
    keyClock_.anchor(now + ahead, keyer_.position());
    placeEdges();
}

// An edge is placed on the sample grid only shortly before it is due, and relative to
// its spacing from the previous edge. The anchors jitter by up to 1 ms, and at the
// start of a session their moving minimum is still dropping: with the clock alone,
// the first character was off by up to 1.4 ms from the following ones. The clock
// pulls by at most kCwSlewS per edge (drift of the Pluto clock against the computer
// clock); from kCwJumpS on, the edge jumps to the clock. kCwPlaceAheadS covers one TX
// block (12.2 ms) plus the remainder in the buffer.
void TxChain::placeEdges() {
    if (!keyClock_.anchored()) {
        return;
    }
    const std::int64_t horizon = keyer_.position() + std::int64_t(kCwPlaceAheadS * audioRate_);
    const std::int64_t slew = std::llround(kCwSlewS * audioRate_);
    const std::int64_t jump = std::llround(kCwJumpS * audioRate_);
    while (!timedEdges_.empty()) {
        const auto [t, on] = timedEdges_.front();
        std::int64_t at = keyClock_.sampleFor(t);
        if (at > horizon) {
            return;
        }
        if (lastEdge_) {
            const std::int64_t relative = lastEdge_->second +
                                          std::llround(std::chrono::duration<double>(t - lastEdge_->first).count() *
                                                       audioRate_);
            const std::int64_t off = at - relative;
            if (std::abs(off) <= jump) {
                at = relative + std::clamp(off, -slew, slew);
            }
        }
        lastEdge_ = std::make_pair(t, at);
        keyer_.keyAt(on, at);
        timedEdges_.pop_front();
    }
}

CVec TxChain::ssb(const FVec& audio, bool bypassSpeech) {
    CVec z = (*modulator_)(audio);
    const auto g = static_cast<float>(drive_ * compensation_);
    for (cf& v : z) {
        v *= g;
    }
    const double clipDb = audio_.envelopeClipDb();
    if (clipDb <= 0.0 || bypassSpeech) {
        return z;
    }
    envelope_.configure(audio_.effectiveLowHz(), audio_.passbandHz().second, modulator_->mode());
    return envelope_(z, drive_, clipDb);
}

CVec TxChain::operator()(const FVec& audio, bool bypassSpeech) {
    if (downlinkHz_ == 0.0) {
        throw std::runtime_error("erst tune(), dann senden");
    }
    if (audio.empty()) {
        return {};
    }
    CVec guided;
    if (mode_ == "CW") {
        const FVec envelope = keyer_(audio.size());
        const auto g = static_cast<float>(drive_);
        guided.resize(envelope.size());
        for (std::size_t i = 0; i < envelope.size(); ++i) {
            guided[i] = cf(envelope[i] * g, 0.0f);
        }
    } else {
        FVec ready;
        if (bypassSpeech) {
            const auto g = static_cast<float>(1.0 / compensation_);
            ready.resize(audio.size());
            for (std::size_t i = 0; i < audio.size(); ++i) {
                ready[i] = audio[i] * g;
            }
        } else {
            ready = audio_(audio);
        }
        if (ready.empty()) {
            return {};
        }
        if (isCarrierMode(mode_)) {
            // AM and FM: the compensation belongs to the audio, since it determines the modulation.
            const auto c = static_cast<float>(compensation_);
            for (float& v : ready) {
                v *= c;
            }
            guided = mode_ == "AM" ? am_(ready) : fm_(ready);
            const auto g = static_cast<float>(drive_);
            for (cf& v : guided) {
                v *= g;
            }
        } else {
            guided = ssb(ready, bypassSpeech);
        }
    }
    if (alc_ && (mode_ == "USB" || mode_ == "LSB")) {
        guided = (*alc_)(guided);
        if (guided.empty()) {
            return {};
        }
    }
    CVec out = limiter_(interpolator_->shifted(guided, nco_));
    // std::abs only for values that can raise the peak; the margin covers the
    // rounding of the float result.
    double candidate = peak_ * peak_ * (1.0 - 1e-6);
    for (const cf& v : out) {
        const double re = v.real();
        const double im = v.imag();
        if (re * re + im * im >= candidate) {
            peak_ = std::max(peak_, double(std::abs(v)));
            candidate = peak_ * peak_ * (1.0 - 1e-6);
        }
    }
    return out;
}

std::pair<double, double> TxChain::readMeter() {
    const double peak = peak_;
    peak_ = 0.0;
    if (alc_ && (mode_ == "USB" || mode_ == "LSB")) {
        return {peak, alc_->readMeter()};
    }
    return {peak, 0.0};
}

std::size_t TxChain::feed(const FVec& audio, bool bypassSpeech) {
    const CVec iq = (*this)(audio, bypassSpeech);
    buffer_.insert(buffer_.end(), iq.begin(), iq.end());
    return buffer_.size();
}

// Exactly `samples` values, missing ones as zeros. A repeated piece would be a
// signal that nobody spoke.
CVec TxChain::fill(std::size_t samples) {
    CVec out(samples, cf(0.0f, 0.0f));
    const std::size_t take = std::min(samples, buffer_.size());
    std::copy(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(take), out.begin());
    buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(take));
    if (take < samples) {
        ++underruns_;
        log::warning(log::kRig, "TX-Unterlauf: " + std::to_string(samples - take) + " von " + std::to_string(samples) +
                                    " Werten fehlten - Stille gesendet");
    }
    return out;
}

double TxChain::latencyS() const {
    double s = interpolator_->latencyS();
    if (mode_ == "AM") {
        s += am_.groupDelayS();
    } else if (mode_ == "FM") {
        s += fm_.groupDelayS();
    } else if (mode_ != "CW") {
        s += modulator_->groupDelayS();
        if (audio_.envelopeClipDb() > 0.0) {
            s += envelope_.groupDelayS();
        }
        if (alc_) {
            s += alc_->latencyS();
        }
    }
    return s;
}

} // namespace styxmtr::dsp
