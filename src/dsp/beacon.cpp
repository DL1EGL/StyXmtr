#include "dsp/beacon.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "core/numtext.h"
#include "dsp/beacon_search.h"
#include "dsp/beaconcheck.h"
#include "dsp/filters.h"
#include "dsp/mmbeacon.h"
#include "dsp/npy.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::dsp {

namespace {

int powerFor(const std::string& method) {
    if (method == "carrier") {
        return 1;
    }
    if (method == "square") {
        return 2;
    }
    if (method == "eighth") {
        return 8;
    }
    return 0;
}

const qo100::Beacon& referenceBeacon(const std::string& key) {
    const qo100::Beacon& beacon = qo100::beacon(key);
    if (powerFor(beacon.referenceMethod) == 0 || !beacon.usableAsReference()) {
        throw std::invalid_argument(beacon.name + " taugt nicht als Referenz (Verfahren '" + beacon.referenceMethod +
                                    "', Lage bekannt: " + (beacon.frequencyKnown ? "True" : "False") + ")");
    }
    return beacon;
}

std::string hz(double value, int digits) {
    return numtext::fixed(value, digits);
}

void append(CVec& to, const CVec& from) {
    to.insert(to.end(), from.begin(), from.end());
}

// x ** n for integer n like numpy (nc_pow): binary exponentiation by repeated
// multiplication; std::pow would go via exp(log) and round differently.
cd integerPower(cd x, int n) {
    cd result(1.0, 0.0);
    cd p = x;
    for (int mask = 1; mask <= n; mask <<= 1) {
        if ((n & mask) != 0) {
            result = result * p;
        }
        p = p * p;
    }
    return result;
}

// max(..., default=0.0) over one field of the checks.
template <typename Field>
double maxOr0(const std::vector<beaconcheck::Check>& checked, Field field) {
    if (checked.empty()) {
        return 0.0;
    }
    double best = -std::numeric_limits<double>::infinity();
    for (const auto& c : checked) {
        best = std::max(best, field(c));
    }
    return best;
}

} // namespace

double BeaconState::ageS(double now) const {
    if (measurements == 0) {
        return std::numeric_limits<double>::infinity();
    }
    return now - lastSeen;
}

BeaconTracker::BeaconTracker(double rateHz, double loHz, BeaconOptions options)
    : rate_(rateHz), lo_(loHz), lnbLo_(options.lnbLoHz), beacon_(referenceBeacon(options.beaconKey)),
      power_(powerFor(beacon_.referenceMethod)), verify_(beacon_.key == qo100::beaconMiddle().key), options_(options),
      nco_(rateHz), decimator_(rateHz, options.measureRateHz, options.measureRateHz * 0.35),
      finalCutoffHz_(options.measureRateHz * 0.35), measureRate_(decimator_.rateOut()),
      blockLen_(std::size_t(1) << npy::ceilLog2(options.measureSeconds * measureRate_)), text_(measureRate_) {
    if (!beacon_.continuous) {
        log::warning(log::kRig, beacon_.name + " ist getastet (" + beacon_.modulation +
                                    ") - als Referenz unruhig. Dauernd an ist nur " + qo100::beaconMiddle().name + ".");
    }
    // With verification a full second: the verification splits into four segments.
    const double coarseS = verify_ ? std::max(options.coarseSeconds, 1.0) : options.coarseSeconds;
    coarseTarget_ = std::max(std::size_t(coarseS * rate_), coarseFft_);
    // The loop behind the measurement; not for the 8APSK beacon.
    if (options.pllBandwidthHz > 0 && (power_ == 1 || power_ == 2)) {
        pll_ = std::make_unique<BeaconPll>(measureRate_, power_, options.pllBandwidthHz, rate_ / measureRate_,
                                           decimator_.delayIn());
    }
    tunedOffsetHz_ = options.initialOffsetHz;
    state_.offsetHz = options.initialOffsetHz;
    state_.beaconKey = beacon_.key;
    retune();
    publish();
}

