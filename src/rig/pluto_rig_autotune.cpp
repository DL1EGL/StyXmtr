// Auto-VFO and Auto-RIT: evaluate the voice pitch of the other station and
// retune. Port of plutotrx/rig_parts/autotune.py (the Python predecessor in the AdalmPluto
// project).
//
// Auto-VFO moves the VFO onto the carrier once; the transmitter follows.
// On the button press the pre-roll (the last 5 s of reception) is evaluated immediately,
// then every 0.5 s; the result is certain when it agrees within 5 Hz with one from at least
// 1 s earlier, for at most 15 s.
//
// Auto-RIT is a switch: RIT on, offset 0, and adjusted every second
// when two results agree and the deviation is at least 5 Hz.
// Only the reception moves. A changed VFO means: a different
// station; the offset goes to 0, and the search starts again.
//
// Both only in USB and LSB and only on QO-100.
#include "rig/pluto_rig.h"

#include <cmath>

#include "core/numtext.h"
#include "rig/pluto_rig_util.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

constexpr double kAgreeHz = 5.0;
constexpr double kAutoVfoMaxS = 15.0;
constexpr double kAutoVfoPollS = 0.5;
constexpr double kAutoVfoSpanS = 1.0;
constexpr double kAutoRitPollS = 1.0;
constexpr double kAutoRitDeadbandHz = 5.0;
constexpr double kRitMaxHz = 2'500.0;

double round1(double x) {
    return std::nearbyint(x * 10.0) / 10.0;
}

double round2(double x) {
    return std::nearbyint(x * 100.0) / 100.0;
}

// Two accepted results that lie within AGREE_HZ of each other.
bool sure(const std::optional<dsp::autotune::Result>& previous, const dsp::autotune::Result& result) {
    if (!previous || !previous->accepted || !result.accepted) {
        return false;
    }
    if (!previous->offsetHz || !result.offsetHz) {
        return false;
    }
    return std::abs(*previous->offsetHz - *result.offsetHz) <= kAgreeHz;
}

} // namespace

// -- Auto-VFO -------------------------------------------------------------------------

void PlutoRig::autoVfoStart() {
    check();
    // One start, one stop at a time: the threads are joined outside of mutex_.
    std::lock_guard serial(autotuneThreadMutex_);
    std::shared_ptr<AutoVfoJob> job;
    std::thread previous;
    double preS = 0.0;
    {
        std::lock_guard lock(mutex_);
        std::lock_guard chainLock(chainMutex_);
        if (!chain_ || !autotuneRing_) {
            throw rigError("Rig ist nicht offen");
        }
        refuseOnDirectBand("Auto-VFO");
        if (!autotuneMode(mode_)) {
            throw refused("Auto-VFO gibt es nur in USB und LSB.");
        }
        if (txMuted_) {
            throw refused("Auto-VFO nicht während des Sendens.");
        }
        if (vfo_.lock) {
            throw refused("Die VFO-Sperre ist gesetzt. Zu lösen ist sie im Reiter VFO.");
        }
        if (autoRitRun_) {
            throw refused("Auto-RIT läuft. Erst Auto-RIT ausschalten.");
        }
        autoVfoDetach();
        job = std::make_shared<AutoVfoJob>();
        job->estimator = std::make_shared<dsp::autotune::Estimator>(mode_, autotuneRing_->rateHz());
        job->freqHz = freqHz_;
        job->mode = mode_;
        job->started = std::chrono::steady_clock::now();
        autotuneJob_ = job;
        // Under the same lock as the processing thread (chainMutex_): nothing is missing between
        // the pre-roll and the first new block.
        const dsp::CVec pre = autotuneRing_->snapshot();
        job->estimator->push(pre);
        preS = double(pre.size()) / autotuneRing_->rateHz();
        autotuneRing_->listener = [estimator = job->estimator](const dsp::CVec& block) { estimator->push(block); };
        Value state = Value::map();
        state.set("state", Value::string("listening"));
        state.set("seconds", Value::number(0.0));
        state.set("max_s", Value::number(kAutoVfoMaxS));
        state.set("pre_s", Value::number(round1(preS)));
        state.set("shift_hz", Value::null());
        state.set("reason", Value::null());
        state.set("margin", Value::number(0.0));
        state.set("voiced", Value::integer(0));
        autotuneState_ = state;
        previous = std::move(autoVfoThread_);
    }
    if (previous.joinable()) {
        previous.join(); // the previous one was cancelled and ends shortly
    }
    std::thread worker([this, job] { autoVfoRun(job); });
    {
        std::lock_guard lock(mutex_);
        autoVfoThread_ = std::move(worker);
    }
    log::info(log::kRig, "Auto-VFO: höre auf " + numtext::fixed(double(job->freqHz) / 1e6, 6) + " MHz " + job->mode +
                             " (Vorlauf " + numtext::fixed(preS, 1) + " s)");
}

