#include "app/web_rig.h"

#include <QTimer>

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

#include "base/log.h"
#include "base/threads.h"
#include "core/bands.h"
#include "core/numtext.h"
#include "dsp/rx_chain.h"
#include "dsp/spectrum.h"
#include "rig/pluto_rig_util.h"

namespace styxmtr::app {

using rig::contains;
using rig::finiteNumber;
using rig::oneOf;
using rig::pyRoundInt;
using rig::refused;
using rig::textOf;
using rig::truthy;
using wire::Value;

namespace {

constexpr double kAudioHz = 48'000.0;
constexpr std::size_t kMostQueued = 48'000; // samples: one second, then the oldest go
constexpr int kPaceMs = 50;
constexpr double kRitMaxHz = 2'500.0;
constexpr double kSquelchMaxDb = 30.0;
constexpr double kFreshS = 2.0;
constexpr double kWidestHz = 5'900.0; // the audio of the distant receiver ends at 6 kHz
constexpr double kDetailAudioSpanHz = 4'000.0;
// S9 per IARU Region 1, below and above 30 MHz.
constexpr double kS9HfDbm = -73.0;
constexpr double kS9VhfDbm = -93.0;
constexpr double kHfEndHz = 30e6;
// Where no amateur band lies: the waterfall with fixed edges moves on in these steps.
constexpr double kGridHz = 500'000.0;
// A receiver that samples more than this at once shows a band, otherwise all it has.
constexpr double kWideWindowHz = 12e6;
constexpr double kNarrowestHz = 5'000.0;

// The same places and names as at the Pluto (rig/pluto_rig.cpp).
const std::map<std::string, std::vector<std::string>> kFilterSlots = {
    {"ssb", {"ssb_weit", "ssb_breit", "ssb_standard", "ssb_eng"}},
    {"cw", {"cw_500", "cw_500", "cw_250", "cw_100"}},
    {"am", {"am_breit", "am_breit", "am_standard", "am_eng"}},
    {"fm", {"fm_breit", "fm_breit", "fm_standard", "fm_eng"}},
};
const std::vector<std::string> kFilterKeys = {"fil0", "fil1", "fil2", "fil3"};
const std::vector<std::string> kModes = {"USB",  "LSB",    "CW", "CW-R", "USB-D", "LSB-D",
                                         "CW-D", "CW-R-D", "AM", "FM",   "WFM"};
const std::vector<std::string> kDataModes = {"USB-D", "LSB-D", "CW-D", "CW-R-D"};
const std::vector<std::pair<std::string, double>> kSpans = {
    {"s2_5", 2.5e3}, {"s5", 5e3},     {"s10", 10e3},   {"s25", 25e3},   {"s50", 50e3},
    {"s100", 100e3}, {"s250", 250e3}, {"s500", 500e3}, {"s750", 750e3}, {"s1000", 1e6}};
const std::vector<std::pair<std::string, int>> kZooms = {{"1x", 1}, {"2x", 2}, {"4x", 4}, {"8x", 8}, {"16x", 16}};

const std::vector<std::string> kMethods = {
    "open",      "close",           "read_state",      "set_frequency",    "set_rig_mode", "rx_settings",
    "set_rx",    "scope_settings",  "set_scope",       "vfo_settings",     "set_vfo",      "set_vfo_frequency",
    "band_info", "tuning_range_hz", "tx_frequency_hz", "s_meter",          "snr_db",       "stream_status",
    "set_ptt",   "beacon_status",   "device_health",   "read_detail_view", "tx_settings",  "tx_meter"};
const std::vector<std::string> kAttrs = {"allow_tx", "describe", "level_dbfs"};
// What the interface asks every radio for; here there is nothing to tell.
const std::vector<std::string> kEmpty = {"beacon_status", "beacon_text", "multimedia_beacon", "read_beacon_view",
                                         "tx_settings",   "tx_meter",    "device_health"};

template <typename T>
T valueOf(const std::vector<std::pair<std::string, T>>& list, const std::string& key) {
    return std::find_if(list.begin(), list.end(), [&](const auto& one) { return one.first == key; })->second;
}

template <typename T>
std::vector<std::string> keysOfList(const std::vector<std::pair<std::string, T>>& list) {
    std::vector<std::string> out;
    for (const auto& one : list) {
        out.push_back(one.first);
    }
    return out;
}

Value textList(const std::vector<std::string>& items) {
    Value out = Value::list();
    for (const std::string& item : items) {
        out.append(Value::string(item));
    }
    return out;
}

double round1(double value) {
    return std::nearbyint(value * 10.0) / 10.0;
}

const dsp::FilterPreset& presetOf(const std::string& mode, const std::string& filter) {
    const auto at = std::size_t(std::find(kFilterKeys.begin(), kFilterKeys.end(), filter) - kFilterKeys.begin());
    return dsp::filterPreset(kFilterSlots.at(dsp::modeFamily(mode)).at(at));
}

double power(double db) {
    return std::pow(10.0, db / 10.0);
}

double decibel(double value) {
    return 10.0 * std::log10(std::max(value, 1e-30));
}

// The level that three quarters of the values exceed: below signals, whatever they fill.
double lowerQuarter(dsp::DVec values) {
    const auto at = values.begin() + std::ptrdiff_t(values.size() / 4);
    std::nth_element(values.begin(), at, values.end());
    return *at;
}

// The shown part of a line of the spectrum as 2000 columns in dB; -300 beside it.
dsp::DVec columnsOf(const web::Frame& frame, const web::Range& view) {
    constexpr double kBlendLowDb = 6.0; // from here on a narrow carrier stands out
    constexpr double kBlendHighDb = 12.0;
    const auto count = std::size_t(dsp::kDefaultPoints);
    const double binHz = (frame.highHz - frame.lowHz) / double(frame.db.size());
    const double columnHz = (view.highHz - view.lowHz) / double(count);
    const double floorDb = lowerQuarter(frame.db);
    const auto bins = std::ptrdiff_t(frame.db.size());
    dsp::DVec out(count, -300.0);
    for (std::size_t i = 0; i < count; ++i) {
        const double from = view.lowHz + double(i) * columnHz;
        const double at = (from + columnHz / 2.0 - frame.lowHz) / binHz - 0.5; // in bins, from the middle of the first
        if (at < -0.5 || at > double(bins) - 0.5) {
            continue;
        }
        if (columnHz <= binHz) {
            const auto left = std::clamp<std::ptrdiff_t>(std::ptrdiff_t(std::floor(at)), 0, bins - 1);
            const auto right = std::min(left + 1, bins - 1);
            const double share = std::clamp(at - double(left), 0.0, 1.0);
            out[i] = frame.db[std::size_t(left)] * (1.0 - share) + frame.db[std::size_t(right)] * share;
            continue;
        }
        const auto first = std::clamp<std::ptrdiff_t>(std::ptrdiff_t((from - frame.lowHz) / binHz), 0, bins - 1);
        const auto last = std::clamp<std::ptrdiff_t>(std::ptrdiff_t((from + columnHz - frame.lowHz) / binHz), first + 1,
                                                     bins);
        double peak = -300.0;
        double sum = 0.0;
        for (std::ptrdiff_t k = first; k < last; ++k) {
            peak = std::max(peak, frame.db[std::size_t(k)]);
            sum += power(frame.db[std::size_t(k)]);
        }
        const double mean = decibel(sum / double(last - first));
        const double weight = std::clamp((peak - floorDb - kBlendLowDb) / (kBlendHighDb - kBlendLowDb), 0.0, 1.0);
        out[i] = mean + weight * (peak - mean);
    }
    return out;
}

} // namespace

// The audio on its way to the sound card; 48 kHz, 16 bit.
class WebAudio : public rig::Audio {
public:
    std::string readRx(double timeoutS) override {
        std::unique_lock lock(mutex_);
        ready_.wait_for(lock, std::chrono::duration<double>(std::max(0.0, timeoutS)),
                        [this] { return closed_ || !pcm_.empty(); });
        return std::exchange(pcm_, {});
    }
    std::int64_t writeTx(const std::string&, int) override { return 0; }
    void close() override {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
            pcm_.clear();
        }
        ready_.notify_all();
    }
    int txRate() const override { return int(kAudioHz); }