void BeaconTracker::publish() {
    PllStatus pll;
    std::shared_ptr<const std::vector<std::pair<double, double>>> track;
    if (pll_) {
        pll.present = true;
        pll.running = pll_->running();
        pll.locked = pll_->locked();
        pll.quality = pll_->quality();
        pll.restarts = pll_->restarts();
        pll.offsetHz = pll_->offsetHz();
        track = std::make_shared<const std::vector<std::pair<double, double>>>(pll_->track().begin(),
                                                                               pll_->track().end());
    }
    auto fine = std::make_shared<const std::vector<std::pair<double, double>>>(fineTrack_.begin(), fineTrack_.end());
    std::lock_guard lock(snapshotMutex_);
    stateCopy_ = state_;
    fineTrackCopy_ = std::move(fine);
    pllCopy_ = std::move(pll);
    pinnedCopy_ = pinned_;
    pllTrackCopy_ = std::move(track);
}

PllStatus BeaconTracker::pllStatus(bool withTrack) const {
    std::lock_guard lock(snapshotMutex_);
    PllStatus status = pllCopy_;
    if (withTrack && pllTrackCopy_) {
        status.track = *pllTrackCopy_;
    }
    return status;
}

std::shared_ptr<const std::vector<std::pair<double, double>>> BeaconTracker::lockedPllTrack() const {
    std::lock_guard lock(snapshotMutex_);
    return pllCopy_.locked ? pllTrackCopy_ : nullptr;
}

bool BeaconTracker::pinned() const {
    std::lock_guard lock(snapshotMutex_);
    return pinnedCopy_;
}

void BeaconTracker::pllStop() {
    if (pll_ && pll_->running()) {
        pll_->reset();
    }
    pllPos_.reset();
}

void BeaconTracker::pllFeed(const CVec& narrow, std::optional<std::int64_t> index) {
    if (!pll_) {
        return;
    }
    // Only while locked and with position information; otherwise the loop rests.
    if (state_.lock != kBeaconLocked || !index) {
        pllStop();
        return;
    }
    if (!pll_->running() || !pllPos_) {
        pll_->start();
        pllPos_ = double(*index);
    }
    if (!narrow.empty()) {
        pll_->feed(narrow, *pllPos_, tunedOffsetHz_);
        *pllPos_ += double(narrow.size()) * rate_ / measureRate_;
    }
}

// Reads the beacon text along the way; only on the middle beacon and while
// locked. Otherwise the chain may be tuned to something else; the timing then
// restarts, and frames already read are kept.
void BeaconTracker::textFeed(const CVec& narrow) {
    if (beacon_.key != qo100::beaconMiddle().key || state_.lock != kBeaconLocked) {
        if (text_.timingLocked()) {
            text_.reset();
        }
        return;
    }
    CDVec x(narrow.size());
    for (std::size_t i = 0; i < narrow.size(); ++i) {
        x[i] = cd(narrow[i].real(), narrow[i].imag());
    }
    for (const BeaconMessage& msg : text_.feed(x)) {
        log::info(log::kRig, "Bakentext (" + msg.kind + ", Block " + msg.block +
                                 "): " + (msg.lines.empty() ? std::string() : msg.lines.front()));
    }
}

void BeaconTracker::pllCheck(std::optional<double> center, double perSample) {
    if (!pll_ || !center || !state_.rawOffsetHz || !fineUsable()) {
        return;
    }
    const double mitte = *center - decimator_.delayIn();
    if (!pll_->check(mitte, double(blockLen_) / 2.0 * perSample, *state_.rawOffsetHz)) {
        log::warning(log::kRig,
                     "Schleife widersprach der Bakenmessung (" + hz(*state_.rawOffsetHz, 1) + " Hz) - läuft neu an");
    }
}

// -- Tuning of the measurement chain ----------------------------------------------

double BeaconTracker::expectedBaseband() const {
    return qo100::downlinkToIf(beacon_.downlinkHz, lnbLo_, state_.offsetHz) - lo_;
}

void BeaconTracker::retune() {
    nco_.setShift(-expectedBaseband());
    tunedOffsetHz_ = state_.offsetHz;
}

// -- Feeding data -------------------------------------------------------------------

