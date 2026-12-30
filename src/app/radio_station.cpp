// What belongs to the station and not to a session (following PlutoTRX under
// TRX control):
//
// - the connection chosen last, so that the next start continues there,
// - bands and converters: the LNB oscillator for QO-100,
// - calibrate receive: gain and noise floor against the transponder.
//
// Everything lives in QSettings, not in the configuration file: that belongs to
// plutotrx/LogRunner and is only read here. On opening, the values are laid on
// top of the configuration (applyStation).
#include "app/radio.h"
#include "app/console.h"
#include "app/foot_switch.h"
#include "app/midi.h"
#include "app/settings_file.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QSysInfo>
#include <QMetaObject>
#include <QRegularExpression>
#include <QSettings>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>

#include "core/bands.h"
#include "core/config.h"
#include "core/numtext.h"
#include "core/xo_clock.h"
#include "device/calibrate.h"
#include "dsp/catch_range.h"
#include "dsp/pskcal.h"
#include "dsp/rade.h"
#include "service/server.h"
#include "base/log.h"

namespace styxmtr::app {

using wire::Value;

namespace {

const std::string kLog = "plutotrx.app";
const QString kLastConnection = QStringLiteral("connection/last");
const QString kLnbMhz = QStringLiteral("station/lnb_mhz");
const QString kTxConverterMhz = QStringLiteral("station/tx_converter_mhz");
const QString kCalGain = QStringLiteral("calibration/gain_db");
const QString kCalNoise = QStringLiteral("calibration/noise_dbfs_per_hz");
const QString kCalRate = QStringLiteral("calibration/rate_hz");
const QString kCalWhen = QStringLiteral("calibration/when");
const QString kCalProfile = QStringLiteral("calibration/noise_profile"); // core/noise_profile.h

// Common LNB oscillators lie between 9 and 11 GHz; anything else is a typo.
constexpr double kLnbLowMhz = 9000.0;
constexpr double kLnbHighMhz = 11000.0;

std::string uriOf(const Value& config) {
    const Value& uri = config.get("uri");
    return uri.kind() == Value::Kind::String ? uri.asString() : std::string();
}

} // namespace

QString Radio::memorySlotsJson() const {
    return QSettings().value(QStringLiteral("ui/memories/slots"), QStringLiteral("[]")).toString();
}

// -- About (like LogRunner's getAbout) ------------------------------------------

QVariantMap Radio::aboutFacts() const {
    QVariantMap out;
    out.insert(QStringLiteral("version"), QStringLiteral(STYXMTR_VERSION));
    out.insert(QStringLiteral("platform"), QSysInfo::prettyProductName() + QStringLiteral(" (") +
                                               QSysInfo::currentCpuArchitecture() + QLatin1Char(')'));
    out.insert(QStringLiteral("qt"), QString::fromLatin1(qVersion()));
    out.insert(QStringLiteral("config_path"), QDir::toNativeSeparators(QString::fromStdString(core::configPath())));
    const QString data = QString::fromStdString(core::configDir());
    out.insert(QStringLiteral("data_dir"), QDir::toNativeSeparators(data));
    out.insert(QStringLiteral("mmbeacon_dir"),
               QDir::toNativeSeparators(QString::fromStdString(service::multimediaDir())));
    out.insert(QStringLiteral("voicekeyer_dir"), QDir::toNativeSeparators(voiceKeyerFolder()));
    out.insert(QStringLiteral("settings"), QDir::toNativeSeparators(QSettings().fileName()));
    out.insert(QStringLiteral("uri"), uri());
    out.insert(QStringLiteral("describe"), describe_);
    out.insert(QStringLiteral("service_version"), serviceVersion_);
    out.insert(QStringLiteral("rade"), dsp::rade::available());
    return out;
}

// -- Last connected ------------------------------------------------------------

void Radio::rememberConnection(const QString& kind) {
    QSettings().setValue(kLastConnection, kind);
}

void Radio::restoreLastConnection() {
    const QString last = QSettings().value(kLastConnection).toString();
    if (last == QLatin1String("remote")) {
        const QString address = savedAddress();
        if (!address.isEmpty()) {
            setRemote(address, savedToken());
            log::info(kLog, "Wie beim letzten Mal: Dienst im Netz " + address.toStdString());
        }
    } else if (last == QLatin1String("local")) {
        const QString uri = savedLocalUri();
        if (!uri.isEmpty()) {
            setRemote({}, {});
            config_.set("uri", Value::string(uri.toStdString()));
            Q_EMIT targetChanged();
            log::info(kLog, "Wie beim letzten Mal: Pluto direkt (" + uri.toStdString() + ")");
        }
    }
    // "synth" or nothing remembered: the simulated transponder, as from the factory.
}

// -- Bands and converters ------------------------------------------------------

QVariant Radio::lnbMhz() const {
    bool ok = false;
    const double mhz = QSettings().value(kLnbMhz).toDouble(&ok);
    return ok && std::isfinite(mhz) && mhz > 0.0 ? QVariant(mhz) : QVariant();
}

void Radio::setLnbMhz(const QVariant& mhz) {
    const QVariant before = lnbMhz();
    bool ok = false;
    const double value = mhz.toDouble(&ok);
    if (!mhz.isValid() || !ok || !std::isfinite(value) || mhz.toString().trimmed().isEmpty()) {
        QSettings().remove(kLnbMhz);
    } else if (value < kLnbLowMhz || value > kLnbHighMhz) {
        setError(QStringLiteral("LNB-Oszillator %1 MHz liegt nicht zwischen %2 und %3 MHz.")
                     .arg(value)
                     .arg(kLnbLowMhz)
                     .arg(kLnbHighMhz));
        Q_EMIT stationChanged(); // the field shows the remembered value again
        return;
    } else {
        QSettings().setValue(kLnbMhz, value);
    }
    Q_EMIT stationChanged();
    if (lnbMhz() != before) {
        reconnectForSettings();
    }
}

double Radio::configLnbMhz() const {
    try {
        return core::Config::fromDict(config_).number("lnb_lo_hz") / 1e6;
    } catch (const std::exception&) {
        return 9750.0;
    }
}

QVariant Radio::txConverterMhz() const {
    bool ok = false;
    const double mhz = QSettings().value(kTxConverterMhz).toDouble(&ok);
    return ok && std::isfinite(mhz) && mhz > 0.0 ? QVariant(mhz) : QVariant();
}

void Radio::setTxConverterMhz(const QVariant& mhz) {
    const QVariant before = txConverterMhz();
    bool ok = false;
    const double value = mhz.toDouble(&ok);
    if (!mhz.isValid() || !ok || !std::isfinite(value) || mhz.toString().trimmed().isEmpty()) {
        QSettings().remove(kTxConverterMhz);
    } else if (const auto veto = bands::txConverterVeto(value * 1e6); veto || value <= 0.0) {
        setError(QString::fromStdString(veto.value_or("Der TX-Konverter muss größer als 0 MHz sein")) +
                 QLatin1Char('.'));
        Q_EMIT stationChanged(); // the field shows the remembered value again
        return;
    } else {
        QSettings().setValue(kTxConverterMhz, value);
    }
    if (txConverterMhz() == before) {
        Q_EMIT stationChanged();
        return;
    }
    Q_EMIT stationChanged();
    log::info(kLog, "TX-Konverter " +
                        (txConverterMhz().isValid() ? txConverterMhz().toString().toStdString() + " MHz" : "aus"));
    reconnectForSettings();
}

// -- Offset compensation --------------------------------------------------------
// As in SDR Console: a fixed correction for receive and transmit. The RX offset
// shifts everything received up by that amount (the rig treats it like a higher
// receive oscillator); transmission is shifted by the TX offset.

bool Radio::rxOffsetOn() const {
    return QSettings().value(QStringLiteral("station/rx_offset_on"), false).toBool();
}

int Radio::rxOffsetHz() const {
    return QSettings().value(QStringLiteral("station/rx_offset_hz"), 0).toInt();
}

bool Radio::txOffsetOn() const {
    return QSettings().value(QStringLiteral("station/tx_offset_on"), false).toBool();
}

int Radio::txOffsetHz() const {
    return QSettings().value(QStringLiteral("station/tx_offset_hz"), 0).toInt();
}

void Radio::setOffset(bool rx, bool on, int hz) {
    if (std::abs(hz) > kOffsetLimitHz) {
        setError(QStringLiteral("%1-Offset %2 Hz liegt nicht zwischen -%3 und +%3 Hz.")
                     .arg(rx ? QStringLiteral("RX") : QStringLiteral("TX"))
                     .arg(hz)
                     .arg(kOffsetLimitHz));
        Q_EMIT stationChanged(); // the field shows the remembered value again
        return;
    }
    const int before = rx ? (rxOffsetOn() ? rxOffsetHz() : 0) : (txOffsetOn() ? txOffsetHz() : 0);
    const QString prefix = rx ? QStringLiteral("station/rx_offset_") : QStringLiteral("station/tx_offset_");
    QSettings settings;
    settings.setValue(prefix + QStringLiteral("on"), on);
    settings.setValue(prefix + QStringLiteral("hz"), hz);
    Q_EMIT stationChanged();
    if ((on ? hz : 0) != before) {
        log::info(kLog, std::string(rx ? "RX" : "TX") + "-Offset " + (on ? std::to_string(hz) + " Hz" : "aus"));
        // The TX offset applies immediately on the transmit NCO;
        // the RX offset shifts the receive LO and needs a reconnect.
        const bool live = !rx && connected_ && client_ && client_->has("set_tx_offset") &&
                          attempt([&] { client_->call("set_tx_offset", {Value::number(on ? hz : 0)}); });
        if (!live) {
            reconnectForSettings();
        }
    }
}

// -- Beacon correction ----------------------------------------------------------
// A station whose Pluto and LNB hang off a GPS reference does not need the
// correction: when it is off, a wrong lock on the beacon (interference, weak
// beacon) can no longer shift the receive frequency. Applies without reconnecting.

bool Radio::beaconCorrection() const {
    return QSettings().value(QStringLiteral("station/beacon_correction"), true).toBool();
}

void Radio::setBeaconCorrection(bool on) {
    if (on == beaconCorrection()) {
        return;
    }
    QSettings().setValue(QStringLiteral("station/beacon_correction"), on);
    Q_EMIT stationChanged();
    log::info(kLog, on ? "Bakenkorrektur an" : "Bakenkorrektur aus");
    const bool live = connected_ && client_ && client_->has("set_beacon_correction") &&
                      attempt([&] { client_->call("set_beacon_correction", {Value::boolean(on)}); });
    if (!live) {
        reconnectForSettings();
    }
}

// -- Catching aid of RADE V2 ------------------------------------------------------
// Moves only the reception. Applies without reconnecting; a service that does
// not know it leaves everything as it is, so no reconnect either.

bool Radio::radeCatch() const {
    return QSettings().value(QStringLiteral("rade/catch"), true).toBool();
}

void Radio::setRadeCatch(bool on) {
    if (on == radeCatch()) {
        return;
    }
    QSettings().setValue(QStringLiteral("rade/catch"), on);
    Q_EMIT radeCatchChanged();
    log::info(kLog, on ? "RADE V2: Fanghilfe an" : "RADE V2: Fanghilfe aus");
    if (connected_ && client_ && client_->has("set_rade_catch")) {
        attempt([&] { client_->call("set_rade_catch", {Value::boolean(on)}); });
    }
}

QVariantList Radio::digitalGuides() const {
    const auto entry = [](const char* key, const char* label, const dsp::CatchRange& range, double reachHz) {
        return QVariant(QVariantMap{{QStringLiteral("key"), QString::fromLatin1(key)},
                                    {QStringLiteral("label"), QString::fromLatin1(label)},
                                    {QStringLiteral("lowHz"), range.lowHz},
                                    {QStringLiteral("highHz"), range.highHz},
                                    {QStringLiteral("reachHz"), reachHz}});
    };
    return {entry("rade1", "RADE V1", dsp::kCatchRade1, dsp::kCatchRade1.reachHz),
            entry("rade2", "RADE V2", dsp::kCatchRade2, radeCatch() ? dsp::kCatchRade2AidHz : dsp::kCatchRade2.reachHz),
            entry("hamdrm", "HamDRM", dsp::kCatchHamdrm, dsp::kCatchHamdrm.reachHz),
            entry("alt", "ALT-Modem", dsp::kCatchDatalink, dsp::kCatchDatalink.reachHz)};
}

// -- Clock correction -------------------------------------------------------------
// The Pluto keeps a written xo_correction until it loses power, whichever
// program wrote it. The field therefore shows what is in the Pluto, so that a
// correction from elsewhere is seen and can be changed. What the operator
// enters is written on the next open; with xoApply on every open.

double Radio::storedXoPpm() const {
    bool ok = false;
    const double ppm = QSettings().value(QStringLiteral("station/xo_ppm"), 0.0).toDouble(&ok);
    return ok && core::xo::ppmAllowed(ppm) ? ppm : 0.0;
}

bool Radio::xoApply() const {
    return QSettings().value(QStringLiteral("station/xo_apply"), false).toBool();
}

QVariantMap Radio::xoState() const {
    QVariantMap state;
    state.insert(QStringLiteral("pending"), xoWritePending_);
    bool ok = false;
    const double hz = health_.value(QStringLiteral("xo_correction_hz")).toDouble(&ok);
    const bool known = connected_ && ok && hz > 0.0;
    state.insert(QStringLiteral("known"), known);
    std::optional<bool> external;
    if (health_.contains(QStringLiteral("external_reference"))) {
        external = health_.value(QStringLiteral("external_reference")).toBool();
        state.insert(QStringLiteral("external"), *external);
    }
    if (known) {
        const double nominal = core::xo::nominalHz(hz, external);
        state.insert(QStringLiteral("plutoHz"), hz);
        // As the field shows it: otherwise 40000060 Hz reads as 1.49999999999 ppm.
        state.insert(QStringLiteral("plutoPpm"), std::round(core::xo::ppmOf(hz, nominal) * 1000.0) / 1000.0);
        state.insert(QStringLiteral("nominalMhz"), nominal / 1e6);
    }
    return state;
}

QVariant Radio::xoPpm() const {
    const QVariantMap state = xoState();
    if (state.value(QStringLiteral("known")).toBool() && !xoWritePending_ && !xoApply()) {
        return state.value(QStringLiteral("plutoPpm"));
    }
    return storedXoPpm();
}

void Radio::setXoPpm(const QVariant& ppmIn) {
    bool ok = false;
    const QString raw = ppmIn.toString().trimmed();
    double ppm = raw.isEmpty() ? 0.0 : ppmIn.toDouble(&ok);
    if (!raw.isEmpty() && (!ok || !core::xo::ppmAllowed(ppm))) {
        setError(QStringLiteral("Taktkorrektur %1 ppm liegt nicht zwischen -100 und +100 ppm.").arg(raw));
        Q_EMIT xoChanged(); // the field shows the value before again
        return;
    }
    ppm = std::round(ppm * 1000.0) / 1000.0;
    if (std::abs(ppm - xoPpm().toDouble()) < 0.0005) {
        return; // left the field without a change
    }
    QSettings().setValue(QStringLiteral("station/xo_ppm"), ppm);
    xoWritePending_ = true;
    log::info(kLog, "Taktkorrektur " + numtext::fixed(ppm, 3) + " ppm, wird beim Verbinden geschrieben");
    Q_EMIT xoChanged();
    reconnectForSettings();
}

void Radio::setXoApply(bool on) {
    if (on == xoApply()) {
        return;
    }
    if (on) {
        // What the field shows is what gets applied: also a value from the Pluto.
        const double shown = xoPpm().toDouble();
        if (std::abs(shown - storedXoPpm()) >= 0.0005) {
            QSettings().setValue(QStringLiteral("station/xo_ppm"), std::round(shown * 1000.0) / 1000.0);
        }
    }
    QSettings().setValue(QStringLiteral("station/xo_apply"), on);
    log::info(kLog, on ? "Taktkorrektur beim Verbinden: an" : "Taktkorrektur beim Verbinden: aus");
    Q_EMIT xoChanged();
}

// -- PTT timer -----------------------------------------------------------------
// One limit for every transmission, whoever keys: the rig's TX guard ends it
// (ptt_timer_s instead of watchdog_s), foot switch, MIDI and console release
// their own PTT at the same moment. 0 switches all of it off, the operator is
// responsible then. A connected rig takes a change at once (set_ptt_timer),
// without reconnecting; otherwise the guard takes it on the next opening.

int Radio::pttMaxMinutes() const {
    bool ok = false;
    const int stored = QSettings().value(QStringLiteral("ptt/max_minutes"), kPttMaxMinutesDefault).toInt(&ok);
    return ok ? std::clamp(stored, 0, kPttMaxMinutesLimit) : kPttMaxMinutesDefault;
}

void Radio::setPttMaxMinutes(int minutes) {
    minutes = std::clamp(minutes, 0, kPttMaxMinutesLimit);
    if (minutes == pttMaxMinutes()) {
        return;
    }
    QSettings().setValue(QStringLiteral("ptt/max_minutes"), minutes);
    applyPttMax();
    Q_EMIT stationChanged();
    log::info(kLog, minutes == 0 ? std::string("PTT-Timer aus: keine Überwachung der Sendedauer")
                                 : "PTT-Timer: " + std::to_string(minutes) + " min");
    const int seconds = minutes * 60;
    const bool live = connected_ && client_ && client_->has("set_ptt_timer") &&
                      attempt([&] { client_->call("set_ptt_timer", {Value::number(seconds)}); });
    if (!live) {
        reconnectForSettings(); // an older service: the TX guard reads it on opening
    }
}

int Radio::pttLimitS() const {
    return pttMaxMinutes() * 60;
}

void Radio::applyPttMax() {
    const std::chrono::seconds max(std::int64_t(pttMaxMinutes()) * 60);
    if (midi_) {
        midi_->engine().setPttMax(max);
    }
    if (console_) {
        console_->engine().setPttMax(max);
    }
    if (footSwitch_) {
        footSwitch_->setMaxKeyed(max);
    }
}

// -- 2R2T mode -----------------------------------------------------------------
// Only when it is on are there ANT RX1/RX2 and ANT TX1/TX2 (side bar). Off means
// RX1 and TX1, regardless of what is remembered per band. The rig chooses the
// channels on opening, so StyXmtr reconnects.

bool Radio::mode2r2t() const {
    return QSettings().value(QStringLiteral("station/mode_2r2t"), false).toBool();
}

void Radio::setMode2r2t(bool on) {
    if (on == mode2r2t()) {
        return;
    }
    QSettings().setValue(QStringLiteral("station/mode_2r2t"), on);
    Q_EMIT stationChanged();
    log::info(kLog, on ? "2R2T-Modus an" : "2R2T-Modus aus");
    reconnectForSettings();
}

void Radio::applyStation(Value& config) const {
    if (const QVariant lnb = lnbMhz(); lnb.isValid()) {
        config.set("lnb_lo_hz", Value::number(lnb.toDouble() * 1e6));
    }
    if (const QVariant converter = txConverterMhz(); converter.isValid()) {
        config.set("tx_converter_lo_hz", Value::number(converter.toDouble() * 1e6));
    }
    config.set("rx_offset_hz", Value::number(rxOffsetOn() ? rxOffsetHz() : 0));
    config.set("tx_offset_hz", Value::number(txOffsetOn() ? txOffsetHz() : 0));
    config.set("beacon_correction", Value::boolean(beaconCorrection()));
    config.set("rade_catch", Value::boolean(radeCatch()));
    config.set("mode_2r2t", Value::boolean(mode2r2t()));
    config.set("xo_correction_write", Value::boolean(xoApply() || xoWritePending_));
    config.set("xo_correction_ppm", Value::number(storedXoPpm()));
    config.set("ptt_timer_s", Value::number(pttMaxMinutes() * 60)); // 0 = off (TxGuard::watch)
    // RADE V2 sends it along (rade_text of FreeDV); empty sends none. FreeDV
    // knows 0-9, A-Z and "/", so a suffix after "-" stays at home.
    config.set("rade_callsign", Value::string(txCallsign().section(QLatin1Char('-'), 0, 0).toStdString()));
    // Antenna per band ("qo100:1,2m:2"), remembered when switching during receive.
    config.set("rx_antenna",
               Value::string(QSettings().value(QStringLiteral("station/rx_antenna")).toString().toStdString()));
    config.set("tx_antenna",
               Value::string(QSettings().value(QStringLiteral("station/tx_antenna")).toString().toStdString()));
    const QSettings settings;
    bool gainOk = false;
    bool noiseOk = false;
    const double gain = settings.value(kCalGain).toDouble(&gainOk);
    const double noise = settings.value(kCalNoise).toDouble(&noiseOk);
    if (gainOk && noiseOk) {
        config.set("rx_gain_db", Value::number(gain));
        config.set("rx_gain_mode", Value::string("manual"));
        config.set("noise_floor_dbfs_per_hz", Value::number(noise));
        config.set("noise_floor_gain_db", Value::number(gain));
        if (const double rate = settings.value(kCalRate).toDouble(); rate > 0.0) {
            config.set("noise_floor_rate_hz", Value::number(rate));
        }
        // Missing after a calibration from before the profile existed: then S/N
        // keeps the plain mean over the transponder.
        config.set("noise_floor_profile", Value::string(settings.value(kCalProfile).toString().toStdString()));
    }
}

// The noise floor per hertz is measured through the filters of one sample rate;
// at another rate it shifts, and S/N, squelch and the audio control go wrong.
void Radio::warnCalibrationRate(const Value& config) const {
    const double calibrated = QSettings().value(kCalRate).toDouble();
    if (calibrated <= 0.0 || !QSettings().contains(kCalNoise)) {
        return;
    }
    double now = 0.0;
    try {
        now = core::Config::fromDict(config).number("rx_sample_rate_hz");
    } catch (const std::exception&) {
        return;
    }
    if (std::abs(now - calibrated) < 1.0) {
        return;
    }
    log::warning(kLog, "Kalibrierung gilt für " + std::to_string(calibrated / 1e6).substr(0, 5) +
                           " MS/s, eingestellt sind " + std::to_string(now / 1e6).substr(0, 5) +
                           " MS/s - S/N, Rauschsperre und Tonregelung rechnen mit falschem Rauschboden, "
                           "bei dieser Abtastrate neu kalibrieren");
}

// -- Station callsign ------------------------------------------------------------
// The measuring frame of the TX offset calibration carries it. Typed in the
// settings or asked for at the first QTOC; for a registered station the
// registered callsign serves without typing.

QString Radio::stationCallsign() const {
    return QSettings().value(QStringLiteral("station/callsign")).toString();
}

QString Radio::txCallsign() const {
    QString callsign = stationCallsign().trimmed();
    if (callsign.isEmpty()) {
        const Value& configured = config_.get("callsign");
        callsign = configured.kind() == Value::Kind::String ? QString::fromStdString(configured.asString()).trimmed()
                                                            : QString();
    }
    if (callsign.isEmpty()) {
        callsign = registration_.value(QStringLiteral("callsign")).toString().trimmed();
    }
    return callsign.toUpper();
}

QString Radio::setStationCallsign(const QString& text) {
    const QString callsign = text.trimmed().toUpper();
    // What the measuring frame can carry: letters, digits, "/" and "-", ten at most.
    static const QRegularExpression allowed(QStringLiteral("^[A-Z0-9/-]{3,10}$"));
    if (!callsign.isEmpty() && !allowed.match(callsign).hasMatch()) {
        return QStringLiteral("Rufzeichen mit 3 bis 10 Zeichen, nur Buchstaben, Ziffern, / und -.");
    }
    if (callsign == stationCallsign()) {
        return {};
    }
    QSettings settings;
    if (callsign.isEmpty()) {
        settings.remove(QStringLiteral("station/callsign"));
    } else {
        settings.setValue(QStringLiteral("station/callsign"), callsign);
    }
    log::info(kLog, "Rufzeichen " + (callsign.isEmpty() ? std::string("gelöscht") : callsign.toStdString()));
    Q_EMIT callsignChanged();
    return {};
}

// -- TX offset calibration -------------------------------------------------------

void Radio::startTxCalibration() {
    startTxCalibrationRun(false);
}

void Radio::startTxCalibrationRun(bool control) {
    const auto refuse = [&](const QString& reason) {
        txCalibration_ = {{QStringLiteral("done"), true},
                          {QStringLiteral("ok"), false},
                          {QStringLiteral("control"), control},
                          {QStringLiteral("reason"), reason}};
        restoreAfterTxCalibration();
        Q_EMIT txCalibrationChanged();
    };
    if (!client_ || !connected_ || !client_->has("tx_calibrate_start")) {
        refuse(QStringLiteral("Der TX-Abgleich braucht einen verbundenen Pluto."));
        return;
    }
    // Remember what is switched below; restoreAfterTxCalibration() sets it
    // back when the run ends, whatever the outcome.
    if (txCalibrationRestore_.isEmpty()) {
        txCalibrationRestore_ = {
            {QStringLiteral("mode"), mode_},
            {QStringLiteral("nr_mode"), rx_.value(QStringLiteral("nr_mode")).toString()},
            {QStringLiteral("auto_rit"), autoRit_.value(QStringLiteral("active")).toBool()},
            {QStringLiteral("rit"), vfo_.value(QStringLiteral("rit")).toBool()},
            {QStringLiteral("xit"), vfo_.value(QStringLiteral("xit")).toBool()},
        };
    }
    // RIT and Auto-RIT (which drives RIT) off, so the run listens on the plain
    // receive frequency, and NR off. XIT stays: with it an operator moves the
    // frame towards the search window, the run takes it into the suggested
    // offset (txcal::Request::xitHz). The offset compensation stays as it is:
    // the run measures what remains on top of it.
    // USB-D or LSB-D: the measuring frame goes out without ALC, as in the
    // digital modes. Switching there also clears RIT and XIT (setMode), so XIT
    // is switched on again afterwards.
    const bool xitOn = vfo_.value(QStringLiteral("xit")).toBool();
    if (mode_ == QLatin1String("USB") || mode_ == QLatin1String("LSB")) {
        setMode(mode_ + QStringLiteral("-D"));
    }
    if (xitOn && !vfo_.value(QStringLiteral("xit")).toBool()) {
        setVfo(QStringLiteral("xit"), true);
    }
    const QString nr = rx_.value(QStringLiteral("nr_mode")).toString();
    if (!nr.isEmpty() && nr != QStringLiteral("off")) {
        setRx(QStringLiteral("nr_mode"), QStringLiteral("off"));
    }
    if (autoRit_.value(QStringLiteral("active")).toBool()) {
        setAutoRit(false);
    }
    if (vfo_.value(QStringLiteral("rit")).toBool()) {
        setVfo(QStringLiteral("rit"), false);
    }
    Value options = Value::map();
    options.set("callsign", Value::string(txCallsign().toStdString()));
    options.set("control", Value::boolean(control));
    options.set("capture_dir", Value::string(QDir(settingsFolder()).filePath(QStringLiteral("QTOC")).toStdString()));
    try {
        txCalibration_ = toVariant(client_->call("tx_calibrate_start", {options})).toMap();
        txCalibrationTimer_.start();
        Q_EMIT txCalibrationChanged();
    } catch (const std::exception& error) {
        refuse(QString::fromStdString(error.what()));
    }
}

void Radio::abortTxCalibration() {
    if (client_ && connected_ && client_->has("tx_calibrate_abort")) {
        attempt([&] { client_->call("tx_calibrate_abort"); });
    }
}

void Radio::pollTxCalibration() {
    if (!client_ || !connected_) {
        txCalibrationTimer_.stop();
        if (txCalibration_.value(QStringLiteral("running")).toBool()) {
            txCalibration_[QStringLiteral("running")] = false;
            txCalibration_[QStringLiteral("done")] = true;
            txCalibration_[QStringLiteral("ok")] = false;
            txCalibration_[QStringLiteral("reason")] = QStringLiteral("Verbindung getrennt.");
            Q_EMIT txCalibrationChanged();
        }
        restoreAfterTxCalibration(); // nothing to set back without a connection: forgotten
        return;
    }
    try {
        const QVariantMap status = toVariant(client_->call("tx_calibrate_status")).toMap();
        if (!status.value(QStringLiteral("running")).toBool()) {
            txCalibrationTimer_.stop();
            restoreAfterTxCalibration();
        }
        if (status != txCalibration_) {
            txCalibration_ = status;
            Q_EMIT txCalibrationChanged();
        }
    } catch (const std::exception&) {
        txCalibrationTimer_.stop();
    }
}

// Mode first: leaving USB-D may bring RIT and XIT back on their own, so
// they are set explicitly afterwards.
void Radio::restoreAfterTxCalibration() {
    if (txCalibrationRestore_.isEmpty()) {
        return;
    }
    const QVariantMap was = std::exchange(txCalibrationRestore_, {});
    if (!client_ || !connected_) {
        return;
    }
    const QString mode = was.value(QStringLiteral("mode")).toString();
    if (!mode.isEmpty() && mode != mode_) {
        setMode(mode);
    }
    for (const QString& key : {QStringLiteral("rit"), QStringLiteral("xit")}) {
        if (vfo_.contains(key) && vfo_.value(key).toBool() != was.value(key).toBool()) {
            setVfo(key, was.value(key).toBool());
        }
    }
    const QString nr = was.value(QStringLiteral("nr_mode")).toString();
    if (!nr.isEmpty() && nr != rx_.value(QStringLiteral("nr_mode")).toString()) {
        setRx(QStringLiteral("nr_mode"), nr);
    }
    if (was.value(QStringLiteral("auto_rit")).toBool() && !autoRit_.value(QStringLiteral("active")).toBool()) {
        setAutoRit(true);
    }
}

void Radio::applyTxCalibration() {
    const QVariant suggested = txCalibration_.value(QStringLiteral("suggested_offset_hz"));
    if (!txCalibration_.value(QStringLiteral("ok")).toBool() ||
        txCalibration_.value(QStringLiteral("control")).toBool() ||
        txCalibration_.value(QStringLiteral("applied")).toBool() || !suggested.isValid() || suggested.isNull()) {
        return;
    }
    setOffset(false, true, int(std::lround(suggested.toDouble())));
    // RIT and XIT were set against the old transmit error and no longer fit;
    // XIT is now inside the new offset. Both offsets to 0, XIT off before the
    // control run, and after it both stay off.
    for (const QString& key : {QStringLiteral("rit_offset"), QStringLiteral("xit_offset")}) {
        if (vfo_.value(key).toDouble() != 0.0) {
            setVfo(key, 0);
        }
    }
    if (vfo_.value(QStringLiteral("xit")).toBool()) {
        setVfo(QStringLiteral("xit"), false);
    }
    // The control run: the same measurement with the new offset, straight away.
    startTxCalibrationRun(true);
    if (!txCalibrationRestore_.isEmpty()) {
        txCalibrationRestore_[QStringLiteral("rit")] = false;
        txCalibrationRestore_[QStringLiteral("xit")] = false;
    }
    txCalibration_[QStringLiteral("applied_offset_hz")] = int(std::lround(suggested.toDouble()));
    Q_EMIT txCalibrationChanged();
}

// -- QTOC-Decode ---------------------------------------------------------------

namespace {
const QString kQtocDecodeKey = QStringLiteral("tune/qtoc_decode");
constexpr double kQtocShowS = 5.0; // a read callsign stays this long above the scope
} // namespace

bool Radio::qtocDecode() const {
    return QSettings().value(kQtocDecodeKey, false).toBool();
}

void Radio::setQtocDecode(bool on) {
    if (on == qtocDecode()) {
        return;
    }
    QSettings().setValue(kQtocDecodeKey, on);
    applyQtocDecode();
    Q_EMIT qtocChanged();
}

// The setting to the rig, and the poll with it.
void Radio::applyQtocDecode() {
    const bool on = qtocDecode();
    if (client_ && connected_ && client_->has("qtoc_decode_set")) {
        attempt([&] { client_->call("qtoc_decode_set", {Value::boolean(on)}); });
    }
    if (on && connected_) {
        qtocTimer_.start();
    } else {
        qtocTimer_.stop();
        if (!qtocHeard_.isEmpty()) {
            qtocHeard_.clear();
            Q_EMIT qtocChanged();
        }
    }
}

void Radio::pollQtoc() {
    if (!client_ || !connected_ || !client_->has("qtoc_decode_status")) {
        qtocTimer_.stop();
        return;
    }
    QVariantList shown;
    // The rig reports the centre of the measuring signal; the mark goes on
    // the station's dial frequency, 1500 Hz below it (above in LSB), the same
    // side the rig listened on.
    const double toDial = mode_.startsWith(QLatin1String("LSB")) ? dsp::pskcal::kSubcarrierHz
                                                                 : -dsp::pskcal::kSubcarrierHz;
    try {
        const QVariantMap status = toVariant(client_->call("qtoc_decode_status")).toMap();
        for (const QVariant& one : status.value(QStringLiteral("heard")).toList()) {
            const QVariantMap h = one.toMap();
            if (h.value(QStringLiteral("age_s")).toDouble() <= kQtocShowS) {
                shown.append(QVariantMap{{QStringLiteral("callsign"), h.value(QStringLiteral("callsign"))},
                                         {QStringLiteral("hz"), h.value(QStringLiteral("hz"))},
                                         {QStringLiteral("dial_hz"), h.value(QStringLiteral("hz")).toDouble() + toDial},
                                         {QStringLiteral("cn0_db_hz"), h.value(QStringLiteral("cn0_db_hz"))}});
            }
        }
    } catch (const std::exception&) {
        return;
    }
    if (shown != qtocHeard_) {
        qtocHeard_ = shown;
        Q_EMIT qtocChanged();
    }
}

// -- Calibrate receive ---------------------------------------------------------

QVariantMap Radio::calibration() const {
    QVariantMap out;
    out.insert(QStringLiteral("running"), calibrating_);
    out.insert(QStringLiteral("progress"), calibrationProgress_);
    out.insert(QStringLiteral("report"), calibrationReport_);
    out.insert(QStringLiteral("error"), calibrationError_);
    out.insert(QStringLiteral("applied"), calibrationApplied_);
    const QSettings settings;
    if (settings.contains(kCalGain)) {
        QVariantMap saved;
        saved.insert(QStringLiteral("gain_db"), settings.value(kCalGain).toDouble());
        saved.insert(QStringLiteral("noise_dbfs_per_hz"), settings.value(kCalNoise).toDouble());
        saved.insert(QStringLiteral("rate_hz"), settings.value(kCalRate).toDouble());
        saved.insert(QStringLiteral("when"), settings.value(kCalWhen).toString());
        out.insert(QStringLiteral("saved"), saved);
    }
    return out;
}

void Radio::setCalibrationTiming(double seconds, int runs, const std::vector<double>& gainsDb) {
    calibrationSeconds_ = seconds;
    calibrationRuns_ = runs;
    calibrationGains_ = gainsDb;
}

void Radio::startCalibration() {
    if (calibrating_ || busy_) {
        return;
    }
    if (calibrator_.joinable()) {
        calibrator_.join();
    }
    const bool reopen = connected_;
    // The measurement sets sample rate and gain itself: the device belongs to it
    // alone, so an open connection is closed for it.
    close();
    Value values = config_;
    // The sample rate chosen in the settings, as when connecting: the noise floor
    // holds for the rate it was measured at, so it must be the one in use.
    if (const QVariant hz = sampleRateHz(); hz.isValid()) {
        values.set("rx_sample_rate_hz", Value::number(hz.toDouble()));
        values.set("tx_sample_rate_hz", Value::number(hz.toDouble()));
    }
    applyStation(values);
    const bool remote = !remoteAddress_.isEmpty();
    if (uriOf(values).empty()) {
        // As when connecting: the service gets the address saved for the Pluto.
        values.set("uri", Value::string(remote ? savedLocalUri().toStdString() : std::string("synth:")));
    }
    calibrating_ = true;
    calibrationProgress_.clear();
    calibrationReport_.clear();
    calibrationError_.clear();
    calibrationApplied_ = false;
    Q_EMIT calibrationChanged();

    device::CalibrationOptions options;
    options.seconds = calibrationSeconds_;
    options.runs = calibrationRuns_;
    if (!calibrationGains_.empty()) {
        options.gainsDb = calibrationGains_;
    }
    options.progress = [this](const std::string& text) {
        QMetaObject::invokeMethod(
            this,
            [this, line = QString::fromStdString(text)] {
                calibrationProgress_ = line;
                Q_EMIT calibrationChanged();
            },
            Qt::QueuedConnection);
    };
    calibrator_ = std::thread([this, values, options, reopen, remote, address = remoteAddress_.toStdString(),
                               token = token_.toStdString()] {
        QVariantMap report;
        QString error;
        try {
            if (remote) {
                // The service measures at its Pluto; the values are kept here and go
                // along with every connection (applyStation).
                Value wanted = Value::map();
                wanted.set("seconds", Value::number(options.seconds));
                wanted.set("runs", Value::integer(options.runs));
                Value gains = Value::list();
                for (const double gain : options.gainsDb) {
                    gains.append(Value::number(gain));
                }
                wanted.set("gains_db", std::move(gains));
                RemoteRig service(address, token, values, {});
                report = toVariant(service.calibrate(wanted, options.progress)).toMap();
                service.close();
            } else {
                report = toVariant(device::calibrateDevice(core::Config::fromDict(values), options).asValue()).toMap();
            }
        } catch (const std::exception& failure) {
            error = QString::fromStdString(failure.what());
        }
        QMetaObject::invokeMethod(
            this, [this, report, error, reopen] { calibrationDone(report, error, reopen); }, Qt::QueuedConnection);
    });
}

void Radio::calibrationDone(const QVariantMap& report, const QString& error, bool reopen) {
    if (calibrator_.joinable()) {
        calibrator_.join();
    }
    calibrating_ = false;
    calibrationReport_ = report;
    calibrationError_ = error;
    if (!error.isEmpty()) {
        log::warning(kLog, "Kalibrierung: " + error.toStdString());
    } else {
        log::info(kLog, "Kalibrierung: " + report.value(QStringLiteral("gain_db")).toString().toStdString() + " dB, " +
                            report.value(QStringLiteral("noise_dbfs_per_hz")).toString().toStdString() + " dBFS/Hz");
    }
    Q_EMIT calibrationChanged();
    if (reopen) {
        open();
    }
}

void Radio::applyCalibration() {
    if (calibrating_ || calibrationReport_.isEmpty()) {
        return;
    }
    QSettings settings;
    settings.setValue(kCalGain, calibrationReport_.value(QStringLiteral("gain_db")).toDouble());
    settings.setValue(kCalNoise, calibrationReport_.value(QStringLiteral("noise_dbfs_per_hz")).toDouble());
    settings.setValue(kCalRate, calibrationReport_.value(QStringLiteral("rate_hz")).toDouble());
    settings.setValue(kCalWhen, QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    settings.setValue(kCalProfile, calibrationReport_.value(QStringLiteral("noise_profile")).toString());
    calibrationApplied_ = true;
    Q_EMIT calibrationChanged();
    // Applies on opening: an open connection is reopened with it right away.
    if (connected_) {
        close();
        open();
    }
}

} // namespace styxmtr::app
