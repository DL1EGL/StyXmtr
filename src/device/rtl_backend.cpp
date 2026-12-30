#include "device/rtl_backend.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <optional>

#include "base/dynlib.h"
#include "base/log.h"
#include "core/exe_dir.h"
#include "core/numtext.h"
#include "core/xo_clock.h"
#include "device/iio_backend.h"

namespace styxmtr::device {

namespace fs = std::filesystem;

namespace {

constexpr double kLowRates[2] = {225'001.0, 300'000.0};
constexpr double kHighRates[2] = {900'001.0, 3'200'000.0};
// One USB transfer: 32768 samples, 21 ms at 1.536 MS/s. Must be a multiple of 512.
constexpr std::uint32_t kTransferBytes = 65'536;
constexpr std::uint32_t kTransfers = 15;
// Bytes waiting for the reader before the oldest are dropped, in blocks.
constexpr std::size_t kMaxWaitingBlocks = 8;
constexpr auto kSilence = std::chrono::seconds(3);
// The AGC steps down at once when the converter is nearly full, and up when the
// next step would still leave room.
constexpr double kPeakFull = 0.95;
constexpr double kPeakAfterStep = 0.6;
constexpr double kQuietFastS = 0.3;
constexpr double kQuietSlowS = 2.0;

struct TunerRange {
    int type;
    const char* name;
    double lowHz;
    double highHz;
};
// enum rtlsdr_tuner, with the ranges the Osmocom project names.
constexpr TunerRange kTuners[] = {
    {1, "E4000", 52e6, 2'200e6}, {2, "FC0012", 22e6, 948.6e6},     {3, "FC0013", 22e6, 1'100e6},
    {4, "FC2580", 146e6, 924e6}, {5, "R820T/R860", 24e6, 1'766e6}, {6, "R828D", 24e6, 1'766e6},
};

const TunerRange* tunerOf(int type) {
    for (const TunerRange& tuner : kTuners) {
        if (tuner.type == type) {
            return &tuner;
        }
    }
    return nullptr;
}

struct Library {
    RtlApi api;
    std::string file;
};

std::vector<fs::path> candidates() {
#ifdef _WIN32
    const std::vector<std::string> names = {"rtlsdr.dll", "librtlsdr.dll"};
#elif defined(__APPLE__)
    const std::vector<std::string> names = {"librtlsdr.dylib", "librtlsdr.2.dylib", "librtlsdr.0.dylib"};
#else
    const std::vector<std::string> names = {"librtlsdr.so.2", "librtlsdr.so.0", "librtlsdr.so"};
#endif
    std::vector<fs::path> folders;
    if (const char* env = std::getenv("STYXMTR_RTLSDR_DIR"); env != nullptr && *env != '\0') {
        folders.emplace_back(env);
    }
    if (const fs::path here = core::exeDir(); !here.empty()) {
        folders.push_back(here);
#ifdef __APPLE__
        folders.push_back(here.parent_path() / "Frameworks");
#endif
    }
#ifdef __APPLE__
    folders.emplace_back("/opt/homebrew/lib");
    folders.emplace_back("/usr/local/lib");
#endif
    std::vector<fs::path> out;
    for (const fs::path& folder : folders) {
        for (const std::string& name : names) {
            out.push_back(folder / name);
        }
    }
#if !defined(_WIN32) && !defined(__APPLE__)
    // The package of the system, by name alone.
    out.insert(out.end(), names.begin(), names.end());
#endif
    return out;
}

template <typename T>
void bind(void* library, T& target, const char* name, std::string& missing) {
    void* found = dynlib::symbol(library, name);
    if (found == nullptr) {
        missing += (missing.empty() ? "" : ", ") + std::string(name);
    }
    target = reinterpret_cast<T>(found);
}

const char* const kInstallHint =
#ifdef _WIN32
    "rtlsdr.dll (64 Bit) mit libusb-1.0.dll in den Ordner StyXmtr\\RTL im Benutzerordner legen oder den Ordner mit "
    "STYXMTR_RTLSDR_DIR nennen.";
#elif defined(__APPLE__)
    "librtlsdr installieren (brew install librtlsdr) oder den Ordner mit STYXMTR_RTLSDR_DIR nennen.";
#else
    "librtlsdr installieren (Paket librtlsdr2, älter librtlsdr0) oder den Ordner mit STYXMTR_RTLSDR_DIR nennen.";
#endif

// Loaded once per run. A failure is not kept: whoever adds the file can try again.
const Library& library() {
    static std::mutex mutex;
    static std::unique_ptr<Library> loaded;
    std::lock_guard lock(mutex);
    if (loaded) {
        return *loaded;
    }
    std::string incomplete;
    for (const fs::path& path : candidates()) {
        std::error_code error;
        if (path.has_parent_path() && !fs::exists(path, error)) {
            continue;
        }
        void* handle = dynlib::open(path);
        if (handle == nullptr) {
            if (path.has_parent_path()) {
                incomplete = path.string() +
                             " lässt sich nicht laden (falsche Bitbreite, oder eine Datei daneben fehlt)";
            }
            continue;
        }
        auto found = std::make_unique<Library>();
        found->file = path.string();
        RtlApi& api = found->api;
        std::string missing;
        bind(handle, api.get_device_count, "rtlsdr_get_device_count", missing);
        bind(handle, api.get_device_name, "rtlsdr_get_device_name", missing);
        bind(handle, api.get_index_by_serial, "rtlsdr_get_index_by_serial", missing);
        bind(handle, api.open, "rtlsdr_open", missing);
        bind(handle, api.close, "rtlsdr_close", missing);
        bind(handle, api.set_center_freq, "rtlsdr_set_center_freq", missing);
        bind(handle, api.set_freq_correction, "rtlsdr_set_freq_correction", missing);
        bind(handle, api.get_tuner_type, "rtlsdr_get_tuner_type", missing);
        bind(handle, api.get_tuner_gains, "rtlsdr_get_tuner_gains", missing);
        bind(handle, api.set_tuner_gain, "rtlsdr_set_tuner_gain", missing);
        bind(handle, api.set_tuner_gain_mode, "rtlsdr_set_tuner_gain_mode", missing);
        bind(handle, api.set_agc_mode, "rtlsdr_set_agc_mode", missing);
        bind(handle, api.set_sample_rate, "rtlsdr_set_sample_rate", missing);
        bind(handle, api.get_sample_rate, "rtlsdr_get_sample_rate", missing);
        bind(handle, api.reset_buffer, "rtlsdr_reset_buffer", missing);
        bind(handle, api.read_async, "rtlsdr_read_async", missing);
        bind(handle, api.cancel_async, "rtlsdr_cancel_async", missing);
        if (!missing.empty()) {
            incomplete = path.string() + " ist keine brauchbare librtlsdr (es fehlen: " + missing + ")";
            continue;
        }
        std::string optional;
        bind(handle, api.set_tuner_bandwidth, "rtlsdr_set_tuner_bandwidth", optional);
        loaded = std::move(found);
        return *loaded;
    }
    throw DeviceError((incomplete.empty() ? std::string("librtlsdr nicht gefunden") : incomplete) + ". " +
                      kInstallHint);
}

// What libusb's number means for whoever plugged in the stick.
std::string openHint(int code) {
#ifdef _WIN32
    const char* const driver =
        " Unter Windows braucht der Stick den Treiber WinUSB; das Programm Zadig richtet ihn ein.";
#elif defined(__linux__)
    const char* const driver = " Unter Linux hält ihn oft der DVB-Treiber (dvb_usb_rtl28xxu) fest, oder die "
                               "udev-Regel von librtlsdr fehlt.";
#else
    const char* const driver = "";
#endif
    switch (code) {
    case -3:
    case -6:
        return std::string("Der Zugriff ist verwehrt, oder ein anderes Programm benutzt ihn schon.") + driver;
    default:
        return "librtlsdr meldet " + std::to_string(code) + "." + driver;
    }
}

double numberOf(const std::string& attr, const std::string& value) {
    try {
        return numtext::parseDouble(value);
    } catch (const std::exception&) {
        throw DeviceError(attr + ": '" + value + "' ist keine Zahl");
    }
}

} // namespace

bool isRtlUri(const std::string& uri) {
    return uri.rfind("rtl:", 0) == 0;
}

// The stick with its stream, which runs from the first startRx until the stick is closed.
// In between the backend only listens or not: every stop is a risk (see keepRunning).
class RtlStream {
public:
    RtlStream(const RtlApi& api, void* device, std::uint32_t index, bool keepRunning)
        : device(device), index(index), api_(api), keepRunning_(keepRunning) {}

