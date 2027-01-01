// VFO A/B, split, RIT and XIT, and the band that the receive LO follows.
// Port of plutotrx/rig_parts/vfo.py and rig_parts/band.py (the Python predecessor in the
// AdalmPluto project).
//
// The frequency determines which band applies (core/bands.h). On QO-100 the
// receive LO is fixed after the LNB. On a direct band (2 m to 13 cm)
// and outside the amateur bands (receive only) the chain computes without
// LNB, the beacon rests, and the LO follows as soon as tuning leaves the
// sampled window. Tracking and beacon view stay at
// the QO-100 LO position (rxLoHz_) and continue computing as soon as QO-100
// applies again.
#include "rig/pluto_rig.h"

#include <algorithm>
#include <cmath>

#include "core/numtext.h"
#include "core/qo100.h"
#include "device/airspyhf_backend.h"
#include "device/rtl_backend.h"
#include "rig/pluto_rig_util.h"
#include "base/log.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

constexpr double kRitMaxHz = 2'500.0;            // RIT_MAX_HZ
constexpr double kLoReadbackToleranceHz = 1'000.0; // LO_READBACK_TOLERANCE_HZ
// How long the beacon must show the drift before the receive LO follows it.
constexpr double kRxLoFollowHoldS = 3.0;

using numtext::mhz;

std::string loRefusedText(double hz, const std::optional<bands::DirectBand>& band, double lo, const std::string& why,
                          const std::string& device) {
    const std::string where = band ? band->label() : "QO-100";
    std::string text = "Der " + device + " nimmt den Empfangs-LO " +
                       mhz(lo, 3) + " MHz für " + mhz(hz, 6) + " MHz (" + where + ") nicht an: " + why + ".";
    if (device == "Pluto" && (lo < 325e6 || lo > 3.8e9)) {
        text += " Ein AD9363 reicht ab Werk nur von 325 MHz bis 3,8 GHz; darüber hinaus braucht der Pluto den "
                "AD9364-Modus (fw_setenv attr_name compatible, fw_setenv attr_val ad9364), dann 70 MHz bis 6 GHz.";
    }
    return text;
}

} // namespace

// -- VFO --------------------------------------------------------------------------

Value PlutoRig::vfoSettings() {
    std::lock_guard lock(mutex_);
    Value out = Value::map();
    out.set("vfo", Value::string(vfo_.vfo));
    out.set("split", Value::boolean(vfo_.split));
    out.set("xit", Value::boolean(vfo_.xit));
    out.set("xit_offset", Value::number(vfo_.xitOffset));
    out.set("vfo_lock", Value::boolean(vfo_.lock));
    out.set("rit", Value::boolean(vfo_.rit));
    out.set("rit_offset", Value::number(vfo_.ritOffset));
    out.set("freq_a_hz", Value::integer(vfoA_ != 0 ? vfoA_ : freqHz_));
    out.set("freq_b_hz", Value::integer(vfoB_ != 0 ? vfoB_ : freqHz_));
    return out;
}

// The frequency that would be transmitted on: the active VFO, with split the
// other one, with XIT plus offset. In the display's scale (on QO-100 the
// downlink); the uplink is computed only by the transmit branch.
std::int64_t PlutoRig::txFrequencyHz() {
    std::lock_guard lock(mutex_);
    std::string name = vfo_.vfo;
    if (vfo_.split) {
        name = name == "a" ? "b" : "a";
    }
    const std::int64_t stored = name == "a" ? vfoA_ : vfoB_;
    std::int64_t hz = stored != 0 ? stored : freqHz_;
    if (vfo_.xit) {
        hz += pyRoundInt(vfo_.xitOffset);
    }
    return hz;
}

std::int64_t& PlutoRig::vfoSlot(const std::string& name) {
    return name == "a" ? vfoA_ : vfoB_;
}

