#include "device/airspyhf_backend.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "base/log.h"
#include "core/bands.h"
#include "core/numtext.h"
#include "core/xo_clock.h"
#include "device/optional_library.h"

namespace styxmtr::device {

namespace {

const std::string kPrefix = "airspyhf:";
constexpr double kDefaultRateHz = 768'000.0;
constexpr int kAttSteps = 8;      // of 6 dB, below full gain
constexpr double kStepDb = 6.0;   // also what the preamplifier adds
constexpr std::size_t kMaxWaitingBlocks = 8;
constexpr auto kSilence = std::chrono::seconds(3);
constexpr auto kLookEvery = std::chrono::milliseconds(200); // whether it is still plugged in

struct Library {
    AirspyHfApi api;
    std::string file;
};

// Loaded once per run. A failure is not kept: whoever adds the file can try again.
const Library& library() {
    static std::mutex mutex;
    static std::unique_ptr<Library> loaded;
    std::lock_guard lock(mutex);
    if (loaded) {
        return *loaded;
    }
    const LoadedLibrary found = loadOptionalLibrary(
        {"libairspyhf",
         "STYXMTR_AIRSPYHF_DIR",
#ifdef _WIN32
         {"airspyhf.dll", "libairspyhf.dll"},
#elif defined(__APPLE__)
         {"libairspyhf.dylib", "libairspyhf.1.dylib", "libairspyhf.0.dylib"},
#else
         {"libairspyhf.so.1", "libairspyhf.so.0", "libairspyhf.so"},
#endif
         {"airspyhf_list_devices", "airspyhf_open_sn", "airspyhf_close", "airspyhf_start", "airspyhf_stop",
          "airspyhf_is_streaming", "airspyhf_set_freq", "airspyhf_get_samplerates", "airspyhf_set_samplerate",
          "airspyhf_get_calibration", "airspyhf_set_calibration", "airspyhf_set_hf_agc", "airspyhf_set_hf_att",
          "airspyhf_set_hf_lna"},
#ifdef _WIN32
         "airspyhf.dll (64 Bit) mit den DLLs daneben (libusb-1.0.dll, pthreadVC2.dll) in den Ordner "
         "StyXmtr\\AIRSPY im Benutzerordner legen oder den Ordner mit STYXMTR_AIRSPYHF_DIR nennen."
#elif defined(__APPLE__)
         "libairspyhf installieren (brew install airspyhf) oder den Ordner mit STYXMTR_AIRSPYHF_DIR nennen."
#else
         "libairspyhf installieren (Paket libairspyhf1) oder den Ordner mit STYXMTR_AIRSPYHF_DIR nennen."
#endif
        });
    auto made = std::make_unique<Library>();
    made->file = found.file;
    AirspyHfApi& api = made->api;
    bindSymbol(found.handle, api.list_devices, "airspyhf_list_devices");
    bindSymbol(found.handle, api.open_sn, "airspyhf_open_sn");
    bindSymbol(found.handle, api.close, "airspyhf_close");
    bindSymbol(found.handle, api.start, "airspyhf_start");
    bindSymbol(found.handle, api.stop, "airspyhf_stop");
    bindSymbol(found.handle, api.is_streaming, "airspyhf_is_streaming");
    bindSymbol(found.handle, api.set_freq, "airspyhf_set_freq");
    bindSymbol(found.handle, api.get_samplerates, "airspyhf_get_samplerates");
    bindSymbol(found.handle, api.set_samplerate, "airspyhf_set_samplerate");
    bindSymbol(found.handle, api.get_calibration, "airspyhf_get_calibration");
    bindSymbol(found.handle, api.set_calibration, "airspyhf_set_calibration");
    bindSymbol(found.handle, api.set_hf_agc, "airspyhf_set_hf_agc");
    bindSymbol(found.handle, api.set_hf_att, "airspyhf_set_hf_att");
    bindSymbol(found.handle, api.set_hf_lna, "airspyhf_set_hf_lna");
    bindSymbol(found.handle, api.set_freq_double, "airspyhf_set_freq_double");
    loaded = std::move(made);
    return *loaded;
}

double numberOf(const std::string& attr, const std::string& value) {
    try {
        return numtext::parseDouble(value);
    } catch (const std::exception&) {
        throw DeviceError(attr + ": '" + value + "' ist keine Zahl");
    }
}

std::string serialText(std::uint64_t serial) {
    char text[24];
    std::snprintf(text, sizeof(text), "%016llX", static_cast<unsigned long long>(serial));
    return text;
}

} // namespace

bool isAirspyHfUri(const std::string& uri) {
    return uri.rfind(kPrefix, 0) == 0;
}

std::unique_ptr<AirspyHfBackend> AirspyHfBackend::open(const std::string& uri) {
    const Library& lib = library();
    log::info(log::kRig, "libairspyhf: " + lib.file);
    return open(uri, lib.api);
}

std::unique_ptr<AirspyHfBackend> AirspyHfBackend::open(const std::string& uri, const AirspyHfApi& api) {
    const std::string wanted = isAirspyHfUri(uri) ? uri.substr(kPrefix.size()) : uri;
    const int count = api.list_devices(nullptr, 0);
    if (count <= 0) {
        throw DeviceError("Kein Airspy HF+ gefunden. Steckt er am USB?");
    }
    std::vector<std::uint64_t> serials(static_cast<std::size_t>(count));
    api.list_devices(serials.data(), count);
    // One or two digits are a position, everything longer a serial number.
    std::uint64_t serial = 0;
    const auto all = [&](int (*kind)(int)) {
        return std::all_of(wanted.begin(), wanted.end(), [&](unsigned char c) { return kind(c) != 0; });
    };
    if (wanted.size() <= 2 && all(std::isdigit)) {
        const std::size_t index = wanted.empty() ? 0 : std::stoul(wanted);
        if (index >= serials.size()) {
            throw DeviceError("Airspy HF+ " + wanted + " gibt es nicht, gefunden: " + std::to_string(count) +
                              " (gezählt ab 0)");
        }
        serial = serials[index];
    } else {
        if (wanted.size() <= 16 && all(std::isxdigit)) {
            serial = std::stoull(wanted, nullptr, 16);
        }
        if (std::find(serials.begin(), serials.end(), serial) == serials.end()) {
            throw DeviceError("Kein Airspy HF+ mit der Seriennummer '" + wanted +
                              "', gefunden: " + serialText(serials.front()));
        }
    }
    void* device = nullptr;
    if (const int code = api.open_sn(&device, serial); code != 0 || device == nullptr) {
        throw DeviceError("Der Airspy HF+ lässt sich nicht öffnen. Benutzt ihn ein anderes Programm?"
#ifdef __linux__
                          " Unter Linux kann auch die udev-Regel von libairspyhf fehlen."
#endif
        );
    }
    std::unique_ptr<AirspyHfBackend> backend(new AirspyHfBackend(api, device, uri, serial));
    log::info(log::kRig, "verbunden: " + backend->describe());
    return backend;
}

AirspyHfBackend::AirspyHfBackend(const AirspyHfApi& api, void* device, std::string uri, std::uint64_t serial)
    : api_(api), device_(device), uri_(std::move(uri)), serial_(serial) {
    std::uint32_t count = 0;
    if (api_.get_samplerates(device_, &count, 0) == 0 && count > 0 && count <= 100) {
        rates_.resize(count);
        if (api_.get_samplerates(device_, rates_.data(), count) != 0) {
            rates_.clear();
        }
    }
    if (rates_.empty()) {
        rates_ = {static_cast<std::uint32_t>(kDefaultRateHz)};
    }
    if (api_.get_calibration(device_, &factoryPpb_) != 0) {
        factoryPpb_ = 0;
    }
}

AirspyHfBackend::~AirspyHfBackend() {
    close();
}

std::string AirspyHfBackend::libraryText() {
    try {
        return library().file;
    } catch (const DeviceError& error) {
        return error.what();
    }
}

std::vector<std::pair<std::string, std::string>> AirspyHfBackend::contextAttrs() {
    std::string rates;
    for (const std::uint32_t rate : rates_) {
        rates += (rates.empty() ? "" : ", ") + std::to_string(rate);
    }
    return {{"hw_model", "Airspy HF+"},
            {"serial", serialText(serial_)},
            {"sample_rates", rates},
            {"calibration_ppb", std::to_string(factoryPpb_)}};
}

std::string AirspyHfBackend::describe() const {
    return "Airspy HF+ " + uri_ + " (" + serialText(serial_) + ")";
}

// -- Attributes ----------------------------------------------------------------

void AirspyHfBackend::needOpen() const {
    if (device_ == nullptr) {
        throw DeviceError("Der Airspy HF+ ist geschlossen");
    }
}

std::string AirspyHfBackend::readAttr(const std::string& device, const std::string& attr, const std::string& channel,
                                      bool output) {
    std::lock_guard lock(controlMutex_);
    needOpen();
    if (device == kPhy) {
        if (attr == "xo_correction" && channel.empty()) {
            return numtext::fixed(xoHz_, 0);
        }
        if (attr == "frequency" && channel == kRxLoChannel) {
            return numtext::fixed(loHz_, 0);
        }
        if (channel == kRfChannel && !output) {
            if (attr == "sampling_frequency") {
                return numtext::fixed(rateHz_, 0);
            }
            if (attr == "rf_bandwidth") {
                return numtext::fixed(bandwidthHz_, 0);
            }
            if (attr == "gain_control_mode") {
                return gainMode_;
            }
            if (attr == "hardwaregain") {
                return numtext::fixed(gainDb(), 1) + " dB";
            }
        }
    }
    throw DeviceError("Der Airspy HF+ hat kein Attribut '" + attr + "'");
}

void AirspyHfBackend::writeAttr(const std::string& device, const std::string& attr, const std::string& value,
                                const std::string& channel, bool output) {
    std::lock_guard lock(controlMutex_);
    needOpen();
    if (device == kPhy) {
        if (attr == "xo_correction" && channel.empty()) {
            setClock(numberOf(attr, value));
            return;
        }
        if (attr == "frequency" && channel == kRxLoChannel) {
            setLo(numberOf(attr, value));
            return;
        }
        if (channel == kRfChannel && !output) {
            if (attr == "sampling_frequency") {
                setRate(numberOf(attr, value));
                return;
            }
            if (attr == "rf_bandwidth") {
                bandwidthHz_ = numberOf(attr, value); // follows from the rate
                return;
            }
            if (attr == "gain_control_mode") {
                if (value != "manual" && value != "slow_attack" && value != "fast_attack") {
                    throw DeviceError("Der Airspy HF+ kennt die Regelung '" + value + "' nicht");
                }
                gainMode_ = value;
                applyGain();
                return;
            }
            if (attr == "hardwaregain") {
                gainStep_ = std::clamp(static_cast<int>(std::lround(numberOf(attr, value) / kStepDb)), 0,
                                       kAttSteps + 1);
                applyGain();
                return;
            }
        }
    }
    throw DeviceError("Der Airspy HF+ hat kein Attribut '" + attr + "'");
}

std::string AirspyHfBackend::readDebugAttr(const std::string&, const std::string& attr) {
    throw DeviceError("Der Airspy HF+ hat kein Debug-Attribut '" + attr + "'");
}

void AirspyHfBackend::writeDebugAttr(const std::string&, const std::string& attr, const std::string&) {
    throw DeviceError("Der Airspy HF+ hat kein Debug-Attribut '" + attr + "'");
}

// A rate it does not have becomes 768 kS/s: the rig asks what came of it.
void AirspyHfBackend::setRate(double hz) {
    const auto has = [&](double rate) {
        return std::find(rates_.begin(), rates_.end(), static_cast<std::uint32_t>(std::llround(rate))) != rates_.end();
    };
    const double rate = has(hz) ? hz : has(kDefaultRateHz) ? kDefaultRateHz : double(rates_.front());
    if (api_.set_samplerate(device_, static_cast<std::uint32_t>(std::llround(rate))) != 0) {
        throw DeviceError("Der Airspy HF+ lehnt die Abtastrate " + numtext::fixed(rate / 1e6, 3) + " MS/s ab");
    }
    rateHz_ = rate;
}

void AirspyHfBackend::setLo(double hz) {
    const bands::Reach reach = bands::reachOf(kPrefix);
    // The library clamps what is too low without a word.
    if (hz < reach.lowestLoHz || !reach.contains(hz)) {
        throw DeviceError("der Airspy HF+ empfängt " + reach.text());
    }
    const int code = api_.set_freq_double != nullptr
                         ? api_.set_freq_double(device_, hz)
                         : api_.set_freq(device_, static_cast<std::uint32_t>(std::llround(hz)));
    if (code != 0) {
        throw DeviceError("der Airspy HF+ stellt " + numtext::fixed(hz / 1e6, 6) + " MHz nicht ein");
    }
    loHz_ = hz;
}

// The clock in the notation of the Pluto, 40 MHz nominal: a clock that runs fast needs a
// lower setting. The factory calibration stays, and nothing is written into the device.
void AirspyHfBackend::setClock(double xoHz) {
    const double ppm = core::xo::ppmOf(xoHz, core::xo::kPlutoXoHz);
    if (!core::xo::ppmAllowed(ppm)) {
        throw DeviceError("Taktkorrektur " + numtext::fixed(ppm, 3) + " ppm ist unmöglich");
    }
    if (api_.set_calibration(device_, factoryPpb_ - static_cast<std::int32_t>(std::lround(ppm * 1'000.0))) != 0) {
        throw DeviceError("Taktkorrektur nicht gesetzt");
    }
    xoHz_ = xoHz;
}

// Full gain without the preamplifier is 48 dB here: 8 steps of attenuation below it, the
// preamplifier above. With AGC the receiver sets its attenuator itself.
double AirspyHfBackend::gainDb() const {
    return (gainMode_ == "manual" ? gainStep_ : kAttSteps) * kStepDb;
}

void AirspyHfBackend::applyGain() {
    const bool manual = gainMode_ == "manual";
    const bool preamp = manual && gainStep_ > kAttSteps;
    int code = api_.set_hf_agc(device_, manual ? 0 : 1);
    if (manual) {
        code |= api_.set_hf_att(device_, static_cast<std::uint8_t>(std::max(0, kAttSteps - gainStep_)));
    }
    code |= api_.set_hf_lna(device_, preamp ? 1 : 0);
    if (code != 0) {
        throw DeviceError("Der Airspy HF+ nimmt die Verstärkung nicht an");
    }
    scale_ = preamp ? static_cast<float>(std::pow(10.0, kStepDb / 20.0)) : 1.0f;
}

// -- Stream --------------------------------------------------------------------

void AirspyHfBackend::startRx(const StreamPlan& plan) {
    {
        std::lock_guard lock(streamMutex_);
        if (running_) {
            throw DeviceError("RX läuft schon");
        }
    }
    if (plan.rxPort != 0) {
        throw DeviceError("Der Airspy HF+ hat nur einen Empfangseingang");
    }
    setSampleRateHz(plan.sampleRateHz, false);
    writeAttr(kPhy, "rf_bandwidth", numtext::fixed(plan.bandwidthHz, 0), kRfChannel, false);
    setLoHz(plan.loHz, false);
    setRxHardwaregainDb(plan.gainDb);
    writeAttr(kPhy, "gain_control_mode", plan.gainMode, kRfChannel, false);
    std::lock_guard control(controlMutex_);
    needOpen();
    {
        std::lock_guard lock(streamMutex_);
        plan_ = plan;
        plan_.sampleRateHz = rateHz_;
        waiting_.clear();
        stats_ = StreamStats();
        t0_ = std::chrono::steady_clock::now();
        running_ = true;
    }
    if (api_.start(device_, &AirspyHfBackend::onSamples, this) != 0) {
        std::lock_guard lock(streamMutex_);
        running_ = false;
        throw DeviceError("Der Airspy HF+ startet den Empfang nicht");
    }
    log::info(log::kRig, "Airspy HF+ läuft: " + fixed(rateHz_ / 1e6, 3) + " MS/s, LO " + fixed(loHz_ / 1e6, 6) +
                             " MHz, " + fixed(gainDb(), 0) + " dB");
}

int AirspyHfBackend::onSamples(AirspyHfApi::Transfer* transfer) {
    auto* self = static_cast<AirspyHfBackend*>(transfer->context);
    const float scale = self->scale_;
    {
        std::lock_guard lock(self->streamMutex_);
        if (!self->running_) {
            return 0; // stop() is on its way
        }
        Samples& waiting = self->waiting_;
        const auto block = static_cast<std::size_t>(self->plan_.bufferSamples);
        const auto count = static_cast<std::size_t>(std::max(transfer->count, 0));
        if (waiting.size() + count > kMaxWaitingBlocks * block) {
            waiting.erase(waiting.begin(), waiting.begin() + std::ptrdiff_t(std::min(block, waiting.size())));
            ++self->stats_.overflows;
        }
        if (transfer->dropped > 0) {
            ++self->stats_.overflows;
        }
        const std::size_t before = waiting.size();
        waiting.insert(waiting.end(), transfer->samples, transfer->samples + count);
        if (scale != 1.0f) {
            for (std::size_t i = before; i < waiting.size(); ++i) {
                waiting[i] *= scale;
            }
        }
    }
    self->wake_.notify_all();
    return 0;
}

Samples AirspyHfBackend::readRx() {
    std::unique_lock lock(streamMutex_);
    const auto need = static_cast<std::size_t>(plan_.bufferSamples);
    const auto until = std::chrono::steady_clock::now() + kSilence;
    while (running_ && waiting_.size() < need) {
        if (wake_.wait_for(lock, kLookEvery, [&] { return !running_ || waiting_.size() >= need; })) {
            break;
        }
        lock.unlock();
        bool streaming = false;
        {
            std::lock_guard control(controlMutex_);
            streaming = device_ != nullptr && api_.is_streaming(device_) != 0;
        }
        lock.lock();
        if (running_ && waiting_.size() < need) {
            if (!streaming) {
                throw DeviceError("Der Airspy HF+ ist weg (abgezogen?)");
            }
            if (std::chrono::steady_clock::now() > until) {
                throw DeviceError("Der Airspy HF+ liefert keine Daten mehr");
            }
        }
    }
    if (!running_) {
        throw DeviceError("RX läuft nicht");
    }
    Samples block(waiting_.begin(), waiting_.begin() + std::ptrdiff_t(need));
    waiting_.erase(waiting_.begin(), waiting_.begin() + std::ptrdiff_t(need));
    ++stats_.buffers;
    stats_.samples += std::int64_t(block.size());
    stats_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count();
    return block;
}

void AirspyHfBackend::stopRx() {
    {
        std::lock_guard lock(streamMutex_);
        if (!running_) {
            return;
        }
        running_ = false;
    }
    wake_.notify_all();
    std::lock_guard control(controlMutex_);
    if (device_ != nullptr) {
        api_.stop(device_); // joins its threads, so streamMutex_ must be free
    }
}

StreamStats AirspyHfBackend::rxStats() {
    std::lock_guard lock(streamMutex_);
    return stats_;
}

void AirspyHfBackend::close() {
    stopRx();
    std::lock_guard lock(controlMutex_);
    if (device_ != nullptr) {
        api_.close(device_);
        device_ = nullptr;
    }
}

} // namespace styxmtr::device
