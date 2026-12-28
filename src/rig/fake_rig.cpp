#include "core/numtext.h"
#include "rig/fake_rig.h"

#include <QFile>

#include <algorithm>
#include <cmath>
#include <map>
#include <random>

#include "base/log.h"
#include "base/threads.h"
#include "wire/codec.h"
#include "wire/json.h"

namespace styxmtr::rig {

using wire::Value;

namespace {

// How often the Python chain computes one pass (one sample window per
// buffer): 11.7 per second.
constexpr double kSweepsPerSecond = 11.7;
// PTT is only on after the lead time (plutotrx: ptt_lead_s, measured 50 ms).
constexpr auto kPttLead = std::chrono::milliseconds(50);

const std::vector<std::string> kMethods = {
    "auto_rit_set",
    "auto_rit_status",
    "auto_vfo_cancel",
    "auto_vfo_start",
    "auto_vfo_status",
    "aux_close",
    "aux_detail",
    "aux_open",
    "aux_read_audio",
    "aux_status",
    "band_info",
    "band_snapshot",
    "beacon_pin_offset",
    "beacon_status",
    "beacon_text",
    "close",
    "device_health",
    "level_vs_beacon_db",
    "multimedia_beacon",
    "open",
    "pin_beacon",
    "pin_beacon_offset",
    "ptt_relay_gpo",
    "ptt_relay_ports",
    "rade_status",
    "read_audio",
    "read_beacon_view",
    "read_detail_view",
    "read_state",
    "read_sweep",
    "rx_settings",
    "s_meter",
    "scope_settings",
    "set_frequency",
    "set_ptt",
    "set_rade_catch",
    "set_rig_mode",
    "set_rx",
    "set_scope",
    "set_tx",
    "set_tx_scope_interval",
    "set_vfo",
    "snr_db",
    "start_iq_recording",
    "stop_iq_recording",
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
    "vfo_settings",
};

const std::vector<std::string> kAttrs = {
    "HEALTH_TTL_S", "allow_tx", "band_key", "beacon_downlink_hz", "beacon_locked", "beacon_offset_hz",
    "beacon_view",  "cfg",      "chain",    "describe",           "direct",        "guard",
    "level_dbfs",   "spectrum", "tracker",  "tx_audio_pending",   "txchain",
};

// The modes of the receive chain (plutotrx.dsp.chain.MODES).
const std::vector<std::string> kModes = {"USB",    "LSB", "CW", "CW-R", "USB-D", "LSB-D", "CW-D",
                                         "CW-R-D", "AM",  "FM", "RADE", "RADE2", "WFM"};

struct Defaults {
    std::map<std::string, Value> methods;
    std::map<std::string, Value> attrs;
};

Value decodeEntry(const Value& entry) {
    wire::Blobs blobs;
    for (const Value& hex : entry.get("blobs").items()) {
        blobs.push_back(QByteArray::fromHex(QByteArray::fromStdString(hex.asString())).toStdString());
    }
    return wire::decode(entry.get("value"), blobs);
}

const Defaults& defaults() {
    static const Defaults instance = [] {
        Defaults out;
        QFile file(QStringLiteral(":/fake_defaults.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            throw std::runtime_error("fake_defaults.json fehlt im Programm");
        }
        const Value all = wire::parseJson(file.readAll().toStdString());
        const Value& methods = all.get("methods");
        for (std::size_t i = 0; i < methods.keys().size(); ++i) {
            out.methods[methods.keys()[i]] = decodeEntry(methods.items()[i]);
        }
        const Value& attrs = all.get("attrs");
        for (std::size_t i = 0; i < attrs.keys().size(); ++i) {
            out.attrs[attrs.keys()[i]] = decodeEntry(attrs.items()[i]);
        }
        return out;
    }();
    return instance;
}

std::string formatHz(double hz) {
    return numtext::fixed(hz / 1e6, 6) + " MHz";
}

class FakeAudio : public Audio {
public:
    explicit FakeAudio(int rateHz) : rate_(rateHz), last_(std::chrono::steady_clock::now()) {}

    std::string readRx(double timeoutS) override {
        using namespace std::chrono;
        const steady_clock::time_point deadline = steady_clock::now() + duration_cast<steady_clock::duration>(
                                                                            duration<double>(std::max(0.0, timeoutS)));
        const auto minimum = duration_cast<steady_clock::duration>(duration<double>(0.02));
        std::unique_lock lock(mutex_);
        while (!closed_ && steady_clock::now() - last_ < minimum && steady_clock::now() < deadline) {
            const steady_clock::time_point ready = last_ + minimum;
            wake_.wait_until(lock, ready < deadline ? ready : deadline);
        }
        if (closed_) {
            return {};
        }
        const auto now = steady_clock::now();
        auto samples = static_cast<std::int64_t>(duration<double>(now - last_).count() * rate_);
        samples = std::min<std::int64_t>(samples, rate_); // at most one second
        if (samples <= 0) {
            return {};
        }
        last_ += duration_cast<steady_clock::duration>(duration<double>(double(samples) / rate_));
        if (now - last_ > seconds(1)) {
            last_ = now; // whoever does not read for a long time loses the rest
        }
        std::string pcm(static_cast<std::size_t>(samples) * 2, '\0');
        std::normal_distribution<double> noise(0.0, 0.01);
        for (std::int64_t i = 0; i < samples; ++i) {
            phase_ += 2.0 * 3.141592653589793 * 700.0 / rate_;
            const double value = 0.1 * std::sin(phase_) + noise(random_);
            const auto sample = static_cast<std::int16_t>(std::clamp(value, -1.0, 1.0) * 32767.0);
            pcm[static_cast<std::size_t>(2 * i)] = static_cast<char>(sample & 0xFF);
            pcm[static_cast<std::size_t>(2 * i + 1)] = static_cast<char>((sample >> 8) & 0xFF);
        }
        phase_ = std::fmod(phase_, 2.0 * 3.141592653589793);
        return pcm;
    }

    std::int64_t writeTx(const std::string& pcm, int) override { return static_cast<std::int64_t>(pcm.size() / 2); }

    void close() override {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
        }
        wake_.notify_all();
    }

    int txRate() const override { return rate_; }

private:
    const int rate_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::chrono::steady_clock::time_point last_;
    bool closed_ = false;
    double phase_ = 0.0;
    std::mt19937 random_{0x5EED};
};

} // namespace

const Value& FakeRig::defaultOf(const std::string& method) {
    static const Value none;
    const auto& methods = defaults().methods;
    const auto found = methods.find(method);
    return found != methods.end() ? found->second : none;
}

FakeRig::FakeRig(bool allowTx, SweepSink onSweep) : allowTx_(allowTx), onSweep_(std::move(onSweep)) {
    freqHz_ = defaultOf("read_state").get("freq_hz").asInt();
    rx_ = defaultOf("rx_settings");
    tx_ = defaultOf("tx_settings");
    scope_ = defaultOf("scope_settings");
    vfo_ = defaultOf("vfo_settings");
}

FakeRig::~FakeRig() {
    close();
}

Names FakeRig::names() const {
    return {kMethods, kAttrs};
}

void FakeRig::open() {
    {
        std::lock_guard lock(mutex_);
        if (open_) {
            return;
        }
        open_ = true;
        stopping_ = false;
        openedAt_ = Clock::now();
    }
    sweepThread_ = std::thread([this] { sweepLoop(); });
    log::info(log::kRig, "Rig offen: " + defaults().attrs.at("describe").asString() + " (Attrappe, C++)");
    if (allowTx_) {
        log::info(log::kRig, "Senden freigegeben: Downlink " + formatHz(double(freqHz_)));
    }
}

void FakeRig::close() {
    {
        std::lock_guard lock(mutex_);
        if (!open_) {
            return;
        }
        open_ = false;
        stopping_ = true;
    }
    stopWake_.notify_all();
    if (sweepThread_.joinable()) {
        sweepThread_.join();
    }
    releasePtt();
    log::info(log::kRig, "Rig geschlossen");
}

bool FakeRig::keyedLocked() const {
    return ptt_ && Clock::now() - pttSince_ >= kPttLead;
}

bool FakeRig::transmitting() {
    std::lock_guard lock(mutex_);
    return keyedLocked();
}

void FakeRig::releasePtt() {
    double seconds = 0.0;
    {
        std::lock_guard lock(mutex_);
        if (!ptt_) {
            return;
        }
        ptt_ = false;
        seconds = std::chrono::duration<double>(Clock::now() - pttSince_).count();
    }
    log::info(log::kRig, "PTT aus nach " + numtext::fixed(seconds, 1) + " s");
}

void FakeRig::setPtt(bool on) {
    if (!on) {
        releasePtt();
        return;
    }
    if (!allowTx_) {
        throw refused("Senden ist für dieses Rig nicht freigegeben (allow_tx).");
    }
    {
        std::lock_guard lock(mutex_);
        if (!open_) {
            throw rigError("Rig ist nicht offen");
        }
        if (ptt_) {
            return;
        }
        ptt_ = true;
        pttSince_ = Clock::now();
    }
    log::info(log::kRig, "PTT ein (Attrappe), 50 ms Vorlauf");
}

Value FakeRig::readState() {
    std::lock_guard lock(mutex_);
    Value state = Value::record();
    state.set("freq_hz", Value::integer(freqHz_));
    state.set("rig_mode", Value::string(mode_));
    state.set("tx", Value::boolean(keyedLocked()));
    state.set("rig_filter", Value::null());
    return state;
}

void FakeRig::setFrequency(std::int64_t hz) {
    const Value range = defaultOf("tuning_range_hz"); // copy: the name is a temporary
    const double low = range.items().at(0).asDouble();
    const double high = range.items().at(1).asDouble();
    if (double(hz) < low || double(hz) > high) {
        throw refused(formatHz(double(hz)) + " liegt ausserhalb von " + formatHz(low) + " bis " + formatHz(high));
    }
    std::lock_guard lock(mutex_);
    freqHz_ = hz;
    vfo_.set(vfo_.get("vfo").asString() == "b" ? "freq_b_hz" : "freq_a_hz", Value::integer(hz));
}

void FakeRig::setSetting(Value& settings, const char* what, const std::string& key, const Value& value) {
    std::lock_guard lock(mutex_);
    Value* slot = settings.find(key);
    if (slot == nullptr) {
        throw refused(std::string("unbekannte ") + what + ": '" + key + "'");
    }
    // The type stays as it was: a number stays a number, text stays text.
    if (slot->kind() == Value::Kind::Int && value.isNumber()) {
        *slot = Value::integer(static_cast<std::int64_t>(std::llround(value.asDouble())));
    } else if (slot->kind() == Value::Kind::Float && value.isNumber()) {
        *slot = Value::number(value.asDouble());
    } else if (slot->kind() == Value::Kind::Bool) {
        *slot = Value::boolean(value.asBool());
    } else if (slot->kind() == Value::Kind::String && value.kind() == Value::Kind::String) {
        *slot = value;
    } else {
        throw refused(std::string("Wert passt nicht zu ") + what + " '" + key + "': " + value.debugString());
    }
}

void FakeRig::setVfo(const std::string& key, const Value& value) {
    std::lock_guard lock(mutex_);
    if (key == "vfo_a" || key == "vfo_b") {
        vfo_.set("vfo", Value::string(key == "vfo_a" ? "a" : "b"));
    } else if (key == "vfo_equalize") {
        vfo_.set("freq_b_hz", vfo_.get("freq_a_hz"));
    } else if (key == "vfo_b_to_a") {
        vfo_.set("freq_a_hz", vfo_.get("freq_b_hz"));
    } else if (key == "vfo_swap") {
        const Value a = vfo_.get("freq_a_hz");
        vfo_.set("freq_a_hz", vfo_.get("freq_b_hz"));
        vfo_.set("freq_b_hz", a);
    } else if (key == "vfo_lock" || key == "rit" || key == "split" || key == "xit") {
        vfo_.set(key, Value::boolean(value.asBool()));
    } else if (key == "rit_offset" || key == "xit_offset") {
        if (!value.isNumber()) {
            throw refused("Ablage muss eine Zahl sein");
        }
        vfo_.set(key, Value::number(value.asDouble()));
    } else {
        throw refused("unbekannte VFO-Stellung: '" + key + "'");
    }
}

Value FakeRig::makeSweep() {
    static std::mt19937 random(0x5EED);
    Value sweep = defaultOf("read_sweep");
    std::string points = sweep.get("points").asString();
    std::uniform_int_distribution<int> jitter(-3, 3);
    const auto n = static_cast<int>(points.size());
    // A carrier that slowly wanders across the display, so that one can see
    // it is alive.
    const int carrier = static_cast<int>((sweepCount_ * 3) % static_cast<std::uint64_t>(n));
    for (int i = 0; i < n; ++i) {
        int value = static_cast<unsigned char>(points[static_cast<std::size_t>(i)]) + jitter(random);
        if (std::abs(i - carrier) <= 2) {
            value += 60 - 15 * std::abs(i - carrier);
        }
        points[static_cast<std::size_t>(i)] = static_cast<char>(std::clamp(value, 0, 255));
    }
    sweep.set("points", Value::bytes(points));
    return sweep;
}

void FakeRig::sweepLoop() {
    threads::nameCurrentThread("plutotrx-dsp");
    const auto period = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / kSweepsPerSecond));
    auto next = Clock::now();
    while (true) {
        next += period;
        Value sweep;
        {
            std::unique_lock lock(mutex_);
            if (stopWake_.wait_until(lock, next, [this] { return stopping_; })) {
                return;
            }
            sweep = makeSweep();
            ++sweepCount_;
            lastSweep_ = sweep;
        }
        if (onSweep_) {
            onSweep_(std::move(sweep));
        }
    }
}