void BeaconTracker::collect(const CVec& iq, std::optional<std::int64_t> index) {
    if (iq.empty()) {
        return;
    }
    std::lock_guard lock(inboxMutex_);
    if (inboxSkip_ > 0) {
        inboxSkip_ -= std::min(inboxSkip_, iq.size());
        return;
    }
    inboxSamples_ += iq.size();
    inbox_.emplace_back(iq, index);
    const auto most = static_cast<std::size_t>(kBeaconInboxSeconds * rate_);
    while (inbox_.size() > kBeaconInboxMax && inboxSamples_ > most) {
        inboxSamples_ -= inbox_.front().first.size();
        inbox_.erase(inbox_.begin());
        ++dropped_;
    }
}

std::optional<BeaconState> BeaconTracker::work() {
    std::vector<std::pair<CVec, std::optional<std::int64_t>>> blocks;
    {
        std::lock_guard lock(inboxMutex_);
        blocks.swap(inbox_);
        inboxSamples_ = 0;
    }
    std::optional<BeaconState> result;
    std::lock_guard lock(workMutex_);
    for (const auto& [block, index] : blocks) {
        if (auto done = process(block, index)) {
            result = done;
        }
    }
    if (!blocks.empty()) {
        publish();
    }
    return result;
}

std::optional<BeaconState> BeaconTracker::feed(const CVec& iq) {
    collect(iq);
    return work();
}

BeaconState BeaconTracker::state() const {
    std::lock_guard lock(snapshotMutex_);
    return stateCopy_;
}

bool BeaconTracker::searchResting() const {
    std::lock_guard lock(workMutex_);
    return restSamples_ > 0;
}

std::int64_t BeaconTracker::dropped() const {
    std::lock_guard lock(inboxMutex_);
    return dropped_;
}

std::shared_ptr<const std::vector<std::pair<double, double>>> BeaconTracker::fineTrackShared() const {
    std::lock_guard lock(snapshotMutex_);
    return fineTrackCopy_;
}

std::vector<std::pair<double, double>> BeaconTracker::fineTrack() const {
    std::lock_guard lock(workMutex_);
    return {fineTrack_.begin(), fineTrack_.end()};
}

std::optional<BeaconState> BeaconTracker::process(const CVec& iq, std::optional<std::int64_t> index) {
    if (iq.empty()) {
        return std::nullopt;
    }
    const bool lost = index && nextIndex_ && *index != *nextIndex_;
    if (lost) {
        // A block was lost at the input: the measurement in progress would have a
        // gap and no reliable timestamp anymore.
        buffer_.clear();
        pllStop();
    }
    nextIndex_ = index ? std::optional<std::int64_t>(*index + std::int64_t(iq.size())) : std::nullopt;
    if (restSamples_ > 0) {
        // Resting between attempts: nothing to measure, nothing to compute.
        restSamples_ -= std::min(restSamples_, iq.size());
        return std::nullopt;
    }
    multimediaFeed(iq, lost);
    if (state_.lock != kBeaconLocked && !coarseDone_) {
        // Coarse first, then fine; collected over coarseTarget_ samples.
        append(coarseBuffer_, iq);
        if (coarseBuffer_.size() >= coarseTarget_) {
            CVec piece;
            piece.swap(coarseBuffer_);
            coarseSearch(piece);
        }
    }
    const CVec narrow = decimator_(nco_(iq));
    pllFeed(narrow, index);
    textFeed(narrow);
    if (buffer_.empty()) {
        // Empty means: the first new sample belongs to the start of this block.
        bufferIndex_ = index ? std::optional<double>(double(*index)) : std::nullopt;
    }
    append(buffer_, narrow);
    std::optional<BeaconState> result;
    const double perSample = rate_ / measureRate_;
    while (buffer_.size() >= blockLen_) {
        const CVec piece(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(blockLen_));
        buffer_.erase(buffer_.begin(), buffer_.begin() + std::ptrdiff_t(blockLen_));
        const std::optional<double> center = bufferIndex_ ? std::optional<double>(*bufferIndex_ +
                                                                                  double(blockLen_) / 2.0 * perSample)
                                                          : std::nullopt;
        result = measure(piece);
        pllCheck(center, perSample);
        if (bufferIndex_) {
            *bufferIndex_ += double(blockLen_) * perSample;
        }
        if (center && fineUsable()) {
            fineTrack_.emplace_back(*center, *state_.rawOffsetHz);
            while (fineTrack_.size() > kBeaconFineTrackLen) {
                fineTrack_.pop_front();
            }
        }
    }
    return result;
}

