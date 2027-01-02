#include "app/radio.h"
#include "app/aux_feed.h"
#include "app/memory_rx_port.h"
#include "app/settings_file.h"
#include "app/rigctld_port.h"
#include "app/web_rig.h"
#include "app/machine_info.h"
#include "dsp/rade.h"
#include "core/bandplan.h"
#include "core/bands.h"
#include "core/config.h"
#include "app/audio_devices.h"
#include "app/mm_page.h"
#include "service/server.h"
#include "core/licensing.h"
#include "core/numtext.h"
#include "core/qo100.h"
#include "device/backend.h"
#include "core/relay_channels.h"
#include "device/hid_relay.h"
#include "device/relay_switch.h"
#include "device/safety.h"
#include "device/serial_lines.h"
#include "device/usb_relay.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QMetaObject>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

#include <algorithm>
#include <array>
#include <chrono>

#include <cmath>
#include <iterator>
#include <limits>
#include <set>
#include <thread>
#include <tuple>

#include "base/log.h"

namespace styxmtr::app {

using wire::Value;

namespace {

const std::string kLog = "plutotrx.app";
constexpr std::size_t kMaxQueued = 16;

// Remembered for the next start.
const QString kFrequencyKey = QStringLiteral("radio/frequency_hz");
const QString kModeKey = QStringLiteral("radio/mode");
const QString kFollowBandplanKey = QStringLiteral("radio/follow_bandplan");
constexpr int kBandplanRestMs = 300;
const QString kAutoRitKey = QStringLiteral("radio/auto_rit");
const QString kBeaconPinKey = QStringLiteral("radio/beacon_pin");
const QString kMemoryRxOutputKey = QStringLiteral("audio/memory_rx_output%1"); // MR number
const QString kMemoryRxTciOnKey = QStringLiteral("tci/memory_rx%1_enabled");
const QString kMemoryRxTciPortKey = QStringLiteral("tci/memory_rx%1_port");
constexpr int kMemoryRxTciPort = 50011; // MR1, the others follow
const QString kRxGroup = QStringLiteral("rx_settings");
const QString kVfoGroup = QStringLiteral("vfo_settings");

// The mode for the next start: RADE and RADE2 become USB.
QString startMode(const QString& mode) {
    return mode == QLatin1String("RADE") || mode == QLatin1String("RADE2") ? QStringLiteral("USB") : mode;
}

bool isRade(const QString& mode) {
    return mode == QLatin1String("RADE") || mode == QLatin1String("RADE2");
}

// AF Mute is a state, not a setting: after the start the audio is open.
// The antenna applies per band and comes via the configuration (rx_antenna);
// replayed as a single value, it would override the band when opening.
bool rememberRx(const QString& key) {
    return key != QLatin1String("af_mute") && key != QLatin1String("antenna") && key != QLatin1String("antennas");
}

// Only the VFO values; vfo_a, vfo_swap and the like are one-shot actions.
bool rememberVfo(const QString& key) {
    static const QStringList kept = {QStringLiteral("split"), QStringLiteral("rit"), QStringLiteral("xit"),
                                     QStringLiteral("rit_offset"), QStringLiteral("xit_offset")};
    return kept.contains(key);
}

QString textOf(const Value& value) {
    return value.kind() == Value::Kind::String ? QString::fromStdString(value.asString()) : QString();
}

double numberOr(const Value& value, double fallback) {
    return value.isNumber() ? value.asDouble() : fallback;
}

} // namespace

QVariant toVariant(const Value& value) {
    switch (value.kind()) {
    case Value::Kind::Null:
        return {};
    case Value::Kind::Bool:
        return value.asBool();
    case Value::Kind::Int:
        return QVariant::fromValue<qlonglong>(value.asInt());
    case Value::Kind::Float:
        return value.asDouble();
    case Value::Kind::String:
        return QString::fromStdString(value.asString());
    case Value::Kind::Bytes:
        return QByteArray::fromStdString(value.asString());
    case Value::Kind::List:
    case Value::Kind::Tuple: {
        QVariantList list;
        for (const Value& item : value.items()) {
            list.append(toVariant(item));
        }
        return list;
    }
    case Value::Kind::Map:
    case Value::Kind::Record: {
        QVariantMap map;
        for (std::size_t i = 0; i < value.keys().size(); ++i) {
            map.insert(QString::fromStdString(value.keys()[i]), toVariant(value.items()[i]));
        }
        return map;
    }
    case Value::Kind::Pairs:
    case Value::Kind::NdArray:
        break;
    }
    return {};
}

Value fromVariant(const QVariant& value) {
    switch (value.typeId()) {
    case QMetaType::Bool:
        return Value::boolean(value.toBool());
    case QMetaType::Int:
    case QMetaType::LongLong:
    case QMetaType::UInt:
    case QMetaType::ULongLong:
        return Value::integer(value.toLongLong());
    case QMetaType::Double:
    case QMetaType::Float: {
        // QML often delivers whole numbers as double - pass them on as integers,
        // as Python would receive them from LogRunner.
        const double number = value.toDouble();
        if (std::isfinite(number) && number == std::trunc(number) && std::abs(number) < 1e15) {
            return Value::integer(static_cast<std::int64_t>(number));
        }
        return Value::number(number);
    }
    case QMetaType::QString:
        return Value::string(value.toString().toStdString());
    default:
        break;
    }
    if (!value.isValid() || value.isNull()) {
        return Value::null();
    }
    return Value::string(value.toString().toStdString());
}

wire::Value fromStored(const QVariant& value) {
    if (value.typeId() == QMetaType::QString) {
        const QString text = value.toString();
        if (text == QLatin1String("true")) {
            return Value::boolean(true);
        }
        if (text == QLatin1String("false")) {
            return Value::boolean(false);
        }
    }
    return fromVariant(value);
}

namespace {
std::vector<core::RelayModule> storedRelays(bool onService = false); // with the other settings of the relays
}

Radio::Radio(Value config, Options options, QObject* parent)
    : QObject(parent), config_(std::move(config)), options_(options), recorder_(std::make_unique<Recorder>()),
      iqRecorder_(std::make_unique<IqRecorder>()), transcriber_(std::make_unique<Transcriber>()),
      cwReader_(std::make_unique<CwReader>()), hamdrm_(std::make_unique<HamDrm>()),
      altModem_(std::make_unique<AltModem>()),
      transmit_(std::make_unique<Transmit>(options.allowTx, options.nullAudio, options.noAudio)),
      snrDb_(std::numeric_limits<double>::quiet_NaN()) {
    applyFirstRunDefaults();
    {
        QSettings settings;
        profiles_.load(settings);
    }
    transmit_->setAllowed(mayTransmit(), receiveOnly());
    relayHub_ = device::RelayHub::create({}, [this](int gpo, const std::string& error) {
        QMetaObject::invokeMethod(
            this,
            [this, gpo, text = QString::fromStdString(error)] {
                setError(QStringLiteral("GPO %1: %2").arg(gpo).arg(text));
                Q_EMIT gpoChanged();
            },
            Qt::QueuedConnection);
    });
    configureLocalRelays(); // the modules at this PC, for the GPO buttons as well
    device::setRelayProvider([hub = std::weak_ptr(relayHub_)](const std::vector<core::RelayModule>& modules) {
        const auto strong = hub.lock();
        return strong ? strong->attach(modules) : nullptr;
    });
    transmit_->setRecorder(recorder_.get());
    recorder_->setFrequencySource([this] { return frequencyHz_; });
    recorder_->setPlayCheck([this]() -> std::string {
        if (!transmit_->available()) {
            return "Senden ist gesperrt - StyXmtr mit --allow-tx starten.";
        }
        if (transmit_->dataMode()) {
            return "In USB-D, LSB-D, CW-D und CW-R-D sendet Recording nicht";
        }
        if (transmit_->keyerActive()) {
            return "Der Voice-Keyer sendet gerade";
        }
        return {};
    });
    // Transcription: the models in ~/StyXmtr/Modelle; the own transmission stays out.
    transcriber_->setFrequencySource([this] { return frequencyHz_; });
    transcriber_->setFolderSource([this] { return recorder_->folder(); });
    transcriber_->setModelFolders({QDir(settingsFolder()).filePath(QStringLiteral("Modelle"))});
    connect(transmit_.get(), &Transmit::pttChanged, this, [this] { transcriber_->setTransmitting(transmit_->ptt()); });
    // The CW decoder: the tone is looked for around the pitch of the configuration.
    double cwPitchHz = 600.0;
    try {
        cwPitchHz = core::Config::fromDict(config_).number("cw_pitch_hz");
    } catch (const std::exception&) {
        // keeps the usual pitch
    }
    cwReader_->setSource(
        [this, cwPitchHz] { return CwReader::Receiver{frequencyHz_, connected_ ? mode_ : QString(), cwPitchHz}; });
    connect(transmit_.get(), &Transmit::pttChanged, this, [this] { cwReader_->setTransmitting(transmit_->ptt()); });
    // HamDRM and the ALT-Modem: the pictures below the recordings; the own transmission
    // stays out.
    connectModem(*hamdrm_);
    connectModem(*altModem_);
    for (FileModem* modem : {static_cast<FileModem*>(hamdrm_.get()), static_cast<FileModem*>(altModem_.get())}) {
        if (modem->receivesFromStart()) {
            modem->start();
        }
    }
    // Mode Follow Bandplan: once the VFO rests, so that fast tuning does not switch through
    // every piece on the way.
    followBandplan_ = QSettings().value(kFollowBandplanKey, false).toBool();
    planTimer_.setSingleShot(true);
    planTimer_.setInterval(kBandplanRestMs);
    connect(&planTimer_, &QTimer::timeout, this, &Radio::applyBandplan);
    connect(this, &Radio::stateChanged, this, &Radio::watchBandplan);
    connect(transmit_.get(), &Transmit::onAirChanged, this, [this] {
        if (followBandplan_ && !transmit_->onAir()) {
            planTimer_.start(); // tuned while transmitting
        }
    });
    // I/Q recording: in the rig; here only whether it is possible and where to.
    iqRecorder_->setFolderSource([this] { return recorder_->folder(); });
    iqRecorder_->setCall([this](const std::string& name, std::vector<Value> args) {
        if (!client_) {
            throw std::runtime_error("Ohne Rig");
        }
        return client_->call(name, std::move(args));
    });
    connect(this, &Radio::connectedChanged, this, [this] {
        QString reason;
        if (!connected_ || !client_) {
            reason = QStringLiteral("Ohne Rig");
        } else if (dynamic_cast<RemoteRig*>(client_.get()) != nullptr) {
            reason = QStringLiteral("I/Q nur am Rechner mit dem Pluto, nicht über das Netz");
        } else if (!client_->has("iq_status")) {
            reason = QStringLiteral("Dieses Rig nimmt kein I/Q auf");
        }
        iqRecorder_->setUnavailable(reason);
    });
    // Start and end of playback move frequency and sideband: read back right away.
    connect(iqRecorder_.get(), &IqRecorder::stateChanged, this, [this] {
        const bool playing = iqRecorder_->state().value(QStringLiteral("playing")).toBool();
        if (playing != iqPlaying_) {
            iqPlaying_ = playing;
            if (connected_) {
                refresh();
            }
        }
    });
    meterTimer_.setInterval(200);
    connect(&meterTimer_, &QTimer::timeout, this, [this] { pollWithSweep(meterDue_, &Radio::poll); });
    tuneSaveTimer_.setSingleShot(true);
    tuneSaveTimer_.setInterval(1000);
    connect(&tuneSaveTimer_, &QTimer::timeout, this, &Radio::saveTuning);
    reconnectTimer_.setSingleShot(true);
    reconnectTimer_.setInterval(400);
    connect(&reconnectTimer_, &QTimer::timeout, this, &Radio::reconnectNow);
    txCalibrationTimer_.setInterval(250);
    connect(&txCalibrationTimer_, &QTimer::timeout, this, &Radio::pollTxCalibration);
    qtocTimer_.setInterval(1000);
    connect(&qtocTimer_, &QTimer::timeout, this, &Radio::pollQtoc);
    viewTimer_.setInterval(100);
    connect(&viewTimer_, &QTimer::timeout, this, [this] { pollWithSweep(viewsDue_, &Radio::pollViews); });
    refreshRegistration();
    rigctldPort_ = makeRigctldPort(*this);
    rigctld_ = std::make_unique<rigctld::Server>(*rigctldPort_);
    tci_ = std::make_unique<tci::Server>(*rigctldPort_, *transmit_);
    for (std::size_t slot = 0; slot < memoryTci_.size(); ++slot) {
        MemoryTci& entry = memoryTci_[slot];
        entry.rig = makeMemoryRxPort(*this, int(slot));
        entry.server = std::make_unique<tci::Server>(*entry.rig);
        connect(entry.server.get(), &tci::Server::changed, this, [this] {
            syncAuxCables(); // a program came or went
            Q_EMIT memoryRxTciChanged();
        });
    }
    auxCables_.setListener([this](std::size_t slot, const std::string& pcm) { memoryTci_[slot].server->feedRx(pcm); });
    applyTciLevels();
    rigMirror_ = std::make_unique<RigMirror>(
        [this](const mirror::Shares& shares) { return mirror::snapshotOf(mirrorInputs(), shares); },
        settingsFolder() + QStringLiteral("/rigmirror.key"),
#ifdef STYXMTR_RIGMIRROR
        true
#else
        false
#endif
    );
    reporter_ = std::make_unique<Reporter>([this] { return report::snapshotOf(reportInputs()); });
    midi_ = std::make_unique<Midi>(*rigctldPort_);
    console_ = std::make_unique<Console>(*rigctldPort_);
    footSwitch_ = std::make_unique<FootSwitch>(*rigctldPort_);
    applyPttMax();
    cwKeyer_ = std::make_unique<CwKeyerInput>(*rigctldPort_);
    cwPaddle_ = std::make_unique<CwPaddleInput>(*rigctldPort_, *cwKeyer_);
    // Network buffer of the CW key to the transmit side; it only goes out on the network.
    transmit_->setCwNetBufferMs(cwKeyer_->netBufferMs());
    connect(cwKeyer_.get(), &CwKeyerInput::settingsChanged, this,
            [this] { transmit_->setCwNetBufferMs(cwKeyer_->netBufferMs()); });
    // CW ID: the own callsign at the speed of the CW key (requested by the author,
    // 19 Dec 2026).
    const auto cwIdSource = [this] { transmit_->setCwIdSource(txCallsign(), cwKeyer_->wpm()); };
    cwIdSource();
    connect(cwKeyer_.get(), &CwKeyerInput::settingsChanged, this, cwIdSource);
    connect(this, &Radio::callsignChanged, this, cwIdSource);
    connect(rigctld_.get(), &rigctld::Server::changed, this, &Radio::rigctldChanged);
    connect(tci_.get(), &tci::Server::changed, this, &Radio::tciChanged);
    // It runs regardless of whether the device is currently open: WSJT-X should
    // then read an error, not a refused connection.
    const QSettings settings;
    shareWanted_ = options_.sharePort > 0 || settings.value(QStringLiteral("share/enabled"), false).toBool();
    if (options_.rigctldPort > 0) {
        rigctld_->start(std::uint16_t(options_.rigctldPort));
    } else if (settings.value(QStringLiteral("rigctld/enabled"), false).toBool()) {
        rigctld_->start(std::uint16_t(settings.value(QStringLiteral("rigctld/port"), 4532).toInt()));
    }
    if (options_.tciPort > 0) {
        tci_->start(std::uint16_t(options_.tciPort));
    } else if (settings.value(QStringLiteral("tci/enabled"), false).toBool()) {
        tci_->start(std::uint16_t(settings.value(QStringLiteral("tci/port"), int(tci::kDefaultPort)).toInt()));
    }
    // Sound cards plugged in or out while running: no restart needed.
    deviceNoticeTimer_.setSingleShot(true);
    deviceNoticeTimer_.setInterval(8000);
    connect(&deviceNoticeTimer_, &QTimer::timeout, this, [this] {
        deviceNotice_.clear();
        Q_EMIT deviceNoticeChanged();
    });
    connect(transmit_.get(), &Transmit::onAirChanged, this, [this] {
        if (audioCheckPending_ && !transmit_->onAir()) {
            applyAudioDevices();
        }
    });
    if (!options_.noAudio && !options_.nullAudio) {
        audioWatch_ = std::make_unique<AudioWatch>([this](const AudioDevices& devices) {
            QMetaObject::invokeMethod(this, [this, devices] { onAudioDevices(devices); }, Qt::QueuedConnection);
        });
        audioWatch_->start();
    }
}

// Check the registration (the trial period begins at the first start of a
// full version). The station's callsign comes from the configuration.
void Radio::refreshRegistration() {
    const licensing::Status status = licensing::check(licensing::defaultStatePath(), STYXMTR_VERSION,
                                                      textOf(config_.get("callsign")).toStdString(),
                                                      licensing::releaseDate());
    registration_ = toVariant(status.toValue()).toMap();
    registration_.insert(QStringLiteral("register_url"), QString::fromLatin1(licensing::kRegisterUrl));
    registration_.insert(QStringLiteral("download_url"), QString::fromLatin1(licensing::kDownloadUrl));
    registration_.insert(QStringLiteral("version"), QStringLiteral(STYXMTR_VERSION));
    Q_EMIT registrationChanged();
    Q_EMIT callsignChanged(); // the registered callsign may serve for the TX calibration
}

QString Radio::installKey(const QString& key) {
    const std::string statePath = licensing::defaultStatePath();
    try {
        licensing::installKey(statePath, key.toStdString());
    } catch (const licensing::InvalidKey& error) {
        // The German text from licensing.cpp, in the language of the user interface.
        return QCoreApplication::translate("licensing", error.what());
    } catch (const std::exception&) {
        return tr("Der Schlüssel ließ sich nicht speichern (%1).").arg(QString::fromStdString(statePath));
    }
    refreshRegistration();
    if (!registration_.value(QStringLiteral("usable")).toBool()) {
        return registration_.value(QStringLiteral("problem")).toString() == QStringLiteral("callsign")
                   ? tr("Der Schlüssel gehört zu einem anderen Rufzeichen.")
                   : tr("Der Schlüssel gilt hier nicht.");
    }
    return {};
}

QVariantMap Radio::share() const {
    return {{QStringLiteral("enabled"), shareWanted_},
            {QStringLiteral("running"), share_.running()},
            {QStringLiteral("host"), options_.shareLan ? QStringLiteral("0.0.0.0") : QStringLiteral("127.0.0.1")},
            {QStringLiteral("port"), int(share_.port())},
            {QStringLiteral("token"), share_.token()},
            {QStringLiteral("sessions"), share_.sessions()},
            {QStringLiteral("ptt_owner"), hub_ ? QString::fromStdString(hub_->pttOwner()) : QString()},
            {QStringLiteral("error"), share_.error()}};
}

void Radio::setShare(bool on) {
    QSettings().setValue(QStringLiteral("share/enabled"), on);
    if (on == shareWanted_ && (on == share_.running() || !connected_)) {
        Q_EMIT shareChanged();
        return;
    }
    shareWanted_ = on;
    if (!on) {
        stopShare();
    } else if (connected_ && remoteAddress_.isEmpty() && !webRadio()) { // that one is public already
        if (hub_) {
            startShare();
        } else {
            // The rig is not attached to the hub yet: reopen once.
            close();
            open();
        }
    }
    Q_EMIT shareChanged();
}

// Port 52100 unless set otherwise; without network sharing only 127.0.0.1.
void Radio::startShare() {
    if (share_.running() || !hub_) {
        return;
    }
    const quint16 port = options_.sharePort > 0
                             ? quint16(options_.sharePort)
                             : quint16(QSettings().value(QStringLiteral("share/port"), int(service::kNetPort)).toInt());
    share_.start(hub_, options_.shareLan, port);
    Q_EMIT shareChanged();
}

void Radio::stopShare() {
    if (share_.stop()) {
        Q_EMIT shareChanged();
    }
}

QVariantMap Radio::rigctld() const {
    return rigctld_ ? rigctld_->status() : QVariantMap();
}

void Radio::setRigctld(bool on, int port) {
    QSettings settings;
    settings.setValue(QStringLiteral("rigctld/enabled"), on);
    settings.setValue(QStringLiteral("rigctld/port"), port);
    if (on) {
        rigctld_->start(std::uint16_t(port));
    } else {
        rigctld_->stop();
    }
    Q_EMIT rigctldChanged();
}

mirror::Inputs Radio::mirrorInputs() const {
    mirror::Inputs in;
    in.connected = connected_;
    in.iqPlayback = iqPlaying_;
    in.canTransmit = transmit_->allowed();
    in.onAir = transmit_->onAir();
    in.describe = describe_;
    in.frequencyHz = frequencyHz_;
    in.txFrequencyHz = txFrequencyHz_;
    in.snrDb = snrDb_;
    in.mode = mode_;
    in.band = band_;
    in.vfo = vfo_;
    in.rx = rx_;
    in.sMeter = sMeter_;
    in.beacon = beacon_;
    in.txMeter = transmit_->meter();
    in.health = health_;
    return in;
}

report::Inputs Radio::reportInputs() const {
    report::Inputs in;
    in.connected = connected_;
    in.iqPlayback = iqPlaying_;
    in.describe = describe_;
    in.callsign = txCallsign();
    in.frequencyHz = frequencyHz_;
    in.mode = mode_;
    return in;
}

QVariantMap Radio::tci() const {
    if (!tci_) {
        return {};
    }
    QVariantMap out = tci_->status();
    if (!tci_->running()) {
        out.insert(QStringLiteral("port"), QSettings().value(QStringLiteral("tci/port"), int(tci::kDefaultPort)));
    }
    return out;
}

void Radio::setTci(bool on, int port) {
    QSettings settings;
    settings.setValue(QStringLiteral("tci/enabled"), on);
    settings.setValue(QStringLiteral("tci/port"), port);
    if (on) {
        tci_->start(std::uint16_t(port));
    } else {
        tci_->stop();
    }
    Q_EMIT tciChanged();
}

void Radio::connectModem(FileModem& modem) {
    modem.setFrequencySource([this] { return frequencyHz_; });
    modem.setFolderSource([this] { return recorder_->folder(); });
    connect(recorder_.get(), &Recorder::settingsChanged, &modem, &FileModem::refresh);
    connect(transmit_.get(), &Transmit::pttChanged, &modem,
            [this, &modem] { modem.setTransmitting(transmit_->ptt()); });
    modem.setSender({[this] {
                         return FileModem::Station{
                             connected_,
                             transmit_->available(),
                             transmit_->onAir(),
                             mode_,
                             txCallsign(),
                             frequencyHz_,
                             pttLimitS(),
                             powerMaxDbm().toString() + QLatin1Char('|') +
                                 transmit_->settings().value(QStringLiteral("rf_power")).toString()};
                     },
                     [this](std::vector<std::int16_t> pcm) { return transmit_->playTone(std::move(pcm)); },
                     [this] { transmit_->stopTone(); }, [this] { return transmit_->toneSeconds(); }});
    connect(transmit_.get(), &Transmit::toneEnded, &modem, &FileModem::played);
    connect(transmit_.get(), &Transmit::meterChanged, &modem,
            [this, &modem] { modem.reduced(transmit_->meter().value(QStringLiteral("alc_db")).toDouble()); });
    connect(this, &Radio::meterChanged, &modem, [this, &modem] { modem.listened(snrDb_); });
    connect(transmit_.get(), &Transmit::onAirChanged, &modem, &FileModem::stationChanged);
    connect(transmit_.get(), &Transmit::availableChanged, &modem, &FileModem::stationChanged);
    connect(transmit_.get(), &Transmit::settingsChanged, &modem, &FileModem::stationChanged);
    connect(this, &Radio::connectedChanged, &modem, &FileModem::stationChanged);
    connect(this, &Radio::stateChanged, &modem, &FileModem::stationChanged);
    connect(this, &Radio::stationChanged, &modem, &FileModem::stationChanged);
    connect(this, &Radio::callsignChanged, &modem, &FileModem::stationChanged);
}

Radio::~Radio() {
    audioWatch_.reset(); // before anything it reports to goes away
    footSwitch_.reset(); // a pressed pedal releases while the rig is still there
    cwPaddle_.reset();   // likewise a CW key
    cwKeyer_.reset();
    if (rigctld_) {
        rigctld_->stop(); // whoever keyed releases - while the rig is still there
    }
    for (MemoryTci& entry : memoryTci_) {
        entry.server->stop();
    }
    if (tci_) {
        tci_->stop(); // likewise
    }
    if (opener_.joinable()) {
        opener_.join();
    }
    if (calibrator_.joinable()) {
        calibrator_.join();
    }
    if (pttChecker_.joinable()) {
        pttChecker_.join();
    }
    if (diagnoser_.joinable()) {
        diagnoser_.join();
    }
    close();
    // Their way to the transmitter goes through this object.
    for (FileModem* modem : {static_cast<FileModem*>(hamdrm_.get()), static_cast<FileModem*>(altModem_.get())}) {
        modem->stop();
        modem->setSender({});
    }
    device::setRelayProvider({});
    relayHub_->stop(); // the GPOs drop, and it no longer reports here
}

QString Radio::uri() const {
    if (!remoteAddress_.isEmpty()) {
        return remoteAddress_;
    }
    const QString uri = textOf(config_.get("uri"));
    return uri.isEmpty() ? QStringLiteral("synth:") : uri;
}

QString Radio::savedAddress() const {
    return QSettings().value(QStringLiteral("remote/address")).toString();
}

QString Radio::savedToken() const {
    return QSettings().value(QStringLiteral("remote/token")).toString();
}

void Radio::setRemote(const QString& address, const QString& token) {
    const bool before = relaysOnService();
    remoteAddress_ = address.trimmed();
    token_ = token.trimmed();
    Q_EMIT targetChanged();
    if (relaysOnService() != before) {
        refreshPttRelays(); // the IO settings show the other set of modules
        // The GPO buttons now switch the other set: none of the old one stays on.
        for (int number = 1; number <= core::kGpoCount; ++number) {
            relayHub_->setGpo(number, false);
        }
        serviceGpo_.fill(false);
        Q_EMIT gpoChanged();
    }
    // calibration() says whether the Pluto is at this PC. Without this the settings
    // kept the calibration locked after a start with the service on the network and
    // a switch to the local Pluto (22 Dec 2026).
    calibrationError_.clear();
    Q_EMIT calibrationChanged();
}

QString Radio::savedLocalUri() const {
    return QSettings().value(QStringLiteral("local/uri"), QStringLiteral("ip:192.168.2.1")).toString();
}

bool Radio::localDevice() const {
    return remoteAddress_.isEmpty() && !textOf(config_.get("uri")).isEmpty() &&
           textOf(config_.get("uri")) != QStringLiteral("synth:");
}

bool Radio::webRadio() const {
    return targetFromRadio_ && profiles_.active().link == RadioProfile::Link::Web;
}

QStringList Radio::modes() const {
    QStringList out = {QStringLiteral("USB"),  QStringLiteral("LSB"),    QStringLiteral("CW"),
                       QStringLiteral("CW-R"), QStringLiteral("USB-D"),  QStringLiteral("LSB-D"),
                       QStringLiteral("CW-D"), QStringLiteral("CW-R-D"), QStringLiteral("AM"),
                       QStringLiteral("FM")};
    // RADE only where the library is present (on the network the service decides and rejects otherwise).
    // A Web-SDR delivers audio, RADE needs more than that.
    if (!webRadio() && (!remoteAddress_.isEmpty() || dsp::rade::available())) {
        out << QStringLiteral("RADE") << QStringLiteral("RADE2");
    }
    out << QStringLiteral("WFM");
    return out;
}

namespace {
const QString kPowerMaxKey = QStringLiteral("tx/power_max_dbm");

// The maximum power into the configuration: limit and power at the same time, so that
// 100 % of power and Tune PWR are exactly this value (as in PlutoTRX). An empty field
// gives 0 dBm (Radio::kDefaultPowerMaxDbm), not the configuration's value.
void applyPowerMax(Value& config, const QVariant& dbm) {
    const double value = dbm.isValid() ? dbm.toDouble() : app::Radio::kDefaultPowerMaxDbm;
    config.set("tx_power_dbm_limit", Value::number(value));
    config.set("tx_power_dbm", Value::number(value));
}

const QString kTxBufferKey = QStringLiteral("tx/buffer_ms");
// Marker that the defaults for the first setup have been set.
const QString kFirstRunDefaultsKey = QStringLiteral("setup/first_run_defaults");

void applyTxBuffer(Value& config, const QVariant& ms) {
    if (ms.isValid()) {
        config.set("tx_buffer_ms", Value::number(ms.toDouble()));
    }
}

// Sample rate: only steps that carry reception on QO-100 and 2 m and the TX
// stream on the simulated Pluto (tst_rig sampleRatesCarryTheChain), all whole
// multiples of 48 kHz. Below about 1.31 MS/s the LO no longer fits 25 kHz
// below the transponder and sits in a gap between the beacons.
const QString kSampleRateKey = QStringLiteral("rig/sample_rate_hz");
constexpr std::array<double, 4> kSampleRates = {768'000.0, 1'344'000.0, 2'304'000.0, 3'072'000.0};

void applySampleRate(Value& config, const QVariant& hz) {
    if (hz.isValid()) {
        config.set("rx_sample_rate_hz", Value::number(hz.toDouble()));
        config.set("tx_sample_rate_hz", Value::number(hz.toDouble()));
    }
}

const QString kRelaysKey = QStringLiteral("ptt/relays");
// The modules at the computer of the service on the network: a set of their own, with
// that computer's port names (/dev/ttyUSB0 where this PC says COM7).
const QString kRelaysNetKey = QStringLiteral("ptt/relays_net");

// Every USB relay module set up so far, also those switched off (core/relay_channels.h).
std::vector<core::RelayModule> storedRelays(bool onService) {
    return core::parseRelayModules(QSettings().value(onService ? kRelaysNetKey : kRelaysKey).toString().toStdString())
        .value_or(std::vector<core::RelayModule>{});
}

core::RelayModule* moduleOf(std::vector<core::RelayModule>& modules, const std::string& key) {
    const auto it = std::find_if(modules.begin(), modules.end(),
                                 [&](const core::RelayModule& module) { return core::relayModuleKey(module) == key; });
    return it != modules.end() ? &*it : nullptr;
}

// The USB relays (IO control) into the configuration - only if one is switched on.
void applyPttRelay(Value& config, const std::vector<core::RelayModule>& modules) {
    if (std::any_of(modules.begin(), modules.end(), [](const core::RelayModule& module) { return module.enabled; })) {
        const bool pin = core::Config::fromDict(config).pttByMio();
        config.set("ptt_output", Value::string(pin ? "mio+usbrelay" : "usbrelay"));
        config.set("ptt_relays", Value::string(core::formatRelayModules(modules)));
    }
}
} // namespace

QVariant Radio::txBufferMs() const {
    const QVariant value = QSettings().value(kTxBufferKey);
    bool ok = false;
    const double ms = value.toDouble(&ok);
    return ok && std::isfinite(ms) ? QVariant(ms) : QVariant();
}

void Radio::setTxBufferMs(const QVariant& ms) {
    const QVariant before = txBufferMs();
    bool ok = false;
    const double number = ms.toDouble(&ok);
    if (!ms.isValid() || !ok || !std::isfinite(number)) {
        QSettings().remove(kTxBufferKey);
    } else {
        // Rounded to 10 ms, within the range the configuration allows.
        QSettings().setValue(kTxBufferKey,
                             std::clamp(std::round(number / 10.0) * 10.0, kTxBufferLowMs, kTxBufferHighMs));
    }
    Q_EMIT txBufferMsChanged();
    if (txBufferMs() != before) {
        reconnectForSettings();
    }
}

QVariant Radio::sampleRateHz() const {
    bool ok = false;
    const double hz = QSettings().value(kSampleRateKey).toDouble(&ok);
    return ok && std::find(kSampleRates.begin(), kSampleRates.end(), hz) != kSampleRates.end() ? QVariant(hz)
                                                                                               : QVariant();
}

void Radio::setSampleRateHz(const QVariant& hz) {
    const QVariant before = sampleRateHz();
    bool ok = false;
    const double number = hz.toDouble(&ok);
    if (hz.isValid() && ok && std::find(kSampleRates.begin(), kSampleRates.end(), number) != kSampleRates.end()) {
        QSettings().setValue(kSampleRateKey, number);
    } else {
        QSettings().remove(kSampleRateKey); // empty or not a step: as in the configuration
    }
    Q_EMIT sampleRateHzChanged();
    if (sampleRateHz() != before) {
        reconnectForSettings();
    }
}

void Radio::applyLowLoadPreset() {
    // Remembered also without a connection, so that the next open restores it.
    QSettings().setValue(QStringLiteral("scope/scope_resolution"), QStringLiteral("coarse"));
    if (connected_) {
        setScope(QStringLiteral("scope_resolution"), QStringLiteral("coarse"));
    }
    setQtocDecode(false);
    transcriber_->stop();
    cwReader_->stop();
    hamdrm_->setReceive(false); // also after the next start
    altModem_->setReceive(false);
    transmit_->setMicNr(false); // a neural network, on receive it pauses anyway
    Q_EMIT lowLoadPresetApplied();
    // Not less load, but more reserve against gaps when the computer falls behind.
    // Both restart the same reconnect timer, so the rig reconnects once.
    setTxBufferMs(kTxBufferHighMs);
    setSampleRateHz(kSampleRates.front());
}

double Radio::configSampleRateHz() const {
    try {
        return core::Config::fromDict(config_).number("rx_sample_rate_hz");
    } catch (const std::exception&) {
        return 1'344'000.0;
    }
}

void Radio::refreshPttRelays() {
    // Ports entered by hand: another chip, or a fixed name such as /dev/serial/by-path/...
    std::vector<std::string> ports;
    for (const core::RelayModule& module : storedRelays(relaysOnService())) {
        if (module.kind == core::RelayKind::Ch340) {
            ports.push_back(module.id);
        }
    }
    if (relaysOnService()) {
        setPttRelaysFound(serviceRelays(ports));
        return;
    }
    std::vector<PttRelayFound> found;
    for (const device::RelayModuleFound& f : device::findRelayModules(ports)) {
        found.push_back({f.kind, f.id, f.relays});
    }
    setPttRelaysFound(std::move(found));
}

// What the service finds at its computer. Not connected, or a service that cannot tell
// (LogRunner's): nothing, the rows then say "fehlt".
std::vector<Radio::PttRelayFound> Radio::serviceRelays(const std::vector<std::string>& ports) {
    std::vector<PttRelayFound> found;
    if (!connected_ || !client_ || !client_->has("ptt_relay_ports")) {
        return found;
    }
    std::vector<Value> asked;
    for (const std::string& port : ports) {
        asked.push_back(Value::string(port));
    }
    try {
        const Value answer = client_->call("ptt_relay_ports", {Value::list(std::move(asked))});
        for (const Value& entry : answer.items()) {
            const std::string kind = textOf(entry.get("kind")).toStdString();
            const std::string id = textOf(entry.get("id")).toStdString();
            const Value relays = entry.get("relays");
            const int count = relays.isNumber() ? int(relays.asDouble()) : 0;
            if (kind == core::relayKindName(core::RelayKind::Ch340)) {
                found.push_back({core::RelayKind::Ch340, id, count});
            } else if (kind == core::relayKindName(core::RelayKind::Tiny45)) {
                found.push_back({core::RelayKind::Tiny45, id, count});
            }
        }
    } catch (const std::exception& error) {
        log::warning(kLog, std::string("USB-Relais am Dienst nicht abgefragt: ") + error.what());
    }
    return found;
}

void Radio::setPttRelaysFound(std::vector<PttRelayFound> found) {
    relaysFound_ = std::move(found);
    std::vector<std::pair<core::RelayKind, std::string>> shown;
    for (const PttRelayFound& f : relaysFound_) {
        shown.emplace_back(f.kind, f.id);
    }
    for (const core::RelayModule& module : storedRelays(relaysOnService())) {
        if (module.enabled) {
            shown.emplace_back(module.kind, module.id); // also unplugged: PTT waits for it
        }
    }
    // COM7 before COM10.
    std::sort(shown.begin(), shown.end(), [](const auto& a, const auto& b) {
        return std::tuple(a.first, a.second.size(), a.second) < std::tuple(b.first, b.second.size(), b.second);
    });
    shown.erase(std::unique(shown.begin(), shown.end()), shown.end());
    relaysShown_ = std::move(shown);
    Q_EMIT pttRelayChanged();
}

// A module as it is set up, or as it starts out: switched off, relays on PTT. A board
// that tells its number of relays always has that many.
core::RelayModule Radio::relayModule(core::RelayKind kind, const std::string& id) const {
    std::vector<core::RelayModule> stored = storedRelays(relaysOnService());
    const core::RelayModule* known = moduleOf(stored, core::relayModuleKey(kind, id));
    core::RelayModule module = known != nullptr ? *known : core::RelayModule{kind, id, false, {core::RelayChannel{}}};
    for (const PttRelayFound& f : relaysFound_) {
        if (f.kind == kind && f.id == id && f.relays > 0) {
            module.channels.resize(std::size_t(std::min(f.relays, core::kRelayChannelMax)));
        }
    }
    return module;
}

std::optional<core::RelayModule> Radio::shownRelayModule(const QString& key) const {
    for (const auto& [kind, id] : relaysShown_) {
        if (!id.empty() && core::relayModuleKey(kind, id) == key.toStdString()) {
            return relayModule(kind, id);
        }
    }
    return std::nullopt;
}

QVariantList Radio::pttRelays() const {
    QVariantList out;
    for (const auto& [kind, id] : relaysShown_) {
        const core::RelayModule module = relayModule(kind, id);
        const auto found = std::find_if(relaysFound_.begin(), relaysFound_.end(),
                                        [&, k = kind, &i = id](const auto& f) { return f.kind == k && f.id == i; });
        QVariantList channels;
        for (const core::RelayChannel& channel : module.channels) {
            channels << QVariantMap{
                {QStringLiteral("event"), QString::fromStdString(core::relayEventName(channel.event))},
                {QStringLiteral("delayMs"), channel.delayMs},
                {QStringLiteral("minMs"), core::relayDelayMinMs(channel.event)},
                {QStringLiteral("maxMs"), core::relayDelayMaxMs(channel.event)}};
        }
        out << QVariantMap{{QStringLiteral("key"), QString::fromStdString(core::relayModuleKey(kind, id))},
                           {QStringLiteral("kind"),
                            kind == core::RelayKind::Ch340 ? QStringLiteral("CH340") : QStringLiteral("TINY45")},
                           {QStringLiteral("id"), QString::fromStdString(id)},
                           {QStringLiteral("found"), found != relaysFound_.end()},
                           {QStringLiteral("enabled"), module.enabled},
                           {QStringLiteral("fixedCount"), kind == core::RelayKind::Tiny45},
                           {QStringLiteral("channels"), channels}};
    }
    return out;
}

void Radio::configureLocalRelays() {
    relayHub_->configure(storedRelays());
}

void Radio::storeRelayModule(const core::RelayModule& module) {
    const bool onService = relaysOnService();
    std::vector<core::RelayModule> modules = storedRelays(onService);
    core::RelayModule* known = moduleOf(modules, core::relayModuleKey(module));
    if (known != nullptr && *known == module) {
        return;
    }
    const bool used = module.enabled || (known != nullptr && known->enabled);
    if (known != nullptr) {
        *known = module;
    } else {
        modules.push_back(module);
    }
    QSettings().setValue(onService ? kRelaysNetKey : kRelaysKey,
                         QString::fromStdString(core::formatRelayModules(modules)));
    if (!onService) {
        relayHub_->configure(modules); // the GPO buttons switch the modules at this PC
    }
    Q_EMIT pttRelayChanged();
    Q_EMIT gpoChanged();
    if (used) {
        reconnectForSettings(); // the rig, here or at the service, takes them on opening
    }
}

namespace {
QString gpoNameKey(int number) {
    return QStringLiteral("gpo/name%1").arg(number);
}
} // namespace

QVariantList Radio::gpos() const {
    const bool service = relaysOnService();
    QVariantList out;
    for (int number = 1; number <= core::kGpoCount; ++number) {
        const bool on = service ? serviceGpo_[std::size_t(number - 1)] : relayHub_->gpo(number);
        const bool assigned = service ? serviceGpoAssigned(number) : relayHub_->gpoAssigned(number);
        out << QVariantMap{{QStringLiteral("number"), number},
                           {QStringLiteral("name"), QSettings().value(gpoNameKey(number)).toString()},
                           {QStringLiteral("on"), on},
                           {QStringLiteral("assigned"), assigned}};
    }
    return out;
}

bool Radio::serviceGpoAssigned(int number) const {
    for (const core::RelayModule& module : storedRelays(true)) {
        if (!module.enabled) {
            continue;
        }
        for (const core::RelayChannel& channel : module.channels) {
            if (channel.event == core::relayGpoEvent(number)) {
                return true;
            }
        }
    }
    return false;
}

void Radio::switchServiceGpo(int number, bool on) {
    if (number < 1 || number > core::kGpoCount) {
        return;
    }
    if (!connected_ || !client_ || !client_->has("ptt_relay_gpo")) {
        if (on) {
            setError(tr("Erst mit dem Dienst verbinden, dann schalten."));
        }
        resetServiceGpo();
        return;
    }
    const QString failed =
        tr("GPO %1 hat am Dienst nicht geschaltet. Steckt das USB-Relais am Rechner des Dienstes?").arg(number);
    if (!askServiceGpo(number, on) || !on) {
        return;
    }
    if (!serviceGpo_[std::size_t(number - 1)]) {
        setError(failed); // already given up: a relay without delay that did not answer
        return;
    }
    // The service switches after the delays and only then knows whether the module
    // answered: ask once more then, so that one that did not switch shows as off.
    int longest = 0;
    for (const core::RelayModule& module : storedRelays(true)) {
        for (const core::RelayChannel& channel : module.channels) {
            if (module.enabled && channel.event == core::relayGpoEvent(number)) {
                longest = std::max(longest, channel.delayMs);
            }
        }
    }
    QTimer::singleShot(longest + 1500, this, [this, number, failed] {
        if (!serviceGpo_[std::size_t(number - 1)]) {
            return; // switched off in the meantime
        }
        if (askServiceGpo(0, false) && !serviceGpo_[std::size_t(number - 1)]) {
            setError(failed);
        }
    });
}

// gpo 0 only asks. False: no answer about the GPOs, the error says why.
bool Radio::askServiceGpo(int number, bool on) {
    if (!connected_ || !client_) {
        resetServiceGpo();
        return false;
    }
    bool answered = false;
    try {
        const Value answer = client_->call("ptt_relay_gpo", {Value::integer(number), Value::boolean(on)});
        if (answer.items().size() == serviceGpo_.size()) {
            answered = true;
            for (std::size_t i = 0; i < serviceGpo_.size(); ++i) {
                serviceGpo_[i] = answer.items()[i].kind() == Value::Kind::Bool && answer.items()[i].asBool();
            }
        } else {
            serviceGpo_.fill(false);
            if (on) {
                setError(tr("Der Dienst hält kein USB-Relais. Ist der Dienst ein StyXmtr-Dienst?"));
            }
        }
    } catch (const std::exception& error) {
        serviceGpo_.fill(false);
        setError(QString::fromStdString(error.what()));
    }
    Q_EMIT gpoChanged();
    return answered;
}

void Radio::resetServiceGpo() {
    if (std::find(serviceGpo_.begin(), serviceGpo_.end(), true) != serviceGpo_.end()) {
        serviceGpo_.fill(false);
        Q_EMIT gpoChanged();
    }
}

void Radio::setGpo(int number, bool on) {
    if (relaysOnService()) {
        switchServiceGpo(number, on);
        return;
    }
    relayHub_->setGpo(number, on);
    Q_EMIT gpoChanged();
}

void Radio::setGpoName(int number, const QString& name) {
    const QString text = name.simplified();
    if (number < 1 || number > core::kGpoCount) {
        return;
    }
    if (text.isEmpty()) {
        QSettings().remove(gpoNameKey(number));
    } else {
        QSettings().setValue(gpoNameKey(number), text);
    }
    Q_EMIT gpoChanged();
}

void Radio::rememberRelayChannels(const core::RelayModule& module) {
    auto& memory = relayMemory_[core::relayModuleKey(module)];
    for (std::size_t i = 0; i < module.channels.size(); ++i) {
        memory[i].event = module.channels[i].event;
        memory[i].delayMs[module.channels[i].event] = module.channels[i].delayMs;
    }
}

void Radio::setPttRelayEnabled(const QString& key, bool enabled) {
    if (auto module = shownRelayModule(key)) {
        module->enabled = enabled;
        storeRelayModule(*module);
    }
}

void Radio::setPttRelayCount(const QString& key, int count) {
    auto module = shownRelayModule(key);
    if (!module || module->kind != core::RelayKind::Ch340) {
        return; // the board with an ATtiny45 says how many it has
    }
    rememberRelayChannels(*module);
    const auto& memory = relayMemory_[key.toStdString()];
    const std::size_t wanted = std::size_t(std::clamp(count, 1, core::kRelayChannelMax));
    for (std::size_t i = module->channels.size(); i < wanted; ++i) {
        module->channels.push_back(memory[i].channel(memory[i].event));
    }
    module->channels.resize(wanted);
    storeRelayModule(*module);
}

// Another event has a delay of its own: the two mean different things.
void Radio::setPttRelayEvent(const QString& key, int index, const QString& event) {
    auto module = shownRelayModule(key);
    const auto wanted = core::relayEventFromName(event.toStdString());
    if (!module || index < 0 || index >= int(module->channels.size()) || !wanted ||
        module->channels[std::size_t(index)].event == *wanted) {
        return;
    }
    rememberRelayChannels(*module);
    module->channels[std::size_t(index)] = relayMemory_[key.toStdString()][std::size_t(index)].channel(*wanted);
    storeRelayModule(*module);
}

void Radio::setPttRelayDelay(const QString& key, int index, int ms) {
    auto module = shownRelayModule(key);
    if (!module || index < 0 || index >= int(module->channels.size())) {
        return;
    }
    core::RelayChannel& channel = module->channels[std::size_t(index)];
    channel.delayMs = std::clamp(ms, core::relayDelayMinMs(channel.event), core::relayDelayMaxMs(channel.event));
    storeRelayModule(*module);
}

bool Radio::addPttRelay(const QString& port) {
    std::string id = port.trimmed().toStdString();
#ifdef _WIN32
    if (!relaysOnService()) { // the service's computer may well be a Linux one
        id = port.trimmed().toUpper().toStdString();
    }
#endif
    // As text it has to stay one word (core/relay_channels.h).
    if (id.empty() || id == device::kRelayAuto ||
        QString::fromStdString(id).contains(QRegularExpression(QStringLiteral("\\s")))) {
        return false;
    }
    core::RelayModule module = relayModule(core::RelayKind::Ch340, id);
    module.enabled = true;
    storeRelayModule(module);
    refreshPttRelays();
    return true;
}

QString Radio::pttRelayCheck(const QString& key) {
    auto module = shownRelayModule(key);
    if (!module) {
        return tr("Kein USB-Relais gewählt.");
    }
    if (busy_) {
        return tr("Die Verbindung zum Pluto wird gerade aufgebaut. Gleich noch einmal prüfen.");
    }
    if (relaysOnService()) {
        // The service's rig holds the modules switched on and does the check.
        if (!module->enabled) {
            return tr("Im Netz prüft der Dienst nur Module mit Haken bei „Aktiv“.");
        }
        if (!connected() || !client_ || !client_->has("ptt_switch_test")) {
            return tr("Erst mit dem Dienst verbinden, dann prüfen.");
        }
        try {
            const Value tested = client_->call("ptt_switch_test",
                                               {Value::number(0.5), Value::string(key.toStdString())});
            if (tested.kind() == Value::Kind::Bool && tested.asBool()) {
                return {};
            }
        } catch (const std::exception& error) {
            return QString::fromStdString(error.what());
        }
        return tr("Der Dienst hält kein USB-Relais. Ist der Dienst ein StyXmtr-Dienst?");
    }
    // While connected, the rig holds the modules in use: then it does the check (there
    // is no button for "disconnect first"). On the network the service does the keying,
    // the relays here are free.
    if (module->enabled && connected() && client_ && dynamic_cast<RemoteRig*>(client_.get()) == nullptr &&
        client_->has("ptt_switch_test")) {
        if (std::none_of(module->channels.begin(), module->channels.end(), [this](const core::RelayChannel& c) {
                const int gpo = core::relayGpoOf(c.event);
                return c.event == core::RelayEvent::Ptt || (gpo > 0 && !relayHub_->gpo(gpo));
            })) {
            return tr("Alle Relais dieses Moduls sind schon in Betrieb (CONNECT oder eingeschalteter GPO).");
        }
        try {
            const Value tested = client_->call("ptt_switch_test",
                                               {Value::number(0.5), Value::string(key.toStdString())});
            if (tested.kind() == Value::Kind::Bool && tested.asBool()) {
                return {};
            }
        } catch (const std::exception& error) {
            return QString::fromStdString(error.what());
        }
        // Nobody holds the module.
    }
    try {
        if (module->enabled) {
            relayHub_->test(0.5, key.toStdString()); // it may hold the module for a GPO
            return {};
        }
        module->enabled = true; // also one not in use: to find out which it is
        device::relaySwitchOf({*module})->test(0.5); // a board that answers: throws if a relay did not pull in
    } catch (const std::exception& error) {
        return QString::fromStdString(error.what());
    }
    return {};
}

QVariantList Radio::sampleRateChoices() const {
    const double highest = RadioProfiles::maxRateHz(profiles_.active().model);
    QVariantList out;
    for (const double hz : kSampleRates) {
        if (hz <= highest) {
            out << hz;
        }
    }
    return out;
}

double Radio::configTxBufferMs() const {
    try {
        return core::Config::fromDict(config_).number("tx_buffer_ms");
    } catch (const std::exception&) {
        return 120.0;
    }
}

// Defaults for the first setup:
// maximum power 0 dBm, TX buffer 300 ms and sample rate 0.768 MS/s (the
// smallest step; every connection to the Pluto can handle it). Set once and marked;
// if the user later clears a field, the configuration applies again.
void Radio::applyFirstRunDefaults() {
    QSettings settings;
    if (settings.value(kFirstRunDefaultsKey).toBool()) {
        return;
    }
    if (!settings.contains(kPowerMaxKey)) {
        settings.setValue(kPowerMaxKey, kFirstRunPowerMaxDbm);
    }
    if (!settings.contains(kTxBufferKey)) {
        settings.setValue(kTxBufferKey, kFirstRunTxBufferMs);
    }
    if (!settings.contains(kSampleRateKey)) {
        settings.setValue(kSampleRateKey, kFirstRunSampleRateHz);
    }
    settings.setValue(kFirstRunDefaultsKey, true);
}

QVariant Radio::powerMaxDbm() const {
    const QVariant value = QSettings().value(kPowerMaxKey);
    bool ok = false;
    const double dbm = value.toDouble(&ok);
    return ok && std::isfinite(dbm) ? QVariant(dbm) : QVariant();
}

void Radio::setPowerMaxDbm(const QVariant& dbm) {
    const QVariant before = powerMaxDbm();
    bool ok = false;
    const double number = dbm.toDouble(&ok);
    if (!dbm.isValid() || !ok || !std::isfinite(number)) {
        QSettings().remove(kPowerMaxKey);
    } else {
        QSettings().setValue(kPowerMaxKey,
                             std::clamp(std::round(number * 2.0) / 2.0, kPowerMaxLowDbm, kPowerMaxHighDbm));
    }
    Q_EMIT powerMaxDbmChanged();
    if (powerMaxDbm() != before) {
        reconnectForSettings();
    }
}

void Radio::reconnectForSettings() {
    if (connected_ || busy_) {
        reconnectTimer_.start();
    }
}

void Radio::reconnectNow() {
    if (busy_) {
        reconnectTimer_.start(); // opening is still running: afterwards with the new values
        return;
    }
    if (!connected_ || calibrating_) {
        return; // without a connection the value applies on the next open anyway
    }
    if (transmit_ && transmit_->ptt()) {
        reconnectTimer_.start(); // never in the middle of a transmission
        return;
    }
    log::info(kLog, "Einstellung geändert, die erst beim Verbinden gilt: verbinde neu");
    close();
    open();
}

void Radio::setStepHz(int hz) {
    if (hz > 0 && hz != stepHz_) {
        stepHz_ = hz;
        Q_EMIT stepHzChanged();
    }
}

// AF Mute acts on the speaker, after the tap for Recording. The data path
// (USB-D, LSB-D, CW-D, CW-R-D) bypasses it, as it previously did in the rig.
void Radio::applyAfMute() {
    if (audio_) {
        const bool data = isDataAudioMode(mode_);
        audio_->setAfMuted(rx_.value(QStringLiteral("af_mute")).toBool() && !data);
        if (data) {
            // In the data path a fixed level instead of AF: the data program
            // always gets the same, regardless of the AF setting.
            const double db = isCwDataMode(mode_) ? cwDataOutputDb() : dataOutputDb();
            audio_->setVolume(std::pow(10.0, db / 20.0));
            return;
        }
        // AF gain also here, after the tap for Recording.
        // Without a value (no rig) it stays at 100 %.
        const QVariant gain = rx_.value(QStringLiteral("af_gain"));
        audio_->setVolume(gain.isValid() ? dsp::volumeFactor(gain.toDouble()) : 1.0);
    }
}

double Radio::dataLevelDb(const char* key) const {
    const double db = QSettings().value(QLatin1String(key), 0.0).toDouble();
    return std::isfinite(db) ? std::clamp(db, kDataLevelMinDb, kDataLevelMaxDb) : 0.0;
}

void Radio::setDataLevelDb(const char* key, double db) {
    if (!std::isfinite(db)) {
        return;
    }
    db = std::clamp(db, kDataLevelMinDb, kDataLevelMaxDb);
    if (db == dataLevelDb(key)) {
        return;
    }
    QSettings().setValue(QLatin1String(key), db);
    applyAfMute();
    applyDataInputLevel();
    applyTciLevels();
    Q_EMIT dataLevelsChanged();
}

void Radio::applyDataInputLevel() {
    if (transmit_) {
        transmit_->setDataGainDb(isCwDataMode(mode_) ? cwDataInputDb() : dataInputDb());
    }
}

void Radio::applyTciLevels() {
    for (const MemoryTci& entry : memoryTci_) {
        if (entry.server) {
            entry.server->setLevelsDb(tciRxDb(), 0.0);
        }
    }
    if (tci_) {
        tci_->setLevelsDb(tciRxDb(), tciTxDb());
    }
}

bool Radio::muted() const {
    return audio_ ? audio_->muted() : mutedWanted_;
}

void Radio::setMuted(bool muted) {
    mutedWanted_ = muted;
    if (audio_) {
        audio_->setMuted(muted && !dataAudio_); // the data path stays open
    }
    Q_EMIT mutedChanged();
}

QString Radio::audioDevice() const {
    return audio_ ? QString::fromStdString(audio_->stats().device) : QString();
}

// Re-read the sound cards (selection in the user interface).
void Radio::refreshDevices() {
    if (options_.noAudio || options_.nullAudio) {
        return;
    }
    setDeviceLists(listAudioDevices());
}

void Radio::setDeviceLists(const AudioDevices& devices) {
    QStringList outputs;
    QStringList inputs;
    for (const std::string& name : devices.playback) {
        outputs << QString::fromStdString(name);
    }
    for (const std::string& name : devices.capture) {
        inputs << QString::fromStdString(name);
    }
    if (outputs != outputDevices_ || inputs != inputDevices_) {
        outputDevices_ = outputs;
        inputDevices_ = inputs;
        Q_EMIT devicesChanged();
    }
    syncAuxCables(); // a cable was plugged in or taken away
}

void Radio::onAudioDevices(const AudioDevices& devices) {
    const AudioDevices before = lastDevices_;
    const bool known = haveDevices_;
    lastDevices_ = devices;
    haveDevices_ = true;
    setDeviceLists(devices);
    if (known) {
        announceAudioDevices(before, devices);
    }
    applyAudioDevices();
}

void Radio::applyAudioDevices() {
    audioCheckPending_ = false;
    if (!haveDevices_ || !connected_ || !client_) {
        return; // on connecting both paths open afresh anyway
    }
    const QString openMic = transmit_->micDevice();
    const AudioRouteCheck check = checkAudioRoute(
        lastDevices_, wantedOutput().toStdString(), audio_ != nullptr, audio_ ? audio_->stats().device : std::string(),
        transmit_->wantedMicName(), !openMic.isEmpty(), openMic.toStdString());
    if (check.micLost) {
        transmit_->micLost(); // releases the PTT at once
    }
    const bool onAir = transmit_->onAir();
    if (check.reopenMic) {
        if (onAir && !check.micLost) {
            audioCheckPending_ = true;
        } else {
            transmit_->reopenMic();
        }
    }
    if (check.restartSpeaker) {
        if (onAir) {
            audioCheckPending_ = true; // after the transmission (anti-VOX, monitor)
        } else {
            log::info(kLog, "Tonausgabe neu geöffnet, die Liste der Soundkarten hat sich geändert");
            restartAudio();
            Q_EMIT statusChanged();
        }
    }
}

// Only the sound cards that matter here: chosen in an AF set or open right now.
void Radio::announceAudioDevices(const AudioDevices& before, const AudioDevices& now) {
    std::vector<std::string> names;
    const auto add = [&names](const std::string& name) {
        if (!name.empty() && !hasAudioDevice(names, name)) {
            names.push_back(name);
        }
    };
    for (int set = 1; set <= 2; ++set) {
        add(setDevice(set, false).toStdString());
        add(setDevice(set, true).toStdString());
    }
    if (audio_) {
        add(audio_->stats().device);
    }
    add(transmit_->micDevice().toStdString());
    QStringList gone;
    QStringList back;
    for (const std::string& name : names) {
        const bool was = hasAudioDevice(before.playback, name) || hasAudioDevice(before.capture, name);
        const bool is = hasAudioDevice(now.playback, name) || hasAudioDevice(now.capture, name);
        if (was && !is) {
            gone << QString::fromStdString(name);
        } else if (!was && is) {
            back << QString::fromStdString(name);
        }
    }
    if (gone.isEmpty() && back.isEmpty()) {
        return;
    }
    if (!gone.isEmpty()) {
        log::info(kLog, "Audiogerät abgezogen: " + gone.join(QStringLiteral(", ")).toStdString());
    }
    if (!back.isEmpty()) {
        log::info(kLog, "Audiogerät angesteckt: " + back.join(QStringLiteral(", ")).toStdString());
    }
    deviceNotice_ = {{QStringLiteral("gone"), gone}, {QStringLiteral("back"), back}};
    Q_EMIT deviceNoticeChanged();
    deviceNoticeTimer_.start();
}

// Two AF sets. Set 1 is stored under the old keys audio/output and
// audio/input, set 2 under audio/output2 and audio/input2. The buttons
// under AF select the active set (audio/af_set).
QString Radio::setDevice(int set, bool input) const {
    const QString key = QLatin1String(input ? "audio/input" : "audio/output") + QLatin1String(set == 2 ? "2" : "");
    return QSettings().value(key).toString();
}

void Radio::setSetDevice(int set, bool input, const QString& name) {
    const QString key = QLatin1String(input ? "audio/input" : "audio/output") + QLatin1String(set == 2 ? "2" : "");
    QSettings().setValue(key, name);
    if (set == afSet()) {
        applyAudioRoute(); // remembered and effective immediately
    }
    Q_EMIT devicesChanged();
    Q_EMIT statusChanged();
}

int Radio::afSet() const {
    return QSettings().value(QStringLiteral("audio/af_set"), 1).toInt() == 2 ? 2 : 1;
}

// Switching: speaker and microphone are reopened with the cards of the set.
void Radio::setAfSet(int set) {
    set = set == 2 ? 2 : 1;
    if (set == afSet()) {
        return;
    }
    const int before = afSet();
    QSettings().setValue(QStringLiteral("audio/af_set"), set);
    transmit_->switchAudioSet(before, set); // Audio section per set
    // AF volume per set: the remembered volume moves under af_set<n>/. If the new
    // set has none yet, the current one stays - as with the audio values. The
    // value from rx_settings is remembered, not the rig's: in a data mode the
    // rig manages the volume itself.
    {
        QSettings settings;
        const QString afKey = kRxGroup + QStringLiteral("/af_gain");
        const auto setKey = [](int n) { return QStringLiteral("af_set%1/rx_settings/af_gain").arg(n); };
        // Never moved: then the volume the rig currently reports (except in a data
        // mode), otherwise the old set would get the new one's when switching back.
        QVariant current = settings.value(afKey);
        if (!current.isValid() && !isDataMode(mode_)) {
            current = rx_.value(QStringLiteral("af_gain"));
        }
        if (current.isValid()) {
            settings.setValue(setKey(before), current);
        }
        const QVariant next = settings.value(setKey(set));
        if (next.isValid()) {
            settings.setValue(afKey, next);
            if (connected_) {
                setRx(QStringLiteral("af_gain"), next);
            }
        }
    }
    log::info(kLog, "AF-Set " + std::to_string(set) + ": " + outputDevice().toStdString() + " / " +
                        inputDevice().toStdString());
    applyAudioRoute();
    Q_EMIT devicesChanged();
    Q_EMIT statusChanged();
}

QString Radio::outputDevice() const {
    return setDevice(afSet(), false);
}

QString Radio::inputDevice() const {
    return setDevice(afSet(), true);
}

// Remembered in the active set and effective immediately.
void Radio::setOutputDevice(const QString& name) {
    setSetDevice(afSet(), false, name);
}

void Radio::setInputDevice(const QString& name) {
    setSetDevice(afSet(), true, name);
}

// -- Data path for USB-D/LSB-D ------------------------------------------------
// Separate sound cards for the data program; the audio bypasses EQ, gain,
// muting and compressor (in data operation the rig's transmit chain bypasses
// compressor, clipper, presence and high-pass).

// CW-D and CW-R-D likewise bypass the processing, but have their own
// sound cards: CW tone from a program such as MorseKeyer, receive audio to a
// CW decoder.
bool Radio::isDataAudioMode(const QString& mode) {
    return mode == QLatin1String("USB-D") || mode == QLatin1String("LSB-D") || isCwDataMode(mode);
}

// The data modes of the rig (DATA_MODES in PlutoTRX).
bool Radio::isDataMode(const QString& mode) {
    return isDataAudioMode(mode) || mode == QLatin1String("RADE") || mode == QLatin1String("RADE2");
}

bool Radio::isCwDataMode(const QString& mode) {
    return mode == QLatin1String("CW-D") || mode == QLatin1String("CW-R-D");
}

QString Radio::dataOutputDevice() const {
    return QSettings().value(QStringLiteral("audio/data_output")).toString();
}

QString Radio::dataInputDevice() const {
    return QSettings().value(QStringLiteral("audio/data_input")).toString();
}

void Radio::setDataOutputDevice(const QString& name) {
    QSettings().setValue(QStringLiteral("audio/data_output"), name);
    applyAudioRoute();
    Q_EMIT devicesChanged();
    Q_EMIT statusChanged();
}

void Radio::setDataInputDevice(const QString& name) {
    QSettings().setValue(QStringLiteral("audio/data_input"), name);
    applyAudioRoute();
    Q_EMIT devicesChanged();
}

QString Radio::cwDataOutputDevice() const {
    return QSettings().value(QStringLiteral("audio/cw_data_output")).toString();
}

QString Radio::cwDataInputDevice() const {
    return QSettings().value(QStringLiteral("audio/cw_data_input")).toString();
}

void Radio::setCwDataOutputDevice(const QString& name) {
    QSettings().setValue(QStringLiteral("audio/cw_data_output"), name);
    applyAudioRoute();
    Q_EMIT devicesChanged();
    Q_EMIT statusChanged();
}

void Radio::setCwDataInputDevice(const QString& name) {
    QSettings().setValue(QStringLiteral("audio/cw_data_input"), name);
    applyAudioRoute();
    Q_EMIT devicesChanged();
}

// Empty means: same as speaker or microphone respectively; kNoAudioDevice: no cable.
QString Radio::wantedOutput() const {
    const QString data = isCwDataMode(mode_) ? cwDataOutputDevice() : dataOutputDevice();
    return dataAudio_ && !data.isEmpty() ? data : outputDevice();
}

QString Radio::wantedInput() const {
    const QString data = isCwDataMode(mode_) ? cwDataInputDevice() : dataInputDevice();
    return dataAudio_ && !data.isEmpty() ? data : inputDevice();
}

void Radio::restartAudio() {
    if (transmit_) {
        transmit_->detachSpeaker();
    }
    if (audio_) {
        audio_->stop();
        audio_.reset();
    }
    startAudio();
    if (transmit_) {
        transmit_->attachSpeaker(audio_.get());
    }
}

void Radio::applyAudioRoute() {
    const bool data = connected_ && isDataAudioMode(mode_);
    const bool switched = data != dataAudio_;
    dataAudio_ = data;
    // From USB-D to CW-D the data path stays on, but switches the sound cards.
    const bool rerouted = data && (wantedOutput() != openOutput_ || wantedInput() != openInput_);
    if (transmit_) {
        transmit_->setDataMode(data);
    }
    applyDataInputLevel(); // USB-D <-> CW-D: different fixed level
    applyAfMute();
    applyAuxListen(); // never into the data program
    if (connected_ && client_) {
        if (wantedOutput() != openOutput_) {
            restartAudio();
        } else if (switched && audio_) {
            audio_->setMuted(mutedWanted_ && !dataAudio_);
        }
        if (transmit_ && wantedInput() != openInput_) {
            openInput_ = wantedInput();
            transmit_->setMicDeviceName(openInput_.toStdString());
        }
    }
    if (switched || rerouted) {
        log::info(kLog, data ? "Datenweg (" + mode_.toStdString() + "): " + wantedInput().toStdString() +
                                   " -> Rig -> " + wantedOutput().toStdString()
                             : std::string("Datenweg aus: Mikrofon und Lautsprecher"));
        Q_EMIT devicesChanged();
    }
}

void Radio::startAudio() {
    if (options_.noAudio || !client_) {
        return;
    }
    // On the network a larger reserve, like LogRunner (NET_PLAYOUT_PREFILL_S = 0.3 s).
    const bool net = dynamic_cast<RemoteRig*>(client_.get()) != nullptr;
    tci_->setNetwork(net);
    AudioOut::Source source = [client = client_.get(), tci = tci_.get(), recorder = recorder_.get(),
                               transcriber = transcriber_.get(), cwReader = cwReader_.get(), hamdrm = hamdrm_.get(),
                               altModem = altModem_.get(), listen = &auxListen_,
                               aux = AuxFeed(&auxCables_.taps())](double timeoutS) mutable {
        std::string pcm = client->readAudio(timeoutS);
        // Recording and transcription keep the main receiver, also while a memory
        // receive window is heard.
        recorder->feed(pcm);
        transcriber->feed(pcm);
        cwReader->feed(pcm);
        hamdrm->feed(pcm);
        altModem->feed(pcm);
        tci->feedRx(pcm);
        return aux.replace(*client, listen->load(), std::move(pcm));
    };
    audio_ = std::make_unique<AudioOut>(std::move(source), options_.nullAudio, net ? 300 : 120, net ? 1500 : 500,
                                        wantedOutput().toStdString());
    openOutput_ = wantedOutput();
    audio_->setMuted(mutedWanted_ && !dataAudio_);
    applyAfMute();
    try {
        audio_->start();
    } catch (const std::exception& failure) {
        // Without a sound card the waterfall remains - that is no reason to give up.
        log::warning(kLog, failure.what());
        setError(QString::fromStdString(failure.what()));
        audio_.reset();
    }
}

void Radio::setAuxListen(int slot) {
    auxListenWanted_ = slot >= 0 && slot < int(auxOpen_.size()) && auxOpen_[std::size_t(slot)] ? slot : -1;
    applyAuxListen();
}

void Radio::applyAuxListen() {
    const int slot = dataAudio_ ? -1 : auxListenWanted_;
    if (auxListen_.exchange(slot) != slot) {
        Q_EMIT auxListeningChanged();
    }
}

QStringList Radio::memoryRxOutputs() const {
    const QSettings settings;
    QStringList out;
    for (std::size_t slot = 0; slot < AuxCables::kSlots; ++slot) {
        out << settings.value(kMemoryRxOutputKey.arg(slot + 1)).toString();
    }
    return out;
}

void Radio::setMemoryRxOutput(int slot, const QString& name) {
    if (slot < 0 || slot >= int(AuxCables::kSlots)) {
        return;
    }
    QSettings().setValue(kMemoryRxOutputKey.arg(slot + 1), name);
    syncAuxCables();
    Q_EMIT devicesChanged();
}

void Radio::setMemoryReceivers(const QVariantList& receivers) {
    const bool counted = receivers.size() != memoryReceivers_.size();
    memoryReceivers_ = receivers;
    if (counted) {
        syncMemoryTci();
    }
}

QVariantList Radio::memoryRxTci() const {
    const QSettings settings;
    QVariantList out;
    for (std::size_t slot = 0; slot < memoryTci_.size(); ++slot) {
        QVariantMap entry = memoryTci_[slot].server->status();
        if (!memoryTci_[slot].server->running()) {
            entry.insert(QStringLiteral("port"),
                         settings.value(kMemoryRxTciPortKey.arg(slot + 1), kMemoryRxTciPort + int(slot)));
        }
        if (!memoryTci_[slot].port) {
            entry.insert(QStringLiteral("error"), QString()); // of an attempt that is over
        }
        entry.insert(QStringLiteral("enabled"), settings.value(kMemoryRxTciOnKey.arg(slot + 1), false).toBool());
        out << entry;
    }
    return out;
}

void Radio::setMemoryRxTci(int slot, bool on, int port) {
    if (slot < 0 || slot >= int(memoryTci_.size())) {
        return;
    }
    QSettings settings;
    settings.setValue(kMemoryRxTciOnKey.arg(slot + 1), on);
    settings.setValue(kMemoryRxTciPortKey.arg(slot + 1), port);
    memoryTci_[std::size_t(slot)].port.reset(); // try again, also on the same port
    syncMemoryTci();
    Q_EMIT memoryRxTciChanged();
}

void Radio::syncMemoryTci() {
    const QSettings settings;
    for (std::size_t slot = 0; slot < memoryTci_.size(); ++slot) {
        MemoryTci& entry = memoryTci_[slot];
        std::optional<int> wanted;
        if (qsizetype(slot) < memoryReceivers_.size() &&
            settings.value(kMemoryRxTciOnKey.arg(slot + 1), false).toBool()) {
            wanted = settings.value(kMemoryRxTciPortKey.arg(slot + 1), kMemoryRxTciPort + int(slot)).toInt();
        }
        if (wanted == entry.port && (wanted || !entry.server->running())) {
            continue;
        }
        entry.port = wanted;
        if (wanted) {
            entry.server->start(std::uint16_t(*wanted));
        } else {
            entry.server->stop();
        }
    }
    Q_EMIT memoryRxTciChanged();
}

void Radio::syncAuxCables() {
    if (!client_ || !connected_ || options_.noAudio) {
        auxCables_.stop();
        return;
    }
    const QStringList chosen = memoryRxOutputs();
    std::vector<std::string> present;
    for (const QString& name : outputDevices_) {
        present.push_back(name.toStdString());
    }
    AuxCables::Wanted wanted;
    for (std::size_t slot = 0; slot < wanted.size(); ++slot) {
        wanted[slot].listener = auxOpen_[slot] && memoryTci_[slot].server->clients() > 0;
        const std::string name = chosen[qsizetype(slot)].toStdString();
        // A card that is not there waits until the list has it again.
        if (auxOpen_[slot] && !name.empty() && (options_.nullAudio || hasAudioDevice(present, name))) {
            wanted[slot].device = name;
        }
    }
    auxCables_.sync(*client_, wanted, options_.nullAudio, dynamic_cast<RemoteRig*>(client_.get()) != nullptr);
}

void Radio::setError(const QString& text) {
    if (text != errorText_) {
        errorText_ = text;
        Q_EMIT errorTextChanged();
    }
}

bool Radio::attempt(const std::function<void()>& action) {
    if (!client_ || !connected_) {
        setError(QStringLiteral("Das Rig ist nicht offen."));
        return false;
    }
    try {
        action();
        setError({});
        return true;
    } catch (const rig::RigException& error) {
        setError(QString::fromStdString(error.what()));
    } catch (const std::exception& error) {
        setError(QString::fromStdString(error.what()));
    }
    return false;
}

// -- Opening and closing -----------------------------------------------------

void Radio::open() {
    if (busy_ || connected_) {
        return;
    }
    if (pttChecking_) {
        setError(QStringLiteral("Der PTT-Ausgang wird gerade geprüft. Gleich noch einmal verbinden."));
        return;
    }
    if (!registration_.value(QStringLiteral("usable"), true).toBool()) {
        // Without a valid registration (or after the beta has expired) the device stays closed.
        setError(QStringLiteral("StyXmtr ist nicht registriert - siehe Startfenster."));
        return;
    }
    if (targetFromRadio_ && profiles_.active().link != RadioProfile::Link::Synth && uri() == QLatin1String("synth:")) {
        setError(QStringLiteral("Dem Radio fehlt die Adresse (Einstellungen > Radio)."));
        return;
    }
    if (webRadio() && !RadioProfiles::webOffered()) {
        setError(QStringLiteral("Diese Fassung von StyXmtr empfängt nicht über einen Web-SDR."));
        return;
    }
    if (opener_.joinable()) {
        opener_.join();
    }
    busy_ = true;
    Q_EMIT busyChanged();
    setError({});
    try {
        auto sink = [this](Value sweep) { onSweep(std::move(sweep)); };
        if (webRadio()) {
            const QString address =
                savedLocalUri().mid(RadioProfiles::addressPrefix(RadioProfiles::Device::Web).size()).trimmed();
            const auto moved = [this] { QMetaObject::invokeMethod(this, [this] { refresh(); }, Qt::QueuedConnection); };
            const auto notice = [this](const QString& what) {
                QMetaObject::invokeMethod(this, [this, what] { setError(what); }, Qt::QueuedConnection);
            };
            hub_.reset();
            client_ = std::make_unique<LocalRig>(std::make_shared<WebRig>(address, savedToken(), sink, moved, notice));
        } else if (remoteAddress_.isEmpty()) {
            // Compute here: without a uri on the simulated transponder, never
            // on the Pluto without being asked.
            Value config = config_;
            applyPowerMax(config, powerMaxDbm());
            applyTxBuffer(config, txBufferMs());
            applySampleRate(config, sampleRateHz());
            applyStation(config); // LNB and calibration from the settings
            warnCalibrationRate(config);
            applyTransmitter(config);
            applyPttRelay(config, storedRelays()); // IO control: the modules at this PC
            if (textOf(config.get("uri")).isEmpty()) {
                config.set("uri", Value::string("synth:"));
            }
            if (shareWanted_) {
                // Shared: one rig, many views - the first one is ours.
                hub_ = rig::RigHub::create(config, mayTransmit());
                client_ = std::make_unique<LocalRig>(hub_->attach(sink, "StyXmtr", mayTransmit(), true));
            } else {
                hub_.reset();
                client_ = std::make_unique<LocalRig>(config, sink, mayTransmit());
            }
        } else {
            // On the network the service opens the uri we pass. After a start
            // straight into "service on the network" none was set, and the
            // service answered "Keine Geräteadresse" (19 Dec 2026): then the
            // Pluto address saved under "Pluto direkt (USB oder Netzwerk)" goes along.
            Value config = config_;
            if (textOf(config.get("uri")).isEmpty()) {
                config.set("uri", Value::string(savedLocalUri().toStdString()));
            }
            applyPowerMax(config, powerMaxDbm());
            applyTxBuffer(config, txBufferMs());
            applySampleRate(config, sampleRateHz());
            applyStation(config); // LNB and calibration from the settings
            applyTransmitter(config);
            applyPttRelay(config, storedRelays(true)); // the service keys the modules at its computer
            client_ = std::make_unique<RemoteRig>(remoteAddress_.toStdString(), token_.toStdString(), config, sink,
                                                  mayTransmit());
        }
    } catch (const std::exception& error) {
        opened(QString::fromStdString(error.what()));
        return;
    }
    RigClient* client = client_.get();
    opener_ = std::thread([this, client] {
        QString error;
        try {
            client->open();
        } catch (const std::exception& failure) {
            error = QString::fromStdString(failure.what());
        }
        QMetaObject::invokeMethod(this, [this, error] { opened(error); }, Qt::QueuedConnection);
    });
}

void Radio::opened(const QString& error) {
    if (opener_.joinable()) {
        opener_.join();
    }
    busy_ = false;
    Q_EMIT busyChanged();
    if (!error.isEmpty()) {
        log::error(kLog, "Rig öffnet nicht: " + error.toStdString());
        if (client_) {
            client_->close();
            client_.reset();
        }
        setError(error);
        return;
    }
    connected_ = true;
    // The clock correction is in the Pluto now; its values from before are stale.
    xoWritePending_ = false;
    health_.clear();
    healthDue_ = true;
    Q_EMIT xoChanged();
    // Ask this remote end anew: a query that broke off with the last connection
    // says nothing about what the new one knows. Without this the beacon, and with
    // it the S9 line and the S-meter, stayed away until the program was restarted.
    beaconAsked_ = true;
    textAsked_ = true;
    multimediaAsked_ = true;
    try {
        describe_ = textOf(client_->get("describe"));
    } catch (const std::exception&) {
        describe_.clear(); // a service without describe is no reason to give up
    }
    auto* remote = dynamic_cast<RemoteRig*>(client_.get());
    serviceVersion_ = remote != nullptr ? QString::fromStdString(remote->serviceVersion()) : QString();
    if (relaysOnService()) {
        refreshPttRelays(); // only now can the service say which modules it has
    }
    startAudio();
    Q_EMIT connectedChanged();
    if (shareWanted_ && hub_) {
        startShare();
    }
    openInput_ = wantedInput();
    transmit_->setMicDeviceName(openInput_.toStdString());
    transmit_->attach(client_.get(), audio_.get());
    tci_->attach(client_.get());
    restoreRig();
    restoreScope();
    refresh(); // sets the data path for the remembered mode
    keepMode(); // as remembered
    if (remote != nullptr && hearsNoOwnSignal() && !remote->has("simplex")) {
        setError(QStringLiteral("Die StyXmtr-Bridge ist älter und kennt kein Simplex: Der Empfang läuft beim Senden "
                                "weiter. Bitte dort StyXmtr aktualisieren."));
    }
    meterTimer_.start();
    updateViewTimer();
}

void Radio::close() {
    if (tuneSaveTimer_.isActive()) {
        saveTuning(); // do not lose the queued frequency
    }
    meterTimer_.stop();
    if (recorder_->recordingNow()) {
        recorder_->toggleRecord(); // without a device there is no more receive audio: stop and save
    }
    viewTimer_.stop();
    stopShare(); // first: the guests leave before the device closes
    if (transmit_) {
        transmit_->detach(); // first: the microphone passes audio on to the rig
    }
    if (tci_) {
        tci_->detach(); // first: its reader fetches I/Q from the rig
    }
    if (audio_) {
        audio_->stop(); // first: the feeder thread reads from the rig
        audio_.reset();
    }
    auxCables_.stop(); // likewise
    if (client_) {
        client_->close();
        client_.reset();
    }
    {
        std::lock_guard lock(sweepMutex_);
        sweeps_.clear();
    }
    if (!detailView_.isEmpty() || !beaconView_.isEmpty()) {
        detailView_.clear();
        beaconView_.clear();
        Q_EMIT viewsChanged();
    }
    // A new connection is a new rig: the windows open their slots again.
    auxOpen_.fill(false);
    auxListenWanted_ = -1;
    applyAuxListen();
    if (!auxSlots_.isEmpty()) {
        auxSlots_.clear();
        Q_EMIT auxChanged();
    }
    openOutput_.clear();
    openInput_.clear();
    if (dataAudio_) {
        dataAudio_ = false;
        if (transmit_) {
            transmit_->setDataMode(false);
        }
        Q_EMIT devicesChanged();
    }
    if (linkCheck_.slow() || linkCheck_.measuredHz() > 0.0 || txLinkCheck_.slow() || txLinkCheck_.measuredHz() > 0.0) {
        linkCheck_.reset();
        txLinkCheck_.reset();
        Q_EMIT linkChanged();
    }
    qtocTimer_.stop();
    if (!qtocHeard_.isEmpty()) {
        qtocHeard_.clear();
        Q_EMIT qtocChanged();
    }
    resetServiceGpo(); // the service drops them with the connection
    if (connected_) {
        connected_ = false;
        Q_EMIT connectedChanged();
        Q_EMIT xoChanged(); // the field shows the remembered value again
    }
}

// -- Commands -----------------------------------------------------------------

namespace {

// Where does the time of a tuning step go? On the Pi one took 51 ms median
// (measured via rigctld). Only in the GUI thread; set during a step,
// otherwise nullptr.
struct TuneTrace {
    std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
    std::string parts;
    double total = 0.0;
    void mark(const char* name) {
        const auto now = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - last).count();
        last = now;
        total += ms;
        parts += std::string(parts.empty() ? "" : ", ") + name + " " + std::to_string(int(std::lround(ms)));
    }
};
TuneTrace* tuneTrace = nullptr;

void traceMark(const char* name) {
    if (tuneTrace != nullptr) {
        tuneTrace->mark(name);
    }
}

} // namespace

void Radio::setFrequency(double hz, bool jump) {
    if (!std::isfinite(hz)) {
        return;
    }
    TuneTrace trace;
    tuneTrace = &trace;
    if (attempt([&] {
            std::vector<Value> args{Value::integer(std::llround(hz))};
            if (jump) {
                args.push_back(Value::boolean(true));
            }
            client_->call("set_frequency", args);
        })) {
        trace.mark("set_frequency");
        if (jump) {
            // The section may have moved (PlutoRig::followZoomAfterVfoJump):
            // read it back and remember it, as in setVfo.
            refresh();
            if (scope_.contains(QStringLiteral("scope_zoom_pos"))) {
                QSettings().setValue(QStringLiteral("scope/scope_zoom_pos"),
                                     scope_.value(QStringLiteral("scope_zoom_pos")));
            }
        } else {
            refreshTuning();
        }
    }
    tuneTrace = nullptr;
    // Slow steps go to the log, at most one per second.
    static auto lastLog = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (trace.total > 30.0 && now - lastLog > std::chrono::seconds(1)) {
        lastLog = now;
        log::info(kLog, "Abstimmschritt " + std::to_string(int(std::lround(trace.total))) + " ms: " + trace.parts);
    }
}

double Radio::turnTo(double hz) {
    const RadioProfile& radio = profiles_.active();
    const double over = bands::reachOf(uri().toStdString()).turnedHz(frequencyHz_, hz);
    // Not to a side that the receive range of the radio leaves out.
    const double to = radio.lowMhz * 1e6 <= over && over <= radio.highMhz * 1e6 ? over : hz;
    setFrequency(to);
    return to;
}

void Radio::tuneSteps(int steps) {
    if (steps == 0 || frequencyHz_ <= 0.0) {
        return;
    }
    const double step = stepHz_;
    // Off the grid, the first step goes to the next grid point in the
    // direction of rotation - like a VFO knob.
    const double base = steps > 0 ? std::floor(frequencyHz_ / step) : std::ceil(frequencyHz_ / step);
    turnTo((base + double(steps)) * step);
    noteTuningStep(step);
}

void Radio::noteTuningStep(double stepHz) {
    if (connected_ && stepHz > 0.0 && stepHz <= 100.0) {
        Q_EMIT fineTuning();
    }
}

namespace {

double planPieceAt(double hz) {
    const bandplan::Piece* piece = bandplan::pieceAt(hz);
    return piece != nullptr ? piece->lowHz : 0.0;
}

} // namespace

void Radio::setFollowBandplan(bool on) {
    if (on == followBandplan_) {
        return;
    }
    followBandplan_ = on;
    QSettings().setValue(kFollowBandplanKey, on);
    planTimer_.stop();
    if (on) {
        planHz_ = frequencyHz_;
        planPiece_ = -1.0; // at once for where the VFO is
        applyBandplan();
    }
    Q_EMIT followBandplanChanged();
}

QVariantList Radio::bandPlan(const QString& band) const {
    QVariantList out;
    const std::string key = band.toStdString(); // named: GCC takes a temporary for a dangling reference
    for (const bandplan::Piece& piece : bandplan::planFor(key)) {
        out << QVariant(QVariantList{piece.lowHz, piece.highHz, QString::fromStdString(piece.kind),
                                     QString::fromStdString(piece.name)});
    }
    return out;
}

void Radio::keepMode() {
    planTimer_.stop();
    planHz_ = frequencyHz_;
    planPiece_ = planPieceAt(frequencyHz_);
}

void Radio::watchBandplan() {
    if (!followBandplan_ || !connected_ || frequencyHz_ == planHz_) {
        return;
    }
    planHz_ = frequencyHz_;
    if (planPieceAt(frequencyHz_) == planPiece_) {
        planTimer_.stop();
    } else if (modeChosen_.isValid() && modeChosen_.elapsed() < kBandplanRestMs) {
        keepMode(); // a program sets the mode first and then the frequency
    } else {
        planTimer_.start();
    }
}

void Radio::applyBandplan() {
    // Both come back here when they are over, the calibration with the mode from before.
    if (!followBandplan_ || !connected_ || transmit_->onAir() || !txCalibrationRestore_.isEmpty()) {
        return;
    }
    const double at = planPieceAt(frequencyHz_);
    if (at == planPiece_) {
        return;
    }
    planPiece_ = at;
    const bandplan::Piece* piece = bandplan::pieceAt(frequencyHz_);
    if (piece == nullptr || bandplan::suits(mode_.toStdString(), piece->mode)) {
        return;
    }
    const QString mode = QString::fromStdString(piece->mode);
    if (modes().contains(mode)) {
        log::info(kLog, "Bandplan: " + piece->mode);
        changeMode(mode);
    }
}

void Radio::setMode(const QString& mode) {
    modeChosen_.start();
    changeMode(mode);
    keepMode();
}

void Radio::changeMode(const QString& mode) {
    // FreeDV on QO-100: selecting RADE or RADE V2 lands with VFO A on the
    // calling frequency, split off. Always; the checkbox under FreeDV only
    // switches the marker above the waterfall. Only when switching into it,
    // not RADE <-> RADE2. If FreeDV is enabled for the whole NB transponder,
    // the frequency stays.
    const bool toCalling = isRade(mode) && !isRade(mode_) && !radeWholeNb() &&
                           band_.value(QStringLiteral("band")).toString() == QLatin1String("qo100");
    if (attempt([&] {
            client_->call("set_rig_mode", {Value::string(mode.toStdString())});
            if (toCalling) {
                if (vfo_.value(QStringLiteral("split")).toBool()) {
                    client_->call("set_vfo", {Value::string("split"), Value::boolean(false)});
                    QSettings().setValue(kVfoGroup + QStringLiteral("/split"), false);
                }
                if (vfo_.value(QStringLiteral("vfo")).toString() != QLatin1String("a")) {
                    client_->call("set_vfo", {Value::string("vfo_a"), Value::null()});
                }
                client_->call("set_frequency", {Value::integer(std::llround(kRadeCallingHz))});
                inDigi_ = true;
                log::info(kLog, "RADE: Anruffrequenz 10489,640 MHz");
            }
            // In USB-D, LSB-D, CW-D and CW-R-D start without RIT and XIT: the
            // data program calculates with the displayed frequency. Afterwards
            // both may be switched on again. The rig itself sets SQL to off when
            // entering (DATA_MEMO).
            if (isDataAudioMode(mode) && !isDataAudioMode(mode_)) {
                for (const char* key : {"rit", "xit"}) {
                    if (vfo_.value(QLatin1String(key)).toBool()) {
                        client_->call("set_vfo", {Value::string(key), Value::boolean(false)});
                        QSettings().setValue(kVfoGroup + QLatin1Char('/') + QLatin1String(key), false);
                    }
                }
            }
        })) {
        refresh();
    }
}

bool Radio::radeWholeNb() const {
    return QSettings().value(QStringLiteral("rade/whole_nb"), false).toBool();
}

void Radio::setRadeWholeNb(bool on) {
    if (on != radeWholeNb()) {
        QSettings().setValue(QStringLiteral("rade/whole_nb"), on);
        Q_EMIT radeWholeNbChanged();
    }
}

// According to the band plan FreeDV belongs in the DIGI segment. If the VFO leaves it
// in RADE or RADE V2, the mode switches to USB.
// Only when leaving: whoever selects RADE outside QO-100 stays with it.
// With the checkbox under Radio the whole NB transponder applies.
bool Radio::radeLeftDigi() {
    const bool whole = radeWholeNb();
    const double low = whole ? kNbLowHz : kDigiLowHz;
    const double high = whole ? kNbHighHz : kDigiHighHz;
    const bool inside = frequencyHz_ >= low && frequencyHz_ <= high;
    const bool left = inDigi_ && !inside && isRade(mode_);
    inDigi_ = inside;
    if (left) {
        log::info(kLog, std::string(whole ? "RADE ausserhalb NB-Transponder (" : "RADE ausserhalb DIGI (") +
                            std::to_string(std::llround(frequencyHz_)) + " Hz): USB");
        client_->call("set_rig_mode", {Value::string("USB")});
    }
    return left;
}

void Radio::setRx(const QString& key, const QVariant& value) {
    if (attempt([&] { client_->call("set_rx", {Value::string(key.toStdString()), fromVariant(value)}); })) {
        // In a data mode the rig manages filter, NR, notch, squelch, AGC and
        // volume itself and restores the previous values when leaving - only the
        // others are remembered there, otherwise they would replace the values for USB.
        const bool dataManaged = isDataMode(mode_) &&
                                 (key == QLatin1String("filter") || key == QLatin1String("nr_mode") ||
                                  key == QLatin1String("squelch") || key == QLatin1String("squelch_on") ||
                                  key == QLatin1String("auto_notch") || key == QLatin1String("agc") ||
                                  key == QLatin1String("dsp_agc") || key == QLatin1String("dsp_gain") ||
                                  key == QLatin1String("af_gain"));
        if (rememberRx(key) && !dataManaged) {
            QSettings().setValue(kRxGroup + QLatin1Char('/') + key, value);
        }
        refresh();
        // Switched off, the rig goes on with the gain of the AGC: that is the value now.
        if (key == QLatin1String("dsp_agc") && !dataManaged && rx_.value(key).toString() == QLatin1String("off")) {
            QSettings().setValue(kRxGroup + QStringLiteral("/dsp_gain"), rx_.value(QStringLiteral("dsp_gain")));
        }
        if (key == QLatin1String("antenna") && rx_.contains(QStringLiteral("antennas"))) {
            QSettings().setValue(QStringLiteral("station/rx_antenna"),
                                 rx_.value(QStringLiteral("antennas")).toString());
        }
    }
}

// After opening: mode, frequency, receive, VFO, auto RIT and beacon as they
// were last time. Whatever the rig rejects is only noted.
void Radio::restoreRig() {
    QSettings settings;
    const auto tryCall = [](const std::string& what, const std::function<void()>& call) {
        try {
            call();
            return true;
        } catch (const std::exception& error) {
            log::info(kLog, "Gemerkte Einstellung " + what + " abgelehnt: " + error.what());
            return false;
        }
    };
    // RADE V1 and V2 are not yet a standard in amateur radio: never remembered,
    // the start then comes up in USB. Also for a RADE entry from an earlier
    // version.
    const QString mode = startMode(settings.value(kModeKey).toString());
    const auto setMode = [&] {
        if (!mode.isEmpty()) {
            tryCall("Betriebsart", [&] { client_->call("set_rig_mode", {Value::string(mode.toStdString())}); });
        }
    };
    // A data mode (USB-D, LSB-D, RADE) only after the receive values: when entering,
    // the rig remembers the previous values and sets filter, NR, notch, squelch and
    // AGC to the data defaults (DATA_MEMO). When the remembered USB values came
    // afterwards, RADE ran with noise reduction - unintelligible.
    // The other modes first, because a change AM/FM <-> SSB resets the filter width.
    const bool dataMode = isDataMode(mode);
    if (!dataMode) {
        setMode();
    }
    const double hz = settings.value(kFrequencyKey, 0.0).toDouble();
    if (hz > 0.0 && std::isfinite(hz)) {
        const auto tune = [&](double to) {
            return tryCall("Frequenz", [&] { client_->call("set_frequency", {Value::integer(std::llround(to))}); });
        };
        // Out of reach of this radio: where its range begins (requested by the author, 31 Dec 2026).
        const RadioProfile& radio = profiles_.active();
        // A Web-SDR knows its range itself and stays where it starts.
        if (!tune(hz) && targetFromRadio_ && radio.link != RadioProfile::Link::Synth && !webRadio()) {
            const double start = bands::reachOf(uri().toStdString()).startHz(std::ceil(radio.lowMhz * 1e6 - 0.5));
            log::info(kLog, "VFO auf die Anfangsfrequenz des Radios: " + numtext::mhz(start, 6) + " MHz");
            tune(start);
        }
    }
    for (const QString& group : {kRxGroup, kVfoGroup}) {
        settings.beginGroup(group);
        const char* call = group == kRxGroup ? "set_rx" : "set_vfo";
        for (const QString& key : settings.childKeys()) {
            if (group == kRxGroup ? !rememberRx(key) : !rememberVfo(key)) {
                continue;
            }
            const QVariant value = settings.value(key);
            tryCall(key.toStdString(),
                    [&] { client_->call(call, {Value::string(key.toStdString()), fromStored(value)}); });
        }
        settings.endGroup();
    }
    if (dataMode) {
        setMode();
    }
    if (settings.contains(kAutoRitKey) && client_->has("auto_rit_set")) {
        const bool on = settings.value(kAutoRitKey).toBool();
        tryCall("Auto-RIT", [&] { client_->call("auto_rit_set", {Value::boolean(on)}); });
    }
    const QVariantList pin = settings.value(kBeaconPinKey).toList();
    if (pin.size() == 2 && client_->has("pin_beacon")) {
        tryCall("Bake", [&] {
            client_->call("pin_beacon", {Value::number(pin[0].toDouble()), Value::number(pin[1].toDouble())});
        });
    }
    applyQtocDecode();
}

void Radio::setScope(const QString& key, const QVariant& value) {
    // Speed applies only to the waterfall: the rig stays at "mid", the user
    // interface writes the lines faster or slower.
    if (key == QLatin1String("scope_speed")) {
        const QString speed = value.toString();
        if (speed != QLatin1String("fast") && speed != QLatin1String("mid") && speed != QLatin1String("slow")) {
            setError(QStringLiteral("Unbekannte Geschwindigkeit: ") + speed);
            return;
        }
        QSettings().setValue(QStringLiteral("scope/scope_speed"), speed);
        if (scope_.contains(QStringLiteral("scope_speed"))) {
            scope_.insert(QStringLiteral("scope_speed"), speed);
            Q_EMIT scopeChanged();
        }
        return;
    }
    if (key == QLatin1String("scope_moving")) {
        // While the zoom bar is dragged: coarse for the time being. Not a setting,
        // so nothing is remembered and nothing needs to be read back.
        attempt([&] { client_->call("set_scope", {Value::string(key.toStdString()), fromVariant(value)}); });
        return;
    }
    if (attempt([&] { client_->call("set_scope", {Value::string(key.toStdString()), fromVariant(value)}); })) {
        // Remembered as in LogRunner, so that the waterfall looks the same after a restart.
        // Not Hold: a frozen waterfall after the start looks like a fault.
        // scope_zoom_vfo is a command: what is remembered is the position it produces.
        if (key != QLatin1String("scope_hold") && key != QLatin1String("scope_zoom_vfo")) {
            QSettings().setValue(QStringLiteral("scope/") + key, value);
        }
        refresh();
        if (key == QLatin1String("scope_zoom_vfo") && scope_.contains(QStringLiteral("scope_zoom_pos"))) {
            QSettings().setValue(QStringLiteral("scope/scope_zoom_pos"),
                                 scope_.value(QStringLiteral("scope_zoom_pos")));
        }
    }
}

// Set the remembered waterfall settings again after opening. Whatever the
// remote end rejects (an older service, a step it does not know) is
// forgotten instead of being reported as an error every time.
void Radio::restoreScope() {
    QSettings settings;
    settings.beginGroup(QStringLiteral("scope"));
    settings.remove(QStringLiteral("scope_hold")); // remembered by older versions, no longer valid
    const QStringList keys = settings.childKeys();
    try {
        client_->call("set_scope", {Value::string("scope_speed"), Value::string("mid")}); // see setScope
    } catch (const std::exception&) {
        // a rig without Speed: then there is nothing to hold on to
    }
    for (const QString& key : keys) {
        if (key == QLatin1String("scope_speed")) {
            continue; // belongs to the waterfall, not to the rig
        }
        try {
            client_->call("set_scope", {Value::string(key.toStdString()), fromStored(settings.value(key))});
        } catch (const std::exception& error) {
            log::info(kLog, "Gemerkte Einstellung " + key.toStdString() + " abgelehnt: " + error.what());
            settings.remove(key);
        }
    }
}

void Radio::setVfo(const QString& key, const QVariant& value) {
    if (attempt([&] {
            client_->call("set_vfo",
                          {Value::string(key.toStdString()), value.isValid() ? fromVariant(value) : Value::null()});
        })) {
        if (rememberVfo(key) && value.isValid()) {
            QSettings().setValue(kVfoGroup + QLatin1Char('/') + key, value);
        }
        refresh();
        // A VFO button may move the zoom section (PlutoRig::followZoomAfterVfoJump):
        // remember where it is now, as after a double click on the bar.
        if (scope_.contains(QStringLiteral("scope_zoom_pos"))) {
            QSettings().setValue(QStringLiteral("scope/scope_zoom_pos"),
                                 scope_.value(QStringLiteral("scope_zoom_pos")));
        }
    }
}

bool Radio::canSetOtherVfo() const {
    return client_ && connected_ && client_->has("set_vfo_frequency") &&
           vfo_.contains(otherVfo() + QStringLiteral("_hz"));
}

QString Radio::otherVfo() const {
    return vfo_.value(QStringLiteral("vfo")).toString() == QLatin1String("b") ? QStringLiteral("freq_a")
                                                                              : QStringLiteral("freq_b");
}

void Radio::setOtherVfoHz(double hz) {
    if (!std::isfinite(hz)) {
        return;
    }
    const std::string name = otherVfo() == QLatin1String("freq_a") ? "a" : "b";
    if (attempt([&] { client_->call("set_vfo_frequency", {Value::string(name), Value::number(std::round(hz))}); })) {
        refreshVfo();
    }
}

void Radio::autoVfoStart() {
    if (attempt([&] { client_->call("auto_vfo_start"); })) {
        refreshVfo();
    }
}

void Radio::autoVfoCancel() {
    if (attempt([&] { client_->call("auto_vfo_cancel"); })) {
        refreshVfo();
    }
}

void Radio::setPanelsShown(const QVariantMap& shown) {
    panelsShown_ = shown;
}

void Radio::updateViewTimer() {
    if ((detailPolled() || beaconViewWanted_ || auxWanted()) && connected_) {
        if (!viewTimer_.isActive()) {
            viewTimer_.start();
        }
    } else {
        viewTimer_.stop();
    }
}

void Radio::setFineView(double ifViewHz) {
    fineIfViewHz_ = std::isfinite(ifViewHz) ? std::max(0.0, ifViewHz) : 0.0;
    updateViewTimer();
    if (!detailPolled() && !detailView_.isEmpty()) {
        detailView_.clear();
        Q_EMIT viewsChanged();
    }
}

void Radio::setViewsWanted(bool detail, bool beacon) {
    detailWanted_ = detail;
    beaconViewWanted_ = beacon;
    updateViewTimer();
    if (!detailPolled() || !beacon) {
        if (!detailPolled()) {
            detailView_.clear();
        }
        if (!beacon) {
            beaconView_.clear();
        }
        Q_EMIT viewsChanged();
    }
}

// Detail view every round (100 ms), the beacon view every second one. If the
// remote end does not know a query, the view stays empty - not a connection error.
// Meters, Detail and band scope each on a clock of their own meant a frame of the whole
// window for each of them, 27 per second instead of 12. While sweeps arrive, a poll
// therefore waits for the next one and shares its frame, by one interval at most.
void Radio::pollWithSweep(bool& due, void (Radio::*poll)()) {
    constexpr qint64 kSweepsFlowMs = 150;
    if (!due && sinceSweep_.isValid() && sinceSweep_.elapsed() < kSweepsFlowMs) {
        due = true;
        return;
    }
    due = false;
    (this->*poll)();
}

void Radio::pollViews() {
    if (!client_ || !connected_) {
        return;
    }
    bool changed = false;
    if (detailPolled()) {
        // An open detail view keeps its span; the fine tuning view alone asks for its own.
        const double ifView = detailWanted_ ? detailIfViewHz_ : fineIfViewHz_;
        try {
            detailView_ = toVariant(
                              client_->call("read_detail_view", {Value::integer(waveDivMs_), Value::number(ifView),
                                                                 Value::number(detailAudioViewHz_)}))
                              .toMap();
            changed = true;
        } catch (const std::exception& error) {
            detailWanted_ = false;
            fineIfViewHz_ = 0.0;
            detailView_.clear();
            log::info(kLog, std::string("Detailansicht nicht abfragbar: ") + error.what());
        }
    }
    if (beaconViewWanted_ && (++viewCount_ % 2 == 0)) {
        try {
            beaconView_ = toVariant(client_->call("read_beacon_view")).toMap();
            changed = true;
        } catch (const std::exception& error) {
            beaconViewWanted_ = false;
            beaconView_.clear();
            log::info(kLog, std::string("Bakenbild nicht abfragbar: ") + error.what());
        }
    }
    if (changed) {
        Q_EMIT viewsChanged();
    }
    // The memory receive windows every second round (200 ms): up to five calls,
    // over the network each one a round trip.
    if (auxWanted() && ++auxTick_ % 2 == 0) {
        pollAux();
    }
}

// -- Memory receive windows -----------------------------------------------------

bool Radio::auxAvailable() const {
    return client_ && connected_ && client_->has("aux_open");
}

bool Radio::auxWanted() const {
    return std::find(auxOpen_.begin(), auxOpen_.end(), true) != auxOpen_.end();
}

void Radio::auxOpen(int slot, const QVariantMap& memory) {
    if (slot < 0 || slot >= int(auxOpen_.size()) || !auxAvailable()) {
        return;
    }
    const auto value = [&memory](const char* key) {
        const QVariant v = memory.value(QString::fromLatin1(key));
        return v.isValid() && !v.isNull() ? fromVariant(v) : Value::null();
    };
    const bool done = attempt([&] {
        client_->call(
            "aux_open",
            {Value::integer(slot), fromVariant(memory.value(QStringLiteral("hz"))),
             fromVariant(memory.value(QStringLiteral("mode"))), value("filter"), value("filter_width"),
             value("nr_mode"), memory.contains(QStringLiteral("nr_level")) ? value("nr_level") : Value::number(50.0),
             value("squelch_on"), memory.contains(QStringLiteral("squelch")) ? value("squelch") : Value::number(0.0),
             memory.contains(QStringLiteral("squelch_mode")) ? value("squelch_mode") : Value::string("level")});
    });
    auxOpen_[std::size_t(slot)] = done;
    syncAuxCables();
    updateViewTimer();
    pollAux();
}

void Radio::auxClose(int slot) {
    if (slot < 0 || slot >= int(auxOpen_.size())) {
        return;
    }
    auxOpen_[std::size_t(slot)] = false;
    syncAuxCables();
    if (auxListenWanted_ == slot) {
        setAuxListen(-1);
    }
    if (auxAvailable()) {
        attempt([&] { client_->call("aux_close", {Value::integer(slot)}); });
    }
    updateViewTimer();
    pollAux();
}

void Radio::setAuxIfView(double hz) {
    auxIfViewHz_ = std::isfinite(hz) ? std::clamp(hz, 500.0, 24'000.0) : 3000.0;
}

void Radio::pollAux() {
    if (!auxAvailable()) {
        if (!auxSlots_.isEmpty()) {
            auxSlots_.clear();
            Q_EMIT auxChanged();
        }
        return;
    }
    QVariantList slots;
    try {
        slots = toVariant(client_->call("aux_status")).toList();
        for (int i = 0; i < slots.size(); ++i) {
            QVariantMap entry = slots[i].toMap();
            if (auxViewsWanted_ && i < int(auxOpen_.size()) && auxOpen_[std::size_t(i)] &&
                entry.value(QStringLiteral("state")).toString() == QLatin1String("receiving")) {
                entry.insert(
                    QStringLiteral("view"),
                    toVariant(client_->call("aux_detail", {Value::integer(i), Value::number(auxIfViewHz_)})).toMap());
            }
            slots[i] = entry;
        }
    } catch (const std::exception& error) {
        log::info(kLog, std::string("Memory-Fenster nicht abfragbar: ") + error.what());
        auxOpen_.fill(false);
        auxListenWanted_ = -1;
        applyAuxListen();
        syncAuxCables();
        slots.clear();
        updateViewTimer();
    }
    auxSlots_ = slots;
    Q_EMIT auxChanged();
}

void Radio::setWaveDivMs(int ms) {
    static const int allowed[] = {1, 3, 10, 30, 100, 300};
    if (std::find(std::begin(allowed), std::end(allowed), ms) != std::end(allowed)) {
        waveDivMs_ = ms;
    }
}

void Radio::setDetailViews(double ifViewHz, double audioViewHz) {
    detailIfViewHz_ = std::isfinite(ifViewHz) ? std::max(0.0, ifViewHz) : 0.0;
    detailAudioViewHz_ = std::isfinite(audioViewHz) ? std::max(0.0, audioViewHz) : 0.0;
}

void Radio::pinBeacon(double downlinkHz, double frameOffsetHz) {
    if (attempt([&] { client_->call("pin_beacon", {Value::number(downlinkHz), Value::number(frameOffsetHz)}); })) {
        QSettings().setValue(kBeaconPinKey, QVariantList{downlinkHz, frameOffsetHz});
        pollBeacon(true);
    }
}

void Radio::unpinBeacon() {
    if (attempt([&] { client_->call("unpin_beacon"); })) {
        QSettings().remove(kBeaconPinKey);
        pollBeacon(true);
    }
}

void Radio::setAutoRit(bool on) {
    if (attempt([&] { client_->call("auto_rit_set", {Value::boolean(on)}); })) {
        QSettings().setValue(kAutoRitKey, on);
        refresh();
    }
}

// VFO, band and the two automatics - only what the rig offers.
void Radio::refreshVfo() {
    if (!client_ || !connected_) {
        return;
    }
    const auto read = [this](const char* name) {
        return client_->has(name) ? toVariant(client_->call(name)).toMap() : QVariantMap();
    };
    vfo_ = read("vfo_settings");
    band_ = read("band_info");
    autoVfo_ = read("auto_vfo_status");
    autoRit_ = read("auto_rit_status");
    traceMark("vfo-Abfragen");
    Q_EMIT vfoChanged();
    traceMark("vfoChanged");
}

// Remembered here, not in setFrequency: tuning also happens via memories,
// spots, the wheel, the detail view and auto VFO.
void Radio::rememberTuning() {
    if (frequencyHz_ > 0.0 && (frequencyHz_ != savedFrequencyHz_ || mode_ != savedMode_)) {
        tuneSaveTimer_.start(); // only one second after the last step
    }
}

void Radio::saveTuning() {
    tuneSaveTimer_.stop();
    if (frequencyHz_ > 0.0 && (frequencyHz_ != savedFrequencyHz_ || mode_ != savedMode_)) {
        QSettings settings;
        settings.setValue(kFrequencyKey, frequencyHz_);
        if (!mode_.isEmpty()) {
            settings.setValue(kModeKey, startMode(mode_));
        }
        savedFrequencyHz_ = frequencyHz_;
        savedMode_ = mode_;
    }
}

// A tuning step changes frequency, TX frequency and perhaps band and
// range - filter, noise reduction, display and automatics stay. On the Pi
// the full refresh() cost ten queries and four signals to the user interface
// per step.
void Radio::refreshTuning() {
    if (!client_ || !connected_) {
        return;
    }
    try {
        const Value state = client_->call("read_state");
        traceMark("read_state");
        const QString mode = textOf(state.get("rig_mode"));
        const QString bandBefore = band_.value(QStringLiteral("band")).toString();
        if (mode != mode_) {
            refresh();
            return;
        }
        frequencyHz_ = numberOr(state.get("freq_hz"), 0.0);
        rememberTuning();
        if (radeLeftDigi()) {
            refresh();
            return;
        }
        txFrequencyHz_ = numberOr(client_->call("tx_frequency_hz"), 0.0);
        const Value range = client_->call("tuning_range_hz");
        if (range.items().size() == 2) {
            tuningLowHz_ = numberOr(range.items()[0], 0.0);
            tuningHighHz_ = numberOr(range.items()[1], 0.0);
        }
        traceMark("tx/range");
        const auto read = [this](const char* name) {
            return client_->has(name) ? toVariant(client_->call(name)).toMap() : QVariantMap();
        };
        vfo_ = read("vfo_settings");
        band_ = read("band_info");
        traceMark("vfo/band");
        if (band_.value(QStringLiteral("band")).toString() != bandBefore) {
            if (transmit_) {
                transmit_->refreshAfterBand(); // ANT TX applies per band
            }
            refresh(); // different band: processing, display and data path may differ
            return;
        }
        Q_EMIT stateChanged();
        traceMark("stateChanged");
        Q_EMIT vfoChanged();
        traceMark("vfoChanged");
    } catch (const std::exception& error) {
        setError(QString::fromStdString(error.what()));
    }
}

void Radio::refresh() {
    if (!client_ || !connected_) {
        return;
    }
    try {
        const Value state = client_->call("read_state");
        traceMark("read_state");
        frequencyHz_ = numberOr(state.get("freq_hz"), 0.0);
        mode_ = textOf(state.get("rig_mode"));
        rememberTuning();
        if (radeLeftDigi()) {
            refresh();
            return;
        }
        if (isDataAudioMode(mode_) != dataAudio_ ||
            (dataAudio_ && (wantedOutput() != openOutput_ || wantedInput() != openInput_))) {
            applyAudioRoute(); // data path on or off, or USB-D <-> CW-D: different sound cards
        } else if (dataAudio_) {
            applyDataInputLevel(); // USB-D <-> CW-D on the same sound cards: different fixed level
            applyAfMute();
        }
        txFrequencyHz_ = numberOr(client_->call("tx_frequency_hz"), 0.0);
        const Value range = client_->call("tuning_range_hz");
        if (range.items().size() == 2) {
            tuningLowHz_ = numberOr(range.items()[0], 0.0);
            tuningHighHz_ = numberOr(range.items()[1], 0.0);
        }
        traceMark("tx/range");
        Q_EMIT stateChanged();
        traceMark("stateChanged");
        rx_ = toVariant(client_->call("rx_settings")).toMap();
        applyAfMute();
        traceMark("rx_settings");
        Q_EMIT rxChanged();
        traceMark("rxChanged");
        scope_ = toVariant(client_->call("scope_settings")).toMap();
        if (scope_.contains(QStringLiteral("scope_speed"))) {
            // The rig always runs at "mid"; what is shown is the choice for the waterfall.
            scope_.insert(QStringLiteral("scope_speed"),
                          QSettings().value(QStringLiteral("scope/scope_speed"), QStringLiteral("mid")).toString());
        }
        traceMark("scope_settings");
        Q_EMIT scopeChanged();
        traceMark("scopeChanged");
        refreshVfo();
    } catch (const std::exception& error) {
        setError(QString::fromStdString(error.what()));
    }
}

void Radio::poll() {
    if (!client_ || !connected_) {
        return;
    }
    if (const std::string gone = client_->gone(); !gone.empty()) {
        // The connection is gone: close and say why.
        close();
        setError(QString::fromStdString(gone));
        return;
    }
    try {
        levelDbfs_ = numberOr(client_->get("level_dbfs"), -300.0);
        afLevelDbfs_ = audio_ ? audio_->levelDbfs() : -120.0;
        snrDb_ = numberOr(client_->call("snr_db"), std::numeric_limits<double>::quiet_NaN());
        pollBeacon(pollCount_ % 5 == 0);
        if ((mode_ == QStringLiteral("RADE") || mode_ == QStringLiteral("RADE2")) && client_->has("rade_status")) {
            try {
                rade_ = toVariant(client_->call("rade_status")).toMap();
                noteRadeCallsign();
            } catch (const std::exception&) {
                rade_.clear();
            }
        } else if (!rade_.isEmpty()) {
            rade_.clear();
            radeCallsignCount_ = 0;
            radeSyncLost_ = true;
        }
        if (textAsked_ && pollCount_ % 20 == 0) {
            try {
                beaconText_ = toVariant(client_->call("beacon_text")).toMap();
                Q_EMIT beaconChanged();
            } catch (const std::exception& error) {
                textAsked_ = false;
                log::info(kLog, std::string("Bakentext nicht abfragbar: ") + error.what());
            }
        }
        if (multimediaAsked_ && pollCount_ % 20 == 10) {
            try {
                multimedia_ = toVariant(client_->call("multimedia_beacon")).toMap();
                Q_EMIT beaconChanged();
            } catch (const std::exception& error) {
                multimediaAsked_ = false;
                log::info(kLog, std::string("Multimedia-Bake nicht abfragbar: ") + error.what());
            }
        }
        // While auto VFO is listening or auto RIT is tracking, every round; otherwise rarely.
        const bool busyAuto = autoVfo_.value(QStringLiteral("state")).toString() == QStringLiteral("listening") ||
                              autoRit_.value(QStringLiteral("active")).toBool();
        if (busyAuto || pollCount_ % 10 == 0) {
            const QString before = autoVfo_.value(QStringLiteral("state")).toString();
            refreshVfo();
            if (before == QStringLiteral("listening") &&
                autoVfo_.value(QStringLiteral("state")).toString() == QStringLiteral("done")) {
                refresh(); // the VFO has been moved
            }
        }
        transmit_->poll(pollCount_);
        Q_EMIT meterChanged();
        if (++pollCount_ % 5 == 0) {
            QVariantMap status = toVariant(client_->call("stream_status")).toMap();
            if (audio_) {
                const AudioOut::Stats stats = audio_->stats();
                status.insert(QStringLiteral("audio_underruns"), QVariant::fromValue<qlonglong>(stats.underruns));
                status.insert(QStringLiteral("audio_dropped"), QVariant::fromValue<qlonglong>(stats.dropped));
                status.insert(QStringLiteral("audio_trimmed"), QVariant::fromValue<qlonglong>(stats.trimmed));
                status.insert(QStringLiteral("audio_resets"), QVariant::fromValue<qlonglong>(stats.resets));
                status.insert(QStringLiteral("audio_buffered_ms"), stats.bufferedMs);
                status.insert(QStringLiteral("audio_target_ms"), stats.targetMs);
            }
            status.insert(QStringLiteral("sweeps_lost"), QVariant::fromValue<qlonglong>(sweepsLost_.load()));
            // The temperatures change slowly: about every ten seconds.
            if (healthDue_ || pollCount_ % 50 == 0) {
                healthDue_ = false;
                try {
                    health_ = toVariant(client_->call("device_health")).toMap();
                } catch (const std::exception&) {
                    health_.clear(); // an older service does not know the query
                }
                Q_EMIT xoChanged();
            }
            status.insert(QStringLiteral("health"), health_);
            reportLosses(status);
            checkLink(status);
            status_ = status;
            Q_EMIT statusChanged();
        }
    } catch (const std::exception& error) {
        setError(QString::fromStdString(error.what()));
    }
}

// The beacon: S-meter on every poll, the status less often. If the remote end
// does not know the beacon (an older service), both stay empty -
// that is not a connection error.
void Radio::pollBeacon(bool withStatus) {
    if (!beaconAsked_) {
        return;
    }
    try {
        sMeter_ = toVariant(client_->call("s_meter")).toMap();
        if (withStatus) {
            beacon_ = toVariant(client_->call("beacon_status")).toMap();
            Q_EMIT beaconChanged();
        }
    } catch (const std::exception& error) {
        beaconAsked_ = false;
        sMeter_.clear();
        beacon_.clear();
        Q_EMIT beaconChanged();
        log::info(kLog, std::string("Bake nicht abfragbar: ") + error.what());
    }
}

QVariantMap Radio::link() const {
    QVariantMap out;
    out.insert(QStringLiteral("slow"), linkCheck_.slow());
    out.insert(QStringLiteral("measured_hz"), linkCheck_.measuredHz());
    out.insert(QStringLiteral("wanted_hz"), linkCheck_.wantedHz());
    out.insert(QStringLiteral("tx_slow"), txLinkCheck_.slow());
    out.insert(QStringLiteral("tx_measured_hz"), txLinkCheck_.measuredHz());
    out.insert(QStringLiteral("tx_wanted_hz"), txLinkCheck_.wantedHz());
    // Already at the smallest rate, "choose a smaller rate" leads nowhere: then the
    // computer or the link does not keep up, and the load tells which.
    out.insert(QStringLiteral("lowest_rate"), smallestRate(linkCheck_.wantedHz()));
    out.insert(QStringLiteral("tx_lowest_rate"), smallestRate(txLinkCheck_.wantedHz()));
    if (const auto load = machine::recentLoad()) {
        out.insert(QStringLiteral("cpu_own"), load->own);
        if (load->all) {
            out.insert(QStringLiteral("cpu_all"), *load->all);
        }
    }
    return out;
}

bool Radio::smallestRate(double hz) {
    return hz > 0.0 && hz <= kSampleRates.front() + 1.0;
}

// Does the full sample rate arrive (app/link_check.h)? A service without
// rx_samples (older than 0.7.0b81) stays unchecked.
void Radio::checkLink(const QVariantMap& status) {
    if (!status.contains(QStringLiteral("rate_hz"))) {
        return;
    }
    if (!linkClock_.isValid()) {
        linkClock_.start();
    }
    const double now = double(linkClock_.nsecsElapsed()) / 1e9;
    const double rate = status.value(QStringLiteral("rate_hz")).toDouble();
    const auto rates = [](const LinkCheck& check) {
        return std::to_string(check.measuredHz() / 1e6).substr(0, 5) + " von " +
               std::to_string(check.wantedHz() / 1e6).substr(0, 5) + " MS/s";
    };
    const auto advice = [](const LinkCheck& check) -> std::string {
        if (!smallestRate(check.wantedHz())) {
            return "kleinere Abtastrate wählen (Einstellungen > Radio)";
        }
        std::string out = "schon die kleinste Abtastrate: Rechner oder Verbindung kommt nicht nach";
        if (const auto load = machine::recentLoad()) {
            out += ", StyXmtr " + std::to_string(int(load->own * 100.0 + 0.5)) + " % des Rechners";
            if (load->all) {
                out += ", alle Programme " + std::to_string(int(*load->all * 100.0 + 0.5)) + " %";
            }
        }
        return out;
    };
    bool changed = false;
    if (status.contains(QStringLiteral("rx_samples"))) {
        if (linkCheck_.feed(now, status.value(QStringLiteral("rx_samples")).toLongLong(), rate)) {
            changed = true;
            if (linkCheck_.slow()) {
                log::warning(kLog, "Verbindung zum Pluto zu langsam: nur " + rates(linkCheck_) + " kommen an - " +
                                       advice(linkCheck_));
            } else {
                log::info(kLog, "Abtastrate kommt wieder vollständig an: " + rates(linkCheck_));
            }
        }
    }
    // The TX stream always runs as well, even when not keyed (zeros). A service
    // without tx_samples (older than 0.7.0b85) or without transmit stays unchecked.
    if (status.contains(QStringLiteral("tx_samples"))) {
        if (txLinkCheck_.feed(now, status.value(QStringLiteral("tx_samples")).toLongLong(), rate)) {
            changed = true;
            if (txLinkCheck_.slow()) {
                log::warning(kLog, "Sendestrom zum Pluto zu langsam: nur " + rates(txLinkCheck_) + " kommen an - " +
                                       advice(txLinkCheck_));
            } else {
                log::info(kLog, "Sendestrom kommt wieder vollständig an: " + rates(txLinkCheck_));
            }
        }
        if (const auto dip = txLinkCheck_.takeBriefDip()) {
            log::info(kLog, "Sendestrom stockte kurz (bis " + std::to_string(*dip / 1e6).substr(0, 5) + " von " +
                                std::to_string(txLinkCheck_.wantedHz() / 1e6).substr(0, 5) +
                                " MS/s), holt auf - der Sendepuffer überbrückt das, Lücken stünden als „Sendelücken“ "
                                "im Protokoll");
        }
    }
    if (changed || linkCheck_.slow() || txLinkCheck_.slow()) {
        Q_EMIT linkChanged(); // slow: the number is renewed every second
    }
}

// If one of the loss counters rises, one line goes to the log - with what helps
// interpret it: the current audio reserve and the longest delivery pause.
void Radio::reportLosses(const QVariantMap& now) {
    static const char* const keys[] = {"dsp_dropped",   "late_buffers",    "overflows",
                                       "audio_lost",    "audio_underruns", "audio_dropped",
                                       "audio_trimmed", "audio_resets",    "sweeps_lost"};
    std::string grew;
    for (const char* key : keys) {
        const QString name = QString::fromLatin1(key);
        if (!now.contains(name)) {
            continue;
        }
        const qlonglong value = now.value(name).toLongLong();
        const qlonglong before = status_.contains(name) ? status_.value(name).toLongLong() : 0;
        if (value > before) {
            grew += (grew.empty() ? "" : ", ") + std::string(key) + " +" + std::to_string(value - before);
        }
    }
    // Gaps while keyed get their own line: until 0.8.0b38 they showed only in the
    // status bar and the error report, so a report of choppy transmit audio could
    // not be checked against the log.
    std::string txGrew;
    for (const char* key : {"tx_gaps_device", "tx_gaps_feed"}) {
        const QString name = QString::fromLatin1(key);
        if (!now.contains(name)) {
            continue;
        }
        const qlonglong value = now.value(name).toLongLong();
        const qlonglong before = status_.contains(name) ? status_.value(name).toLongLong() : 0;
        if (value > before) {
            txGrew += (txGrew.empty() ? "" : ", ") + std::string(key) + " +" + std::to_string(value - before);
        }
    }
    if (!txGrew.empty()) {
        log::warning(kLog, "Sendelücken: " + txGrew + " (Sendepuffer " +
                               std::to_string(int(now.value(QStringLiteral("tx_buffer_ms")).toDouble())) + " ms)");
    }
    const double gap = audio_ ? audio_->takeLongestFeedGapMs() : 0.0;
    if (!grew.empty()) {
        log::warning(kLog, "Verluste: " + grew + " (Tonvorrat " +
                               std::to_string(int(now.value(QStringLiteral("audio_buffered_ms")).toDouble())) +
                               " ms, Vorlauf " +
                               std::to_string(int(now.value(QStringLiteral("audio_target_ms")).toDouble())) +
                               " ms, längste Lieferpause " + std::to_string(int(gap)) + " ms)");
    }
}

// -- Waterfall ----------------------------------------------------------------

void Radio::onSweep(Value sweep) {
    {
        std::lock_guard lock(sweepMutex_);
        if (sweeps_.size() >= kMaxQueued) {
            sweeps_.pop_front();
            ++sweepsLost_;
        }
        sweeps_.push_back(std::move(sweep));
    }
    if (!deliveryPending_.exchange(true)) {
        QMetaObject::invokeMethod(this, [this] { deliverSweeps(); }, Qt::QueuedConnection);
    }
}

void Radio::deliverSweeps() {
    std::deque<Value> ready;
    {
        std::lock_guard lock(sweepMutex_);
        ready.swap(sweeps_);
        deliveryPending_ = false;
    }
    for (const Value& item : ready) {
        const Value& points = item.get("points");
        if (points.kind() != Value::Kind::Bytes) {
            continue;
        }
        sweepPeaks_.clear();
        const Value& peaks = item.get("peaks");
        for (const Value& column : peaks.items()) {
            sweepPeaks_.append(int(numberOr(column, -1.0)));
        }
        sweepS9BelowDb_ = numberOr(item.get("s9_below_ref_db"), std::numeric_limits<double>::quiet_NaN());
        sweepRangeDb_ = numberOr(item.get("range_db"), 60.0);
        sweepFrameSeconds_ = numberOr(item.get("frame_s"), 0.0);
        Q_EMIT sweep(QByteArray::fromStdString(points.asString()), numberOr(item.get("low_hz"), 0.0),
                     numberOr(item.get("high_hz"), 0.0));
    }
    sinceSweep_.start();
    // What pollWithSweep() put off, for the same frame.
    if (std::exchange(viewsDue_, false) && viewTimer_.isActive()) {
        pollViews();
    }
    if (std::exchange(meterDue_, false) && meterTimer_.isActive()) {
        poll();
    }
}

// -- Multimedia beacon: stored files (as in PlutoTRX/LogRunner _mmbeacon.py) ---

namespace {

constexpr int kMmHistoryMax = 200;
constexpr std::int64_t kMmFileMax = 8'000'000;   // same as the service (kMaxFileBytes)
constexpr std::int64_t kMmChunk = 32 * 1024;     // same as the service (kFileChunkBytes)

QString mmKind(const QString& name, const QByteArray& head = {}) {
    const QString suffix = QFileInfo(name).suffix().toLower();
    static const QStringList images = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                       QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("webp")};
    if (images.contains(suffix)) {
        return QStringLiteral("image");
    }
    if (suffix == QLatin1String("html") || suffix == QLatin1String("htm")) {
        return QStringLiteral("html");
    }
    if (suffix == QLatin1String("blt")) {
        // Bulletins come sometimes as HTML, sometimes as text.
        return head.contains('<') && head.contains('>') ? QStringLiteral("bulletin") : QStringLiteral("text");
    }
    return QStringLiteral("text");
}

// Only a file name, no path: this way the user interface cannot read anything outside.
bool mmNameOk(const QString& name) {
    return !name.isEmpty() && !name.startsWith(QLatin1Char('.')) && !name.contains(QLatin1Char('/')) &&
           !name.contains(QLatin1Char('\\')) && !name.contains(QLatin1Char(':')) && !name.contains(QChar(0));
}

// HTML from the beacon for the Text element: without scripts, styles, forms and
// without images from the network (the Text element would otherwise load them).
QString mmSafeHtml(QString html) {
    static const QRegularExpression blocks(
        QStringLiteral("<(script|style|iframe|object|embed|form)\\b[\\s\\S]*?</\\1\\s*>"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression single(QStringLiteral("<(script|iframe|object|embed|link|meta|base)\\b[^>]*>"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression remoteImages(QStringLiteral("<img\\b[^>]*src\\s*=\\s*[\"']?\\s*(https?:|//)[^>]*>"),
                                                 QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression handlers(QStringLiteral("\\son[a-z]+\\s*=\\s*(\"[^\"]*\"|'[^']*'|[^\\s>]+)"),
                                             QRegularExpression::CaseInsensitiveOption);
    html.remove(blocks);
    html.remove(single);
    html.remove(remoteImages);
    html.remove(handlers);
    return html;
}

QString mmText(const QByteArray& data) {
    // The beacon mostly sends ASCII/Latin-1; UTF-8 only if it decodes cleanly.
    const QString utf8 = QString::fromUtf8(data);
    return utf8.contains(QChar::ReplacementCharacter) ? QString::fromLatin1(data) : utf8;
}

} // namespace

QVariantList Radio::mmHistory() {
    struct Entry {
        QString name;
        qint64 size;
        double modified;
    };
    std::vector<Entry> entries;
    auto* remote = connected_ ? dynamic_cast<RemoteRig*>(client_.get()) : nullptr;
    if (remote != nullptr) {
        try {
            const Value list = remote->listFiles();
            for (const Value& item : list.items()) {
                entries.push_back({textOf(item.get("name")), qint64(numberOr(item.get("size"), 0.0)),
                                   numberOr(item.get("mtime"), 0.0)});
            }
        } catch (const std::exception& error) {
            log::info(kLog, std::string("Dateien der Multimedia-Bake nicht abfragbar: ") + error.what());
        }
    } else {
        const QDir dir(QString::fromStdString(service::multimediaDir()));
        for (const QFileInfo& info : dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot)) {
            entries.push_back({info.fileName(), info.size(), double(info.lastModified().toMSecsSinceEpoch()) / 1000.0});
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.modified > b.modified; });
    QVariantList out;
    for (const Entry& e : entries) {
        if (!mmNameOk(e.name)) {
            continue;
        }
        QVariantMap m;
        m.insert(QStringLiteral("name"), e.name);
        m.insert(QStringLiteral("size"), e.size);
        m.insert(QStringLiteral("modified"), e.modified);
        m.insert(QStringLiteral("kind"), mmKind(e.name));
        out.append(m);
        if (out.size() >= kMmHistoryMax) {
            break;
        }
    }
    return out;
}

QVariantMap Radio::mmOpen(const QString& name) {
    QVariantMap out;
    out.insert(QStringLiteral("name"), name);
    if (!mmNameOk(name)) {
        out.insert(QStringLiteral("error"), QStringLiteral("Kein Dateiname der Multimedia-Bake."));
        return out;
    }
    QByteArray data;
    QString localPath;
    auto* remote = connected_ ? dynamic_cast<RemoteRig*>(client_.get()) : nullptr;
    try {
        if (remote != nullptr) {
            // On the network the file is on the service: fetch it in chunks.
            for (std::int64_t offset = 0; offset < kMmFileMax; offset += kMmChunk) {
                const std::string part = remote->readFile(name.toStdString(), offset, kMmChunk);
                data.append(part.data(), qsizetype(part.size()));
                if (std::int64_t(part.size()) < kMmChunk) {
                    break;
                }
            }
            // Images need a file for the Image element: into a separate folder.
            const QDir cache(QDir(QString::fromStdString(service::multimediaDir())).filePath(QStringLiteral(".netz")));
            cache.mkpath(QStringLiteral("."));
            localPath = cache.filePath(name);
            QFile file(localPath);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                file.write(data);
            }
        } else {
            localPath = QDir(QString::fromStdString(service::multimediaDir())).filePath(name);
            QFile file(localPath);
            if (!file.open(QIODevice::ReadOnly) || file.size() > kMmFileMax) {
                out.insert(QStringLiteral("error"), QStringLiteral("Die Datei ist nicht (mehr) da."));
                return out;
            }
            data = file.readAll();
        }
    } catch (const std::exception& error) {
        out.insert(QStringLiteral("error"), QString::fromStdString(error.what()));
        return out;
    }
    const QString kind = mmKind(name, data.left(4096));
    out.insert(QStringLiteral("kind"), kind);
    if (kind == QLatin1String("image")) {
        out.insert(QStringLiteral("url"), QUrl::fromLocalFile(localPath).toString());
    } else if (kind == QLatin1String("text")) {
        out.insert(QStringLiteral("text"), mmText(data));
    } else {
        out.insert(QStringLiteral("text"), mmSafeHtml(mmText(data)));
    }
    // For the web view as in PlutoTRX: the whole page, sanitized and
    // locked down; .blt light with structure.
    out.insert(QStringLiteral("html"), mmpage::page(name, data));
    // qo100info.html runs live on the HSModem counterpart. If its port is taken
    // (a real HSModem), the window shows the page sanitized like any other.
    if (name.compare(QLatin1String(mmpage::kLivePage), Qt::CaseInsensitive) == 0) {
        if (HsModemFeed* feed = hsmodemFeed(); feed != nullptr && feed->running()) {
            out.insert(QStringLiteral("liveUrl"), feed->pageUrl().toString());
        } else {
            out.insert(QStringLiteral("feedError"), feed != nullptr ? feed->error() : QString());
        }
    }
    return out;
}

// -- HSModem counterpart for qo100info.html (hsmodem_feed.h) ------------------------

namespace {

// The content of a beacon file: here from the folder, on the network from the service.
QByteArray readMmFile(RemoteRig* remote, const QString& name) {
    QByteArray data;
    if (remote != nullptr) {
        for (std::int64_t offset = 0; offset < kMmFileMax; offset += kMmChunk) {
            const std::string part = remote->readFile(name.toStdString(), offset, kMmChunk);
            data.append(part.data(), qsizetype(part.size()));
            if (std::int64_t(part.size()) < kMmChunk) {
                break;
            }
        }
        return data;
    }
    QFile file(QDir(QString::fromStdString(service::multimediaDir())).filePath(name));
    if (file.open(QIODevice::ReadOnly) && file.size() <= kMmFileMax) {
        data = file.readAll();
    }
    return data;
}

} // namespace

HsModemFeed* Radio::hsmodemFeed() {
    if (!feed_) {
        feed_ = std::make_unique<HsModemFeed>(
            [this] { return multimedia_; }, [this] { return mmBulletins(); },
            [this]() -> QByteArray {
                try {
                    auto* remote = connected_ ? dynamic_cast<RemoteRig*>(client_.get()) : nullptr;
                    return readMmFile(remote, QString::fromLatin1(mmpage::kLivePage));
                } catch (const std::exception& error) {
                    log::info(kLog, std::string("qo100info.html nicht lesbar: ") + error.what());
                    return {};
                }
            },
            HsModemFeed::kPort, this);
    }
    // A second attempt after the port was taken: whoever has closed HSModem
    // should not have to restart StyXmtr for it.
    if (!feed_->running()) {
        feed_->start();
    }
    return feed_.get();
}

// The stored bulletins (.blt). On the network only fetched again when a file
// has changed - the counterpart asks every second.
std::vector<HsModemFeed::Bulletin> Radio::mmBulletins() {
    std::vector<HsModemFeed::Bulletin> out;
    auto* remote = connected_ ? dynamic_cast<RemoteRig*>(client_.get()) : nullptr;
    try {
        for (const QVariant& item : mmHistory()) {
            const QVariantMap entry = item.toMap();
            const QString name = entry.value(QStringLiteral("name")).toString();
            if (!name.endsWith(QLatin1String(".blt"), Qt::CaseInsensitive)) {
                continue;
            }
            const double mtime = entry.value(QStringLiteral("modified")).toDouble();
            const auto cached = bulletinCache_.find(name);
            if (cached != bulletinCache_.end() && cached->mtime == mtime) {
                out.push_back(*cached);
                continue;
            }
            HsModemFeed::Bulletin bulletin{mtime, name, readMmFile(remote, name)};
            bulletinCache_.insert(name, bulletin);
            out.push_back(bulletin);
        }
    } catch (const std::exception& error) {
        log::info(kLog, std::string("Bulletins nicht lesbar: ") + error.what());
    }
    return out;
}

// RADE V2: a callsign decoded since the last poll goes into the list, with
// time and the station's dial frequency (ours plus the measured offset).
// Every cycle of the transmitter decodes it again: the same callsign in the
// same over stays one line.
void Radio::noteRadeCallsign() {
    constexpr qint64 kRecentMs = 30'000;
    constexpr qsizetype kMaxLines = 200;
    const int count = rade_.value(QStringLiteral("callsign_count")).toInt();
    if (!rade_.value(QStringLiteral("sync")).toBool()) {
        radeSyncLost_ = true;
    }
    if (count < radeCallsignCount_) {
        radeCallsignCount_ = 0; // the receiver was reset
    }
    const QString callsign = rade_.value(QStringLiteral("callsign")).toString();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (count > radeCallsignCount_ && !callsign.isEmpty()) {
        radeCallsignCount_ = count;
        const double dialHz = std::round((frequencyHz_ + rade_.value(QStringLiteral("freq_offset_hz")).toDouble()) /
                                         10.0) *
                              10.0;
        const QVariantMap last = radeHeard_.isEmpty() ? QVariantMap() : radeHeard_.constLast().toMap();
        if (radeSyncLost_ || last.value(QStringLiteral("callsign")).toString() != callsign) {
            radeHeard_.append(
                QVariantMap{{QStringLiteral("utc"), QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"))},
                            {QStringLiteral("frequencyHz"), dialHz},
                            {QStringLiteral("callsign"), callsign},
                            {QStringLiteral("seenMs"), now}});
            while (radeHeard_.size() > kMaxLines) {
                radeHeard_.removeFirst();
            }
        } else {
            QVariantMap again = last;
            again[QStringLiteral("seenMs")] = now;
            again[QStringLiteral("frequencyHz")] = dialHz;
            radeHeard_.last() = again;
        }
        radeSyncLost_ = false;
        Q_EMIT radeHeardChanged();
    }
    QVariantList recent;
    QStringList seen;
    for (qsizetype i = radeHeard_.size() - 1; i >= 0; --i) {
        const QVariantMap h = radeHeard_.at(i).toMap();
        if (now - h.value(QStringLiteral("seenMs")).toLongLong() > kRecentMs) {
            break;
        }
        if (!seen.contains(h.value(QStringLiteral("callsign")).toString())) {
            seen.append(h.value(QStringLiteral("callsign")).toString());
            recent.append(QVariantMap{{QStringLiteral("callsign"), h.value(QStringLiteral("callsign"))},
                                      {QStringLiteral("dial_hz"), h.value(QStringLiteral("frequencyHz"))}});
        }
    }
    rade_[QStringLiteral("recent")] = recent;
}

void Radio::clearRadeHeard() {
    if (!radeHeard_.isEmpty()) {
        radeHeard_.clear();
        Q_EMIT radeHeardChanged();
    }
}

} // namespace styxmtr::app
