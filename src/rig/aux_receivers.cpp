#include "rig/aux_receivers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

#include "base/log.h"
#include "base/threads.h"
#include "core/qo100.h"
#include "dsp/resample.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

// Like the rig's tuning range: 40 % of the rate on either side of the LO.
constexpr double kReachFraction = 0.4;
// A slot counts as heard while aux_read_audio fetched it within this time; the
// speaker fetches every block, so one second bridges any gap of the feed.
constexpr std::int64_t kHeardNs = 1'000'000'000;

void putSample(std::string& pcm, std::size_t i, float value) {
    const auto sample = static_cast<std::int16_t>(std::clamp(double(value), -1.0, 1.0) * 32767.0);
    pcm[2 * i] = static_cast<char>(sample & 0xFF);
    pcm[2 * i + 1] = static_cast<char>((sample >> 8) & 0xFF);
}

} // namespace

AuxReceivers::AuxReceivers(core::Config config) : config_(std::move(config)) {}

AuxReceivers::~AuxReceivers() {
    stop();
}

AuxReceivers::Slot& AuxReceivers::at(int slot) {
    if (slot < 0 || slot >= kSlots) {
        throw std::out_of_range("Nebenempfänger " + std::to_string(slot) + " gibt es nicht (0 bis " +
                                std::to_string(kSlots - 1) + ")");
    }
    return slots_[std::size_t(slot)];
}

const AuxReceivers::Slot& AuxReceivers::at(int slot) const {
    return const_cast<AuxReceivers*>(this)->at(slot);
}

bool AuxReceivers::hasAudio(const std::string& mode) {
    // RADE needs its voice decoder, which only the main chain carries: the
    // auxiliary chain shows the signal but stays silent.
    return mode != "RADE" && mode != "RADE2" && mode != "WFM";
}

const char* AuxReceivers::stateName(State state) {
    switch (state) {
    case State::Off:
        return "off";
    case State::Waiting:
        return "waiting";
    case State::Receiving:
        return "receiving";
    case State::OutOfRange:
        return "out_of_range";
    case State::Resting:
        return "resting";
    case State::Unsupported:
        return "unsupported";
    }
    return "off";
}

void AuxReceivers::start() {
    std::lock_guard lock(queueMutex_);
    if (running_) {
        return;
    }
    running_ = true;
    queue_.clear();
    lost_ = 0;
    thread_ = std::thread([this] { loop(); });
}

void AuxReceivers::stop() {
    {
        std::lock_guard lock(queueMutex_);
        if (!running_) {
            return;
        }
        running_ = false;
        queue_.clear();
    }
    queueReady_.notify_all();
    audioReady_.notify_all();
    if (thread_.joinable()) {
        thread_.join();
    }
    for (Slot& slot : slots_) {
        std::lock_guard lock(slot.mutex);
        slot.chain.reset();
        slot.detail.reset();
        slot.changed = slot.setup.has_value();
        slot.state = slot.setup ? State::Waiting : State::Off;
        slot.snrDb.reset();
        slot.levelDbfs = -300.0;
    }
    std::lock_guard audio(audioMutex_);
    for (Slot& slot : slots_) {
        slot.audio.clear();
    }
}

void AuxReceivers::open(int index, const AuxSetup& setup) {
    Slot& slot = at(index);
    {
        std::lock_guard lock(slot.mutex);
        slot.setup = setup;
        slot.changed = true;
        slot.state = setup.mode == "WFM" ? State::Unsupported : State::Waiting;
        slot.snrDb.reset();
    }
    slot.wantedHz = setup.mode == "WFM" ? 0 : setup.freqHz;
    openMask_.fetch_or(1U << unsigned(index));
    std::lock_guard audio(audioMutex_);
    slot.audio.clear();
}

void AuxReceivers::close(int index) {
    Slot& slot = at(index);
    openMask_.fetch_and(~(1U << unsigned(index)));
    slot.wantedHz = 0;
    {
        std::lock_guard lock(slot.mutex);
        slot.setup.reset();
        slot.changed = false;
        slot.chain.reset();
        slot.detail.reset();
        slot.state = State::Off;
        slot.snrDb.reset();
        slot.levelDbfs = -300.0;
    }
    {
        std::lock_guard audio(audioMutex_);
        slot.audio.clear();
    }
    audioReady_.notify_all();
}

void AuxReceivers::closeAll() {
    for (int i = 0; i < kSlots; ++i) {
        close(i);
    }
}

bool AuxReceivers::anyOpen() const {
    return openMask_.load() != 0;
}