    void* const device;
    const std::uint32_t index;

    bool ended() const { return ended_; }
    int result() const { return result_; }

    void listen(RtlBackend* sink) {
        std::lock_guard lock(mutex_);
        sink_ = sink;
        if (!ended_) {
            skip_ = kStaleTransfers;
            return;
        }
        if (thread_.joinable()) {
            thread_.join();
        }
        skip_ = 0;
        api_.reset_buffer(device); // without it the first samples are old
        ended_ = false;
        thread_ = std::thread([this] {
            result_ = api_.read_async(device, &RtlStream::onBytes, this, kTransfers, kTransferBytes);
            ended_ = true;
            std::lock_guard ending(mutex_);
            if (sink_ != nullptr) {
                {
                    std::lock_guard waiting(sink_->streamMutex_);
                }
                sink_->wake_.notify_all();
            }
        });
    }

    void mute() {
        std::lock_guard lock(mutex_);
        sink_ = nullptr;
    }

    // Takes the stream over: closes the stick or leaves it running for the next open.
    static void release(std::unique_ptr<RtlStream> stream) {
        stream->mute();
        if (stream->keepRunning_ && stream->thread_.joinable()) {
            if (!stream->ended_) {
                stream->api_.set_sample_rate(stream->device, kIdleRateHz);
                std::lock_guard lock(keptMutex());
                kept().push_back(std::move(stream));
                return;
            }
            stream->thread_.join();
            return; // pulled out: closing it has the same risk, and nobody can use it again
        }
        stream->stop();
        stream->api_.close(stream->device);
    }