void PlutoRig::setVfo(const std::string& key, const Value& value) {
    if (key == "vfo_a" || key == "vfo_b") {
        // Buttons, not switches, like on the Icom.
        vfoSelect(key == "vfo_a" ? "a" : "b");
    } else if (key == "vfo_equalize") {
        vfoEqualize();
    } else if (key == "vfo_b_to_a") {
        vfoBToA();
    } else if (key == "vfo_swap") {
        vfoSwap();
    } else if (key == "vfo_lock" || key == "rit" || key == "split" || key == "xit") {
        std::lock_guard lock(mutex_);
        const bool on = truthy(value);
        if (key == "vfo_lock") {
            vfo_.lock = on;
        } else if (key == "rit") {
            vfo_.rit = on;
            ritApply();
        } else if (key == "split") {
            vfo_.split = on;
            txFollow();
        } else {
            vfo_.xit = on;
            txFollow();
        }
    } else if (key == "rit_offset" || key == "xit_offset") {
        // Clamped instead of rejected: the limit is the honest answer to
        // a value outside the scale.
        const double number = std::clamp(finiteNumber(value, "Ablage"), -kRitMaxHz, kRitMaxHz);
        std::lock_guard lock(mutex_);
        if (key == "rit_offset") {
            vfo_.ritOffset = number;
            ritApply(); // only the receive offset goes into the chain
        } else {
            vfo_.xitOffset = number;
            txFollow(); // the transmit branch reads the TX offset
        }
    } else {
        throw refused("unbekannte VFO-Stellung: '" + key + "'");
    }
}

// The frequency of one VFO by name, also of the one that is not heard: a program that
// works in split sets it. Reception stays where it is, the transmit branch follows.
void PlutoRig::setVfoFrequency(const std::string& name, double hzIn) {
    check();
    if (name != "a" && name != "b") {
        throw refused("unbekannter VFO: '" + name + "'");
    }
    std::unique_lock lock(mutex_);
    if (vfo_.vfo == name) {
        lock.unlock();
        setFrequency(hzIn);
        return;
    }
    if (vfo_.lock) {
        throw refused("Die VFO-Sperre ist gesetzt. Zu lösen ist sie im Reiter VFO.");
    }
    if (chain_) {
        // What this radio cannot hear could not become the active VFO either.
        checkReachable(hzIn);
    }
    vfoSlot(name) = static_cast<std::int64_t>(hzIn);
    txFollow();
}

// A = B: B takes over A, not the other way round.
void PlutoRig::vfoEqualize() {
    std::lock_guard lock(mutex_);
    const std::int64_t target = vfoA_ != 0 ? vfoA_ : freqHz_;
    if (vfo_.vfo == "b" && chain_) {
        // Band first, then the switch: if the Pluto rejects the LO position,
        // everything stays as it was.
        checkReachable(double(target));
        followBand(double(target));
    }
    vfoB_ = target;
    if (vfo_.vfo == "b") {
        freqHz_ = vfoB_;
        ritApply();
        followZoomAfterVfoJump();
    }
    txFollow();
}

// B = A: the reverse of A = B; VFO A gets the frequency of B.
void PlutoRig::vfoBToA() {
    std::lock_guard lock(mutex_);
    const std::int64_t target = vfoB_ != 0 ? vfoB_ : freqHz_;
    if (vfo_.vfo == "a" && chain_) {
        // Band first, then the switch: if the Pluto rejects the LO position,
        // everything stays as it was.
        checkReachable(double(target));
        followBand(double(target));
    }
    vfoA_ = target;
    if (vfo_.vfo == "a") {
        freqHz_ = vfoA_;
        ritApply();
        followZoomAfterVfoJump();
    }
    txFollow();
}

// A <-> B: the active VFO keeps its name and gets the content of the other one.
void PlutoRig::vfoSwap() {
    check();
    std::lock_guard lock(mutex_);
    const std::int64_t a = vfoA_ != 0 ? vfoA_ : freqHz_;
    const std::int64_t b = vfoB_ != 0 ? vfoB_ : freqHz_;
    if (chain_) {
        const std::int64_t target = vfo_.vfo == "a" ? b : a;
        checkReachable(double(target));
        followBand(double(target));
    }
    vfoA_ = b;
    vfoB_ = a;
    freqHz_ = vfoSlot(vfo_.vfo);
    if (chain_) {
        ritApply();
        if (scope_.mode == "center") {
            applyScopeView();
        } else {
            followZoomAfterVfoJump();
        }
    }
    txFollow();
}