bool BeaconTracker::fineUsable() const {
    return state_.lock == kBeaconLocked && state_.rawOffsetHz && (state_.verified || !verify_);
}

// -- Coarse search -------------------------------------------------------------------

void BeaconTracker::coarseSearch(const CVec& iq) {
    // Costs more than real time and may wait; the tracking of a locked beacon may not.
    const threads::BackgroundScope background;
    double halfWidth = 0.0;
    if (pinned_ && anchor_) {
        // Pinned: narrow window around the last reliable position, no pattern search.
        state_.offsetHz = *anchor_;
        retune();
        halfWidth = kBeaconPinWindowHz;
    } else {
        const std::string pattern = patternSearch(iq);
        if (pattern == "angenommen" || pattern == "kandidat") {
            return;
        }
        halfWidth = std::min(options_.searchHz, kBeaconCoarseFallbackHz);
    }
    if (verify_) {
        coarseVerified(iq, expectedBaseband(), halfWidth);
        return;
    }
    // Centroid search, averaged over all segments.
    const std::size_t nfft = std::min(coarseFft_, std::size_t(1) << static_cast<int>(std::log2(double(iq.size()))));
    const auto [freqs, raw] = averagedSpectrum(iq, nfft);
    const std::size_t size = raw.size();
    const double binHz = rate_ / double(size);
    std::vector<double> achse(size);
    std::vector<double> spektrum(size);
    for (std::size_t j = 0; j < size; ++j) {
        const std::size_t source = (j + size / 2) % size;
        achse[j] = freqs[source] * rate_;
        spektrum[j] = raw[source];
    }
    const double expected = expectedBaseband();
    std::vector<double> gewichte(size, 0.0);
    bool any = false;
    for (std::size_t j = 0; j < size; ++j) {
        if (std::abs(achse[j] - expected) <= halfWidth) {
            gewichte[j] = spektrum[j];
            any = true;
        }
    }
    if (!any) {
        return;
    }
    const std::size_t spitze = npy::argmax(gewichte);
    const double sockel = npy::median(spektrum);
    if (sockel <= 0) {
        return;
    }
    const double snrDb = 10.0 * std::log10(spektrum[spitze] / sockel);
    const double schwelle = std::max(options_.minSnrDb, noisePeakDb(size) + kBeaconNoiseMarginDb);
    if (snrDb < schwelle) {
        return;
    }
    const auto halbe = static_cast<std::size_t>(
        std::max(1, int(1.5 * std::max(beacon_.bandwidthHz, 500.0) / 2.0 / binHz)));
    const std::size_t a = spitze >= halbe ? spitze - halbe : 0;
    const std::size_t b = std::min(size, spitze + halbe + 1);
    std::vector<double> masse;
    std::vector<double> moment;
    for (std::size_t j = a; j < b; ++j) {
        const double m = std::max(spektrum[j] - sockel, 0.0);
        masse.push_back(m);
        moment.push_back(achse[j] * m);
    }
    const double total = npy::pairwiseSum(masse.data(), masse.size());
    if (total <= 0) {
        return;
    }
    const double mitte = npy::pairwiseSum(moment.data(), moment.size()) / total;
    coarseDone_ = true;
    const double rest = mitte - expected;
    if (std::abs(rest) < 1e-9) {
        return;
    }
    state_.offsetHz -= rest;
    log::info(log::kRig, std::string("Grobsuche") + (pinned_ ? " (festgelegt)" : "") + ": Bake " + hz(rest, 0) +
                             " Hz neben der Erwartung, Versatz jetzt " + hz(state_.offsetHz, 1) + " Hz");
    retune();
    buffer_.clear();
    decimator_.reset();
}

