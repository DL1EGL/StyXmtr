#include "core/numtext.h"
#include "core/config.h"
#include "core/relay_channels.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "core/bands.h"
#include "core/callsign.h"
#include "core/pluto_uri.h"
#include "core/qo100.h"
#include "wire/json.h"

namespace styxmtr::core {

using wire::Value;

namespace {

// Limits as in plutotrx/config.py (the Python predecessor in the AdalmPluto
// project); tests/tst_core.cpp checks them against tests/data/core_vectors.json.
constexpr double kTxBufferMsMin = 60.0;
constexpr double kTxBufferMsMax = 500.0;
constexpr double kTxFeedReserveMsMin = 0.0;
constexpr double kTxFeedReserveMsMax = 500.0;
constexpr std::int64_t kTxBlockSamplesChoices[] = {8192, 16384, 32768, 65536};
const char* const kPttOutputs[] = {"power", "gpo", "mio", "usbrelay", "mio+usbrelay"};
const char* const kKnownUriSchemes[] = {
    "ip:", "usb:", "local:", "serial:", "fake:", "replay:", "synth:", "rtl:", "airspyhf:"};
constexpr double kBeaconPllMinHz = 5.0;
constexpr double kBeaconPllMaxHz = 300.0;
constexpr double kOldAgcTargetDbfs = -10.0;
constexpr double kAgcTargetDbfs = -3.0;
// Transmit watchdog: StyXmtr allows 15 minutes in one go, plutotrx 180 s.
// 600 s was StyXmtr's own default for a day (10.12.2026).
constexpr double kOldWatchdogS = 180.0;
constexpr double kOldStyxWatchdogS = 600.0;
constexpr double kWatchdogS = 900.0;

const Value& defaults() {
    static const Value instance = [] {
        QFile file(QStringLiteral(":/config_defaults.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            throw std::runtime_error("config_defaults.json fehlt im Programm");
        }
        return wire::parseJson(file.readAll().toStdString());
    }();
    return instance;
}

std::string pyRepr(const Value& value) {
    switch (value.kind()) {
    case Value::Kind::Float:
        return wire::pythonFloatRepr(value.asDouble());
    case Value::Kind::Int:
        return std::to_string(value.asInt());
    case Value::Kind::Bool:
        return value.asBool() ? "True" : "False";
    case Value::Kind::String:
        return "'" + value.asString() + "'";
    case Value::Kind::Null:
        return "None";
    default:
        return value.debugString();
    }
}

// Python's format(x, "g").
std::string g(double value) {
    return numtext::general(value);
}

} // namespace

std::string configPath() {
    const QByteArray env = qgetenv("PLUTOTRX_CONFIG");
    if (!env.isEmpty()) {
        return QString::fromLocal8Bit(env).toStdString();
    }
    const QString classic = QDir::home().filePath(QStringLiteral(".plutotrx/config.json"));
    const QString moved = QDir::home().filePath(QStringLiteral("LogRunner/plutotrx/AdalmPluto.json"));
    return (!QFileInfo::exists(classic) && QFileInfo::exists(moved) ? moved : classic).toStdString();
}

std::string configDir() {
    const QByteArray env = qgetenv("PLUTOTRX_CONFIG");
    QString config;
    if (!env.isEmpty()) {
        config = QString::fromLocal8Bit(env);
    } else {
        const QString classic = QDir::home().filePath(QStringLiteral(".plutotrx/config.json"));
        const QString moved = QDir::home().filePath(QStringLiteral("LogRunner/plutotrx/AdalmPluto.json"));
        config = !QFileInfo::exists(classic) && QFileInfo::exists(moved) ? moved : classic;
    }
    return QFileInfo(config).absolutePath().toStdString();
}

Config::Config() : values_(defaults()) {}

Config Config::fromDict(const Value& data) {
    Config config;
    if (data.kind() != Value::Kind::Map) {
        return config;
    }
    for (std::size_t i = 0; i < data.keys().size(); ++i) {
        config.values_.set(data.keys()[i], data.items()[i]);
    }
    // The old default of the audio control is in every saved file.
    const Value& agc = config.values_.get("agc_target_dbfs");
    if (agc.isNumber() && agc.asDouble() == kOldAgcTargetDbfs) {
        config.values_.set("agc_target_dbfs", Value::number(kAgcTargetDbfs));
    }
    // Likewise the old watchdog defaults: the file is shared with LogRunner, which
    // keeps reading 180 s from it; StyXmtr reads it (and its own former 600 s)
    // as its own default. Any other value was set on purpose and stays.
    const Value& watchdog = config.values_.get("watchdog_s");
    if (watchdog.isNumber() && (watchdog.asDouble() == kOldWatchdogS || watchdog.asDouble() == kOldStyxWatchdogS)) {
        config.values_.set("watchdog_s", Value::number(kWatchdogS));
    }
    return config;
}

double Config::number(const std::string& key) const {
    const Value& value = values_.get(key);
    return value.isNumber() || value.kind() == Value::Kind::Bool ? value.asDouble() : 0.0;
}

std::int64_t Config::integer(const std::string& key) const {
    const Value& value = values_.get(key);
    return value.isNumber() || value.kind() == Value::Kind::Bool ? value.asInt() : 0;
}

std::string Config::text(const std::string& key) const {
    const Value& value = values_.get(key);
    return value.kind() == Value::Kind::String ? value.asString() : std::string();
}

bool Config::flag(const std::string& key) const {
    const Value& value = values_.get(key);
    return value.kind() == Value::Kind::String ? !value.asString().empty() : value.asBool();
}

std::string Config::repr(const std::string& key) const {
    return pyRepr(values_.get(key));
}

double Config::clampedTxPowerDbm() const {
    return std::min(number("tx_power_dbm"), number("tx_power_dbm_limit"));
}

std::string Config::uri() const {
    return normalizePlutoUri(text("uri"));
}

std::string Config::mqttHost() const {
    const std::string u = uri();
    if (u.rfind("ip:", 0) != 0) {
        return {};
    }
    const std::string rest = u.substr(3);
    return rest.substr(0, rest.find(':'));
}

std::string Config::redactedUri() const {
    const std::string u = uri();
    if (u.rfind("ip:", 0) == 0) {
        return "ip:<adresse>";
    }
    return u.empty() ? "<nicht gesetzt>" : u;
}

double Config::effectiveRxLoHz(double beaconOffsetHz, std::optional<double> rateHz) const {
    if (number("rx_lo_hz") != 0.0) {
        return number("rx_lo_hz");
    }
    // Includes the RX offset (offset compensation): it acts like a higher LNB
    // oscillator. Without it, the transponder slid out of the sampled window at
    // offsets of a few 10 kHz.
    return qo100::planRxLo(rateHz ? *rateHz : number("rx_sample_rate_hz"), number("lnb_lo_hz") + number("rx_offset_hz"),
                           beaconOffsetHz, number("rx_lo_guard_hz"), 0.8, text("rx_lo_placement"))
        .loHz;
}

double Config::effectiveTxLoHz(std::optional<double> uplinkHz) const {
    if (number("tx_lo_hz") != 0.0) {
        return number("tx_lo_hz");
    }
    return qo100::planTxLo(number("tx_sample_rate_hz"), number("tx_lo_guard_hz"), 0.8, text("tx_lo_placement"),
                           uplinkHz)
               .loHz -
           txConverterLoHz();
}

std::vector<std::string> Config::problems() const {
    std::vector<std::string> out = problemsConnection();
    for (const std::vector<std::string>& more : {problemsPtt(), problemsPttOutput()}) {
        out.insert(out.end(), more.begin(), more.end());
    }
    return out;
}

std::vector<std::string> Config::problemsConnection() const {
    std::vector<std::string> out;
    const std::string u = uri();
    if (u.empty()) {
        out.emplace_back("uri fehlt (z. B. 'ip:192.168.2.1' oder 'usb:')");
    } else if (std::none_of(std::begin(kKnownUriSchemes), std::end(kKnownUriSchemes),
                            [&](const char* scheme) { return u.rfind(scheme, 0) == 0; })) {
        out.push_back("uri '" + u + "' hat kein bekanntes Schema");
    }
    if (!text("callsign").empty()) {
        for (const std::string& problem : checkCallsign(text("callsign"))) {
            out.push_back("callsign: " + problem);
        }
    }
    try {
        const std::string referenceKey = text("reference_beacon");
        const qo100::Beacon& reference = qo100::beacon(referenceKey);
        if (reference.key != qo100::beaconMiddle().key) {
            out.push_back("reference_beacon " + repr("reference_beacon") + ": synchronisiert wird nur auf " +
                          qo100::beaconMiddle().name + " ('" + qo100::beaconMiddle().key + "')");
        }
    } catch (const std::out_of_range& error) {
        // str(KeyError) puts the message in quotes, like Python.
        out.push_back("\"" + std::string(error.what()) + "\"");
    }
    const double pll = number("beacon_pll_bandwidth_hz");
    if (pll != 0.0 && !(kBeaconPllMinHz <= pll && pll <= kBeaconPllMaxHz)) {
        out.push_back("beacon_pll_bandwidth_hz " + g(pll) + " ist weder 0 (aus) noch zwischen " + g(kBeaconPllMinHz) +
                      " und " + g(kBeaconPllMaxHz) + " Hz");
    }
    return out;
}

std::vector<std::string> Config::problemsPtt() const {
    std::vector<std::string> out;
    if (number("ptt_off_dbm") > -30.0) {
        out.push_back("ptt_off_dbm " + repr("ptt_off_dbm") +
                      " dBm ist kein sicherer Ruhewert (Firmware-Schwelle liegt bei -40 dBm)");
    }
    if (number("tx_power_dbm_limit") < number("ptt_off_dbm")) {
        out.emplace_back("tx_power_dbm_limit liegt unter der PTT-Schwelle, so kommt die PTT nie");
    }
    if (const auto veto = bands::txConverterVeto(txConverterLoHz())) {
        out.push_back(*veto);
    }
    const double buffer = number("tx_buffer_ms");
    if (!(kTxBufferMsMin <= buffer && buffer <= kTxBufferMsMax)) {
        out.push_back("tx_buffer_ms " + g(buffer) + " liegt nicht zwischen " + g(kTxBufferMsMin) + " und " +
                      g(kTxBufferMsMax) + " ms");
    }
    const double reserve = number("tx_feed_reserve_ms");
    if (!(kTxFeedReserveMsMin <= reserve && reserve <= kTxFeedReserveMsMax)) {
        out.push_back("tx_feed_reserve_ms " + g(reserve) + " liegt nicht zwischen " + g(kTxFeedReserveMsMin) + " und " +
                      g(kTxFeedReserveMsMax) + " ms");
    }
    const std::int64_t block = integer("tx_block_samples");
    if (std::find(std::begin(kTxBlockSamplesChoices), std::end(kTxBlockSamplesChoices), block) ==
        std::end(kTxBlockSamplesChoices)) {
        std::string choices;
        for (std::int64_t n : kTxBlockSamplesChoices) {
            choices += (choices.empty() ? "" : ", ") + std::to_string(n);
        }
        out.push_back("tx_block_samples " + std::to_string(block) + " ist keine der Blockgrössen " + choices);
    }
    if (number("tx_idle_hardwaregain_db") > number("ptt_off_dbm")) {
        out.push_back("tx_idle_hardwaregain_db " + repr("tx_idle_hardwaregain_db") +
                      " dB liegt über der PTT-Schwelle " + repr("ptt_off_dbm") + ". Der Ruhezustand wäre nicht stumm");
    }
    if (number("watchdog_s") <= 0.0) {
        out.emplace_back("watchdog_s muss grösser als 0 sein");
    }
    for (const char* side : {"rx", "tx"}) {
        if (number(std::string(side) + "_sample_rate_hz") <= 0.0) {
            out.push_back(std::string(side) + "_sample_rate_hz muss grösser als 0 sein");
        }
    }
    return out;
}

bool Config::pttByMio() const {
    const std::string output = text("ptt_output");
    return output == "mio" || output == "mio+usbrelay";
}

bool Config::pttByRelays() const {
    const std::string output = text("ptt_output");
    return output == "usbrelay" || output == "mio+usbrelay";
}

std::vector<std::string> Config::problemsPttOutput() const {
    std::vector<std::string> out;
    const std::string output = text("ptt_output");
    if (std::none_of(std::begin(kPttOutputs), std::end(kPttOutputs),
                     [&](const char* known) { return output == known; })) {
        out.push_back("ptt_output " + repr("ptt_output") +
                      " gibt es nicht. Erlaubt: power, gpo, mio, usbrelay, mio+usbrelay");
    }
    const std::int64_t gpo = integer("ptt_gpo_pin");
    if (gpo < 0 || gpo > 3) {
        out.push_back("ptt_gpo_pin " + std::to_string(gpo) + " gibt es nicht, nur GPO0 bis GPO3");
    }
    const std::int64_t mio = integer("ptt_mio_pin");
    if (mio < 0 || mio >= 54) {
        out.push_back("ptt_mio_pin " + std::to_string(mio) + " gibt es nicht, nur MIO0 bis MIO53");
    }
    const auto relays = parseRelayModules(text("ptt_relays"));
    if (!relays) {
        out.push_back("ptt_relays " + repr("ptt_relays") +
                      " ist ungültig. Je Modul ch340:<Port> oder tiny45:<Seriennummer>, dann je Relais (1 bis 8) ein "
                      "Eintrag: ptt:30 bis ptt:2000 oder connect:0 bis connect:60000, durch Leerzeichen getrennt");
    } else if (pttByRelays() &&
               std::none_of(relays->begin(), relays->end(), [](const RelayModule& module) { return module.enabled; })) {
        out.emplace_back("ptt_output 'usbrelay' braucht ein eingeschaltetes Modul in ptt_relays");
    }
    if (pttByMio() && mqttHost().empty()) {
        out.emplace_back("ptt_output 'mio' braucht eine Netzadresse (uri = ip:...) für SSH");
    }
    return out;
}

std::vector<std::string> Config::warningsTxPower() const {
    std::vector<std::string> out;
    if (number("tx_power_dbm") > number("tx_power_dbm_limit")) {
        out.push_back("tx_power_dbm " + repr("tx_power_dbm") + " dBm liegt über der Grenze " +
                      repr("tx_power_dbm_limit") + " dBm, gesendet wird mit der Grenze");
    }
    if (number("tx_drive_dbfs") > number("limiter_dbfs")) {
        out.push_back("tx_drive_dbfs " + g(number("tx_drive_dbfs")) + " liegt über limiter_dbfs " +
                      g(number("limiter_dbfs")) + ". Der Begrenzer vor dem DAC schneidet dann jede Spitze");
    }
    if (number("tx_idle_hardwaregain_db") < kRelayFloorHardwaregainDb) {
        out.push_back("tx_idle_hardwaregain_db " + repr("tx_idle_hardwaregain_db") + " dB liegt unter " +
                      wire::pythonFloatRepr(kRelayFloorHardwaregainDb) +
                      " dB. Mit der PlutoDVB2-Firmware schaltet der PTT-Kontakt dann nicht mit: "
                      "Der Sender bleibt stumm und die Endstufe wird nie getastet");
    }
    return out;
}

} // namespace styxmtr::core