void PlutoRig::autoVfoCancel() {
    std::lock_guard lock(mutex_);
    if (autotuneJob_) {
        autoVfoDetach();
        autotuneState_.set("state", Value::string("cancelled"));
    }
}

Value PlutoRig::autoVfoStatus() {
    std::lock_guard lock(mutex_);
    return autotuneState_;
}

// Under mutex_: detach Auto-VFO from the pre-roll.
void PlutoRig::autoVfoDetach() {
    std::shared_ptr<AutoVfoJob> job = std::move(autotuneJob_);
    autotuneJob_.reset();
    if (job) {
        {
            std::lock_guard wait(job->mutex);
            job->cancelled = true;
        }
        job->wake.notify_all();
    }
    std::lock_guard chainLock(chainMutex_);
    if (autotuneRing_) {
        autotuneRing_->listener = nullptr;
    }
}

// Under mutex_: why listening must not continue, or nothing.
std::optional<std::string> PlutoRig::autoVfoInterrupted(const AutoVfoJob& job) {
    if (stopping_ || !open_) {
        return "closed";
    }
    if (txMuted_) {
        return "tx";
    }
    if (freqHz_ != job.freqHz) {
        return "retuned";
    }
    if (mode_ != job.mode) {
        return "mode";
    }
    return std::nullopt;
}

void PlutoRig::autoVfoFinish(const std::shared_ptr<AutoVfoJob>& job, const std::string& state,
                             std::optional<std::string> reason) {
    std::lock_guard lock(mutex_);
    if (autotuneJob_ != job) {
        return; // cancelled or restarted: then the other one applies
    }
    autoVfoDetach();
    autotuneState_.set("state", Value::string(state));
    if (reason) {
        autotuneState_.set("reason", Value::string(*reason));
    }
}

// The thread: evaluate the pre-roll immediately, then until the result is certain, and move
// once. The comparison is against the most recent result that lies at least
// AUTO_VFO_SPAN_S back.
void PlutoRig::autoVfoRun(std::shared_ptr<AutoVfoJob> job) {
    threads::nameCurrentThread("plutotrx-autovfo");
    std::vector<std::pair<double, dsp::autotune::Result>> history;
    double wait = 0.0;
    while (true) {
        {
            std::unique_lock lock(job->mutex);
            if (job->wake.wait_for(lock, std::chrono::duration<double>(wait),
                                   [&] { return job->cancelled || stopping_; })) {
                return;
            }
        }
        wait = kAutoVfoPollS;
        std::optional<std::string> reason;
        {
            std::lock_guard lock(mutex_);
            reason = autoVfoInterrupted(*job);
        }
        if (reason) {
            log::info(log::kRig, "Auto-VFO abgebrochen: " + *reason);
            autoVfoFinish(job, "aborted", reason);
            return;
        }
        dsp::autotune::Result result;
        try {
            result = job->estimator->update();
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Auto-VFO: Schätzung fehlgeschlagen: ") + error.what());
            autoVfoFinish(job, "aborted", std::string("error"));
            return;
        }
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - job->started).count();
        {
            std::lock_guard lock(mutex_);
            if (autotuneJob_ == job) {
                autotuneState_.set("seconds", Value::number(round1(now)));
                autotuneState_.set("margin", Value::number(round2(result.margin)));
                autotuneState_.set("voiced", Value::integer(result.voiced));
            }
        }
        // A little slack for the thread's timing.
        std::optional<dsp::autotune::Result> earlier;
        for (auto it = history.rbegin(); it != history.rend(); ++it) {
            if (now - it->first >= kAutoVfoSpanS - 0.1 * kAutoVfoPollS) {
                earlier = it->second;
                break;
            }
        }
        if (sure(earlier, result)) {
            autoVfoApply(job, result.offsetHz.value_or(0.0));
            return;
        }
        history.emplace_back(now, result);
        if (now >= kAutoVfoMaxS) {
            const std::string state = result.offsetHz ? "ambiguous" : "no_speech";
            log::info(log::kRig, "Auto-VFO ohne Ergebnis: " + state + " (Abstand " + numtext::fixed(result.margin, 2) +
                                     ", " + std::to_string(result.voiced) + " Rahmen)");
            autoVfoFinish(job, state, std::nullopt);
            return;
        }
    }
}