// The VFO lock does not apply here: a button that someone presses on purpose
// is not an accidental slip.
void PlutoRig::vfoSelect(const std::string& name) {
    check();
    std::lock_guard lock(mutex_);
    if (vfo_.vfo == name) {
        return;
    }
    // A VFO without a frequency starts at the current one.
    if (vfoSlot(name) == 0) {
        vfoSlot(name) = freqHz_;
    }
    if (chain_) {
        checkReachable(double(vfoSlot(name)));
        followBand(double(vfoSlot(name)));
    }
    vfo_.vfo = name;
    freqHz_ = vfoSlot(name);
    if (chain_) {
        ritApply();
        if (scope_.mode == "center") {
            applyScopeView();
        } else {
            followZoomAfterVfoJump();
        }
    }
    txFollow();
}

// The chain to frequency plus receive offset; under mutex_. The reported value
// stays the set frequency, and the waterfall stays where it is.
void PlutoRig::ritApply() {
    if (!chain_ || freqHz_ == 0) {
        return;
    }
    const double offset = vfo_.rit ? vfo_.ritOffset : 0.0;
    // Pending: if the chain is busy computing, it takes it over with the next block.
    pendingTuneHz_ = double(freqHz_) + offset;
    applyPendingIfFree();
}

// -- Band -------------------------------------------------------------------------

std::string PlutoRig::bandKey() const {
    return direct_ ? direct_->key : "qo100";
}

Value PlutoRig::bandInfo() {
    std::lock_guard lock(mutex_);
    Value out = Value::map();
    out.set("band", Value::string(bandKey()));
    out.set("direct", Value::boolean(direct_.has_value()));
    out.set("receive_only", Value::boolean(direct_ && !bands::directBand(double(freqHz_))));
    // Only what the receive range of the radio reaches, as in checkReachable.
    const double low = config_.number("rx_range_low_hz");
    const double high = config_.number("rx_range_high_hz");
    const bands::Reach reach = bands::reachOf(config_.uri());
    const auto reached = [&](double from, double to) {
        return reach.touches(from, to) && (high <= low || (from <= high && to >= low));
    };
    std::vector<bands::DirectBand> all = bands::directBands();
    all.insert(all.end(), bands::receiveOnlyBands().begin(), bands::receiveOnlyBands().end());
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.lowHz < b.lowHz; });
    std::vector<Value> list;
    for (const bands::DirectBand& band : all) {
        if (!reached(double(band.lowHz), double(band.highHz))) {
            continue;
        }
        long long start = band.startHz;
        if (high > low) {
            start = std::clamp(start, std::max(band.lowHz, (long long)(low)), std::min(band.highHz, (long long)(high)));
        }
        Value item = Value::map();
        item.set("key", Value::string(band.key));
        item.set("low_hz", Value::integer(band.lowHz));
        item.set("high_hz", Value::integer(band.highHz));
        item.set("start_hz", Value::integer(start));
        list.push_back(std::move(item));
    }
    out.set("bands", Value::list(std::move(list)));
    out.set("qo100", Value::boolean(reached(qo100::downlinkToIf(qo100::kNbDownlinkLow, qo100LnbHz(), 0.0),
                                            qo100::downlinkToIf(qo100::kNbDownlinkHigh, qo100LnbHz(), 0.0))));
    return out;
}

// Offset compensation (like in SDR Console):
// the RX offset acts like a receive oscillator that is higher by that much; on
// QO-100 together with the LNB, on a direct band on its own. This way demodulator,
// spectrum, waterfall and beacon all shift together.
double PlutoRig::qo100LnbHz() const {
    return config_.number("lnb_lo_hz") + config_.number("rx_offset_hz");
}

double PlutoRig::rxLnbHz() const {
    return direct_ ? config_.number("rx_offset_hz") : qo100LnbHz();
}

double PlutoRig::rateNow() const {
    return rateHz_ != 0.0 ? rateHz_ : config_.number("rx_sample_rate_hz");
}

double PlutoRig::qo100Lo() const {
    return rxLoHz_ != 0.0 ? rxLoHz_ : config_.effectiveRxLoHz(0.0, rateNow());
}