    static std::unique_ptr<RtlStream> takeKept(std::uint32_t index) {
        std::lock_guard lock(keptMutex());
        for (auto it = kept().begin(); it != kept().end();) {
            std::unique_ptr<RtlStream> stream;
            if ((*it)->ended_) {
                (*it)->thread_.join();
            } else if ((*it)->index == index) {
                stream = std::move(*it);
            } else {
                ++it;
                continue;
            }
            it = kept().erase(it);
            if (stream) {
                return stream;
            }
        }
        return nullptr;
    }

    static void stopKept() {
        std::lock_guard lock(keptMutex());
        for (const auto& stream : kept()) {
            stream->stop();
            stream->api_.close(stream->device);
        }
        kept().clear();
    }

private:
    static constexpr int kStaleTransfers = 4; // still from before the settings changed
    static constexpr std::uint32_t kIdleRateHz = 240'000;

    // Never destroyed: at the end of the program Windows takes the stick back.
    static std::vector<std::unique_ptr<RtlStream>>& kept() {
        static auto* const list = new std::vector<std::unique_ptr<RtlStream>>();
        return *list;
    }
    static std::mutex& keptMutex() {
        static auto* const mutex = new std::mutex();
        return *mutex;
    }

    static void onBytes(unsigned char* bytes, std::uint32_t count, void* context) {
        auto* self = static_cast<RtlStream*>(context);
        std::lock_guard lock(self->mutex_);
        if (self->skip_ > 0) {
            --self->skip_;
        } else if (self->sink_ != nullptr) {
            self->sink_->take(bytes, count);
        }
    }