// Moves the VFO by the measured offset, once. If RIT was set by hand,
// it stays: VFO plus offset then lands on the carrier.
void PlutoRig::autoVfoApply(const std::shared_ptr<AutoVfoJob>& job, double offsetHz) {
    const auto shift = static_cast<std::int64_t>(pyRoundInt(offsetHz));
    double seconds = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (autotuneJob_ != job) {
            return;
        }
        if (const std::optional<std::string> reason = autoVfoInterrupted(*job)) {
            autoVfoFinish(job, "aborted", reason);
            return;
        }
        // Detach first: setFrequency changes freqHz_, and the thread must
        // not read that as "changed".
        autoVfoDetach();
        try {
            setFrequency(double(job->freqHz + shift));
        } catch (const RigException& error) {
            autotuneState_.set("state", Value::string("refused"));
            autotuneState_.set("reason", Value::string(error.what()));
            return;
        }
        seconds = round1(std::chrono::duration<double>(std::chrono::steady_clock::now() - job->started).count());
        autotuneState_.set("state", Value::string("done"));
        autotuneState_.set("shift_hz", Value::integer(shift));
        autotuneState_.set("seconds", Value::number(seconds));
    }
    log::info(log::kRig, "Auto-VFO: VFO um " + std::string(shift >= 0 ? "+" : "") + std::to_string(shift) + " Hz auf " +
                             numtext::fixed(double(job->freqHz + shift) / 1e6, 6) + " MHz nach " +
                             numtext::fixed(seconds, 1) + " s");
}

// -- Auto-RIT -------------------------------------------------------------------------

void PlutoRig::autoRitSet(bool on) {
    if (!on) {
        autoRitStop("off");
        return;
    }
    check();
    std::lock_guard serial(autotuneThreadMutex_);
    std::shared_ptr<AutoRitRun> run;
    std::thread previous;
    {
        std::lock_guard lock(mutex_);
        std::lock_guard chainLock(chainMutex_);
        if (!chain_ || !autotuneRing_) {
            throw rigError("Rig ist nicht offen");
        }
        refuseOnDirectBand("Auto-RIT");
        if (!autotuneMode(mode_)) {
            throw refused("Auto-RIT gibt es nur in USB und LSB.");
        }
        if (autoRitRun_) {
            return;
        }
        if (autotuneJob_) {
            autoVfoDetach();
            autotuneState_.set("state", Value::string("cancelled"));
        }
        run = std::make_shared<AutoRitRun>();
        run->freqHz = freqHz_;
        autoRitRun_ = run;
        vfo_.rit = true;
        vfo_.ritOffset = 0.0;
        ritApply();
        Value state = Value::map();
        state.set("active", Value::boolean(true));
        state.set("rit_hz", Value::number(0.0));
        state.set("updates", Value::integer(0));
        state.set("last_shift_hz", Value::null());
        state.set("seconds", Value::number(0.0));
        state.set("margin", Value::number(0.0));
        state.set("voiced", Value::integer(0));
        state.set("reason", Value::null());
        autoRitState_ = state;
        previous = std::move(autoRitThread_);
    }
    if (previous.joinable()) {
        previous.join();
    }
    std::thread worker([this, run] { autoRitLoop(run); });
    {
        std::lock_guard lock(mutex_);
        autoRitThread_ = std::move(worker);
    }
    log::info(log::kRig, "Auto-RIT ein auf " + numtext::fixed(double(run->freqHz) / 1e6, 6) + " MHz");
}