// The beacon correction when QO-100 applies again: the chain gets what the
// gliding currently applies, the waterfall the last locked measurement.
std::pair<double, double> PlutoRig::qo100OffsetNow() {
    if (!beaconCorrection_) {
        return {0.0, 0.0}; // beacon correction off
    }
    double measured = 0.0;
    if (tracker_) {
        const dsp::BeaconState state = tracker_->state();
        if (state.locked()) {
            measured = state.offsetHz;
        }
    }
    const std::optional<double> applied = glide_.appliedHz();
    return {applied ? *applied : measured, measured};
}

// The other receivers reach further down than the Pluto.
std::optional<bands::DirectBand> PlutoRig::receiveBandOf(double hz) const {
    return bands::receiveBand(hz, bands::reachOf(config_.uri()));
}

// Without a receive range of the radio (0) the limits of the device apply. Half a Hertz
// for a limit in MHz that is no whole number of Hertz.
bool PlutoRig::atDeviceReached(double hz) const {
    const double low = config_.number("rx_range_low_hz");
    const double high = config_.number("rx_range_high_hz");
    return bands::reachOf(config_.uri()).contains(hz) && (high <= low || (hz >= low - 0.5 && hz <= high + 0.5));
}

// Under mutex_: can StyXmtr reach this frequency at all?
void PlutoRig::checkReachable(double hz) {
    const bool direct = receiveBandOf(hz).has_value();
    // The receive range of the radio holds at the device: on QO-100 behind the LNB.
    // Without one (0) the limits of the chip apply.
    const double low = config_.number("rx_range_low_hz");
    const double high = config_.number("rx_range_high_hz");
    const double atDevice = direct ? hz : qo100::downlinkToIf(hz, qo100LnbHz(), qo100OffsetNow().first);
    if (high > low && (atDevice < low - 0.5 || atDevice > high + 0.5)) {
        throw refused(numtext::fixed(hz / 1e6, 3) + " MHz liegt außerhalb des Frequenzbereichs dieses Radios (" +
                      numtext::fixed(low / 1e6, 3) + " bis " + numtext::fixed(high / 1e6, 3) +
                      " MHz, am Gerät sind es " + numtext::fixed(atDevice / 1e6, 3) + " MHz).");
    }
    if (direct) {
        return;
    }
    const std::string uri = config_.uri();
    if (device::isAirspyHfUri(uri) && (!bands::isQo100(hz) || !atDeviceReached(atDevice))) {
        throw refused(numtext::fixed(hz / 1e6, 3) + " MHz erreicht der Airspy HF+ nicht (am Gerät " +
                      numtext::fixed(atDevice / 1e6, 3) + " MHz). Er empfängt " + bands::reachOf(uri).text() + ".");
    }
    const double reach = rateNow() * 0.4;
    const double lnb = qo100LnbHz();
    const double offset = qo100OffsetNow().first;
    const double shift = qo100::downlinkToIf(hz, lnb, offset) - qo100Lo();
    if (std::abs(shift) > reach) {
        const double centre = qo100Lo() + lnb;
        throw refused(numtext::fixed(hz / 1e6, 3) +
                      " MHz erreicht StyXmtr nicht: Die Frequenz liegt ausserhalb des abgetasteten Fensters für "
                      "QO-100 (" +
                      numtext::fixed((centre - reach) / 1e6, 3) + " bis " + numtext::fixed((centre + reach) / 1e6, 3) +
                      " MHz, über den LNB) und ausserhalb dessen, was " +
                      (device::isRtlUri(uri) ? std::string("der RTL-SDR-Stick direkt")
                                                       : "der Pluto " + bands::receiveRangeText()) +
                      " empfängt.");
    }
}