    void stop() {
        // A cancel that comes before read_async has started is refused: repeat it, but only
        // until it is taken. A second one makes librtlsdr leave even earlier.
        while (!ended_ && api_.cancel_async(device) != 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    const RtlApi api_;
    const bool keepRunning_;
    std::mutex mutex_; // before the streamMutex_ of the backend
    RtlBackend* sink_ = nullptr;
    int skip_ = 0;
    std::thread thread_;
    std::atomic<bool> ended_{true};
    std::atomic<int> result_{0};
};

void RtlBackend::stopKept() {
    RtlStream::stopKept();
}

std::unique_ptr<RtlBackend> RtlBackend::open(const std::string& uri) {
    const Library& lib = library();
    log::info(log::kRig, "librtlsdr: " + lib.file);
#ifdef _WIN32
    return open(uri, lib.api, true);
#else
    return open(uri, lib.api);
#endif
}

std::unique_ptr<RtlBackend> RtlBackend::open(const std::string& uri, const RtlApi& api, bool keepRunning) {
    const std::string wanted = isRtlUri(uri) ? uri.substr(4) : uri;
    const std::uint32_t count = api.get_device_count();
    if (count == 0) {
        throw DeviceError("Kein RTL-SDR-Stick gefunden. Steckt er, und ist sein Treiber eingerichtet?");
    }
    // One or two digits are a position, everything longer a serial number ("00000001").
    std::uint32_t index = 0;
    const bool position = wanted.size() <= 2 && std::all_of(wanted.begin(), wanted.end(),
                                                            [](unsigned char c) { return std::isdigit(c) != 0; });
    if (position) {
        index = wanted.empty() ? 0 : static_cast<std::uint32_t>(std::stoul(wanted));
        if (index >= count) {
            throw DeviceError("RTL-SDR-Stick " + wanted + " gibt es nicht, gefunden: " + std::to_string(count) +
                              " (gezählt ab 0)");
        }
    } else {
        const int found = api.get_index_by_serial(wanted.c_str());
        if (found < 0) {
            throw DeviceError("Kein RTL-SDR-Stick mit der Seriennummer '" + wanted + "'");
        }
        index = static_cast<std::uint32_t>(found);
    }
    const char* name = api.get_device_name(index);
    std::unique_ptr<RtlStream> stream = RtlStream::takeKept(index);
    if (!stream) {
        void* device = nullptr;
        if (const int code = api.open(&device, index); code < 0 || device == nullptr) {
            throw DeviceError("RTL-SDR-Stick lässt sich nicht öffnen. " + openHint(code));
        }
        stream = std::make_unique<RtlStream>(api, device, index, keepRunning);
    }
    std::unique_ptr<RtlBackend> backend(
        new RtlBackend(api, std::move(stream), uri, name != nullptr ? name : "RTL-SDR"));
    log::info(log::kRig, "verbunden: " + backend->describe());
    return backend;
}

RtlBackend::RtlBackend(const RtlApi& api, std::unique_ptr<RtlStream> stream, std::string uri, std::string name)
    : api_(api), stream_(std::move(stream)), device_(stream_->device), uri_(std::move(uri)), name_(std::move(name)) {
    tuner_ = api_.get_tuner_type(device_);
    if (const int count = api_.get_tuner_gains(device_, nullptr); count > 0) {
        gains_.resize(static_cast<std::size_t>(count));
        api_.get_tuner_gains(device_, gains_.data());
        std::sort(gains_.begin(), gains_.end());
    }
    if (gains_.empty()) {
        gains_ = {0};
    }
    api_.set_tuner_gain_mode(device_, 1); // manual, also for the AGC of this class
    api_.set_agc_mode(device_, 0);        // no digital gain in the RTL2832
    api_.set_freq_correction(device_, 0); // one taken over still has the last
}

RtlBackend::~RtlBackend() {
    close();
}

std::string RtlBackend::libraryText() {
    try {
        return library().file;
    } catch (const DeviceError& error) {
        return error.what();
    }
}

std::vector<std::pair<std::string, std::string>> RtlBackend::scan() {
    const RtlApi& api = library().api;
    std::vector<std::pair<std::string, std::string>> out;
    const std::uint32_t count = api.get_device_count();
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* name = api.get_device_name(i);
        out.emplace_back("rtl:" + std::to_string(i), name != nullptr ? name : "");
    }
    return out;
}

int RtlBackend::decimationFor(double rateHz) {
    const auto inside = [](double hz, const double (&range)[2]) { return range[0] <= hz && hz <= range[1]; };
    if (inside(rateHz, kLowRates) || inside(rateHz, kHighRates)) {
        return 1;
    }
    if (rateHz > kLowRates[1] && rateHz < kHighRates[0]) {
        for (int factor = 2; factor <= 4; ++factor) {
            if (inside(rateHz * factor, kHighRates)) {
                return factor;
            }
        }
    }
    return 0;
}

std::size_t RtlBackend::nextGainStep(const std::vector<int>& tenthsDb, std::size_t step, double peak, double quietS,
                                     bool fast) {
    if (peak >= kPeakFull) {
        return step > 0 ? step - 1 : 0;
    }
    if (step + 1 >= tenthsDb.size() || quietS < (fast ? kQuietFastS : kQuietSlowS)) {
        return step;
    }
    const double moreDb = double(tenthsDb[step + 1] - tenthsDb[step]) / 10.0;
    return peak * std::pow(10.0, moreDb / 20.0) < kPeakAfterStep ? step + 1 : step;
}

std::vector<std::pair<std::string, std::string>> RtlBackend::contextAttrs() {
    const TunerRange* tuner = tunerOf(tuner_);
    return {{"hw_model", name_}, {"tuner", tuner != nullptr ? tuner->name : "unbekannt"}};
}

std::string RtlBackend::describe() const {
    const TunerRange* tuner = tunerOf(tuner_);
    return "RTL-SDR " + uri_ + " (Tuner " + (tuner != nullptr ? tuner->name : "unbekannt") + ")";
}

// -- Attributes ----------------------------------------------------------------

void RtlBackend::needOpen() const {
    if (device_ == nullptr) {
        throw DeviceError("RTL-SDR-Stick ist geschlossen");
    }
}

std::string RtlBackend::readAttr(const std::string& device, const std::string& attr, const std::string& channel,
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
                return numtext::fixed(double(gains_[gainStep_]) / 10.0, 1) + " dB";
            }
        }
    }
    throw DeviceError("Der RTL-SDR-Stick hat kein Attribut '" + attr + "'");
}