void BeaconTracker::coarseVerified(const CVec& iq, double expected, double halfWidth) {
    const auto [found, checked] = beaconcheck::findVerified(iq, rate_, expected, halfWidth);
    if (!found) {
        state_.confidence = maxOr0(checked, [](const beaconcheck::Check& c) { return c.score; });
        state_.verified = false;
        return;
    }
    coarseDone_ = true;
    const double rest = found->carrierHz - expected;
    state_.offsetHz -= rest;
    state_.confidence = found->score;
    log::info(log::kRig, std::string("Grobsuche") + (pinned_ ? " (festgelegt)" : "") + ": Bake " + hz(rest, 0) +
                             " Hz neben der Erwartung, Güte " + hz(found->score, 2) + ", Versatz jetzt " +
                             hz(state_.offsetHz, 1) + " Hz");
    retune();
    buffer_.clear();
    decimator_.reset();
}

std::string BeaconTracker::patternSearch(const CVec& piece) {
    const PatternMatch match = findLnbOffset(piece, rate_, lo_, lnbLo_, options_.searchHz);
    if (!match.found()) {
        patternCandidate_.reset();
        return "nichts";
    }
    // Two independent searches must agree.
    const double offset = *match.lnbErrorHz;
    const std::optional<double> before = patternCandidate_;
    patternCandidate_ = offset;
    if (!before || std::abs(*before - offset) > kBeaconPatternAgreeHz) {
        return "kandidat";
    }
    state_.offsetHz = offset;
    patternCandidate_.reset();
    coarseDone_ = true;
    if (verify_) {
        // Refine onto the carrier while the chunk is still available.
        retune();
        coarseVerified(piece, expectedBaseband(), kBeaconPatternRefineHz);
    }
    if (std::abs(offset) > 50'000.0) {
        log::warning(log::kRig, "LNB liegt " + hz(offset, 0) +
                                    " Hz daneben. Gehört in die Konfiguration (lnb_lo_hz = " + hz(lnbLo_ + offset, 0) +
                                    "), sonst muss das Muster jedes Mal neu gesucht werden.");
    } else {
        log::info(log::kRig, "Muster gefunden: LNB " + hz(offset, 0) + " Hz daneben, " + std::to_string(match.hits) +
                                 " von " + std::to_string(match.teeth) + " Baken");
    }
    retune();
    buffer_.clear();
    decimator_.reset();
    return "angenommen";
}

// -- Measurement ----------------------------------------------------------------------