Value PlutoRig::autoRitStatus() {
    std::lock_guard lock(mutex_);
    return autoRitState_;
}

// Ends Auto-RIT: RIT off, offset 0. Does not throw.
void PlutoRig::autoRitStop(const std::string& reason) {
    {
        std::lock_guard lock(mutex_);
        std::shared_ptr<AutoRitRun> run = std::move(autoRitRun_);
        autoRitRun_.reset();
        if (!run) {
            return;
        }
        {
            std::lock_guard wait(run->mutex);
            run->stopped = true;
        }
        run->wake.notify_all();
        {
            std::lock_guard chainLock(chainMutex_);
            if (autotuneRing_) {
                autotuneRing_->listener = nullptr;
            }
        }
        vfo_.rit = false;
        vfo_.ritOffset = 0.0;
        ritApply();
        autoRitState_.set("active", Value::boolean(false));
        autoRitState_.set("rit_hz", Value::number(0.0));
        autoRitState_.set("reason", Value::string(reason));
    }
    log::info(log::kRig, "Auto-RIT aus (" + reason + ")");
}

// Under mutex_: why Auto-RIT ends, or nothing.
std::optional<std::string> PlutoRig::autoRitEnded() {
    if (stopping_ || !open_) {
        return "closed";
    }
    if (!autotuneMode(mode_)) {
        return "mode";
    }
    if (!vfo_.rit) {
        return "rit_off";
    }
    return std::nullopt;
}

void PlutoRig::autoRitLoop(std::shared_ptr<AutoRitRun> run) {
    threads::nameCurrentThread("plutotrx-autorit");
    std::optional<dsp::autotune::Result> previous;
    while (true) {
        {
            std::unique_lock lock(run->mutex);
            if (run->wake.wait_for(lock, std::chrono::duration<double>(kAutoRitPollS),
                                   [&] { return run->stopped || stopping_; })) {
                if (stopping_ && !run->stopped) {
                    lock.unlock();
                    autoRitStop("closed");
                }
                return;
            }
        }
        try {
            previous = autoRitStep(run, previous);
        } catch (const std::exception& error) {
            log::error(log::kRig, std::string("Auto-RIT: Schätzung fehlgeschlagen: ") + error.what());
            autoRitStop("error");
            return;
        }
        std::lock_guard lock(run->mutex);
        if (run->stopped) {
            return;
        }
    }
}

// One cycle of Auto-RIT. Returns the result for the next comparison.
std::optional<dsp::autotune::Result> PlutoRig::autoRitStep(const std::shared_ptr<AutoRitRun>& run,
                                                           const std::optional<dsp::autotune::Result>& previous) {
    std::shared_ptr<dsp::autotune::Estimator> estimator;
    std::optional<std::string> reason;
    {
        std::lock_guard lock(mutex_);
        if (autoRitRun_ != run) {
            std::lock_guard wait(run->mutex);
            run->stopped = true;
            return std::nullopt;
        }
        reason = autoRitEnded();
        if (!reason) {
            estimator = autoRitTake(*run);
        }
    }
    if (reason) {
        autoRitStop(*reason);
        return std::nullopt;
    }
    if (!estimator) {
        return std::nullopt;
    }
    const dsp::autotune::Result result = estimator->update();
    std::int64_t shift = 0;
    double offset = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (autoRitRun_ != run || run->estimator != estimator) {
            return std::nullopt;
        }
        autoRitState_.set("seconds", Value::number(round1(result.seconds)));
        autoRitState_.set("margin", Value::number(round2(result.margin)));
        autoRitState_.set("voiced", Value::integer(result.voiced));
        if (!sure(previous, result)) {
            return result;
        }
        shift = static_cast<std::int64_t>(pyRoundInt(result.offsetHz.value_or(0.0)));
        if (double(std::llabs(shift)) < kAutoRitDeadbandHz) {
            return result;
        }
        if (!run->stamp || !(autotuneStamp() == *run->stamp)) {
            return std::nullopt; // changed in the meantime: the measurement no longer applies
        }
        offset = autoRitShift(shift);
    }
    log::info(log::kRig, "Auto-RIT: " + std::string(shift >= 0 ? "+" : "") + std::to_string(shift) + " Hz, RIT jetzt " +
                             numtext::fixed(offset, 0) + " Hz");
    return std::nullopt;
}