    // Returns how many samples nobody fetched in time.
    std::size_t put(const std::string& pcm) {
        std::size_t lost = 0;
        {
            std::lock_guard lock(mutex_);
            if (closed_) {
                return 0;
            }
            pcm_ += pcm;
            if (pcm_.size() > 2 * kMostQueued) {
                lost = pcm_.size() / 2 - kMostQueued;
                pcm_.erase(0, 2 * lost);
            }
        }
        ready_.notify_all();
        return lost;
    }

private:
    std::mutex mutex_;
    std::condition_variable ready_;
    std::string pcm_;
    bool closed_ = false;
};

WebRig::WebRig(QString address, QString password, rig::SweepSink onSweep, std::function<void()> moved,
               std::function<void(const QString&)> notice)
    : address_(std::move(address)), password_(std::move(password)), onSweep_(std::move(onSweep)),
      moved_(std::move(moved)), notice_(std::move(notice)), nr_(kAudioHz, 32.0, 0.75, -15.0, 0.96, std::nullopt),
      output_(kAudioHz) {}

WebRig::~WebRig() {
    close();
}

rig::Names WebRig::names() const {
    return {kMethods, kAttrs};
}

std::string WebRig::gone() {
    std::lock_guard lock(mutex_);
    return state_ == State::Failed ? why_ : std::string();
}

// -- Connection ------------------------------------------------------------------

void WebRig::open() {
    {
        std::lock_guard once(openClose_);
        if (thread_) {
            return;
        }
        {
            std::lock_guard lock(mutex_);
            state_ = State::Opening;
            why_.clear();
        }
        stopping_ = false;
        thread_ = std::make_unique<QThread>();
        inThread_ = std::make_unique<QObject>();
        inThread_->moveToThread(thread_.get());
        QObject::connect(
            thread_.get(), &QThread::finished, thread_.get(),
            [this] {
                pace_.reset(); // sockets and timers end in the thread they live in
                receiver_.reset();
            },
            Qt::DirectConnection);
        thread_->start();
        QMetaObject::invokeMethod(inThread_.get(), [this] { run(); }, Qt::QueuedConnection);
    }
    std::string why;
    {
        std::unique_lock lock(mutex_);
        opened_.wait(lock, [this] { return state_ != State::Opening; });
        if (state_ == State::Open) {
            log::info(log::kRig, "Web-SDR offen: " + name_);
            return;
        }
        why = state_ == State::Failed ? why_ : std::string("Die Verbindung wurde abgebrochen.");
    }
    close();
    throw rig::rigError(why);
}

void WebRig::close() {
    stopping_ = true;
    {
        std::lock_guard lock(mutex_);
        state_ = State::Closed;
        for (const auto& reader : readers_) {
            if (const auto audio = reader.lock()) {
                audio->close();
            }
        }
        readers_.clear();
    }
    opened_.notify_all();
    std::lock_guard once(openClose_);
    if (!thread_) {
        return;
    }
    thread_->quit();
    thread_->wait();
    inThread_.reset();
    thread_.reset();
    log::info(log::kRig, "Web-SDR geschlossen");
}