std::vector<double> AuxReceivers::frequenciesHz() const {
    std::vector<double> out;
    for (const Slot& slot : slots_) {
        if (const std::int64_t hz = slot.wantedHz.load(); hz > 0) {
            out.push_back(double(hz));
        }
    }
    return out;
}

void AuxReceivers::feed(const dsp::CVec& block, std::int64_t index, const AuxContext& context) {
    if (!anyOpen()) {
        return;
    }
    {
        std::lock_guard lock(queueMutex_);
        if (!running_) {
            return;
        }
        while (queue_.size() >= kQueueBlocks) {
            queue_.pop_front();
            ++lost_;
        }
        queue_.push_back({block, index, context});
    }
    queueReady_.notify_one();
}

std::int64_t AuxReceivers::lostBlocks() const {
    std::lock_guard lock(queueMutex_);
    return lost_;
}

void AuxReceivers::loop() {
    threads::nameCurrentThread("plutotrx-aux");
    while (true) {
        Job job;
        {
            std::unique_lock lock(queueMutex_);
            queueReady_.wait(lock, [this] { return !queue_.empty() || !running_; });
            if (!running_) {
                return;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
        }
        const unsigned mask = openMask_.load();
        for (int i = 0; i < kSlots; ++i) {
            if ((mask & (1U << unsigned(i))) == 0) {
                continue;
            }
            try {
                compute(slots_[std::size_t(i)], job);
            } catch (const std::exception& error) {
                // One broken slot must not take the others along: it closes.
                log::error(log::kRig, "Nebenempfänger " + std::to_string(i) + " beendet: " + error.what());
                close(i);
            }
        }
    }
}

void AuxReceivers::build(Slot& slot, const AuxContext& context) {
    const AuxSetup& setup = *slot.setup;
    // RADE has no voice decoder here: the chain demodulates it as USB, for the
    // detail view and the S/N.
    const std::string mode = (setup.mode == "RADE" || setup.mode == "RADE2") ? "USB" : setup.mode;
    // Another mode is another memory: a new chain too. The old one is still tuned to its last
    // frequency, and setMode tunes there again: after a jump of the LO to another band that
    // threw, and the slot closed.
    if (!slot.chain || slot.rateHz != context.rateHz || slot.chain->mode() != mode) {
        // RxChain tunes itself to QO-100 when it is built. On a direct band (2 m, 70 cm) that
        // lies hundreds of MHz from the LO and throws, which closed the slot at once: build it
        // on the QO-100 IF of that frequency, the retarget below moves it to the real LO.
        const double qo100IfHz = qo100::downlinkToIf(qo100::beaconMiddle().downlinkHz + 50'000.0,
                                                     config_.number("lnb_lo_hz"), 0.0);
        const double builtLoHz = std::abs(qo100IfHz - context.loHz) < context.rateHz / 2.0 ? context.loHz : qo100IfHz;
        slot.chain = std::make_unique<dsp::RxChain>(context.rateHz, builtLoHz, config_, mode);
        slot.detail = std::make_shared<dsp::DetailView>(dsp::kAudioRateHz, setup.ifWindow);
        slot.chain->setDetail(slot.detail);
        slot.rateHz = context.rateHz;
        slot.loHz = std::nan("");
    }
    if (slot.loHz != context.loHz || slot.lnbLoHz != context.lnbLoHz) {
        slot.chain->retarget(context.loHz, context.lnbLoHz, context.beaconOffsetHz);
        slot.loHz = context.loHz;
        slot.lnbLoHz = context.lnbLoHz;
    }
    if (!setup.filterPreset.empty()) {
        slot.chain->setFilterPreset(setup.filterPreset, setup.filterWidthHz);
    }
    slot.chain->setNr(setup.nrPercent);
    slot.chain->setSquelchDb(setup.squelchDb);
    slot.chain->setSquelchVoice(setup.squelchVoice);
    slot.chain->setFmDeviation(setup.fmDeviationHz);
    slot.detail->setIfWindow(setup.ifWindow);
    slot.changed = false;
}

void AuxReceivers::compute(Slot& slot, const Job& job) {
    dsp::FVec audio;
    {
        std::lock_guard lock(slot.mutex);
        if (!slot.setup || slot.setup->mode == "WFM") {
            return;
        }
        const AuxContext& context = job.context;
        if (context.rateHz <= 0.0) {
            return;
        }
        if (slot.changed || !slot.chain || slot.rateHz != context.rateHz || slot.loHz != context.loHz ||
            slot.lnbLoHz != context.lnbLoHz) {
            build(slot, context);
        }
        const double hz = double(slot.setup->freqHz);
        const double offset = qo100::downlinkToIf(hz, context.lnbLoHz, context.beaconOffsetHz) - context.loHz;
        if (std::abs(offset) > context.rateHz * kReachFraction) {
            slot.state = State::OutOfRange;
            slot.snrDb.reset();
            slot.levelDbfs = -300.0;
            return;
        }
        if (context.resting) {
            slot.state = State::Resting;
            return;
        }
        slot.chain->setPllSource(context.pll);
        slot.chain->setRxGainDb(context.rxGainDb);
        slot.chain->tune(hz, context.beaconOffsetHz);
        // Heard: fetched within the last second (the speaker asks every block).
        const std::int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count();
        const bool heard = hasAudio(slot.setup->mode) && now - slot.readNs.load() < kHeardNs;
        if (heard) {
            audio = (*slot.chain)(job.block, job.index);
        } else {
            slot.chain->measure(job.block, job.index);
        }
        slot.state = State::Receiving;
        slot.snrDb = slot.chain->snrShownDb(); // the display value
        slot.levelDbfs = slot.chain->levelDbfs();
        if (!hasAudio(slot.setup->mode)) {
            audio.clear();
        }
    }
    if (audio.empty()) {
        return;
    }
    const auto maxSamples = static_cast<std::size_t>(kAudioSeconds * dsp::kAudioRateHz);
    {
        std::lock_guard lock(audioMutex_);
        slot.audio.insert(slot.audio.end(), audio.begin(), audio.end());
        if (slot.audio.size() > maxSamples) {
            slot.audio.erase(slot.audio.begin(),
                             slot.audio.begin() + std::ptrdiff_t(slot.audio.size() - maxSamples));
        }
    }
    audioReady_.notify_all();
}

Value AuxReceivers::status() const {
    Value out = Value::list();
    for (int i = 0; i < kSlots; ++i) {
        const Slot& slot = slots_[std::size_t(i)];
        std::lock_guard lock(slot.mutex);
        Value entry = Value::map();
        entry.set("slot", Value::integer(i));
        entry.set("open", Value::boolean(slot.setup.has_value()));
        entry.set("freq_hz", slot.setup ? Value::integer(slot.setup->freqHz) : Value::null());
        entry.set("mode", slot.setup ? Value::string(slot.setup->mode) : Value::null());
        entry.set("state", Value::string(stateName(slot.state)));
        entry.set("audio", Value::boolean(slot.setup && hasAudio(slot.setup->mode)));
        // The filter in Hz around the slot's frequency, as read_detail_view's caller
        // gets it from rx_settings (filter_low, filter_high).
        if (slot.chain && slot.setup && slot.setup->mode != "WFM") {
            const auto [low, high] = slot.chain->passbandAroundVfoHz();
            entry.set("filter_low", Value::number(low));
            entry.set("filter_high", Value::number(high));
        } else {
            entry.set("filter_low", Value::null());
            entry.set("filter_high", Value::null());
        }
        entry.set("snr_db", slot.snrDb ? Value::number(*slot.snrDb) : Value::null());
        entry.set("level_dbfs", Value::number(slot.levelDbfs));
        out.append(std::move(entry));
    }
    return out;
}

Value AuxReceivers::readDetail(int index, double ifViewHz) {
    Slot& slot = at(index);
    std::lock_guard lock(slot.mutex);
    if (!slot.detail || slot.state != State::Receiving) {
        // Asking still counts: the view starts computing with the next block.
        if (slot.detail) {
            slot.detail->markAsked();
        }
        return Value::null();
    }
    slot.detail->setViews(ifViewHz, 0.0);
    return slot.detail->read();
}

std::string AuxReceivers::readAudio(int index, double timeoutS) {
    Slot& slot = at(index);
    slot.readNs.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now().time_since_epoch())
                          .count());
    std::unique_lock lock(audioMutex_);
    if (slot.audio.empty()) {
        audioReady_.wait_for(lock, std::chrono::duration<double>(std::max(0.0, timeoutS)), [&] {
            return !slot.audio.empty() || !running_.load() || (openMask_.load() & (1U << unsigned(index))) == 0;
        });
    }
    std::string pcm(slot.audio.size() * 2, '\0');
    std::size_t i = 0;
    for (const float value : slot.audio) {
        putSample(pcm, i++, value);
    }
    slot.audio.clear();
    return pcm;
}

} // namespace styxmtr::rig