BeaconState BeaconTracker::measure(const CVec& piece) {
    const auto [restHz, snrDb] = verify_ ? carrierVerified(piece) : carrierPlain(piece);
    clock_ += double(blockLen_) / measureRate_;
    const double now = clock_;
    state_.snrDb = snrDb;

    // With verification, the verification is the gate, not the margin above the base level.
    const double schwelle = verify_ ? -std::numeric_limits<double>::infinity()
                                    : std::max(options_.minSnrDb, noisePeakDb(blockLen_) + kBeaconNoiseMarginDb);
    if (!restHz || !snrDb || *snrDb < schwelle) {
        beaconMissing(now);
        return state_;
    }
    const double measureSpan = measureRate_ / 2.0 / std::max(power_, 1);
    const double catchHz = verify_ ? kBeaconVerifiedCatchHz : 0.8 * measureSpan;
    if (std::abs(*restHz) > catchHz) {
        log::warning(log::kRig, "Feinmessung " + hz(*restHz, 1) +
                                    " Hz daneben - ausserhalb des sicheren Fangbereichs (+-" + hz(catchHz, 0) +
                                    " Hz), zurück zur Grobsuche");
        state_.lock = kBeaconSearching;
        state_.rejected += 1;
        coarseDone_ = false;
        buffer_.clear();
        return state_;
    }
    const double gemessen = state_.offsetHz - *restHz;
    state_.rawOffsetHz = gemessen;

    if (state_.lock != kBeaconLocked) {
        if (!coarseDone_) {
            // Lock only if the coarse search has confirmed the beacon.
            beaconMissing(now);
            return state_;
        }
        state_.offsetHz = gemessen;
        state_.driftHzS = 0.0;
        state_.lock = kBeaconLocked;
        state_.measurements += 1;
        state_.lastSeen = now;
        misses_ = 0;
        failedSearches_ = 0;
        log::info(log::kRig, "Bake " + beacon_.name + " eingerastet, Versatz " + hz(gemessen, 2) + " Hz");
    } else {
        const double dt = double(blockLen_) / measureRate_;
        const double prediction = state_.offsetHz + state_.driftHzS * dt;
        const double deviation = gemessen - prediction;
        if (std::abs(deviation) > options_.jumpLimitHz) {
            if (!confirmed(gemessen)) {
                // Count it, but only up to the limit. Discarding it would let only
                // the measurements on the tracker's own side through: with an LNB
                // that wobbles faster than a measurement lasts, the values alternate
                // from second to second, and the tracker would stay 40 to 100 Hz off
                // to one side. Limited, both sides cancel out;
                // a single outlier moves the offset by at most alpha * limit.
                // jumpCandidate_ stays: a real jump is still confirmed below.
                state_.limited += 1;
                track(std::clamp(deviation, -options_.jumpLimitHz, options_.jumpLimitHz), prediction, dt);
                state_.measurements += 1;
                state_.lastSeen = now;
                if (pinned_) {
                    anchor_ = state_.offsetHz;
                }
                retune();
                return state_;
            }
            state_.rejected += 1;
            log::warning(log::kRig,
                         "Messung weicht wiederholt um " + hz(deviation, 1) + " Hz ab - zurück zur Grobsuche");
            // "verloren" (lost), not "suchend" (searching): the last value is held.
            state_.lock = kBeaconHolding;
            coarseDone_ = false;
            jumpCandidate_.reset();
            jumpCount_ = 0;
            buffer_.clear();
            return state_;
        }
        track(deviation, prediction, dt);
        state_.measurements += 1;
        state_.lastSeen = now;
    }
    jumpCandidate_.reset();
    jumpCount_ = 0;
    if (pinned_) {
        anchor_ = state_.offsetHz;
    }
    retune();
    return state_;
}

void BeaconTracker::track(double deviation, double prediction, double dt) {
    // Two-state tracking: offset and drift rate.
    const double alpha = 1.0 - std::exp(-dt / std::max(options_.timeConstantS, 1e-6));
    const double beta = alpha * alpha / 2.0;
    state_.offsetHz = prediction + alpha * deviation;
    state_.driftHzS += beta * deviation / dt;
}

std::pair<std::optional<double>, std::optional<double>> BeaconTracker::carrierVerified(const CVec& piece) {
    CDVec x(piece.size());
    for (std::size_t i = 0; i < piece.size(); ++i) {
        x[i] = cd(piece[i].real(), piece[i].imag());
    }
    const double measureSpan = measureRate_ / 2.0 / std::max(power_, 1);
    const auto [chosen, checked] = beaconcheck::bestLine(x, measureRate_, 0.8 * measureSpan);
    if (!chosen) {
        state_.confidence = maxOr0(checked, [](const beaconcheck::Check& c) { return c.score; });
        state_.verified = false;
        if (checked.empty()) {
            return {std::nullopt, std::nullopt};
        }
        return {std::nullopt, maxOr0(checked, [](const beaconcheck::Check& c) { return c.lineDb; })};
    }
    state_.confidence = chosen->score;
    state_.verified = true;
    return {chosen->carrierHz, chosen->lineDb};
}