// Band and receive LO for this frequency, the LO positions in the order
// of attempts. On a direct band the LO stays put as long as the frequency is
// well reachable from it, even across a band edge, unless another position also
// brings a memory receiver back into the window.
std::pair<std::optional<bands::DirectBand>, std::vector<double>> PlutoRig::rxTarget(double hz) {
    const std::optional<bands::DirectBand> band = receiveBandOf(hz);
    if (!band) {
        return {std::nullopt, {qo100Lo()}};
    }
    const double rate = rateNow();
    const bool stays = chain_ && direct_ && bands::loFits(hz, chainLoHz_, rate, config_.number("lo_tune_guard_hz"));
    if (stays && !aux_->anyOpen()) {
        return {band, {chainLoHz_}};
    }
    const auto [first, other] = bands::loChoices(hz, *band, rate);
    std::vector<double> choices = {first, other};
    if (backend_ && !backend_->isPluto()) {
        // At the edges only one side is possible, at the very bottom neither: then the lowest LO.
        const bands::Reach reach = bands::reachOf(config_.uri());
        if (reach.lowestLoHz > 0.0 && bands::loFits(hz, reach.lowestLoHz, rate, 0.0)) {
            choices.push_back(reach.lowestLoHz);
        }
        std::erase_if(choices, [&](double lo) { return lo < reach.lowestLoHz || !reach.contains(lo); });
        if (choices.empty()) {
            choices = {first, other};
        }
    }
    if (stays) {
        choices.insert(choices.begin(), chainLoHz_);
    }
    choices = loForAuxReceivers(hz, std::move(choices));
    if (stays && choices.front() == chainLoHz_) {
        return {band, {chainLoHz_}};
    }
    return {band, choices};
}

// Under mutex_. A window moves only when the VFO reaches its edge. Tuned away and back
// again it therefore stayed where it was, and a memory receiver close to the VFO remained
// outside. Another position goes first only if it loses no memory receiver that the first
// one has and gains at least one: so the LO cannot jump back and forth. Never while
// transmitting or during an I/Q recording, which depend on the position.
std::vector<double> PlutoRig::loForAuxReceivers(double hz, std::vector<double> choices) {
    const std::vector<double> wanted = aux_->frequenciesHz();
    if (wanted.empty() || choices.size() < 2 || txOn_ || pttWanted_ || txCalRunning_) {
        return choices;
    }
    {
        const std::unique_lock recording(iqMutex_, std::try_to_lock);
        if (!recording || iqWriter_ || wavRecorder_) {
            return choices;
        }
    }
    const double rate = rateNow();
    const double guard = config_.number("lo_tune_guard_hz");
    const auto hears = [&](double lo, double at) { return std::abs(at - lo) <= rate * bands::kReachFraction; };
    std::size_t best = 0;
    for (std::size_t i = 1; i < choices.size(); ++i) {
        const bool keeps = std::ranges::all_of(
            wanted, [&](double at) { return hears(choices[i], at) || !hears(choices[best], at); });
        const bool gains = std::ranges::any_of(
            wanted, [&](double at) { return hears(choices[i], at) && !hears(choices[best], at); });
        if (keeps && gains && bands::loFits(hz, choices[i], rate, guard)) {
            best = i;
        }
    }
    std::rotate(choices.begin(), choices.begin() + std::ptrdiff_t(best), choices.begin() + std::ptrdiff_t(best) + 1);
    return choices;
}

// Under mutex_: receive LO and computation to the band of hz. If the Pluto
// does not accept the LO position, everything stays as it was (throws refused).
void PlutoRig::followBand(double hz) {
    if (playback_) {
        return; // the chain stays on the position of the I/Q recording
    }
    if (!chain_) {
        // Not open yet: open plans from the remembered frequency.
        setDirect(receiveBandOf(hz));
        return;
    }
    const auto [band, choices] = rxTarget(hz);
    if (std::abs(choices.front() - chainLoHz_) < 0.5 && band.has_value() == direct_.has_value()) {
        // Same LO, same computation: whoever tunes directly across a band edge
        // needs no restart.
        setDirect(band);
        return;
    }
    const double lo = setDeviceRxLoFrom(hz, band, choices, chainLoHz_);
    // New LO position: rare, waiting for the running block is acceptable here.
    std::lock_guard chainLock(chainMutex_);
    if (band) {
        // Before converting: when ending, Auto-RIT tunes the chain once more
        // to the old frequency; that only works with the old position.
        directBandEntered();
    }
    const bool changed = band.has_value() != direct_.has_value();
    setDirect(band);
    double chainOffset = 0.0;
    double viewOffset = 0.0;
    if (!band) {
        std::tie(chainOffset, viewOffset) = qo100OffsetNow();
    }
    const double lnb = rxLnbHz();
    chain_->retarget(lo, lnb, chainOffset);
    chainLoHz_ = lo;
    // What was pending for the old position does not fit the new one: a QO-100 frequency
    // not yet taken over shifted the 2 m chain by -10 GHz,
    // and the beacon thread aborted with the exception (on the Pi). So here
    // go to the new frequency right away, while nobody else can access the chain.
    pendingTuneHz_.reset();
    pendingChainBeaconOffset_.reset();
    chain_->tune(hz + (vfo_.rit ? vfo_.ritOffset : 0.0));
    // The simultaneous beacon correction (RADE) measures on the beacon; on a
    // direct band there is none.
    attachFineSource();
    if (spectrum_) {
        spectrum_->retarget(lo, lnb, viewOffset);
        // The section belongs to the new position.
        applyScopeView();
    }
    if (changed || band) {
        log::info(log::kRig, "Band " + bandKey() + ": Empfangs-LO " + mhz(lo, 3) + " MHz fuer " + mhz(hz, 6) + " MHz" +
                                 (band ? "" : " (QO-100, hinter dem LNB)"));
    }
}