void WebRig::run() {
    threads::nameCurrentThread("websdr");
    threads::setPriority(threads::Priority::Processing);
    try {
        const web::Address address = web::parseAddress(address_);
        const web::Found found = web::detect(address);
        if (stopping_) {
            return;
        }
        log::info(log::kRig, "Web-SDR: " + found.name.toStdString() + " unter " + found.base.toString().toStdString());
        web::Events events;
        events.ready = [this] { onReady(); };
        events.failed = [this](const QString& why) { onFailed(why); };
        events.audio = [this](const dsp::FVec& audio, double rateHz) { onAudio(audio, rateHz); };
        events.spectrum = [this](const web::Frame& frame) { onSpectrum(frame); };
        events.level = [this](double dbm) {
            std::lock_guard lock(mutex_);
            levelDbm_ = dbm;
            levelAt_ = Clock::now();
        };
        events.ranges = [this](std::vector<web::Range> ranges, web::Range window) {
            {
                std::lock_guard lock(mutex_);
                ranges_ = std::move(ranges);
                window_ = window;
            }
            apply();
        };
        events.moved = [this](double hz) { onMoved(hz); };
        events.notice = [this](const QString& what) {
            log::info(log::kRig, "Web-SDR: " + what.toStdString());
            if (notice_) {
                notice_(what);
            }
        };
        receiver_ = web::makeReceiver(found, password_.isEmpty() ? address.password : password_, std::move(events));
        {
            std::lock_guard lock(mutex_);
            name_ = address.shown.toStdString() + " (" + found.name.toStdString() + ")";
            wfm_ = receiver_->hasWfm();
            calibrated_ = receiver_->calibrated();
        }
        pace_ = std::make_unique<QTimer>();
        pace_->setSingleShot(true);
        pace_->setInterval(kPaceMs);
        QObject::connect(pace_.get(), &QTimer::timeout, pace_.get(), [this] {
            if (std::exchange(applyAgain_, false)) {
                applyNow();
            }
        });
        receiver_->start();
    } catch (const std::exception& error) {
        onFailed(QString::fromUtf8(error.what()));
    }
}

void WebRig::onReady() {
    {
        std::lock_guard lock(mutex_);
        if (state_ != State::Opening) {
            return;
        }
        if (hz_ == 0) {
            setHzLocked(7'100'000);
        }
        state_ = State::Open;
    }
    opened_.notify_all();
    apply();
}

void WebRig::onFailed(const QString& why) {
    {
        std::lock_guard lock(mutex_);
        if (state_ == State::Closed) {
            return;
        }
        state_ = State::Failed;
        why_ = why.toStdString();
    }
    opened_.notify_all();
}

void WebRig::onMoved(double hz) {
    bool running = false;
    {
        std::lock_guard lock(mutex_);
        // Back from the carrier to what the display shows.
        const double shift = tuningLocked().hz - double(hz_);
        setHzLocked(pyRoundInt(hz - shift));
        running = state_ == State::Open;
    }
    if (running && moved_) {
        moved_();
    }
}

void WebRig::apply() {
    if (QThread::currentThread() == thread_.get()) {
        applyNow();
        return;
    }
    std::lock_guard once(openClose_);
    if (inThread_) {
        QMetaObject::invokeMethod(inThread_.get(), [this] { applyNow(); }, Qt::QueuedConnection);
    }
}

// Turning the VFO gives dozens of steps a second; the distant receiver gets the last one.
void WebRig::applyNow() {
    if (!receiver_ || !pace_) {
        return;
    }
    if (pace_->isActive()) {
        applyAgain_ = true;
        return;
    }
    web::Tuning tuning;
    web::Range view;
    {
        std::lock_guard lock(mutex_);
        if (hz_ == 0) {
            return;
        }
        tuning = tuningLocked();
        view = viewLocked();
    }
    pace_->start();
    if (sentTuning_ != tuning) {
        sentTuning_ = tuning;
        receiver_->tune(tuning);
    }
    if (!sentView_ || sentView_->lowHz != view.lowHz || sentView_->highHz != view.highHz) {
        sentView_ = view;
        receiver_->setView(view);
    }
}

// -- Audio -------------------------------------------------------------------------

void WebRig::onAudio(const dsp::FVec& audio, double rateHz) {
    if (rateHz != audioRateHz_) {
        audioRateHz_ = rateHz;
        resampler_ = rateHz == kAudioHz ? nullptr : std::make_unique<dsp::FractionalResampler>(rateHz, kAudioHz, 16);
    }
    dsp::FVec out = audio;
    if (resampler_) {
        dsp::CVec in(audio.size());
        std::transform(audio.begin(), audio.end(), in.begin(), [](float v) { return dsp::cf(v, 0.0F); });
        const dsp::CVec fine = (*resampler_)(in);
        out.resize(fine.size());
        std::transform(fine.begin(), fine.end(), out.begin(), [](const dsp::cf& v) { return v.real(); });
    }
    std::optional<double> snr;
    {
        std::lock_guard lock(mutex_);
        nr_.enabled = rx_.nrMode == "omlsa" || (rx_.squelchOn && rx_.squelchMode == "voice");
        nr_.setLevel(rx_.nrMode == "omlsa" ? rx_.nrLevel : 0.0);
        output_.setThresholdDb(rx_.squelchOn && rx_.squelch > 0.0 ? std::optional(rx_.squelch / 100.0 * kSquelchMaxDb)
                                                                  : std::nullopt);
        output_.setVoice(rx_.squelchOn && rx_.squelchMode == "voice");
        snr = snrDb_;
    }
    out = nr_(out);
    {
        std::lock_guard lock(mutex_);
        if (detail_) {
            detail_->feedAudio(out, kDetailAudioSpanHz);
        }
    }
    out = output_(limiter_(out), snr, nr_.speechPresence());
    std::string pcm(out.size() * 2, '\0');
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto sample = std::uint16_t(std::int16_t(std::clamp(out[i], -1.0F, 1.0F) * 32767.0F));
        pcm[2 * i] = char(sample & 0xFFU);
        pcm[2 * i + 1] = char(sample >> 8U);
    }
    std::lock_guard lock(mutex_);
    std::erase_if(readers_, [](const auto& reader) { return reader.expired(); });
    for (const auto& reader : readers_) {
        if (const auto queue = reader.lock()) {
            audioLost_ += std::int64_t(queue->put(pcm));
        }
    }
}