std::pair<std::optional<double>, std::optional<double>> BeaconTracker::carrierPlain(const CVec& piece) {
    const std::size_t n = piece.size();
    const DVec window = hanning(int(n));
    CDVec signal(n);
    for (std::size_t i = 0; i < n; ++i) {
        cd v(piece[i].real(), piece[i].imag());
        if (power_ > 1) {
            v = integerPower(v, power_);
        }
        signal[i] = v * window[i];
    }
    const CDVec bins = fft(signal, n);
    // fftshift: the centre (0 Hz) to n/2.
    std::vector<double> spektrum(n);
    std::vector<double> achse(n);
    for (std::size_t j = 0; j < n; ++j) {
        const cd v = bins[(j + n / 2) % n];
        const double a = std::hypot(v.real(), v.imag());
        spektrum[j] = a * a;
        achse[j] = (double(j) - double(n) / 2.0) * (measureRate_ / double(n));
    }
    const double grenze = std::min(finalCutoffHz_ * power_, measureRate_ / 2.0);
    std::vector<double> innen;
    std::vector<double> suche(n, 0.0);
    for (std::size_t j = 0; j < n; ++j) {
        if (std::abs(achse[j]) <= grenze) {
            innen.push_back(spektrum[j]);
            suche[j] = spektrum[j];
        }
    }
    if (innen.empty()) {
        return {std::nullopt, std::nullopt};
    }
    const double sockel = npy::median(innen);
    const std::size_t spitze = npy::argmax(suche);
    if (sockel <= 0) {
        return {std::nullopt, std::nullopt};
    }
    const double snr = 10.0 * std::log10(spektrum[spitze] / sockel);
    double fein = 0.0;
    if (spitze > 0 && spitze < n - 1) {
        const double links = spektrum[spitze - 1];
        const double mitte = spektrum[spitze];
        const double rechts = spektrum[spitze + 1];
        const double nenner = links - 2.0 * mitte + rechts;
        if (nenner != 0) {
            fein = 0.5 * (links - rechts) / nenner;
        }
    }
    const double binHz = measureRate_ / double(n);
    const double gemessen = (double(spitze) + fein - double(n) / 2.0) * binHz;
    return {gemessen / power_, snr};
}

bool BeaconTracker::confirmed(double value) {
    if (!jumpCandidate_ || std::abs(value - *jumpCandidate_) > options_.jumpLimitHz) {
        jumpCandidate_ = value;
        jumpCount_ = 1;
        return false;
    }
    jumpCount_ += 1;
    jumpCandidate_ = value;
    return jumpCount_ >= options_.confirmations;
}

void BeaconTracker::beaconMissing(double now) {
    // Beacon gone: hold the last value, do not jump.
    if (state_.lock == kBeaconLocked) {
        if (state_.ageS(now) > options_.holdS) {
            state_.lock = kBeaconHolding;
            coarseDone_ = false;
            log::warning(log::kRig, "Bake " + beacon_.name + " seit " + hz(state_.ageS(now), 0) + " s weg - Versatz " +
                                        hz(state_.offsetHz, 2) + " Hz wird gehalten");
        }
    } else {
        // Searching, or holding after the beacon was lost: both search again.
        if (state_.lock == kBeaconSearching) {
            state_.rawOffsetHz.reset();
        }
        misses_ += 1;
        if (misses_ >= kBeaconSearchRetries) {
            misses_ = 0;
            coarseDone_ = false;
            coarseBuffer_.clear();
            buffer_.clear();
            failedSearches_ += 1;
            if (failedSearches_ < kBeaconFastSearches) {
                log::warning(log::kRig, "Bake nach " + std::to_string(kBeaconSearchRetries) +
                                            " Feinmessungen nicht gefunden (Versatz " + hz(state_.offsetHz, 1) +
                                            " Hz) - Grobsuche läuft neu");
            } else {
                restSamples_ = static_cast<std::size_t>(kBeaconSearchRestS * rate_);
                if (failedSearches_ == kBeaconFastSearches) {
                    log::warning(log::kRig, "Bake " + std::to_string(kBeaconFastSearches) +
                                                "-mal nicht gefunden - weiter nur alle " + hz(kBeaconSearchRestS, 0) +
                                                " s ein Versuch (kein Bakensignal? LNB-Wert prüfen)");
                }
            }
        }
    }
}

// -- Control ---------------------------------------------------------------------------