void RtlBackend::writeAttr(const std::string& device, const std::string& attr, const std::string& value,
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
                bandwidthHz_ = numberOf(attr, value);
                if (api_.set_tuner_bandwidth != nullptr &&
                    api_.set_tuner_bandwidth(device_, static_cast<std::uint32_t>(bandwidthHz_)) != 0) {
                    log::warning(log::kRig, "RTL-SDR: Tuner-Bandbreite nicht gesetzt");
                }
                return;
            }
            if (attr == "gain_control_mode") {
                if (value != "manual" && value != "slow_attack" && value != "fast_attack") {
                    throw DeviceError("Der RTL-SDR-Stick kennt die Regelung '" + value + "' nicht");
                }
                gainMode_ = value;
                quietS_ = 0.0;
                return;
            }
            if (attr == "hardwaregain") {
                setGainStep(stepFor(numberOf(attr, value)));
                return;
            }
        }
    }
    throw DeviceError("Der RTL-SDR-Stick hat kein Attribut '" + attr + "'");
}

std::string RtlBackend::readDebugAttr(const std::string&, const std::string& attr) {
    throw DeviceError("Der RTL-SDR-Stick hat kein Debug-Attribut '" + attr + "'");
}

void RtlBackend::writeDebugAttr(const std::string&, const std::string& attr, const std::string&) {
    throw DeviceError("Der RTL-SDR-Stick hat kein Debug-Attribut '" + attr + "'");
}

void RtlBackend::setRate(double hz) {
    const int factor = decimationFor(hz);
    if (factor == 0) {
        throw DeviceError("Der RTL-SDR-Stick kann die Abtastrate " + numtext::fixed(hz / 1e6, 3) +
                          " MS/s nicht (möglich sind 0,226 bis 3,2 MS/s)");
    }
    const auto wanted = static_cast<std::uint32_t>(std::llround(hz * factor));
    if (api_.set_sample_rate(device_, wanted) < 0) {
        throw DeviceError("Der RTL-SDR-Stick lehnt die Abtastrate " + std::to_string(wanted) + " Hz ab");
    }
    // The resampler of the RTL2832 is off by fractions of a Hertz, and librtlsdr cuts them off.
    const double got = double(api_.get_sample_rate(device_)) / factor;
    rateHz_ = std::abs(got - hz) <= 1.0 ? hz : got;
    factor_ = factor;
}

