#include "app/transmit.h"

#include <QFile>
#include <QSettings>

#include <QMetaObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>

#include "app/audio_devices.h"
#include "app/settings_file.h"
#include "core/config.h"
#include "base/log.h"
#include "base/threads.h"

namespace styxmtr::app {

using wire::Value;

// From radio.cpp.
QVariant toVariant(const wire::Value& value);
wire::Value fromVariant(const QVariant& value);
wire::Value fromStored(const QVariant& value);

namespace {

const std::string kLog = "plutotrx.tx";
const QString kMicBoost = QStringLiteral("mic/boost");
const QString kEqOn = QStringLiteral("mic/eq_on");
const QString kEqLowCut = QStringLiteral("mic/eq_low_cut");
const QString kEqGains = QStringLiteral("mic/eq_gains");
const QString kEqPresets = QStringLiteral("mic_eq_presets");
const QString kEqPreset = QStringLiteral("mic/eq_preset");
const QString kMicGain = QStringLiteral("mic/gain_db");
const QString kMicNr = QStringLiteral("mic/nr");
const QString kVoxOn = QStringLiteral("vox/on");
const QString kVoxThreshold = QStringLiteral("vox/threshold_dbfs");
const QString kVoxDelay = QStringLiteral("vox/delay_s");
const QString kAntiVox = QStringLiteral("vox/anti");
// Transmit settings of the rig (set_tx), saved under tx/<key>.
const QString kTxGroup = QStringLiteral("tx_settings");

// What the Audio section sets and applies per AF set: saved here ...
const QString kAudioLocalKeys[] = {kMicBoost, kMicNr, kEqOn,         kEqLowCut, kEqGains, kEqPreset,
                                   kMicGain,  kVoxOn, kVoxThreshold, kVoxDelay, kAntiVox};
// ... and in the rig (group tx_settings).
const char* const kAudioTxKeys[] = {"tx_rx_mute", "tx_rx_mute_depth", "roger_peep", "roger_level", "cw_id_level"};

QString audioSetGroup(int set) {
    return QStringLiteral("af_set%1/").arg(set);
}
constexpr double kVoxDelayMaxS = 2.0; // like LogRunner's VOX_DELAY_MAX_S

// Anti-VOX in percent mapped to the VOX isolation: the microphone must overpower
// the speaker by -20 + 0.3 * percent dB (LogRunner), the VOX calculates with
// 3 dB reserve - so isolation = 23 - 0.3 * percent.
double isolationFor(int antiPercent) {
    return 23.0 - 0.3 * double(antiPercent);
}

// Anti-VOX over the delay speaker -> microphone (output, air, input): the
// comparison curve holds its peak this long, then falls this fast.
constexpr double kAntiVoxHoldS = 0.5;
constexpr double kAntiVoxReleaseDbPerS = 20.0;
// Mic NR keeps running this long after the microphone was last at the VOX threshold,
// so that it does not catch up again at every word or key press.
constexpr std::size_t kNrHoldSamples = AudioIn::kRateHz;

// Only settings, no states: the tuning aid never runs by itself after startup.
// The model for Mic NR, read once from the resource.
const std::vector<char>& micNrModel() {
    static const std::vector<char> model = [] {
        QFile file(QStringLiteral(":/models/gtcrn_simple.onnx"));
        if (!file.open(QIODevice::ReadOnly)) {
            return std::vector<char>();
        }
        const QByteArray bytes = file.readAll();
        return std::vector<char>(bytes.begin(), bytes.end());
    }();
    return model;
}

// The antenna applies per band and comes via the configuration (tx_antenna).
bool rememberTx(const QString& key) {
    // The CW ID's callsign and speed come from the settings of the station and
    // of the CW key (setCwIdSource).
    return key != QLatin1String("tx_tune") && key != QLatin1String("antenna") && key != QLatin1String("antennas") &&
           key != QLatin1String("cw_id_text") && key != QLatin1String("cw_id_wpm");
}

// The fixed preset: all bands 0 dB, low cut off. Replaces the "Flat" button;
// it cannot be overwritten or deleted.
const QString kFlatPreset = QStringLiteral("Flat");

bool sameCurve(const dsp::MicEqCurve& a, const dsp::MicEqCurve& b) {
    return a.lowCut == b.lowCut && a.gains == b.gains;
}

bool isFlatPreset(const QString& name) {
    return name.trimmed().compare(kFlatPreset, Qt::CaseInsensitive) == 0;
}

// Not every character works as a key ("/" separates groups): replace, trim.
QString presetKey(const QString& name) {
    QString key = name.trimmed();
    key.replace(QLatin1Char('/'), QLatin1Char('-'));
    key.replace(QLatin1Char('\\'), QLatin1Char('-'));
    return key;
}

// The recordings live next to StyXmtr.ini, in ~/StyXmtr/voicekeyer. Before, they
// lay next to the rig configuration (~/.plutotrx/voicekeyer/StyxMTR, or
// ~/LogRunner/plutotrx/voicekeyer/StyxMTR). As long as the new folder does not
// exist, the old files are copied over; the old folder stays as it is.
std::filesystem::path keyerFolder() {
    const std::filesystem::path folder(voiceKeyerFolder().toStdWString());
    const std::filesystem::path old = std::filesystem::path(QString::fromStdString(core::configDir()).toStdWString()) /
                                      "voicekeyer" / "StyxMTR";
    if (const int copied = VoiceKeyer::takeOver(old, folder); copied >= 0) {
        log::info(kLog, "Voice-Keyer: " + std::to_string(copied) + " Dateien aus " +
                            QString::fromStdWString(old.wstring()).toStdString() + " übernommen");
    }
    return folder;
}

} // namespace

Transmit::Transmit(bool allowed, bool nullAudio, bool noAudio, QObject* parent)
    : QObject(parent), allowed_(allowed), nullAudio_(nullAudio), noAudio_(noAudio),
      keyer_(std::make_unique<VoiceKeyer>(keyerFolder())),
      // Speech up to 6 kHz, the transition above up to 8 kHz; 60 dB is enough for the ear.
      monitorUp_(std::make_unique<dsp::Interpolator>(double(AudioIn::kRateHz), 3, 6'000.0, 60.0)) {
    connect(this, &Transmit::pttChanged, this, &Transmit::onAirChanged);
    // Saved as in LogRunner's console: boost and curve persist across restarts.
    QSettings settings;
    micBoost_ = settings.value(kMicBoost, false).toBool();
    eqOn_ = settings.value(kEqOn, false).toBool();
    eqCurve_.lowCut = settings.value(kEqLowCut, dsp::kMicEqLowCutMin).toInt();
    const QVariantList gains = settings.value(kEqGains).toList();
    if (gains.size() == qsizetype(eqCurve_.gains.size())) {
        for (std::size_t i = 0; i < eqCurve_.gains.size(); ++i) {
            eqCurve_.gains[i] = gains[qsizetype(i)].toDouble();
        }
    }
    eqCurve_ = eqCurve_.normalised();
    auto eq = std::make_unique<dsp::MicEqualizer>(eqCurve_, double(AudioIn::kRateHz));
    if (eqOn_ && eq->active()) {
        probeEq_ = std::make_unique<dsp::MicEqualizer>(*eq);
        eq_ = std::move(eq);
    }
    // The preset active last - only if it still exists and the curve still matches.
    const QString preset = settings.value(kEqPreset).toString();
    if (const auto curve = presetCurve(preset); !preset.isEmpty() && curve && sameCurve(*curve, eqCurve_)) {
        eqPreset_ = isFlatPreset(preset) ? kFlatPreset : presetKey(preset);
        presetCurve_ = eqCurve_;
    }
    // Gain and VOX likewise (everything for the next start).
    micGainDb_ = std::clamp(settings.value(kMicGain, 0.0).toDouble(), -20.0, 30.0);
    voxThreshold_ = std::clamp(settings.value(kVoxThreshold, -35.0).toDouble(), -80.0, 0.0);
    voxDelay_ = std::clamp(settings.value(kVoxDelay, dsp::kVoxDefaultHangS).toDouble(), 0.0, kVoxDelayMaxS);
    antiVoxLevel_ = std::clamp(settings.value(kAntiVox, 10).toInt(), 0, 100);
    if (settings.value(kVoxOn, false).toBool()) {
        setVox(true);
    }
    if (settings.value(kMicNr, false).toBool()) {
        applyMicNr(true);
    }
}

// Hand the saved transmit settings back to the rig after connecting.
// Whatever it rejects is only logged: locked transmitting (--no-tx) should not delete anything.
void Transmit::restoreTx() {
    std::lock_guard lock(clientMutex_);
    if (client_ == nullptr || !available_) {
        return;
    }
    QSettings settings;
    settings.beginGroup(kTxGroup);
    // On the first start (nothing saved yet) the defaults for transmitting.
    // After that, whatever the user sets applies.
    if (settings.childKeys().isEmpty()) {
        const std::pair<const char*, QVariant> firstRun[] = {
            {"compressor", true},
            {"comp_level", 6},
            {"tx_clip", 6},
            {"tx_clip_envelope", true},
            {"tbw", QStringLiteral("wide")},
            {"tx_presence", 6.0},
            {"tx_highpass", QStringLiteral("150")},
        };
        for (const auto& [key, value] : firstRun) {
            settings.setValue(QLatin1String(key), value);
        }
    }
    const QStringList keys = settings.childKeys();
    for (const QString& key : keys) {
        if (!rememberTx(key)) {
            continue;
        }
        try {
            client_->call("set_tx", {Value::string(key.toStdString()), fromStored(settings.value(key))});
        } catch (const std::exception& error) {
            log::info(kLog, "Gemerkte Sendeeinstellung " + key.toStdString() + " abgelehnt: " + error.what());
        }
    }
}

Transmit::~Transmit() {
    detach();
}

void Transmit::setCwIdSource(const QString& callsign, int wpm) {
    if (callsign == cwIdText_ && wpm == cwIdWpm_) {
        return;
    }
    cwIdText_ = callsign;
    cwIdWpm_ = wpm;
    sendCwIdSource();
    refreshSettings();
}

void Transmit::sendCwIdSource() {
    std::lock_guard lock(clientMutex_);
    if (client_ == nullptr || !available_) {
        return;
    }
    try {
        client_->call("set_tx", {Value::string("cw_id_text"), Value::string(cwIdText_.toStdString())});
        client_->call("set_tx", {Value::string("cw_id_wpm"), Value::integer(cwIdWpm_)});
    } catch (const std::exception& error) {
        // An older service without the CW ID: nothing to send.
        log::info(kLog, std::string("CW-ID: ") + error.what());
    }
}

void Transmit::setAllowed(bool allowed, bool receiver) {
    {
        std::lock_guard lock(clientMutex_);
        if (client_ != nullptr || (allowed == allowed_ && receiver == receiver_)) {
            return;
        }
        allowed_ = allowed;
        receiver_ = receiver;
        micMissing_.clear(); // of the radio before
    }
    Q_EMIT allowedChanged();
}

namespace {
// A rig on a plain receiver (RTL-SDR) refuses every key. One that does not say counts as yes.
bool mayTransmit(RigClient& client) {
    try {
        const Value answer = client.get("allow_tx");
        return answer.kind() != Value::Kind::Bool || answer.asBool();
    } catch (const std::exception&) {
        return true;
    }
}
} // namespace

void Transmit::attach(RigClient* client, AudioOut* speaker) {
    {
        std::lock_guard lock(clientMutex_);
        client_ = client;
    }
    speaker_ = speaker;
    available_ = allowed_ && client != nullptr && client->has("set_tx") && mayTransmit(*client);
    Q_EMIT availableChanged();
    restoreTx();
    sendCwIdSource();
    refreshSettings();
    if (!noAudio_ && !receiver_ && !mic_) {
        startMic();
    }
}

void Transmit::startMic() {
    mic_ = std::make_unique<AudioIn>([this](const std::vector<std::int16_t>& chunk) { onChunk(chunk); }, nullAudio_,
                                     micWanted_);
    micMissing_.clear();
    try {
        mic_->start();
    } catch (const std::exception& error) {
        log::warning(kLog, error.what());
        setNote(QString::fromStdString(error.what()));
        if (mic_->missing()) {
            micMissing_ = QString::fromStdString(micWanted_);
        }
        mic_.reset();
    }
    Q_EMIT micChanged();
}

// Also when no microphone is open: after the chosen one vanished, mic_ is gone, and
// choosing another in the Audio area must open it and lift the lock (17 Dec 2026:
// Jabra unplugged, Sound Blaster chosen, the lock stayed).
void Transmit::setMicDeviceName(const std::string& name) {
    micWanted_ = name;
    reopenMic();
}

void Transmit::micLost() {
    const QString name = micDevice();
    log::warning(kLog, "Mikrofon '" + name.toStdString() + "' ist weg");
    if (!toneActive_ && !streamActive_ && (ptt_ || pttWanted_ || voxKeyed_)) {
        voxKeyed_ = false;
        applyPtt(false, true);
        setNote(QStringLiteral("Mikrofon '%1' abgezogen - PTT freigegeben").arg(name));
    }
}

void Transmit::reopenMic() {
    bool attached = false;
    {
        std::lock_guard lock(clientMutex_);
        attached = client_ != nullptr;
    }
    const bool wasMissing = !micMissing_.isEmpty();
    if (mic_) {
        mic_->stop();
        mic_.reset();
    }
    if (!attached || noAudio_ || receiver_) {
        Q_EMIT micChanged();
        return;
    }
    startMic();
    if (mic_ && wasMissing) {
        log::info(kLog, "Mikrofon '" + mic_->deviceName() + "' offen, Senden wieder frei");
        setNote({}); // the lock note is out of date
    }
}

void Transmit::setAntiVoxLevel(int percent) {
    antiVoxLevel_ = std::clamp(percent, 0, 100);
    {
        std::lock_guard lock(voxMutex_);
        if (voxDsp_) {
            voxDsp_->setIsolation(isolationFor(antiVoxLevel_));
        }
    }
    QSettings().setValue(kAntiVox, antiVoxLevel_.load());
    Q_EMIT voxChanged();
}

void Transmit::setVoxDelayS(double seconds) {
    voxDelay_ = std::clamp(std::round(seconds * 10.0) / 10.0, 0.0, kVoxDelayMaxS);
    {
        std::lock_guard lock(voxMutex_);
        if (voxDsp_) {
            voxDsp_->setHang(voxDelay_);
        }
    }
    QSettings().setValue(kVoxDelay, voxDelay_);
    Q_EMIT voxChanged();
}

void Transmit::detach() {
    stopTone();
    stopStream();
    keyer_->stop();
    if (Recorder* recorder = recorder_.load()) {
        recorder->cancelPlayback();
    }
    if (mic_) {
        mic_->stop(); // first: the microphone thread passes on to the rig
        mic_.reset();
    }
    {
        std::lock_guard lock(clientMutex_);
        client_ = nullptr;
    }
    speaker_ = nullptr;
    pttWanted_ = false;
    voxKeyed_ = false;
    if (ptt_) {
        ptt_ = false;
        Q_EMIT pttChanged();
    }
    if (rigKeyed_) {
        rigKeyed_ = false; // without the rig nothing is on the air
        Q_EMIT onAirChanged();
    }
    setPttTail({});
    if (available_) {
        available_ = false;
        Q_EMIT availableChanged();
    }
}

QString Transmit::micDevice() const {
    return mic_ ? QString::fromStdString(mic_->deviceName()) : QString();
}

void Transmit::setMicMuted(bool on) {
    micMuted_ = on;
    Q_EMIT micChanged();
}

void Transmit::setMicBoost(bool on) {
    micBoost_ = on;
    QSettings().setValue(kMicBoost, on);
    Q_EMIT micChanged();
}

void Transmit::setMicMonitor(bool on) {
    micMonitor_ = on;
    Q_EMIT micChanged();
}

void Transmit::setMicNr(bool on) {
    applyMicNr(on);
    QSettings().setValue(kMicNr, micNr_); // what really applies: with a damaged model it stays off
}

// In the main thread: reading the model takes a moment, which should not happen in the microphone thread. It is always
// switched on fresh, without the earlier history.
void Transmit::applyMicNr(bool on) {
    std::unique_ptr<dsp::mic_nr::MicDenoiser> next;
    QString note;
    if (on) {
        try {
            const std::vector<char>& model = micNrModel();
            if (model.empty()) {
                throw std::runtime_error("Das Modell fuer Mic NR fehlt im Programm");
            }
            next = std::make_unique<dsp::mic_nr::MicDenoiser>(model);
        } catch (const std::exception& error) {
            note = QString::fromStdString(error.what());
            log::warning(kLog, std::string("Mic NR geht nicht: ") + error.what());
        }
    }
    {
        std::lock_guard lock(nrMutex_);
        nr_.swap(next);
    }
    micNr_ = on && note.isEmpty();
    micNrNote_ = note;
    Q_EMIT micChanged();
}

void Transmit::setEqOn(bool on) {
    eqOn_ = on;
    rebuildEq();
}

void Transmit::setEqLowCut(int hz) {
    eqCurve_.lowCut = hz;
    rebuildEq();
}

void Transmit::setEqGain(int band, double db) {
    if (band < 0 || band >= int(eqCurve_.gains.size())) {
        return;
    }
    eqCurve_.gains[std::size_t(band)] = db;
    rebuildEq();
}

QStringList Transmit::eqPresets() const {
    QSettings settings;
    settings.beginGroup(kEqPresets);
    QStringList names = settings.childGroups();
    names.removeIf([](const QString& n) { return isFlatPreset(n); }); // from older versions
    names.sort(Qt::CaseInsensitive);
    names.prepend(kFlatPreset); // built in, always first
    return names;
}

bool Transmit::saveEqPreset(const QString& name) {
    const QString key = presetKey(name);
    if (key.isEmpty() || isFlatPreset(key)) {
        return false; // "Flat" is fixed and cannot be overwritten
    }
    QSettings settings;
    settings.beginGroup(kEqPresets + QLatin1Char('/') + key);
    settings.setValue(QStringLiteral("low_cut"), eqCurve_.lowCut);
    settings.setValue(QStringLiteral("gains"), eqGains());
    settings.endGroup();
    Q_EMIT eqPresetsChanged();
    setEqPreset(key); // the curve is now this preset
    return true;
}

std::optional<dsp::MicEqCurve> Transmit::presetCurve(const QString& name) const {
    const QString key = presetKey(name);
    if (key.isEmpty()) {
        return std::nullopt;
    }
    if (isFlatPreset(key)) {
        return dsp::MicEqCurve{}.normalised();
    }
    QSettings settings;
    settings.beginGroup(kEqPresets + QLatin1Char('/') + key);
    const QVariantList gains = settings.value(QStringLiteral("gains")).toList();
    dsp::MicEqCurve curve;
    if (gains.size() != qsizetype(curve.gains.size())) {
        return std::nullopt;
    }
    curve.lowCut = settings.value(QStringLiteral("low_cut"), dsp::kMicEqLowCutMin).toInt();
    for (std::size_t i = 0; i < curve.gains.size(); ++i) {
        curve.gains[i] = gains[qsizetype(i)].toDouble();
    }
    return curve.normalised();
}

void Transmit::setEqPreset(const QString& name) {
    eqPreset_ = name;
    presetCurve_ = eqCurve_;
    QSettings().setValue(kEqPreset, name);
    Q_EMIT eqChanged();
}

bool Transmit::loadEqPreset(const QString& name) {
    const QString key = presetKey(name);
    if (isFlatPreset(key)) {
        eqFlat();
        return true;
    }
    QSettings settings;
    settings.beginGroup(kEqPresets + QLatin1Char('/') + key);
    const QVariantList gains = settings.value(QStringLiteral("gains")).toList();
    if (key.isEmpty() || gains.size() != qsizetype(eqCurve_.gains.size())) {
        return false; // unknown or from a version with different bands
    }
    eqCurve_.lowCut = settings.value(QStringLiteral("low_cut"), dsp::kMicEqLowCutMin).toInt();
    for (std::size_t i = 0; i < eqCurve_.gains.size(); ++i) {
        eqCurve_.gains[i] = gains[qsizetype(i)].toDouble();
    }
    settings.endGroup();
    rebuildEq();
    setEqPreset(key);
    return true;
}

void Transmit::deleteEqPreset(const QString& name) {
    const QString key = presetKey(name);
    if (key.isEmpty() || isFlatPreset(key)) {
        return;
    }
    QSettings settings;
    settings.beginGroup(kEqPresets);
    settings.remove(key);
    settings.endGroup();
    Q_EMIT eqPresetsChanged();
    if (eqPreset_ == key) {
        setEqPreset({}); // the curve stays, only the preset no longer exists
    }
}

void Transmit::eqFlat() {
    eqCurve_ = dsp::MicEqCurve{};
    rebuildEq();
    setEqPreset(kFlatPreset);
}

QVariantList Transmit::eqGains() const {
    QVariantList out;
    for (double g : eqCurve_.gains) {
        out << g;
    }
    return out;
}

QVariantList Transmit::eqBands() const {
    QVariantList out;
    for (int hz : dsp::kMicEqBands) {
        out << hz;
    }
    return out;
}

void Transmit::rebuildEq() {
    eqCurve_ = eqCurve_.normalised();
    auto next = std::make_unique<dsp::MicEqualizer>(eqCurve_, double(AudioIn::kRateHz));
    {
        std::lock_guard lock(eqMutex_);
        eq_ = eqOn_ && next->active() ? std::move(next) : nullptr;
        probeEq_ = eq_ ? std::make_unique<dsp::MicEqualizer>(*eq_) : nullptr;
    }
    QSettings settings;
    settings.setValue(kEqOn, eqOn_);
    settings.setValue(kEqLowCut, eqCurve_.lowCut);
    settings.setValue(kEqGains, eqGains());
    // Changed by hand: then no preset applies any more (EQ on/off leaves it in place).
    if (!eqPreset_.isEmpty() && !sameCurve(eqCurve_, presetCurve_)) {
        eqPreset_.clear();
        settings.setValue(kEqPreset, QString());
    }
    Q_EMIT eqChanged();
}

void Transmit::setMicGainDb(double db) {
    micGainDb_ = std::clamp(db, -20.0, 30.0);
    QSettings().setValue(kMicGain, micGainDb_.load());
    Q_EMIT micChanged();
}

void Transmit::setVox(bool on) {
    {
        std::lock_guard lock(voxMutex_);
        if (!on) {
            voxDsp_.reset();
        } else if (!voxDsp_) {
            voxDsp_ = std::make_unique<dsp::Vox>(double(AudioIn::kRateHz), voxThreshold_, voxDelay_, 0.3,
                                                 isolationFor(antiVoxLevel_));
            // The other station arrives later at the microphone than at the speaker tap:
            // hold the peak for 0.5 s, then back at 20 dB/s (otherwise the VOX keyed
            // on the other station when using a headset).
            voxDsp_->setMonitorHold(kAntiVoxHoldS, kAntiVoxReleaseDbPerS);
        }
    }
    voxOn_ = on;
    QSettings().setValue(kVoxOn, on);
    if (!on && voxKeyed_) {
        voxKeyed_ = false;
        applyPtt(false, false);
    }
    Q_EMIT voxChanged();
}

void Transmit::setVoxThresholdDbfs(double db) {
    voxThreshold_ = std::clamp(db, -80.0, 0.0);
    {
        std::lock_guard lock(voxMutex_);
        if (voxDsp_) {
            voxDsp_->setThreshold(voxThreshold_); // during operation, without dropping the PTT
        }
    }
    QSettings().setValue(kVoxThreshold, voxThreshold_);
    Q_EMIT voxChanged();
}

QVariantMap Transmit::keyer() const {
    const VoiceKeyer::State s = keyer_->state();
    QVariantList slots;
    for (const VoiceKeyer::SlotInfo& info : s.slots) {
        QVariantMap m;
        m.insert(QStringLiteral("slot"), info.slot);
        m.insert(QStringLiteral("filled"), info.filled);
        m.insert(QStringLiteral("seconds"), info.seconds);
        slots.append(m);
    }
    QVariantMap out;
    out.insert(QStringLiteral("slots"), slots);
    out.insert(QStringLiteral("recording"), s.recording);
    out.insert(QStringLiteral("playing"), s.playing);
    out.insert(QStringLiteral("phase"), QString::fromStdString(s.phase));
    out.insert(QStringLiteral("pause_left_s"), s.pauseLeftS);
    out.insert(QStringLiteral("repeat"), s.repeat);
    out.insert(QStringLiteral("pause_s"), s.pauseS);
    out.insert(QStringLiteral("note"), QString::fromStdString(s.note));
    return out;
}

void Transmit::setNote(const QString& text) {
    if (note_ != text) {
        note_ = text;
        Q_EMIT noteChanged();
    }
}

// Keying - always from the event loop. `fromUser`: own keying aborts the
// voice keyer, as in LogRunner.
void Transmit::applyPtt(bool on, bool fromUser, bool withRoger) {
    if (fromUser) {
        stopTone();
        stopStream();
    }
    if (fromUser && keyer_->active()) {
        keyer_->stop();
        Q_EMIT keyerChanged();
    }
    if (Recorder* recorder = recorder_.load(); fromUser && recorder != nullptr && recorder->playing()) {
        recorder->cancelPlayback();
    }
    std::lock_guard lock(clientMutex_);
    if (client_ == nullptr) {
        return;
    }
    try {
        // On release with roger: the rig appends the roger beep if it is
        // configured (otherwise it was always dropped).
        // No roger beep with VOX: every pause in speech would otherwise beep.
        const bool roger = !voxOn_ && withRoger;
        client_->call("set_ptt", on ? std::vector<Value>{Value::boolean(true)}
                                    : std::vector<Value>{Value::boolean(false), Value::boolean(roger)});
        pttWanted_ = on;
        // The tail runs only if a peep is set; the rig keeps the keying, so
        // the next poll that sees receive ends it (also when the mode has no peep).
        const QString peep = settings_.value(QStringLiteral("roger_peep")).toString();
        const bool tail = !on && ptt_ && roger && !peep.isEmpty() && peep != QLatin1String("off");
        setPttTail(tail ? (peep == QLatin1String("cw_id") ? QStringLiteral("cw_id") : QStringLiteral("roger"))
                        : QString());
        if (ptt_ != on) {
            ptt_ = on;
            Q_EMIT pttChanged();
        }
        setNote({});
    } catch (const std::exception& error) {
        pttWanted_ = false;
        setPttTail({});
        if (ptt_) {
            ptt_ = false;
            Q_EMIT pttChanged();
        }
        setNote(QString::fromStdString(error.what()));
    }
}

void Transmit::setPttTail(const QString& tail) {
    if (pttTail_ != tail) {
        pttTail_ = tail;
        Q_EMIT pttTailChanged();
    }
}

QString Transmit::lockedReason() const {
    return receiver_ ? QStringLiteral("Senden gesperrt: Das Radio ist ein Empfänger.")
                     : QStringLiteral("Senden ist gesperrt - StyXmtr mit --allow-tx starten.");
}

void Transmit::setPtt(bool on) {
    if (!available_ && on) {
        setNote(lockedReason());
        return;
    }
    // No keying without an open microphone: nothing would go out, and the person
    // speaking would not notice.
    if (on && !noAudio_ && !mic_) {
        setNote(micMissing_.isEmpty()
                    ? QStringLiteral("Kein Mikrofon offen - Senden gesperrt")
                    : QStringLiteral("Mikrofon '%1' nicht gefunden - Senden gesperrt").arg(micMissing_));
        return;
    }
    // The same without a cable; TCI, HamDRM and ALT modem bring their own audio and key past here.
    if (on && micWanted_ == kNoAudioDevice) {
        setNote(QStringLiteral("Kein Kabel gewählt (Einstellungen > Audio) - Senden gesperrt"));
        return;
    }
    applyPtt(on, true);
}

std::string Transmit::cwKey(bool down, std::int64_t ageUs) {
    if (!available_ && down) {
        return lockedReason().toStdString();
    }
    std::lock_guard lock(clientMutex_);
    if (client_ == nullptr) {
        return "Das Rig ist nicht offen.";
    }
    try {
        // On the network: transmit time for the remote end's clock and the network buffer.
        Value kw = Value::map();
        kw.set("sent_us", Value::integer(std::chrono::duration_cast<std::chrono::microseconds>(
                                             std::chrono::steady_clock::now().time_since_epoch())
                                             .count()));
        kw.set("buffer_us", Value::integer(std::int64_t(cwNetBufferMs_.load()) * 1000));
        client_->post("cw_key", {Value::boolean(down), Value::number(double(std::max<std::int64_t>(0, ageUs)))}, kw);
    } catch (const std::exception& error) {
        return error.what();
    }
    return {};
}

void Transmit::toggleTune() {
    const bool running = settings_.value(QStringLiteral("tx_tune")).toBool();
    setTx(QStringLiteral("tx_tune"), !running);
}

void Transmit::toggleTuneSignal(const QString& signal) {
    const bool running = settings_.value(QStringLiteral("tx_tune")).toBool();
    const bool same = settings_.value(QStringLiteral("tx_tune_signal")).toString() == signal;
    if (running && same) {
        setTx(QStringLiteral("tx_tune"), false);
        return;
    }
    if (!same) {
        setTx(QStringLiteral("tx_tune_signal"), signal);
    }
    if (!running) {
        setTx(QStringLiteral("tx_tune"), true);
    }
}

void Transmit::setTx(const QString& key, const QVariant& value) {
    if (!available_) {
        setNote(lockedReason());
        return;
    }
    {
        std::lock_guard lock(clientMutex_);
        if (client_ == nullptr) {
            return;
        }
        try {
            client_->call("set_tx", {Value::string(key.toStdString()), fromVariant(value)});
            if (rememberTx(key)) {
                QSettings().setValue(kTxGroup + QLatin1Char('/') + key, value);
            }
            setNote({});
        } catch (const std::exception& error) {
            setNote(QString::fromStdString(error.what()));
        }
    }
    refreshSettings();
    if (key == QLatin1String("antenna") && settings_.contains(QStringLiteral("antennas"))) {
        QSettings().setValue(QStringLiteral("station/tx_antenna"),
                             settings_.value(QStringLiteral("antennas")).toString());
    }
}

void Transmit::switchAudioSet(int from, int to) {
    if (from == to) {
        return;
    }
    QSettings settings;
    const QString fromGroup = audioSetGroup(from);
    const QString toGroup = audioSetGroup(to);
    QStringList keys;
    for (const QString& key : kAudioLocalKeys) {
        keys << key;
    }
    for (const char* key : kAudioTxKeys) {
        keys << kTxGroup + QLatin1Char('/') + QLatin1String(key);
    }
    for (const QString& key : keys) { // store with the old set
        if (settings.contains(key)) {
            settings.setValue(fromGroup + key, settings.value(key));
        } else {
            settings.remove(fromGroup + key);
        }
    }
    settings.setValue(fromGroup + QStringLiteral("stored"), true);
    if (!settings.value(toGroup + QStringLiteral("stored")).toBool()) {
        log::info(kLog, "AF-Set " + std::to_string(to) + " zum ersten Mal: beginnt mit den Werten von Set " +
                            std::to_string(from));
        return;
    }
    for (const QString& key : keys) { // fetch those of the new one
        if (settings.contains(toGroup + key)) {
            settings.setValue(key, settings.value(toGroup + key));
        } else {
            settings.remove(key);
        }
    }
    settings.sync();
    // Microphone, equalizer and VOX as at startup.
    setMicBoost(settings.value(kMicBoost, false).toBool());
    if (settings.value(kMicNr, false).toBool() != micNr_) {
        applyMicNr(!micNr_);
    }
    setMicGainDb(settings.value(kMicGain, 0.0).toDouble());
    const QString preset = settings.value(kEqPreset).toString();
    eqOn_ = settings.value(kEqOn, false).toBool();
    dsp::MicEqCurve curve;
    curve.lowCut = settings.value(kEqLowCut, dsp::kMicEqLowCutMin).toInt();
    const QVariantList gains = settings.value(kEqGains).toList();
    if (gains.size() == qsizetype(curve.gains.size())) {
        for (std::size_t i = 0; i < curve.gains.size(); ++i) {
            curve.gains[i] = gains[qsizetype(i)].toDouble();
        }
    }
    eqCurve_ = curve.normalised();
    eqPreset_.clear();
    presetCurve_ = eqCurve_;
    if (const auto stored = presetCurve(preset); !preset.isEmpty() && stored && sameCurve(*stored, eqCurve_)) {
        eqPreset_ = isFlatPreset(preset) ? kFlatPreset : presetKey(preset);
    }
    rebuildEq();
    QSettings().setValue(kEqPreset, eqPreset_);
    setVoxThresholdDbfs(settings.value(kVoxThreshold, -35.0).toDouble());
    setVoxDelayS(settings.value(kVoxDelay, dsp::kVoxDefaultHangS).toDouble());
    setAntiVoxLevel(settings.value(kAntiVox, 10).toInt());
    setVox(settings.value(kVoxOn, false).toBool());
    // RX mute and roger beep to the rig; without a connection they apply on connecting (restoreTx).
    {
        std::lock_guard lock(clientMutex_);
        if (client_ != nullptr && available_) {
            for (const char* key : kAudioTxKeys) {
                const QString stored = kTxGroup + QLatin1Char('/') + QLatin1String(key);
                if (!settings.contains(stored)) {
                    continue;
                }
                try {
                    client_->call("set_tx", {Value::string(key), fromStored(settings.value(stored))});
                } catch (const std::exception& error) {
                    log::info(kLog, std::string("AF-Set: ") + key + " abgelehnt: " + error.what());
                }
            }
        }
    }
    refreshSettings();
    log::info(kLog, "AF-Set " + std::to_string(to) + " geladen");
}

void Transmit::refreshSettings() {
    std::lock_guard lock(clientMutex_);
    if (client_ == nullptr || !client_->has("tx_settings")) {
        return;
    }
    try {
        settings_ = toVariant(client_->call("tx_settings")).toMap();
        Q_EMIT settingsChanged();
    } catch (const std::exception&) {
    }
}

void Transmit::poll(int count) {
    micLevel_ = micLevelRaw_.load();
    bool toneDropped = false;
    bool streamDropped = false;
    if (available_) {
        std::lock_guard lock(clientMutex_);
        if (client_ != nullptr) {
            try {
                meter_ = toVariant(client_->call("tx_meter")).toMap();
                const bool keyed = client_->call("read_state").get("tx").asBool();
                if (keyed != rigKeyed_) {
                    rigKeyed_ = keyed;
                    Q_EMIT onAirChanged();
                }
                toneDropped = toneActive_ && toneKeyed_ && !keyed; // the PTT timer, or a refusal
                streamDropped = streamActive_ && streamKeyed_ && !keyed;
                if (ptt_ && !keyed && !pttWanted_) {
                    ptt_ = false;
                    Q_EMIT pttChanged();
                }
                if (!keyed) {
                    setPttTail({});
                }
            } catch (const std::exception&) {
            }
        }
        if (count % 5 == 0) {
            // The tuning aid counts down and drops by itself after 90 s.
            try {
                if (client_ != nullptr) {
                    settings_ = toVariant(client_->call("tx_settings")).toMap();
                    Q_EMIT settingsChanged();
                }
            } catch (const std::exception&) {
            }
        }
    }
    if (toneDropped) {
        stopTone();
    }
    if (streamDropped) {
        stopStream();
    }
    Q_EMIT meterChanged();
    Q_EMIT keyerChanged();
}

void Transmit::keyerRecord(int slot) {
    const std::string why = keyer_->record(slot);
    setNote(QString::fromStdString(why));
    Q_EMIT keyerChanged();
}

void Transmit::keyerPlay(int slot) {
    if (!available_) {
        setNote(lockedReason());
        return;
    }
    if (Recorder* recorder = recorder_.load(); recorder != nullptr && recorder->playing()) {
        setNote(QStringLiteral("Erst die Wiedergabe von Recording beenden"));
        return;
    }
    const bool wasActive = keyer_->active();
    const std::string why = keyer_->play(slot);
    if (wasActive && !keyer_->active()) {
        applyPtt(false, false); // aborted
    }
    setNote(QString::fromStdString(why));
    Q_EMIT keyerChanged();
}

void Transmit::keyerOptions(bool repeat, double pauseS) {
    keyer_->setOptions(repeat, pauseS);
    Q_EMIT keyerChanged();
}

// USB-D/LSB-D in the microphone thread: only the level for the display and the
// fixed level of the data path, otherwise the input goes out as the data program
// delivers it. Keying is via PTT, ^ or rigctld, not via the VOX.
void Transmit::onDataChunk(const std::vector<std::int16_t>& raw) {
    if (voxKeyed_.exchange(false)) {
        QMetaObject::invokeMethod(this, [this] { applyPtt(false, false); }, Qt::QueuedConnection);
    }
    const double gain = dataGain_.load();
    std::vector<std::int16_t> chunk(raw);
    if (gain != 1.0) {
        for (std::int16_t& sample : chunk) {
            sample = std::int16_t(std::clamp(std::lround(double(sample) * gain), -32768L, 32767L));
        }
    }
    double sum = 0.0;
    for (const std::int16_t sample : chunk) {
        const double v = double(sample) / 32768.0;
        sum += v * v;
    }
    const double rms = std::sqrt(sum / double(std::max<std::size_t>(1, chunk.size())));
    micLevelRaw_ = 20.0 * std::log10(std::max(rms, 1e-6));
    if (AudioOut* speaker = speaker_.load()) {
        std::vector<std::int16_t> played(chunk.size(), 0); // let the tap run along (anti-VOX)
        speaker->takeMonitor(played.data(), played.size());
    }
    if (!pttWanted_) {
        return;
    }
    writePcm(chunk);
}

// 16 bit little endian to the rig; false if there is none any more.
bool Transmit::writePcm(const std::vector<std::int16_t>& chunk, int rateHz) {
    std::string pcm(chunk.size() * 2, '\0');
    for (std::size_t i = 0; i < chunk.size(); ++i) {
        const auto v = static_cast<std::uint16_t>(chunk[i]);
        pcm[2 * i] = char(v & 0xFF);
        pcm[2 * i + 1] = char((v >> 8) & 0xFF);
    }
    std::lock_guard lock(clientMutex_);
    if (client_ != nullptr && allowed_) {
        try {
            client_->writeTx(pcm, rateHz);
        } catch (const std::exception&) {
        }
    }
    return client_ != nullptr;
}

// -- Audio from the network -----------------------------------------------------

bool Transmit::startStream() {
    if (!available_) {
        setNote(lockedReason());
        return false;
    }
    Recorder* recorder = recorder_.load();
    if (streamActive_ || toneActive_ || onAir() || keyer_->active() || (recorder != nullptr && recorder->playing())) {
        return false;
    }
    streamKeyed_ = false;
    streamActive_ = true; // before the PTT: the input must not get a word in
    applyPtt(true, false);
    if (!pttWanted_) {
        streamActive_ = false;
        return false;
    }
    return true;
}

void Transmit::stopStream() {
    if (!streamActive_) {
        return;
    }
    applyPtt(false, false, false);
    streamActive_ = false;
    micLevelRaw_ = -120.0;
    Q_EMIT streamEnded();
}

void Transmit::streamAudio(const std::vector<std::int16_t>& chunk, int rateHz) {
    if (!streamActive_ || chunk.empty()) {
        return;
    }
    double sum = 0.0;
    for (const std::int16_t sample : chunk) {
        sum += double(sample) * double(sample) / (32768.0 * 32768.0);
    }
    micLevelRaw_ = 10.0 * std::log10(std::max(sum / double(chunk.size()), 1e-12));
    writePcm(chunk, rateHz);
}

bool Transmit::streamOnAir() {
    if (!streamActive_ || streamKeyed_) {
        return streamActive_;
    }
    try {
        const std::lock_guard lock(clientMutex_);
        streamKeyed_ = client_ != nullptr && client_->call("read_state").get("tx").asBool();
    } catch (const std::exception&) {
        // not yet, the caller has a time limit
    }
    return streamKeyed_;
}

double Transmit::streamPendingS() {
    try {
        const std::lock_guard lock(clientMutex_);
        if (client_ == nullptr || dynamic_cast<LocalRig*>(client_) == nullptr || !client_->has("tx_audio_pending")) {
            return -1.0;
        }
        return client_->get("tx_audio_pending").asDouble() / 48'000.0;
    } catch (const std::exception&) {
        return -1.0;
    }
}

// -- A finished signal ----------------------------------------------------------

void Transmit::setDataMode(bool on) {
    if (!on) {
        stopTone();
    }
    dataMode_ = on;
}

bool Transmit::playTone(std::vector<std::int16_t> pcm) {
    if (!available_ || !dataMode_ || pcm.empty() || toneActive_ || streamActive_ || onAir()) {
        return false;
    }
    toneSeconds_ = 0.0;
    toneKeyed_ = false;
    toneActive_ = true; // before the PTT: the input must not get a word in
    applyPtt(true, false);
    if (!pttWanted_) {
        toneActive_ = false;
        return false;
    }
    tone_ = std::move(pcm);
    toneStop_ = false;
    toneThread_ = std::thread(&Transmit::toneLoop, this, ++toneRun_);
    return true;
}

void Transmit::stopTone() {
    if (toneActive_) {
        toneFinished(toneRun_, false);
    }
}

void Transmit::toneFinished(std::uint64_t run, bool complete) {
    if (run != toneRun_ || !toneActive_) {
        return;
    }
    {
        const std::lock_guard lock(toneMutex_);
        toneStop_ = true;
    }
    toneWake_.notify_all();
    if (toneThread_.joinable()) {
        toneThread_.join();
    }
    applyPtt(false, false, false);
    toneActive_ = false;
    micLevelRaw_ = -120.0;
    Q_EMIT toneEnded(complete);
}

void Transmit::toneLoop(std::uint64_t run) {
    threads::nameCurrentThread("plutotrx-tx-tone");
    threads::setPriority(threads::Priority::Stream);
    using Clock = std::chrono::steady_clock;
    using Seconds = std::chrono::duration<double>;
    constexpr Seconds kKeyWithin{5.0};
    constexpr Seconds kAfterKeying{0.15}; // the rig empties its audio once when it keys
    constexpr double kAheadS = 0.3;       // against stalls here and on the network; the rig holds 1 s
    constexpr std::size_t kBlock = AudioIn::kRateHz / 50;
    // False: broken off, whoever did it also joins this thread.
    const auto waitUntil = [this](Clock::time_point when) {
        std::unique_lock lock(toneMutex_);
        return !toneWake_.wait_until(lock, when, [this] { return toneStop_; });
    };
    const auto after = [](Clock::time_point from, Seconds span) {
        return from + std::chrono::duration_cast<Clock::duration>(span);
    };
    const auto finish = [this, run](bool complete) {
        QMetaObject::invokeMethod(this, [this, run, complete] { toneFinished(run, complete); }, Qt::QueuedConnection);
    };
    const Clock::time_point asked = Clock::now();
    while (!toneKeyed_) {
        if (!waitUntil(after(Clock::now(), Seconds{0.05}))) {
            return;
        }
        try {
            const std::lock_guard lock(clientMutex_);
            toneKeyed_ = client_ != nullptr && client_->call("read_state").get("tx").asBool();
        } catch (const std::exception&) {
            // not yet, the time limit decides
        }
        if (!toneKeyed_ && Clock::now() - asked > kKeyWithin) {
            log::warning(kLog, "Fertiger Ton: das Rig ging nicht auf Sendung");
            finish(false);
            return;
        }
    }
    const Clock::time_point begun = after(Clock::now(), kAfterKeying);
    for (std::size_t at = 0; at < tone_.size(); at += kBlock) {
        const double seconds = double(at) / AudioIn::kRateHz;
        if (!waitUntil(after(begun, Seconds{seconds - kAheadS}))) {
            return;
        }
        std::vector<std::int16_t> chunk(tone_.begin() + std::ptrdiff_t(at),
                                        tone_.begin() + std::ptrdiff_t(std::min(at + kBlock, tone_.size())));
        double sum = 0.0;
        for (const std::int16_t sample : chunk) {
            sum += double(sample) * double(sample) / (32768.0 * 32768.0);
        }
        micLevelRaw_ = 10.0 * std::log10(std::max(sum / double(chunk.size()), 1e-12));
        toneSeconds_ = std::max(0.0, seconds - kAheadS);
        if (!writePcm(chunk)) {
            finish(false);
            return;
        }
    }
    const double length = double(tone_.size()) / AudioIn::kRateHz;
    if (waitUntil(after(begun, Seconds{length + VoiceKeyer::kTailS}))) {
        toneSeconds_ = length;
        finish(true);
    }
}

// In steps of 1 ms like dsp::Vox, so that nothing that would key slips through.
bool Transmit::voxMayKey(dsp::FVec audio, double gain) {
    {
        std::lock_guard lock(eqMutex_);
        if (probeEq_) {
            probeEq_->process(audio);
        }
    }
    double threshold = 0.0;
    {
        std::lock_guard lock(voxMutex_);
        if (!voxDsp_) {
            return false;
        }
        threshold = voxDsp_->state().thresholdDbfs;
    }
    constexpr std::size_t block = AudioIn::kRateHz / 1000;
    const double limit = std::pow(10.0, threshold / 10.0);
    for (std::size_t begin = 0; begin < audio.size(); begin += block) {
        const std::size_t end = std::min(audio.size(), begin + block);
        double sum = 0.0;
        for (std::size_t i = begin; i < end; ++i) {
            const double v = std::clamp(double(audio[i]) * gain, -1.0, 1.0);
            sum += v * v;
        }
        if (sum / double(end - begin) >= limit) {
            return true;
        }
    }
    return false;
}

// In the microphone thread: level, voice keyer, VOX, passing on.
void Transmit::onChunk(const std::vector<std::int16_t>& chunk) {
    if (toneActive_ || streamActive_) {
        // A finished signal or the audio of a network client is on the air, the input stays out.
        if (AudioOut* speaker = speaker_.load()) {
            std::vector<std::int16_t> played(chunk.size(), 0); // let the tap run along (anti-VOX)
            speaker->takeMonitor(played.data(), played.size());
        }
        return;
    }
    if (dataMode_) {
        onDataChunk(chunk);
        return;
    }
    VoiceKeyer::Ptt keyerPtt = VoiceKeyer::Ptt::Keep;
    std::optional<std::vector<std::int16_t>> replaced = keyer_->step(chunk, keyerPtt);
    // Recording transmits a file along the same path, never at the same time
    // as the voice keyer.
    bool fromFile = false;
    if (Recorder* recorder = recorder_.load(); !replaced && keyerPtt == VoiceKeyer::Ptt::Keep && recorder != nullptr) {
        replaced = recorder->step(chunk.size(), keyerPtt);
        fromFile = replaced.has_value();
    }
    const std::vector<std::int16_t>& source = replaced ? *replaced : chunk;
    // Like LogRunner's console: +20 dB, equalizer, then the gain. The voice
    // keyer records the raw microphone and runs through the same chain on
    // playback - so the announcement sounds like the live voice, even if the
    // equalizer is set differently later.
    // A file is already at full level (raised to -1 dBFS): without the +20 dB
    // and the microphone gain, otherwise it would be overdriven.
    const double boost = micBoost_ && !fromFile ? 10.0 : 1.0;
    const double gain = fromFile ? 1.0 : std::pow(10.0, micGainDb_.load() / 20.0);
    dsp::FVec audio(source.size());
    for (std::size_t i = 0; i < source.size(); ++i) {
        audio[i] = float(std::clamp(double(source[i]) / 32768.0 * boost, -1.0, 1.0));
    }
    // Mic NR before the equalizer and before level and VOX: whatever the neural network
    // recognises as noise then no longer keys the VOX. A file from Recording is
    // already finished and stays as it is.
    // The network only runs while someone hears the result. The level meter then
    // shows the unfiltered microphone. With VOX it waits until the unfiltered
    // microphone reaches the threshold: the network only makes noise quieter, so
    // below it nothing could key anyway.
    if (!fromFile) {
        const bool vox = voxOn_ && !replaced;
        std::lock_guard lock(nrMutex_);
        if (nr_ && vox && voxMayKey(audio, micMuted_ ? 0.0 : gain)) {
            nrHoldLeft_ = kNrHoldSamples;
        } else {
            nrHoldLeft_ -= std::min(nrHoldLeft_, audio.size());
        }
        const bool needed = pttWanted_ || micMonitor_ || replaced || (vox && (voxKeyed_ || nrHoldLeft_ > 0));
        if (nr_ && !needed && vox) {
            nr_->skipDelayed(audio); // passes through the lookahead of the VOX and may go out
        } else if (nr_ && !needed) {
            nr_->skip(audio);
        } else if (nr_) {
            try {
                nr_->process(audio);
            } catch (const std::exception&) {
                std::fill(audio.begin(), audio.end(), 0.0f); // error in the neural network: better silence than noise
            }
        }
    }
    {
        std::lock_guard lock(eqMutex_);
        if (eq_) {
            eq_->process(audio);
        }
    }
    // Mic Mute: silence instead of audio, before level and VOX - then nothing keys either.
    const double mute = micMuted_ ? 0.0 : 1.0;
    double sum = 0.0;
    for (float& sample : audio) {
        const double v = std::clamp(double(sample) * gain * mute, -1.0, 1.0);
        sample = float(v);
        sum += v * v;
    }
    const double rms = std::sqrt(sum / double(std::max<std::size_t>(1, source.size())));
    micLevelRaw_ = 20.0 * std::log10(std::max(rms, 1e-6));
    // Monitor: what would go out, before the VOX (which only delays), at 48 kHz to
    // the speaker - also without PTT, that is what it is for.
    if (micMonitor_) {
        if (AudioOut* speaker = speaker_.load()) {
            dsp::CVec block(audio.size());
            for (std::size_t i = 0; i < audio.size(); ++i) {
                block[i] = dsp::cf(audio[i], 0.0f);
            }
            const dsp::CVec up = (*monitorUp_)(block);
            std::vector<std::int16_t> pcm(up.size());
            for (std::size_t i = 0; i < up.size(); ++i) {
                pcm[i] = static_cast<std::int16_t>(
                    std::clamp(std::lround(double(up[i].real()) * 32767.0), -32768L, 32767L));
            }
            speaker->pushMicMonitor(pcm.data(), pcm.size());
        }
    }
    if (keyerPtt != VoiceKeyer::Ptt::Keep) {
        const bool on = keyerPtt == VoiceKeyer::Ptt::On;
        QMetaObject::invokeMethod(this, [this, on] { applyPtt(on, false); }, Qt::QueuedConnection);
    }
    // What the speaker played in the same cycle - for the anti-VOX. It is always
    // fetched, so that the tap does not run ahead.
    dsp::FVec monitor;
    if (AudioOut* speaker = speaker_.load()) {
        std::vector<std::int16_t> played(audio.size(), 0);
        speaker->takeMonitor(played.data(), played.size());
        monitor.resize(played.size());
        for (std::size_t i = 0; i < played.size(); ++i) {
            monitor[i] = float(played[i]) / 32768.0f;
        }
    }
    // The VOX does not hear the voice keyer, only the microphone.
    if (voxOn_ && !replaced) {
        std::lock_guard lock(voxMutex_);
        if (voxDsp_) {
            const bool withMonitor = antiVoxLevel_ > 0 && monitor.size() == audio.size();
            auto [delayed, keyed] = voxDsp_->process(audio, withMonitor ? &monitor : nullptr);
            audio = std::move(delayed);
            if (keyed != voxKeyed_) {
                voxKeyed_ = keyed;
                QMetaObject::invokeMethod(this, [this, keyed] { applyPtt(keyed, keyed); }, Qt::QueuedConnection);
            }
        }
    }
    // Recording also captures what goes out: only while transmitting.
    if (Recorder* recorder = recorder_.load(); recorder != nullptr && (pttWanted_ || replaced)) {
        recorder->feedMic(audio);
    }
    if (!pttWanted_ && !voxOn_ && !replaced) {
        return; // only the level; nothing is transmitted
    }
    std::string pcm(audio.size() * 2, '\0');
    for (std::size_t i = 0; i < audio.size(); ++i) {
        const auto v = static_cast<std::int16_t>(std::lround(double(audio[i]) * 32767.0));
        pcm[2 * i] = char(v & 0xFF);
        pcm[2 * i + 1] = char((v >> 8) & 0xFF);
    }
    std::lock_guard lock(clientMutex_);
    if (client_ != nullptr && allowed_) {
        try {
            client_->writeTx(pcm, AudioIn::kRateHz);
        } catch (const std::exception&) {
        }
    }
}

} // namespace styxmtr::app