void BeaconTracker::pin(double offsetHz, bool confirmedByUser) {
    {
        std::lock_guard lock(workMutex_);
        pinned_ = true;
        anchor_ = offsetHz;
        state_.offsetHz = offsetHz;
        state_.driftHzS = 0.0;
        state_.rawOffsetHz.reset();
        state_.lock = kBeaconSearching;
        coarseDone_ = confirmedByUser;
        coarseBuffer_.clear();
        buffer_.clear();
        patternCandidate_.reset();
        jumpCandidate_.reset();
        jumpCount_ = 0;
        misses_ = 0;
        failedSearches_ = 0;
        restSamples_ = 0;
        decimator_.reset();
        retune();
        publish();
    }
    log::info(log::kRig, "Bake " + beacon_.name + " festgelegt: Versatz " + hz(offsetHz, 1) + " Hz");
}

void BeaconTracker::unpin() {
    {
        std::lock_guard lock(workMutex_);
        if (!pinned_) {
            return;
        }
        pinned_ = false;
        anchor_.reset();
        state_.lock = kBeaconSearching;
        coarseDone_ = false;
        coarseBuffer_.clear();
        buffer_.clear();
        misses_ = 0;
        failedSearches_ = 0;
        restSamples_ = 0;
        decimator_.reset();
        publish();
    }
    log::info(log::kRig, "Bake " + beacon_.name + " wieder selbständig gesucht");
}

std::optional<double> BeaconTracker::pinnedOffsetHz() const {
    std::lock_guard lock(workMutex_);
    return pinned_ ? anchor_ : std::nullopt;
}

void BeaconTracker::reset() {
    std::lock_guard lock(workMutex_);
    state_ = BeaconState();
    state_.beaconKey = beacon_.key;
    state_.offsetHz = pinned_ && anchor_ ? *anchor_ : 0.0;
    buffer_.clear();
    jumpCandidate_.reset();
    jumpCount_ = 0;
    coarseDone_ = false;
    failedSearches_ = 0;
    restSamples_ = 0;
    clock_ = 0.0;
    decimator_.reset();
    nco_.reset();
    pllStop();
    text_.reset();
    retune();
    publish();
}

void BeaconTracker::setLo(double loHz) {
    {
        std::lock_guard lock(inboxMutex_);
        inbox_.clear();
        inboxSamples_ = 0;
        // Blocks already on their way from the device still carry the old position.
        inboxSkip_ = static_cast<std::size_t>(kBeaconRetuneSkipS * rate_);
    }
    {
        std::lock_guard lock(workMutex_);
        lo_ = loHz;
        buffer_.clear();
        coarseBuffer_.clear();
        jumpCandidate_.reset();
        jumpCount_ = 0;
        decimator_.reset();
        nco_.reset();
        pllStop();
        retune();
        publish();
    }
    log::info(log::kRig, "Bake: Empfangs-LO jetzt " + hz(loHz, 0) + " Hz, Versatz bleibt " + hz(state().offsetHz, 1) +
                             " Hz");
}

double BeaconTracker::loHz() const {
    std::lock_guard lock(workMutex_);
    return lo_;
}

void BeaconTracker::setMultimedia(std::shared_ptr<mmbeacon::Receiver> receiver) {
    std::lock_guard lock(multimediaMutex_);
    multimedia_ = std::move(receiver);
}

std::shared_ptr<mmbeacon::Receiver> BeaconTracker::multimedia() const {
    std::lock_guard lock(multimediaMutex_);
    return multimedia_;
}

// Reads the multimedia beacon along the way; only while locked and without gaps.
// Only the locked correction tells where the beacon lies in the stream; the
// receiver measures the remaining offset itself. A lost block breaks the symbol
// timing: start over.
void BeaconTracker::multimediaFeed(const CVec& iq, bool lost) {
    const std::shared_ptr<mmbeacon::Receiver> receiver = multimedia();
    if (!receiver) {
        return;
    }
    if (lost || state_.lock != kBeaconLocked) {
        receiver->pause();
        return;
    }
    const double baseband = qo100::downlinkToIf(mmbeacon::kCenterHz, lnbLo_, state_.offsetHz) - lo_;
    receiver->feed(iq, -baseband);
}

} // namespace styxmtr::dsp