std::shared_ptr<rig::Audio> WebRig::openAudio(int rateHz, bool /*withoutVolume*/) {
    if (double(rateHz) != kAudioHz) {
        throw rig::valueError("Der Web-SDR liefert den Ton nur mit 48000 Hz");
    }
    auto audio = std::make_shared<WebAudio>();
    std::lock_guard lock(mutex_);
    readers_.push_back(audio);
    return audio;
}

// -- Spectrum ------------------------------------------------------------------------

void WebRig::onSpectrum(const web::Frame& frame) {
    const auto now = Clock::now();
    const double passed = std::chrono::duration<double>(now - frameAt_).count();
    frameAt_ = now;
    if (passed < 2.0) {
        frameSeconds_ += 0.1 * (std::clamp(passed, 0.01, 1.0) - frameSeconds_);
    }
    dsp::Sweep sweep;
    web::Range view;
    {
        std::lock_guard lock(mutex_);
        if (state_ != State::Open) {
            return;
        }
        measureLocked(frame);
        if (scope_.hold) {
            return;
        }
        view = viewLocked();
        sweep.scopeMode = scope_.mode;
        sweep.rangeDb = scope_.range;
        const double reference = receiver_->referenceDb() - scope_.ref;
        sweep.outOfRange = double(hz_) < view.lowHz || double(hz_) > view.highHz;
        if (calibrated_) {
            sweep.s9BelowRefDb = reference + rx_.levelOffsetDb - (double(hz_) < kHfEndHz ? kS9HfDbm : kS9VhfDbm);
        }
        sweep.centerHz = (view.lowHz + view.highHz) / 2.0;
        sweep.spanHz = (view.highHz - view.lowHz) / 2.0;
        sweep.frameSeconds = frameSeconds_;
        const dsp::DVec columns = columnsOf(frame, view);
        sweep.points.resize(columns.size());
        for (std::size_t i = 0; i < columns.size(); ++i) {
            const double level = (columns[i] - reference + scope_.range) / scope_.range * dsp::kMaxLevel;
            sweep.points[i] = char(std::uint8_t(std::clamp(level, 0.0, double(dsp::kMaxLevel))));
        }
    }
    if (onSweep_) {
        onSweep_(sweep.toRecord());
    }
}

// The signal against the noise around it. Only as good as the shown part is narrow: with
// columns wider than the filter a signal is understated.
void WebRig::measureLocked(const web::Frame& frame) {
    const double share = std::clamp(frameSeconds_ / 1.0, 0.02, 1.0);
    if (floor_.size() != frame.db.size() || floorOf_.lowHz != frame.lowHz || floorOf_.highHz != frame.highHz) {
        floorOf_ = {frame.lowHz, frame.highHz};
        floor_.resize(frame.db.size());
        std::transform(frame.db.begin(), frame.db.end(), floor_.begin(), power);
        snrShown_.reset();
    } else {
        for (std::size_t i = 0; i < floor_.size(); ++i) {
            floor_[i] += share * (power(frame.db[i]) - floor_[i]);
        }
    }
    const web::Tuning tuning = tuningLocked();
    const double binHz = (frame.highHz - frame.lowHz) / double(frame.db.size());
    const double low = (tuning.hz + tuning.lowHz - frame.lowHz) / binHz;
    const double high = (tuning.hz + tuning.highHz - frame.lowHz) / binHz;
    if (low < 0.0 || high > double(frame.db.size())) {
        snrDb_.reset(); // the VFO lies beside what is shown
        snrShown_.reset();
        return;
    }
    const auto first = std::size_t(low);
    const auto last = std::clamp(std::size_t(std::ceil(high)), first + 1, frame.db.size());
    double sum = 0.0;
    for (std::size_t i = first; i < last; ++i) {
        sum += power(frame.db[i]);
    }
    const double ratio = sum / double(last - first) / std::max(lowerQuarter(floor_), 1e-30);
    snrDb_ = decibel(ratio);
    snrShown_ = snrShown_ ? *snrShown_ + std::min(1.0, 2.0 * share) * (ratio - *snrShown_) : ratio;
}

web::Range WebRig::reachLocked() const {
    web::Range out = window_;
    for (const web::Range& range : ranges_) {
        out.lowHz = std::min(out.lowHz, range.lowHz);
        out.highHz = std::max(out.highHz, range.highHz);
    }
    return out;
}