// Under mutex_, in the beacon thread with a locked measurement. The LO for
// QO-100 was planned with the LNB as configured; a drift of more than the
// reserve on the far side cuts off the band's end, towards the LO the DC spike
// moves into the band. Only after kRxLoFollowHoldS, never while transmitting, during
// QTOC, an I/Q recording or playback; with a LO set by hand (rx_lo_hz) never.
std::optional<double> PlutoRig::rxLoFollow(double offsetHz, double now, bool recording) {
    if (!chain_ || direct_ || playback_ || config_.number("rx_lo_hz") != 0.0) {
        rxLoFollowSince_.reset();
        return std::nullopt;
    }
    const std::optional<double> wanted =
        qo100::rxLoRecenter(rxLoHz_, rateHz_, qo100LnbHz(), offsetHz, config_.number("rx_lo_guard_hz"),
                            config_.text("rx_lo_placement"));
    if (!wanted) {
        rxLoFollowSince_.reset();
        return std::nullopt;
    }
    if (!rxLoFollowSince_) {
        rxLoFollowSince_ = now;
    }
    if (now - *rxLoFollowSince_ < kRxLoFollowHoldS || txOn_ || pttWanted_ || txCalRunning_ || recording) {
        return std::nullopt; // the drift must hold, and nothing may depend on the position
    }
    rxLoFollowSince_.reset();
    const double old = rxLoHz_;
    try {
        setDeviceRxLo(double(freqHz_), std::nullopt, *wanted, old);
    } catch (const RigException& error) {
        log::warning(log::kRig, std::string("Empfangs-LO bleibt: ") + error.what());
        return std::nullopt;
    }
    std::lock_guard chainLock(chainMutex_);
    rxLoHz_ = *wanted;
    const auto [chainOffset, viewOffset] = qo100OffsetNow();
    const double lnb = rxLnbHz();
    chain_->retarget(*wanted, lnb, chainOffset);
    chainLoHz_ = *wanted;
    pendingTuneHz_.reset();
    pendingChainBeaconOffset_.reset();
    chain_->tune(double(freqHz_) + (vfo_.rit ? vfo_.ritOffset : 0.0));
    if (spectrum_) {
        spectrum_->retarget(*wanted, lnb, viewOffset);
        applyScopeView();
    }
    if (beaconView_) {
        beaconView_->retarget(*wanted, qo100LnbHz(), beaconView_->beaconOffsetHz());
    }
    log::info(log::kRig, "Empfangs-LO nachgesetzt: " + mhz(old, 6) + " auf " + mhz(*wanted, 6) +
                             " MHz, die Bake zeigt den LNB " + numtext::fixed(offsetHz / 1e3, 1) + " kHz daneben");
    return wanted;
}

void PlutoRig::setDirect(std::optional<bands::DirectBand> band) {
    direct_ = std::move(band);
    directNow_ = direct_.has_value();
    // In operation the antenna follows the band; not on open (open plans
    // it itself) and not during I/Q playback.
    if (open_ && backend_ && rx2_ && !playback_) {
        applyRxAntenna(false);
    }
}

int PlutoRig::rxAntennaFor(const std::string& band) const {
    const auto found = rxAntenna_.find(band);
    return found == rxAntenna_.end() ? 1 : found->second;
}

namespace {
std::string antennasText(const std::map<std::string, int>& antennas) {
    std::string out;
    for (const auto& [band, port] : antennas) {
        out += (out.empty() ? "" : ",") + band + ":" + std::to_string(port);
    }
    return out;
}
} // namespace