std::shared_ptr<Audio> FakeRig::openAudio(int rateHz, bool /*withoutVolume*/) {
    if (rateHz <= 0) {
        throw valueError("Rate muss positiv sein");
    }
    return std::make_shared<FakeAudio>(rateHz);
}

Value FakeRig::get(const std::string& name) {
    if (name == "allow_tx") {
        return Value::boolean(allowTx_);
    }
    if (name == "tx_audio_pending") {
        return Value::integer(0);
    }
    if (name == "cfg") {
        throw typeError("Config geht nicht ueber die Leitung");
    }
    if (name == "beacon_view" || name == "chain" || name == "guard" || name == "spectrum" || name == "tracker" ||
        name == "txchain") {
        return Value::null(); // in Python these are chain objects; the fake has none
    }
    const auto& attrs = defaults().attrs;
    if (const auto found = attrs.find(name); found != attrs.end()) {
        return found->second;
    }
    throw attributeError("'PlutoRig' object has no attribute '" + name + "'");
}

// Like PlutoRig: four slots, the same checks and the same entries. The fake
// computes no chain: an open slot receives as soon as the rig is open, without
// detail view and with silence.
Value FakeRig::auxEntry(int slot) const {
    const std::optional<AuxSlot>& aux = aux_[std::size_t(slot)];
    const bool wfm = aux && aux->mode == "WFM";
    const bool audio = aux && !wfm && aux->mode != "RADE" && aux->mode != "RADE2";
    Value entry = Value::map();
    entry.set("slot", Value::integer(slot));
    entry.set("open", Value::boolean(aux.has_value()));
    entry.set("freq_hz", aux ? Value::integer(aux->freqHz) : Value::null());
    entry.set("mode", aux ? Value::string(aux->mode) : Value::null());
    entry.set("state", Value::string(!aux ? "off" : wfm ? "unsupported" : open_ ? "receiving" : "waiting"));
    entry.set("audio", Value::boolean(audio));
    entry.set("filter_low", Value::null()); // no chain, no filter
    entry.set("filter_high", Value::null());
    entry.set("snr_db", Value::null());
    entry.set("level_dbfs", Value::number(-300.0));
    entry.set("s_meter", Value::null()); // no spectrum, no S9 line
    return entry;
}