// Fixed edges: all the receiver shows at once, or with a wide one the amateur band.
web::Range WebRig::fixedRangeLocked() const {
    if (window_.highHz - window_.lowHz <= kWideWindowHz) {
        return window_;
    }
    for (const auto* list : {&bands::receiveOnlyBands(), &bands::directBands()}) {
        for (const bands::DirectBand& band : *list) {
            if (band.contains(double(hz_)) && window_.contains(double(band.lowHz)) &&
                window_.contains(double(band.highHz))) {
                return {double(band.lowHz), double(band.highHz)};
            }
        }
    }
    const double low = std::floor(double(hz_) / kGridHz) * kGridHz;
    return {std::max(low, window_.lowHz), std::min(low + kGridHz, window_.highHz)};
}

std::vector<std::string> WebRig::spansLocked() const {
    std::vector<std::string> out;
    for (const auto& [key, half] : kSpans) {
        if (out.empty() || 2.0 * half <= window_.highHz - window_.lowHz) {
            out.push_back(key);
        }
    }
    return out;
}

std::vector<std::string> WebRig::zoomsLocked() const {
    const web::Range full = fixedRangeLocked();
    std::vector<std::string> out;
    for (const auto& [key, factor] : kZooms) {
        if (factor == 1 || (full.highHz - full.lowHz) / factor >= kNarrowestHz - 1e-6) {
            out.push_back(key);
        }
    }
    return out;
}

web::Range WebRig::viewLocked() const {
    web::Range full;
    double width = 0.0;
    double middle = 0.0;
    if (scope_.mode == "fixed") {
        full = fixedRangeLocked();
        const auto zooms = zoomsLocked();
        width = (full.highHz - full.lowHz) / valueOf(kZooms, contains(zooms, scope_.zoom) ? scope_.zoom : zooms.back());
        middle = full.lowHz + scope_.zoomPos * (full.highHz - full.lowHz);
    } else {
        full = window_;
        const auto spans = spansLocked();
        width = std::min(2.0 * valueOf(kSpans, contains(spans, scope_.span) ? scope_.span : spans.back()),
                         full.highHz - full.lowHz);
        middle = double(hz_);
    }
    middle = std::min(std::max(middle, full.lowHz + width / 2.0), full.highHz - width / 2.0);
    return {middle - width / 2.0, middle + width / 2.0};
}

void WebRig::aimZoomLocked() {
    const web::Range full = fixedRangeLocked();
    const double width = full.highHz - full.lowHz;
    scope_.zoomPos = width > 0.0 && full.contains(double(hz_)) ? (double(hz_) - full.lowHz) / width : 0.5;
}

// -- Tuning --------------------------------------------------------------------------

std::pair<double, double> WebRig::passbandLocked() const {
    if (mode_ == "WFM") {
        return {-75'000.0, 75'000.0};
    }
    const dsp::FilterPreset& preset = presetOf(mode_, rx_.filter);
    auto [low, high] = preset.passband(web::kCwPitchHz,
                                       rx_.filterWidth != 0.0 ? std::optional(rx_.filterWidth) : std::nullopt);
    if (preset.isCw()) {
        return {low - web::kCwPitchHz, high - web::kCwPitchHz};
    }
    low = std::max(low, -kWidestHz);
    high = std::min(high, kWidestHz);
    return mode_.rfind("LSB", 0) == 0 ? std::pair(-high, -low) : std::pair(low, high);
}

// CW is heard with a tone: as USB on a carrier that much lower, CW-R as LSB above it.
web::Tuning WebRig::tuningLocked() const {
    const auto [low, high] = passbandLocked();
    web::Tuning out;
    const double rit = vfo_.rit ? vfo_.ritOffset : 0.0;
    double shift = 0.0;
    if (mode_ == "CW" || mode_ == "CW-D") {
        shift = -web::kCwPitchHz;
        out.mod = "usb";
    } else if (mode_ == "CW-R" || mode_ == "CW-R-D") {
        shift = web::kCwPitchHz;
        out.mod = "lsb";
    } else {
        out.mod = mode_ == "AM"                ? "am"
                  : mode_ == "FM"              ? "fm"
                  : mode_ == "WFM"             ? "wfm"
                  : mode_.rfind("LSB", 0) == 0 ? "lsb"
                                               : "usb";
    }
    out.hz = double(hz_) + rit + shift;
    out.lowHz = int(std::lround(low - shift));
    out.highHz = int(std::lround(high - shift));
    return out;
}

void WebRig::checkOpenLocked() const {
    if (state_ != State::Open) {
        throw rig::rigError("Der Web-SDR ist nicht verbunden");
    }
}

void WebRig::checkReachableLocked(double hz) const {
    if (std::any_of(ranges_.begin(), ranges_.end(), [hz](const web::Range& range) { return range.contains(hz); })) {
        return;
    }
    std::vector<web::Range> all = ranges_;
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.lowHz < b.lowHz; });
    std::string text;
    std::size_t shown = 0;
    constexpr std::size_t kMostShown = 8;
    for (std::size_t i = 0; i < all.size(); ++shown) {
        web::Range range = all[i];
        for (++i; i < all.size() && all[i].lowHz <= range.highHz; ++i) {
            range.highHz = std::max(range.highHz, all[i].highHz);
        }
        if (shown < kMostShown) {
            text += (text.empty() ? "" : ", ") + numtext::fixed(range.lowHz / 1e6, 2) + " bis " +
                    numtext::fixed(range.highHz / 1e6, 2);
        }
    }
    throw refused(numtext::fixed(hz / 1e6, 3) + " MHz empfängt dieser Web-SDR nicht. Er hat " + text + " MHz" +
                  (shown > kMostShown ? " und weitere Bereiche." : "."));
}

void WebRig::setHzLocked(std::int64_t hz) {
    hz_ = hz;
    slotLocked(vfo_.active) = hz;
    snrDb_.reset();
    snrShown_.reset();
}