// Under mutex_: the estimator for this cycle; nothing if there is nothing
// to measure this time (transmitted, VFO changed).
std::shared_ptr<dsp::autotune::Estimator> PlutoRig::autoRitTake(AutoRitRun& run) {
    if (freqHz_ != run.freqHz) {
        // A different station: start over, without offset.
        run.freqHz = freqHz_;
        vfo_.ritOffset = 0.0;
        ritApply();
        autoRitState_.set("rit_hz", Value::number(0.0));
        return nullptr;
    }
    if (txMuted_ || !autotuneRing_) {
        return nullptr;
    }
    std::lock_guard chainLock(chainMutex_);
    const AutotuneStamp stamp = autotuneStamp();
    if (!run.estimator || !run.stamp || !(stamp == *run.stamp)) {
        run.estimator = std::make_shared<dsp::autotune::Estimator>(mode_, autotuneRing_->rateHz(), kAutotunePreS);
        run.estimator->push(autotuneRing_->snapshot());
        run.stamp = stamp;
        autotuneRing_->listener = [estimator = run.estimator](const dsp::CVec& block) { estimator->push(block); };
    }
    return run.estimator;
}

// Under mutex_: adjust the RIT by shift. Returns the new offset.
double PlutoRig::autoRitShift(std::int64_t shift) {
    const double offset = std::clamp(vfo_.ritOffset + double(shift), -kRitMaxHz, kRitMaxHz);
    vfo_.ritOffset = offset;
    ritApply();
    const std::int64_t updates = autoRitState_.get("updates").isNull() ? 0 : autoRitState_.get("updates").asInt();
    autoRitState_.set("rit_hz", Value::number(offset));
    autoRitState_.set("last_shift_hz", Value::integer(shift));
    autoRitState_.set("updates", Value::integer(updates + 1));
    return offset;
}

// Under mutex_: what keeps the pre-roll valid.
AutotuneStamp PlutoRig::autotuneStamp() {
    return {freqHz_, mode_, txMuted_, vfo_.rit ? vfo_.ritOffset : 0.0};
}

// Under mutex_: on a direct band Auto-VFO and Auto-RIT do not continue.
void PlutoRig::directBandEntered() {
    if (autotuneJob_) {
        autoVfoDetach();
        autotuneState_.set("state", Value::string("cancelled"));
    }
    if (autoRitRun_) {
        autoRitStop("band");
    }
}

// Under mutex_, in open after the chain: create the pre-roll and attach it.
void PlutoRig::buildAutotune() {
    std::lock_guard chainLock(chainMutex_);
    // The ring asks in the processing thread, without mutex_: for the stamp that process
    // stored for this block under mutex_.
    autotuneRing_ = std::make_unique<AutotuneRing>(chain_->audioRateHz(), [this] { return blockStamp_; });
    chain_->setRing([ring = autotuneRing_.get()](const dsp::CVec& block) { ring->feed(block); });
}

// On close, without mutex_: end both and join their threads.
void PlutoRig::stopAutotune() {
    autoVfoCancel();
    autoRitStop("closed");
    std::lock_guard serial(autotuneThreadMutex_);
    std::thread vfoThread;
    std::thread ritThread;
    {
        std::lock_guard lock(mutex_);
        vfoThread = std::move(autoVfoThread_);
        ritThread = std::move(autoRitThread_);
    }
    if (vfoThread.joinable()) {
        vfoThread.join();
    }
    if (ritThread.joinable()) {
        ritThread.join();
    }
}

} // namespace styxmtr::rig