std::string PlutoRig::rxAntennaText() const {
    return antennasText(rxAntenna_);
}

int PlutoRig::txAntennaFor(const std::string& band) const {
    const auto found = txAntenna_.find(band);
    return found == txAntenna_.end() ? 1 : found->second;
}

std::string PlutoRig::txAntennaText() const {
    return antennasText(txAntenna_);
}

void PlutoRig::applyTxAntenna() {
    if (!tx2_ || !guard_ || !backend_) {
        return;
    }
    std::lock_guard one(txAntennaMutex_);
    int wanted = 0;
    std::string band;
    {
        std::lock_guard lock(mutex_);
        band = bandKey();
        wanted = txAntennaFor(band) - 1;
    }
    if (wanted == backend_->txPort()) {
        return;
    }
    guard_->switchPort(wanted); // SafetyError if currently keyed
    {
        std::lock_guard lock(mutex_);
        if (txPlan_) {
            txPlan_->txPort = wanted;
        }
    }
    log::info(log::kRig, "Band " + band + ": Senden über TX" + std::to_string(wanted + 1));
}

void PlutoRig::applyRxAntenna(bool strict) {
    const int wanted = rxAntennaFor(bandKey());
    if (wanted == rxAntennaNow_) {
        return;
    }
    try {
        backend_->switchRxPort(wanted - 1);
        rxAntennaNow_ = wanted;
        log::info(log::kRig, "Band " + bandKey() + ": Empfang über RX" + std::to_string(wanted));
    } catch (const device::DeviceError& error) {
        if (strict) {
            throw refused(std::string("Antenne ließ sich nicht umschalten: ") + error.what());
        }
        log::warning(log::kRig, std::string("Antenne für ") + bandKey() + " nicht umgeschaltet: " + error.what());
    }
}

// Sets the first LO position the device accepts. The refusal refers to the first choice.
double PlutoRig::setDeviceRxLoFrom(double hz, const std::optional<bands::DirectBand>& band,
                                   const std::vector<double>& choices, double previous) {
    std::optional<std::string> first;
    for (const double lo : choices) {
        try {
            setDeviceRxLo(hz, band, lo, previous);
        } catch (const RigException& error) {
            if (!first) {
                first = error.what();
            }
            continue;
        }
        return lo;
    }
    if (!first) {
        throw refused("Für " + mhz(hz, 6) + " MHz gibt es keine LO-Lage.");
    }
    throw refused(*first);
}

// Sets the receive LO and reads it back. If the device refuses or sets
// a different value, the previous one is written back.
void PlutoRig::setDeviceRxLo(double hz, const std::optional<bands::DirectBand>& band, double lo, double previous) {
    if (!backend_) {
        return;
    }
    double read = 0.0;
    try {
        backend_->setLoHz(lo);
        read = backend_->loHz();
    } catch (const device::DeviceError& error) {
        restoreDeviceRxLo(previous);
        throw refused(loRefusedText(hz, band, lo, error.what(), backend_->label()));
    }
    if (std::abs(read - lo) > kLoReadbackToleranceHz) {
        restoreDeviceRxLo(previous);
        throw refused(loRefusedText(hz, band, lo, "es stellt " + mhz(read, 3) + " MHz ein", backend_->label()));
    }
}

void PlutoRig::restoreDeviceRxLo(double previous) {
    if (!backend_) {
        return;
    }
    try {
        backend_->setLoHz(previous);
    } catch (const device::DeviceError& error) {
        log::warning(log::kRig, std::string("Empfangs-LO liess sich nicht zuruecksetzen: ") + error.what());
    }
}

void PlutoRig::refuseOnDirectBand(const std::string& what) {
    if (direct_) {
        const std::string where = direct_->key == "general" ? "dieser Frequenz" : direct_->key;
        throw refused(what + " gibt es nur auf QO-100. Auf " + where + " gibt es keine Bake und keinen LNB.");
    }
}

// Whether transmitting would currently happen on a direct band; under mutex_.
bool PlutoRig::txDirect() {
    if (freqHz_ == 0) {
        return false;
    }
    return !bands::isQo100(double(txFrequencyHz()));
}

} // namespace styxmtr::rig