void WebRig::setFrequency(double hz) {
    {
        std::lock_guard lock(mutex_);
        checkOpenLocked();
        if (vfo_.lock) {
            throw refused("Die VFO-Sperre ist gesetzt. Zu lösen ist sie im Reiter VFO.");
        }
        checkReachableLocked(hz);
        setHzLocked(pyRoundInt(hz));
    }
    apply();
}

void WebRig::setMode(const std::string& wanted) {
    const std::string mode = wanted == "NFM" ? "FM" : wanted;
    {
        std::lock_guard lock(mutex_);
        checkOpenLocked();
        if (!contains(kModes, mode) || (mode == "WFM" && !wfm_)) {
            throw refused("Die Betriebsart " + wanted + " gibt es an diesem Web-SDR nicht.");
        }
        const bool isData = contains(kDataModes, mode);
        const bool wasData = contains(kDataModes, mode_);
        // As at the Pluto: a data mode starts wide and without anything that bends the signal.
        if (isData && !wasData) {
            dataMemo_ = rx_;
            rx_.filter = "fil0";
            rx_.filterWidth = 0.0;
            rx_.nrMode = "off";
            rx_.squelchOn = false;
            rx_.afGain = std::min(rx_.afGain, 100.0);
        } else if (wasData && !isData && dataMemo_) {
            const Rx memo = *dataMemo_;
            dataMemo_.reset();
            const double level = rx_.levelOffsetDb;
            const bool mute = rx_.afMute;
            rx_ = memo;
            rx_.levelOffsetDb = level;
            rx_.afMute = mute;
        }
        const auto twoSided = [](const std::string& m) { return m == "AM" || m == "FM"; };
        if (twoSided(mode) != twoSided(mode_)) {
            rx_.filterWidth = 0.0;
        }
        mode_ = mode;
    }
    apply();
}

// -- Settings ------------------------------------------------------------------------

Value WebRig::rxSettingsLocked() const {
    const auto [low, high] = passbandLocked();
    Value out = Value::map();
    out.set("filter", Value::string(rx_.filter));
    out.set("filter_width", Value::integer(pyRoundInt(high - low)));
    out.set("filter_low", Value::integer(pyRoundInt(low)));
    out.set("filter_high", Value::integer(pyRoundInt(high)));
    out.set("nr_mode", Value::string(rx_.nrMode));
    out.set("nr_level", Value::integer(pyRoundInt(rx_.nrLevel)));
    out.set("af_gain", Value::integer(pyRoundInt(rx_.afGain)));
    out.set("af_gain_max", Value::integer(contains(kDataModes, mode_) ? 100 : 200));
    out.set("squelch", Value::integer(pyRoundInt(rx_.squelch)));
    out.set("squelch_on", Value::boolean(rx_.squelchOn));
    out.set("squelch_mode", Value::string(rx_.squelchMode));
    out.set("af_mute", Value::boolean(rx_.afMute));
    out.set("level_offset_db", Value::number(rx_.levelOffsetDb));
    return out;
}