Value FakeRig::auxCall(const std::string& name, const Args& args) {
    const auto slotOf = [&args] {
        const Value& value = args.at(0, "slot");
        if (!value.isNumber() || value.asDouble() != std::floor(value.asDouble()) || value.asDouble() < 0.0 ||
            value.asDouble() >= double(kAuxSlots)) {
            throw refused("slot " + value.debugString() + " gibt es nicht (0 bis 7)");
        }
        return static_cast<int>(value.asDouble());
    };
    std::lock_guard lock(mutex_);
    if (name == "aux_status") {
        Value out = Value::list();
        for (int i = 0; i < int(aux_.size()); ++i) {
            out.append(auxEntry(i));
        }
        return out;
    }
    const int slot = slotOf();
    if (name == "aux_open") {
        const Value& hz = args.at(1, "freq_hz");
        const Value& mode = args.at(2, "mode");
        if (!hz.isNumber() || hz.asDouble() <= 0.0) {
            throw refused("freq_hz muss grösser als 0 sein");
        }
        if (mode.kind() != Value::Kind::String ||
            std::find(kModes.begin(), kModes.end(), mode.asString()) == kModes.end()) {
            throw refused("unbekannte Betriebsart: " + mode.debugString());
        }
        aux_[std::size_t(slot)] = AuxSlot{static_cast<std::int64_t>(hz.asDouble()), mode.asString()};
        return auxEntry(slot);
    }
    if (name == "aux_close") {
        aux_[std::size_t(slot)].reset();
        return {};
    }
    if (name == "aux_detail") {
        return {};
    }
    if (name == "aux_read_audio") {
        return Value::bytes({});
    }
    throw attributeError("'PlutoRig' object has no attribute '" + name + "'");
}