void RtlBackend::setLo(double hz) {
    if (const TunerRange* tuner = tunerOf(tuner_); tuner != nullptr && (hz < tuner->lowHz || hz > tuner->highHz)) {
        throw DeviceError("der Tuner " + std::string(tuner->name) + " im RTL-SDR-Stick reicht von " +
                          numtext::fixed(tuner->lowHz / 1e6, 0) + " bis " + numtext::fixed(tuner->highHz / 1e6, 0) +
                          " MHz");
    }
    const auto wanted = static_cast<std::uint32_t>(std::llround(hz * (1.0 - restPpm_ / 1e6)));
    if (const int code = api_.set_center_freq(device_, wanted); code != 0) {
        throw DeviceError("der RTL-SDR-Stick stellt " + numtext::fixed(hz / 1e6, 6) + " MHz nicht ein (" +
                          std::to_string(code) + ")");
    }
    loHz_ = hz;
}

// The clock in the notation of the Pluto, 40 MHz nominal. The stick takes whole
// ppm; the rest goes into the LO.
void RtlBackend::setClock(double xoHz) {
    const double ppm = core::xo::ppmOf(xoHz, core::xo::kPlutoXoHz);
    if (!core::xo::ppmAllowed(ppm)) {
        throw DeviceError("Taktkorrektur " + numtext::fixed(ppm, 3) + " ppm ist unmöglich");
    }
    const int whole = static_cast<int>(std::lround(ppm));
    // -2: this correction is set already.
    if (const int code = api_.set_freq_correction(device_, whole); code != 0 && code != -2) {
        throw DeviceError("Taktkorrektur nicht gesetzt (" + std::to_string(code) + ")");
    }
    xoHz_ = xoHz;
    restPpm_ = ppm - whole;
    if (loHz_ > 0.0) {
        setLo(loHz_);
    }
}

std::size_t RtlBackend::stepFor(double db) const {
    std::size_t best = 0;
    for (std::size_t i = 1; i < gains_.size(); ++i) {
        if (std::abs(double(gains_[i]) / 10.0 - db) < std::abs(double(gains_[best]) / 10.0 - db)) {
            best = i;
        }
    }
    return best;
}

void RtlBackend::setGainStep(std::size_t step) {
    if (api_.set_tuner_gain(device_, gains_[step]) != 0) {
        throw DeviceError("Der RTL-SDR-Stick nimmt die Verstärkung " + numtext::fixed(double(gains_[step]) / 10.0, 1) +
                          " dB nicht an");
    }
    gainStep_ = step;
    quietS_ = 0.0;
}

void RtlBackend::followLevel(double peak, double seconds) {
    std::lock_guard lock(controlMutex_);
    if (device_ == nullptr || gainMode_ == "manual") {
        return;
    }
    quietS_ += seconds;
    const std::size_t next = nextGainStep(gains_, gainStep_, peak, quietS_, gainMode_ == "fast_attack");
    if (next != gainStep_) {
        try {
            setGainStep(next);
        } catch (const DeviceError& error) {
            quietS_ = 0.0;
            log::warning(log::kRig, error.what());
        }
    }
}

// -- Stream --------------------------------------------------------------------

void RtlBackend::startRx(const StreamPlan& plan) {
    {
        std::lock_guard lock(streamMutex_);
        if (running_) {
            throw DeviceError("RX läuft schon");
        }
    }
    if (plan.rxPort != 0) {
        throw DeviceError("Der RTL-SDR-Stick hat nur einen Empfangseingang");
    }
    setSampleRateHz(plan.sampleRateHz, false);
    writeAttr(kPhy, "rf_bandwidth", numtext::fixed(plan.bandwidthHz, 0), kRfChannel, false);
    setLoHz(plan.loHz, false);
    writeAttr(kPhy, "gain_control_mode", plan.gainMode, kRfChannel, false);
    // Also the starting point of the AGC.
    setRxHardwaregainDb(plan.gainDb);
    {
        std::lock_guard control(controlMutex_);
        needOpen();
        std::lock_guard lock(streamMutex_);
        plan_ = plan;
        plan_.sampleRateHz = rateHz_;
        streamFactor_ = factor_;
        decimator_ = factor_ == 1 ? nullptr
                                  : std::make_unique<dsp::Decimator>(rateHz_ * factor_, std::vector<int>{factor_},
                                                                     rateHz_ * 0.45);
        bytes_.clear();
        stats_ = StreamStats();
        t0_ = std::chrono::steady_clock::now();
        running_ = true;
    }
    stream_->listen(this);
    log::info(log::kRig, "RTL-SDR läuft: " + fixed(plan_.sampleRateHz / 1e6, 3) + " MS/s" +
                             (streamFactor_ > 1 ? " (Stick " + fixed(rateHz_ * factor_ / 1e6, 3) + ")" : "") + ", LO " +
                             fixed(plan.loHz / 1e6, 6) + " MHz, " + fixed(rxHardwaregainDb(), 1) + " dB");
}