void WebRig::setRx(const std::string& key, const Value& value) {
    {
        std::lock_guard lock(mutex_);
        if (key == "filter") {
            rx_.filter = oneOf(value, kFilterKeys, "Filterplatz");
            rx_.filterWidth = 0.0;
        } else if (key == "filter_width") {
            const bool twoSided = presetOf(mode_, rx_.filter).twoSided;
            rx_.filterWidth = std::clamp(finiteNumber(value, "Bandbreite"), twoSided ? 2'000.0 : 100.0,
                                         twoSided ? 2.0 * kWidestHz : 3'500.0);
        } else if (key == "nr_mode") {
            rx_.nrMode = oneOf(value, {"off", "omlsa"}, "Rauschminderung");
        } else if (key == "nr_level") {
            rx_.nrLevel = std::clamp(finiteNumber(value, "NR-Staerke"), 0.0, 100.0);
        } else if (key == "af_gain") {
            rx_.afGain = std::clamp(finiteNumber(value, key), 0.0, contains(kDataModes, mode_) ? 100.0 : 200.0);
        } else if (key == "af_mute") {
            rx_.afMute = truthy(value);
        } else if (key == "squelch") {
            rx_.squelch = std::clamp(finiteNumber(value, key), 0.0, 100.0);
        } else if (key == "squelch_on") {
            rx_.squelchOn = truthy(value);
        } else if (key == "squelch_mode") {
            rx_.squelchMode = oneOf(value, {"level", "voice"}, "Squelch-Art");
        } else if (key == "level_offset_db") {
            rx_.levelOffsetDb = std::clamp(finiteNumber(value, "Pegelkorrektur"), -30.0, 30.0);
        } else if (!contains({"rf_gain", "agc", "auto_notch", "fm_deviation", "antenna", "antennas"}, key)) {
            throw refused("unbekannte Empfangsstellung: '" + key + "'");
        } // those belong to a radio of one's own and are left alone
    }
    if (key == "filter" || key == "filter_width") {
        apply();
    }
}

Value WebRig::scopeSettingsLocked() const {
    const auto spans = spansLocked();
    const auto zooms = zoomsLocked();
    Value out = Value::map();
    out.set("scope_mode", Value::string(scope_.mode));
    out.set("scope_span", Value::string(contains(spans, scope_.span) ? scope_.span : spans.back()));
    out.set("scope_spans", textList(spans));
    out.set("scope_ref", Value::number(scope_.ref));
    out.set("scope_range", Value::number(scope_.range));
    out.set("scope_speed", Value::string("mid")); // the waterfall goes by it, not the receiver
    out.set("scope_hold", Value::boolean(scope_.hold));
    out.set("scope_zoom",
            Value::string(scope_.mode != "fixed" || contains(zooms, scope_.zoom) ? scope_.zoom : zooms.back()));
    out.set("scope_zooms", textList(zooms));
    out.set("scope_zoom_pos", Value::number(scope_.zoomPos));
    return out;
}

void WebRig::setScope(const std::string& key, const Value& value) {
    {
        std::lock_guard lock(mutex_);
        if (key == "scope_mode") {
            scope_.mode = oneOf(value, {"center", "fixed"}, "Anzeigemodus");
        } else if (key == "scope_span") {
            scope_.span = oneOf(value, keysOfList(kSpans), "Spanne");
        } else if (key == "scope_zoom") {
            scope_.zoom = oneOf(value, keysOfList(kZooms), "Zoomstufe");
            aimZoomLocked();
        } else if (key == "scope_zoom_pos") {
            scope_.zoomPos = std::clamp(finiteNumber(value, "Lage des Ausschnitts"), 0.0, 1.0);
        } else if (key == "scope_zoom_vfo") {
            aimZoomLocked();
        } else if (key == "scope_ref") {
            scope_.ref = std::clamp(finiteNumber(value, "Bezugspegel"), -60.0, 60.0);
        } else if (key == "scope_range") {
            scope_.range = std::clamp(finiteNumber(value, "Umfang"), 20.0, 90.0);
        } else if (key == "scope_hold") {
            scope_.hold = truthy(value);
        }
        // Resolution, window, peaks and edges are those of the receive chain of StyXmtr. Not
        // refused: the remembered values would be thrown away (Radio::restoreScope).
    }
    apply();
}

Value WebRig::vfoSettingsLocked() const {
    Value out = Value::map();
    out.set("vfo", Value::string(vfo_.active));
    out.set("split", Value::boolean(vfo_.split));
    out.set("xit", Value::boolean(vfo_.xit));
    out.set("xit_offset", Value::number(vfo_.xitOffset));
    out.set("vfo_lock", Value::boolean(vfo_.lock));
    out.set("rit", Value::boolean(vfo_.rit));
    out.set("rit_offset", Value::number(vfo_.ritOffset));
    out.set("freq_a_hz", Value::integer(vfo_.a != 0 ? vfo_.a : hz_));
    out.set("freq_b_hz", Value::integer(vfo_.b != 0 ? vfo_.b : hz_));
    return out;
}

void WebRig::setVfo(const std::string& key, const Value& value) {
    {
        std::lock_guard lock(mutex_);
        const std::int64_t a = vfo_.a != 0 ? vfo_.a : hz_;
        const std::int64_t b = vfo_.b != 0 ? vfo_.b : hz_;
        // What the active VFO will be on; refused before anything changes.
        const auto put = [&](const std::string& active, std::int64_t newA, std::int64_t newB) {
            const std::int64_t hz = active == "a" ? newA : newB;
            if (hz != hz_) {
                checkReachableLocked(double(hz));
            }
            vfo_.active = active;
            vfo_.a = newA;
            vfo_.b = newB;
            setHzLocked(hz);
        };
        if (key == "vfo_a" || key == "vfo_b") {
            put(key == "vfo_a" ? "a" : "b", a, b);
        } else if (key == "vfo_equalize") {
            put(vfo_.active, a, a);
        } else if (key == "vfo_b_to_a") {
            put(vfo_.active, b, b);
        } else if (key == "vfo_swap") {
            put(vfo_.active, b, a);
        } else if (key == "vfo_lock") {
            vfo_.lock = truthy(value);
        } else if (key == "rit") {
            vfo_.rit = truthy(value);
        } else if (key == "split") {
            vfo_.split = truthy(value);
        } else if (key == "xit") {
            vfo_.xit = truthy(value);
        } else if (key == "rit_offset") {
            vfo_.ritOffset = std::clamp(finiteNumber(value, "Ablage"), -kRitMaxHz, kRitMaxHz);
        } else if (key == "xit_offset") {
            vfo_.xitOffset = std::clamp(finiteNumber(value, "Ablage"), -kRitMaxHz, kRitMaxHz);
        } else {
            throw refused("unbekannte VFO-Stellung: '" + key + "'");
        }
    }
    apply();
}

std::int64_t WebRig::txHzLocked() const {
    const bool useA = (vfo_.active == "a") != vfo_.split;
    const std::int64_t stored = useA ? vfo_.a : vfo_.b;
    return (stored != 0 ? stored : hz_) + (vfo_.xit ? pyRoundInt(vfo_.xitOffset) : 0);
}

Value WebRig::bandInfoLocked() const {
    std::vector<bands::DirectBand> all = bands::receiveOnlyBands();
    all.insert(all.end(), bands::directBands().begin(), bands::directBands().end());
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.lowHz < b.lowHz; });
    Value list = Value::list();
    std::string now = bands::isQo100(double(hz_)) ? "qo100" : "general";
    bool qo100 = false;
    for (const web::Range& range : ranges_) {
        qo100 = qo100 || (range.lowHz <= 10'489.9e6 && range.highHz >= 10'489.5e6);
    }
    for (const bands::DirectBand& band : all) {
        if (band.contains(double(hz_))) {
            now = band.key;
        }
        // The first frequency of the band that is received, its usual one if possible.
        std::optional<double> start;
        for (const web::Range& range : ranges_) {
            const double low = std::max(range.lowHz, double(band.lowHz));
            const double high = std::min(range.highHz, double(band.highHz));
            if (low < high) {
                const double hz = std::ceil(std::clamp(double(band.startHz), low, high));
                if (!start || std::abs(hz - double(band.startHz)) < std::abs(*start - double(band.startHz))) {
                    start = hz;
                }
            }
        }
        if (start) {
            Value item = Value::map();
            item.set("key", Value::string(band.key));
            item.set("low_hz", Value::integer(band.lowHz));
            item.set("high_hz", Value::integer(band.highHz));
            item.set("start_hz", Value::integer(pyRoundInt(*start)));
            list.append(item);
        }
    }
    Value out = Value::map();
    out.set("band", Value::string(now));
    out.set("direct", Value::boolean(now != "qo100"));
    out.set("receive_only", Value::boolean(true));
    out.set("bands", list);
    out.set("qo100", Value::boolean(qo100));
    return out;
}