Value FakeRig::call(const std::string& name, const Args& args) {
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
    if (name == "read_sweep") {
        std::lock_guard lock(mutex_);
        return lastSweep_;
    }
    if (name == "set_frequency") {
        setFrequency(args.at(0, "hz").asInt());
        return {};
    }
    if (name == "tx_frequency_hz") {
        std::lock_guard lock(mutex_);
        return Value::integer(freqHz_);
    }
    if (name == "set_rig_mode") {
        const Value& mode = args.at(0, "rig_mode");
        if (mode.kind() != Value::Kind::String ||
            std::find(kModes.begin(), kModes.end(), mode.asString()) == kModes.end()) {
            throw refused("unbekannte Betriebsart: " + mode.debugString());
        }
        std::lock_guard lock(mutex_);
        mode_ = mode.asString();
        return {};
    }
    if (name == "ptt_relay_ports" || name == "ptt_relay_gpo") {
        return Value::list(); // the simulated transponder has no relays
    }
    if (name == "set_ptt") {
        setPtt(args.at(0, "on").asBool());
        return {};
    }
    if (name == "set_rx") {
        setSetting(rx_, "Empfangsstellung", args.at(0, "key").asString(), args.at(1, "value"));
        return {};
    }
    if (name == "set_tx") {
        setSetting(tx_, "Sendestellung", args.at(0, "key").asString(), args.at(1, "value"));
        return {};
    }
    if (name == "set_scope") {
        setSetting(scope_, "Stellung der Anzeige", args.at(0, "key").asString(), args.at(1, "value"));
        return {};
    }
    if (name == "set_vfo") {
        setVfo(args.at(0, "key").asString(), args.at(1, "value"));
        return {};
    }
    if (name == "rx_settings" || name == "tx_settings" || name == "scope_settings" || name == "vfo_settings") {
        std::lock_guard lock(mutex_);
        return name == "rx_settings" ? rx_ : name == "tx_settings" ? tx_ : name == "scope_settings" ? scope_ : vfo_;
    }
    if (name == "stream_status") {
        Value status = defaultOf("stream_status");
        std::lock_guard lock(mutex_);
        const double seconds = open_ ? std::chrono::duration<double>(Clock::now() - openedAt_).count() : 0.0;
        status.set("buffers", Value::integer(static_cast<std::int64_t>(seconds * kSweepsPerSecond)));
        return status;
    }
    if (name == "pin_beacon") {
        args.at(0, "downlink_hz");
        std::lock_guard lock(mutex_);
        pinnedOffset_ = args.orDefault(1, "frame_offset_hz", Value::number(0.0)).asDouble();
        return Value::number(*pinnedOffset_);
    }
    if (name == "pin_beacon_offset") {
        std::lock_guard lock(mutex_);
        pinnedOffset_ = args.at(0, "offset_hz").asDouble();
        return {};
    }
    if (name == "unpin_beacon") {
        std::lock_guard lock(mutex_);
        pinnedOffset_.reset();
        return {};
    }
    if (name == "beacon_pin_offset") {
        std::lock_guard lock(mutex_);
        return pinnedOffset_ ? Value::number(*pinnedOffset_) : Value::null();
    }
    if (name == "auto_rit_set") {
        std::lock_guard lock(mutex_);
        autoRit_ = args.at(0, "on").asBool();
        return {};
    }
    if (name == "auto_rit_status") {
        std::lock_guard lock(mutex_);
        Value status = Value::map();
        status.set("active", Value::boolean(autoRit_));
        return status;
    }
    if (name == "auto_vfo_start" || name == "auto_vfo_cancel") {
        std::lock_guard lock(mutex_);
        autoVfo_ = "idle"; // the fake hears nothing it could tune to
        return {};
    }
    if (name == "auto_vfo_status") {
        std::lock_guard lock(mutex_);
        Value status = Value::map();
        status.set("state", Value::string(autoVfo_));
        return status;
    }
    if (name == "set_rade_catch") {
        args.at(0, "on");
        return {}; // the fake decodes no RADE
    }
    if (name == "set_tx_scope_interval") {
        std::lock_guard lock(mutex_);
        txScopeInterval_ = args.at(0, "seconds").asDouble();
        return {};
    }
    if (name == "band_snapshot" || name == "level_vs_beacon_db") {
        args.at(0, "downlink_hz");
        args.at(1, "width_hz");
        return {}; // the fake computes no spectrum
    }
    if (name == "read_audio") {
        return Value::bytes({});
    }
    if (name.rfind("aux_", 0) == 0) {
        return auxCall(name, args);
    }
    if (name == "submit_tx_audio") {
        return Value::integer(static_cast<std::int64_t>(args.at(0, "pcm").asString().size() / 2));
    }
    if (name == "start_iq_recording") {
        throw refused("Die Attrappe in C++ nimmt noch nichts auf");
    }
    if (name == "stop_iq_recording") {
        return {};
    }
    if (std::find(kMethods.begin(), kMethods.end(), name) != kMethods.end()) {
        return defaultOf(name); // reading methods: the answer of the Python fake
    }
    throw attributeError("'PlutoRig' object has no attribute '" + name + "'");
}

} // namespace styxmtr::rig