void RtlBackend::take(const unsigned char* bytes, std::uint32_t count) {
    {
        std::lock_guard lock(streamMutex_);
        if (!running_) {
            return;
        }
        const std::size_t block = static_cast<std::size_t>(plan_.bufferSamples) * streamFactor_ * 2;
        if (bytes_.size() + count > kMaxWaitingBlocks * block) {
            // Whole blocks, so that I stays I.
            bytes_.erase(bytes_.begin(), bytes_.begin() + std::ptrdiff_t(std::min(block, bytes_.size() / 2 * 2)));
            ++stats_.overflows;
        }
        bytes_.insert(bytes_.end(), bytes, bytes + count);
    }
    wake_.notify_all();
}

Samples RtlBackend::readRx() {
    std::vector<unsigned char> raw;
    double seconds = 0.0;
    {
        std::unique_lock lock(streamMutex_);
        const std::size_t need = static_cast<std::size_t>(plan_.bufferSamples) * streamFactor_ * 2;
        const bool there = wake_.wait_for(lock, kSilence,
                                          [&] { return !running_ || stream_->ended() || bytes_.size() >= need; });
        if (!running_) {
            throw DeviceError("RX läuft nicht");
        }
        if (bytes_.size() < need) {
            if (stream_->ended()) {
                throw DeviceError("Der RTL-SDR-Stick ist weg (abgezogen?), librtlsdr meldet " +
                                  std::to_string(stream_->result()));
            }
            if (!there) {
                throw DeviceError("Der RTL-SDR-Stick liefert keine Daten mehr");
            }
        }
        raw.assign(bytes_.begin(), bytes_.begin() + std::ptrdiff_t(need));
        bytes_.erase(bytes_.begin(), bytes_.begin() + std::ptrdiff_t(need));
        seconds = plan_.secondsPerBuffer();
    }
    // Eight bits around 127.5.
    Samples block(raw.size() / 2);
    int low = 255;
    int high = 0;
    for (std::size_t i = 0; i < block.size(); ++i) {
        const int re = raw[2 * i];
        const int im = raw[2 * i + 1];
        low = std::min({low, re, im});
        high = std::max({high, re, im});
        block[i] = {(float(re) - 127.5f) / 127.5f, (float(im) - 127.5f) / 127.5f};
    }
    followLevel(std::max(127.5 - low, high - 127.5) / 127.5, seconds);
    if (decimator_) {
        block = (*decimator_)(block);
    }
    std::lock_guard lock(streamMutex_);
    ++stats_.buffers;
    stats_.samples += std::int64_t(block.size());
    stats_.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0_).count();
    return block;
}

void RtlBackend::stopRx() {
    {
        std::lock_guard lock(streamMutex_);
        running_ = false;
    }
    wake_.notify_all();
    if (stream_) {
        stream_->mute();
    }
}

StreamStats RtlBackend::rxStats() {
    std::lock_guard lock(streamMutex_);
    return stats_;
}

void RtlBackend::close() {
    if (device_ == nullptr) {
        return;
    }
    stopRx();
    std::lock_guard lock(controlMutex_);
    RtlStream::release(std::move(stream_));
    device_ = nullptr;
}

std::unique_ptr<Backend> openBackend(const std::string& uri, double timeoutS, const std::string& libiioDir) {
    if (isRtlUri(uri)) {
        return RtlBackend::open(uri);
    }
    return IioBackend::open(uri, timeoutS, libiioDir);
}

} // namespace styxmtr::device