Value WebRig::sMeterLocked() const {
    if (!levelDbm_ || std::chrono::duration<double>(Clock::now() - levelAt_).count() > kFreshS) {
        return Value::null();
    }
    const double dbm = *levelDbm_ + rx_.levelOffsetDb;
    const bool hf = double(hz_) < kHfEndHz;
    const double above = dbm - (hf ? kS9HfDbm : kS9VhfDbm);
    const double units = 9.0 + above / 6.0;
    Value meter = Value::map();
    meter.set("db_vs_beacon", Value::number(round1(above)));
    meter.set("s", Value::number(round1(std::clamp(units, 1.0, 9.0))));
    meter.set("plus_db", Value::integer(units > 9.0 ? pyRoundInt(above) : 0));
    meter.set("dbm", Value::number(round1(dbm)));
    meter.set("reference", Value::string(hf ? "iaru_r1_hf" : "iaru_r1_vhf"));
    return meter;
}

// -- Names ---------------------------------------------------------------------------

Value WebRig::get(const std::string& name) {
    std::lock_guard lock(mutex_);
    if (name == "allow_tx") {
        return Value::boolean(false);
    }
    if (name == "describe") {
        return Value::string("Web-SDR " + name_);
    }
    if (name == "level_dbfs") {
        return Value::number(-300.0); // no receive chain of one's own, no full scale
    }
    throw rig::attributeError("'WebRig' object has no attribute '" + name + "'");
}

Value WebRig::call(const std::string& name, const rig::Args& args) {
    if (name == "open") {
        open();
        return {};
    }
    if (name == "close") {
        close();
        return {};
    }
    if (name == "set_frequency") {
        setFrequency(finiteNumber(args.at(0, "hz"), "Frequenz"));
        return {};
    }
    if (name == "set_rig_mode") {
        setMode(textOf(args.at(0, "rig_mode")));
        return {};
    }
    if (name == "set_rx") {
        setRx(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "set_scope") {
        setScope(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "set_vfo") {
        setVfo(textOf(args.at(0, "key")), args.at(1, "value"));
        return {};
    }
    if (name == "set_vfo_frequency") {
        const std::string vfo = oneOf(args.at(0, "vfo"), {"a", "b"}, "VFO");
        const double hz = finiteNumber(args.at(1, "hz"), "Frequenz");
        {
            std::lock_guard lock(mutex_);
            if (vfo != vfo_.active) {
                if (vfo_.lock) {
                    throw refused("Die VFO-Sperre ist gesetzt. Zu lösen ist sie im Reiter VFO.");
                }
                checkReachableLocked(hz);
                slotLocked(vfo) = pyRoundInt(hz);
                return {};
            }
        }
        setFrequency(hz);
        return {};
    }
    if (name == "set_ptt") {
        if (truthy(args.at(0, "on"))) {
            throw refused("Ein Web-SDR empfängt nur.");
        }
        return {};
    }
    std::lock_guard lock(mutex_);
    if (name == "read_state") {
        Value state = Value::record();
        state.set("freq_hz", hz_ != 0 ? Value::integer(hz_) : Value::null());
        state.set("rig_mode", Value::string(mode_));
        state.set("tx", Value::boolean(false));
        state.set("rig_filter", Value::null());
        return state;
    }
    if (name == "rx_settings") {
        return rxSettingsLocked();
    }
    if (name == "scope_settings") {
        return scopeSettingsLocked();
    }
    if (name == "vfo_settings") {
        return vfoSettingsLocked();
    }
    if (name == "band_info") {
        return bandInfoLocked();
    }
    if (name == "tx_frequency_hz") {
        return Value::integer(txHzLocked());
    }
    if (name == "tuning_range_hz") {
        const web::Range reach = reachLocked();
        return Value::tuple({Value::number(reach.lowHz), Value::number(reach.highHz)});
    }
    if (name == "s_meter") {
        return sMeterLocked();
    }
    if (name == "snr_db") {
        return snrShown_ ? Value::number(std::max(0.0, decibel(*snrShown_))) : Value::null();
    }
    if (name == "stream_status") {
        Value status = Value::map();
        status.set("audio_lost", Value::integer(audioLost_));
        return status;
    }
    if (name == "read_detail_view") {
        if (!detail_) {
            detail_ = std::make_unique<dsp::DetailView>(kAudioHz, "hann");
        }
        detail_->setViews(0.0, finiteNumber(args.orDefault(2, "audio_view_hz", Value::number(0.0)), "audio_view_hz"));
        Value view = detail_->read(
            int(finiteNumber(args.orDefault(0, "wave_div_ms", Value::integer(300)), "wave_div_ms")));
        if (!view.isNull()) {
            view.set("s9_db", Value::null());
        }
        return view;
    }
    if (contains(kEmpty, name)) {
        return Value::map();
    }
    throw rig::attributeError("'WebRig' object has no attribute '" + name + "'");
}

} // namespace styxmtr::app
