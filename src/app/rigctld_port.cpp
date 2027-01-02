#include "app/rigctld_port.h"
#include "app/radio.h"
#include "core/qo100.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace styxmtr::app {

namespace {

// The output for WSJT-X through this user interface: tuning works as by
// hand, keying goes through the transmit section - with the same lock (--allow-tx).
// A frequency that was just set counts as the current one for 1.5 s, until the
// next reading confirms it (PENDING_S in LogRunner).
class RigctldPort : public rigctld::RigPort {
public:
    explicit RigctldPort(Radio& radio) : radio_(radio) {}

    bool receiveOnly() const override { return radio_.receiveOnly(); }

    rigctld::Reading reading() override {
        rigctld::Reading out;
        if (!radio_.connected()) {
            return out;
        }
        out.connected = true;
        std::int64_t hz = std::llround(radio_.frequencyHz());
        if (pendingHz_ && hz != *pendingHz_ &&
            std::chrono::steady_clock::now() - pendingAt_ < std::chrono::milliseconds(1500)) {
            hz = *pendingHz_;
        }
        if (hz > 0) {
            out.freqHz = hz;
        }
        if (std::int64_t txHz = std::llround(radio_.txFrequencyHz()); hz > 0 && txHz > 0) {
            // Without split the transmit frequency moves along with one that was just set.
            if (!radio_.vfo().value(QStringLiteral("split")).toBool()) {
                txHz += hz - std::llround(radio_.frequencyHz());
            }
            out.txFreqHz = txHz;
        }
        if (!radio_.mode().isEmpty()) {
            out.mode = rigctld::hamlibName(radio_.mode().toStdString());
        }
        out.tx = radio_.transmit()->ptt();
        return out;
    }

    void tunedByStep(int stepHz) override {
        radio_.noteTuningStep(double(stepHz));
    }

    std::string turnTo(std::int64_t hz) override {
        if (!radio_.connected()) {
            return "Das Rig ist nicht offen.";
        }
        return tuned(std::llround(radio_.turnTo(double(hz))));
    }

    std::string setFrequency(std::int64_t hz) override {
        if (!radio_.connected()) {
            return "Das Rig ist nicht offen.";
        }
        radio_.setFrequency(double(hz));
        if (Radio::isDataMode(radio_.mode())) {
            radio_.keepMode(); // a data program such as WSJT-X chooses the mode itself
        }
        return tuned(hz);
    }

    std::string tuned(std::int64_t hz) {
        if (!radio_.errorText().isEmpty() && std::llround(radio_.frequencyHz()) != hz) {
            return radio_.errorText().toStdString();
        }
        pendingHz_ = hz;
        pendingAt_ = std::chrono::steady_clock::now();
        return {};
    }

    std::string setMode(const std::string& hamlibMode) override {
        const std::optional<std::string> mode = rigctld::rigModeFor(hamlibMode);
        if (!mode) {
            return "Betriebsart " + hamlibMode + " gibt es hier nicht";
        }
        if (!radio_.connected()) {
            return "Das Rig ist nicht offen.";
        }
        radio_.setMode(QString::fromStdString(*mode));
        if (radio_.mode().toStdString() != *mode) {
            return radio_.errorText().isEmpty() ? std::string("abgelehnt") : radio_.errorText().toStdString();
        }
        return {};
    }

    std::string cwKey(bool down, std::int64_t ageUs) override {
        if (!radio_.connected()) {
            return "Das Rig ist nicht offen.";
        }
        return radio_.transmit()->cwKey(down, ageUs);
    }

    std::string setPtt(bool on) override {
        Transmit* tx = radio_.transmit();
        tx->setPtt(on);
        if (tx->ptt() != on) {
            return tx->note().isEmpty() ? std::string("abgelehnt") : tx->note().toStdString();
        }
        return {};
    }

    // -- Controls and buttons, keys as in rigctld::controls() --

    QVariant control(const std::string& fullKey) override {
        const auto [area, key] = split(fullKey);
        if (receiveOnly() && rigctld::transmitControl(fullKey)) {
            return {};
        }
        Transmit* tx = radio_.transmit();
        // Microphone, VOX, EQ and voice keyer live here, not in the rig.
        if (area == "mic") {
            return key == "gain_db" ? QVariant(tx->micGainDb())
                   : key == "boost" ? QVariant(tx->micBoost())
                   : key == "muted" ? QVariant(tx->micMuted())
                                    : QVariant();
        }
        if (area == "vox") {
            return key == "on"               ? QVariant(tx->vox())
                   : key == "threshold_dbfs" ? QVariant(tx->voxThresholdDbfs())
                   : key == "delay_s"        ? QVariant(tx->voxDelayS())
                   : key == "antivox"        ? QVariant(tx->antiVoxLevel())
                                             : QVariant();
        }
        if (area == "eq") {
            if (key == "on") {
                return tx->eqOn();
            }
            if (key == "low_cut") {
                return tx->eqLowCut();
            }
            const QVariantList gains = tx->eqGains();
            const int band = QString::fromStdString(key).toInt() - 1;
            return band >= 0 && band < gains.size() ? gains[band] : QVariant();
        }
        if (area == "keyer") {
            return tx->keyer().value(QString::fromStdString(key));
        }
        if (area == "radio" && key == "step") {
            return radio_.stepHz();
        }
        // recording/playing as switches, elapsed/left as a clock time "0:12" (button image).
        if (area == "record") {
            return radio_.recorder()->state().value(QString::fromStdString(key));
        }
        if (area == "iq") {
            return radio_.iqRecorder()->state().value(QString::fromStdString(key));
        }
        if (area == "panel") {
            return radio_.panelsShown().value(QString::fromStdString(key)); // current1/2 as text
        }
        if (area == "mr") {
            return radio_.memoryReceivers().value(QString::fromStdString(key).toInt() - 1); // {hz, mode, on, held}
        }
        if (area == "tune" && key == "qtoc_decode") {
            return radio_.qtocDecode();
        }
        if (area == "memory" && key == "slots") {
            // The assigned memory buttons as "n:hz:mode", separated by
            // spaces; "0" = none. For the labels on the keypad.
            const QJsonArray slots = memorySlots();
            QStringList filled;
            for (int i = 0; i < slots.size(); ++i) {
                const QJsonObject slot = slots[i].toObject();
                if (!slots[i].isObject() || !slot.contains(QStringLiteral("hz"))) {
                    continue;
                }
                filled << QStringLiteral("%1:%2:%3")
                              .arg(i + 1)
                              .arg(std::llround(slot.value(QStringLiteral("hz")).toDouble()))
                              .arg(slot.value(QStringLiteral("mode")).toString());
            }
            return filled.isEmpty() ? QStringLiteral("0") : filled.join(QLatin1Char(' '));
        }
        if (!radio_.connected()) {
            return {};
        }
        const QString name = QString::fromStdString(key);
        if (area == "rx") {
            if (key == "nr_on") {
                const QVariant mode = radio_.rx().value(QStringLiteral("nr_mode"));
                return mode.isValid() ? QVariant(mode.toString() != QLatin1String("off")) : QVariant();
            }
            return radio_.rx().value(name);
        }
        if (area == "tx") {
            return tx->settings().value(name);
        }
        if (area == "peep") {
            const QVariant peep = tx->settings().value(QStringLiteral("roger_peep"));
            return peep.isValid() ? QVariant(peep.toString() == name) : QVariant();
        }
        if (area == "scope") {
            return radio_.scope().value(name);
        }
        if (area == "vfo") {
            if (key == "other_hz") { // the VFO that is not heard; empty: it cannot be set
                return radio_.canSetOtherVfo() ? radio_.vfo().value(radio_.otherVfo() + QStringLiteral("_hz"))
                                               : QVariant();
            }
            return radio_.vfo().value(name);
        }
        if (area == "auto") {
            if (key == "rit") {
                return radio_.autoRit().value(QStringLiteral("active"));
            }
            const QVariant state = radio_.autoVfo().value(QStringLiteral("state"));
            return state.isValid() ? QVariant(state.toString() == QLatin1String("listening")) : QVariant();
        }
        if (area == "beacon") {
            return radio_.beacon().value(name); // pinned: set by hand
        }
        if (area == "txcal") {
            return radio_.txCalibration().value(name).toBool(); // running
        }
        if (area == "audio" && key == "af_set") {
            return radio_.afSet();
        }
        if (area == "memory" && key == "active") {
            return activeMemory(memorySlots()) + 1; // 0 = none
        }
        if (area == "meter" && key == "strength") {
            // Hamlib's STRENGTH: dB above S9, below that 6 dB per S unit.
            const QVariantMap meter = radio_.sMeter();
            if (!meter.contains(QStringLiteral("s"))) {
                return {};
            }
            const double plus = meter.value(QStringLiteral("plus_db")).toDouble();
            return plus > 0.0 ? plus : (meter.value(QStringLiteral("s")).toDouble() - 9.0) * 6.0;
        }
        if (area == "meter" && key == "db_over_s9") {
            return radio_.sMeter().value(QStringLiteral("db_vs_beacon")); // unlike the S units without an end
        }
        if (area == "radio") {
            if (key == "mode") {
                return radio_.mode().isEmpty() ? QVariant() : QVariant(radio_.mode());
            }
            if (key == "mode#choices") {
                return radio_.modes();
            }
            if (key == "band") {
                return radio_.band().value(QStringLiteral("band"));
            }
            if (key == "band#choices") {
                QStringList keys;
                for (const auto& entry : bands()) {
                    keys << entry.first;
                }
                return keys;
            }
            if (key == "power_max_dbm") {
                const QVariant wanted = radio_.powerMaxDbm();
                return wanted.isValid() ? wanted : tx->meter().value(QStringLiteral("power_max_dbm"));
            }
        }
        return {};
    }

    rigctld::Outcome setControl(const std::string& fullKey, const QVariant& value) override {
        using rigctld::Outcome;
        const auto [area, key] = split(fullKey);
        if (receiveOnly() && rigctld::transmitControl(fullKey)) {
            return Outcome::Unavailable;
        }
        Transmit* tx = radio_.transmit();
        const QString name = QString::fromStdString(key);
        if (area == "mic") {
            if (key == "gain_db") {
                tx->setMicGainDb(value.toDouble());
            } else if (key == "boost") {
                tx->setMicBoost(value.toBool());
            } else if (key == "muted") {
                tx->setMicMuted(value.toBool());
            } else {
                return Outcome::Unavailable;
            }
            return Outcome::Ok;
        }
        if (area == "vox") {
            if (key == "on") {
                tx->setVox(value.toBool());
            } else if (key == "threshold_dbfs") {
                tx->setVoxThresholdDbfs(value.toDouble());
            } else if (key == "delay_s") {
                tx->setVoxDelayS(value.toDouble());
            } else if (key == "antivox") {
                tx->setAntiVoxLevel(value.toInt());
            } else {
                return Outcome::Unavailable;
            }
            return Outcome::Ok;
        }
        if (area == "eq") {
            if (key == "on") {
                tx->setEqOn(value.toBool());
            } else if (key == "low_cut") {
                tx->setEqLowCut(value.toInt());
            } else {
                const int band = name.toInt() - 1;
                if (band < 0 || band >= tx->eqGains().size()) {
                    return Outcome::Unavailable;
                }
                tx->setEqGain(band, value.toDouble());
            }
            return Outcome::Ok;
        }
        if (area == "keyer") {
            const QVariantMap keyer = tx->keyer();
            const bool repeat = key == "repeat" ? value.toBool() : keyer.value(QStringLiteral("repeat")).toBool();
            const double pause = key == "pause_s" ? value.toDouble()
                                                  : keyer.value(QStringLiteral("pause_s"), 5).toDouble();
            tx->keyerOptions(repeat, pause);
            return Outcome::Ok;
        }
        if (area == "tune" && key == "qtoc_decode") {
            radio_.setQtocDecode(value.toBool());
            return Outcome::Ok;
        }
        if (area == "radio" && key == "step") {
            radio_.setStepHz(value.toInt());
            return radio_.stepHz() == value.toInt() ? Outcome::Ok : Outcome::Rejected;
        }
        if (area == "radio" && key == "power_max_dbm") {
            radio_.setPowerMaxDbm(value); // applies on the next open
            return Outcome::Ok;
        }
        if (!radio_.connected()) {
            return Outcome::Rejected;
        }
        if (area == "rx") {
            if (key == "nr_on") {
                return rigCall([&] {
                    radio_.setRx(QStringLiteral("nr_mode"),
                                 value.toBool() ? QStringLiteral("omlsa") : QStringLiteral("off"));
                });
            }
            if (!radio_.rx().contains(name)) {
                return Outcome::Unavailable;
            }
            return rigCall([&] { radio_.setRx(name, value); });
        }
        if (area == "tx") {
            if (!tx->settings().contains(name)) {
                return Outcome::Unavailable;
            }
            tx->setTx(name, value);
            return tx->note().isEmpty() ? Outcome::Ok : Outcome::Rejected;
        }
        if (area == "peep") {
            return this->setPeep(name, value.toBool());
        }
        if (area == "scope") {
            if (!radio_.scope().contains(name)) {
                return Outcome::Unavailable;
            }
            return rigCall([&] { radio_.setScope(name, value); });
        }
        if (fullKey == "vfo/other_hz") {
            if (!radio_.canSetOtherVfo()) {
                return Outcome::Unavailable;
            }
            return rigCall([&] { radio_.setOtherVfoHz(value.toDouble()); });
        }
        if (area == "vfo") {
            if (!radio_.vfo().contains(name) || key == "vfo") {
                return Outcome::Unavailable;
            }
            return rigCall([&] { radio_.setVfo(name, value); });
        }
        if (area == "auto") {
            if (key == "rit") {
                return rigCall([&] { radio_.setAutoRit(value.toBool()); });
            }
            return rigCall([&] {
                if (value.toBool()) {
                    radio_.autoVfoStart();
                } else {
                    radio_.autoVfoCancel();
                }
            });
        }
        if (area == "radio") {
            if (key == "mode") {
                const QString mode = value.toString().toUpper();
                if (!radio_.modes().contains(mode)) {
                    return Outcome::Rejected;
                }
                radio_.setMode(mode);
                return radio_.mode() == mode ? Outcome::Ok : Outcome::Rejected;
            }
            if (key == "band") {
                const QString wanted = value.toString().toLower();
                for (const auto& entry : bands()) {
                    if (entry.first == wanted) {
                        return rigCall([&] { radio_.setFrequency(entry.second); });
                    }
                }
                return Outcome::Rejected;
            }
        }
        return Outcome::Unavailable;
    }

    rigctld::Outcome act(const std::string& action, const std::string& argument) override {
        using rigctld::Outcome;
        if (receiveOnly() && rigctld::transmitAction(action)) {
            return Outcome::Unavailable;
        }
        Transmit* tx = radio_.transmit();
        const int number = QString::fromStdString(argument).toInt();
        if (action == "keyer_play" || action == "keyer_record") {
            if (action == "keyer_play") {
                tx->keyerPlay(number);
            } else {
                tx->keyerRecord(number);
            }
            return tx->note().isEmpty() ? Outcome::Ok : Outcome::Rejected;
        }
        if (action == "keyer_stop") {
            const int playing = tx->keyer().value(QStringLiteral("playing")).toInt();
            if (playing > 0) {
                tx->keyerPlay(playing); // the same button again aborts
            }
            return Outcome::Ok;
        }
        if (action == "eq_flat") {
            tx->eqFlat();
            return Outcome::Ok;
        }
        if (action == "eq_preset") {
            return tx->loadEqPreset(QString::fromStdString(argument)) ? Outcome::Ok : Outcome::Rejected;
        }
        // Expand and collapse displays: the window decides where they sit
        // in the chosen layout.
        if (action.rfind("clock_", 0) == 0) {
            return Outcome::Ok; // display on the image button only
        }
        if (action.rfind("panel_", 0) == 0) {
            Q_EMIT radio_.panelToggleRequested(QString::fromStdString(action.substr(6)));
            return Outcome::Ok;
        }
        // Memory receivers like their buttons; the window keeps them.
        if (action.rfind("mr_", 0) == 0) {
            return this->memoryReceiver(number - 1, QString::fromStdString(action.substr(3)));
        }
        // AF set like the buttons under AF; works without a device, too.
        if (action == "af_set1" || action == "af_set2") {
            radio_.setAfSet(action == "af_set1" ? 1 : 2);
            return Outcome::Ok;
        }
        if (!radio_.connected()) {
            return Outcome::Rejected;
        }
        // Recording like the buttons in its section.
        if (action == "rec_record") {
            radio_.recorder()->toggleRecord();
            return Outcome::Ok;
        }
        if (action == "rec_play") {
            radio_.recorder()->play();
            return Outcome::Ok;
        }
        if (action == "iq_record" || action == "iq_play") {
            IqRecorder* iq = radio_.iqRecorder();
            if (!iq->state().value(QStringLiteral("available")).toBool()) {
                return Outcome::Unavailable;
            }
            if (action == "iq_record") {
                iq->toggleRecord();
            } else {
                iq->play();
            }
            return Outcome::Ok;
        }
        if (action == "vfo_a" || action == "vfo_b" || action == "vfo_equalize" || action == "vfo_b_to_a" ||
            action == "vfo_swap" || action == "vfo_toggle") {
            if (radio_.vfo().isEmpty()) {
                return Outcome::Unavailable;
            }
            QString key = QString::fromStdString(action);
            if (action == "vfo_toggle") {
                const bool onB = radio_.vfo().value(QStringLiteral("vfo")).toString() == QLatin1String("b");
                key = onB ? QStringLiteral("vfo_a") : QStringLiteral("vfo_b");
            }
            return rigCall([&] { radio_.setVfo(key); });
        }
        if (action == "tune_up" || action == "tune_down") {
            return rigCall([&] { radio_.tuneSteps(action == "tune_up" ? 1 : -1); });
        }
        if (action == "band_up" || action == "band_down") {
            const std::vector<std::pair<QString, double>> list = bands();
            if (list.empty()) {
                return Outcome::Unavailable;
            }
            const QString current = radio_.band().value(QStringLiteral("band")).toString();
            int index = -1;
            for (std::size_t i = 0; i < list.size(); ++i) {
                if (list[i].first == current) {
                    index = int(i);
                }
            }
            // Wrap around like a band knob; outside the bands start at the front or the back.
            const int count = int(list.size());
            const bool up = action == "band_up";
            const int next = index < 0 ? (up ? 0 : count - 1) : (index + (up ? 1 : count - 1)) % count;
            return rigCall([&] { radio_.setFrequency(list[std::size_t(next)].second); });
        }
        if (action == "memory_recall") {
            return this->recall(number - 1);
        }
        if (action == "memory_store") {
            return this->store(number - 1);
        }
        if (action == "af_up" || action == "af_down") {
            const QVariant gain = radio_.rx().value(QStringLiteral("af_gain"));
            if (!gain.isValid()) {
                return Outcome::Unavailable;
            }
            // 5 % per press, 0 to the top of the slider in the window (200 %, in
            // USB-D, LSB-D, CW-D and CW-R-D 100 %).
            const int top = radio_.rx().value(QStringLiteral("af_gain_max"), 200).toInt();
            const int next = std::clamp(gain.toInt() + (action == "af_up" ? 5 : -5), 0, top);
            return rigCall([&] { radio_.setRx(QStringLiteral("af_gain"), next); });
        }
        if (action.rfind("tx_tune_", 0) == 0) {
            // One button per signal: off if Tune is already running with this signal;
            // otherwise select the signal and switch Tune on.
            const QString signal = QString::fromStdString(action.substr(8));
            if (!tx->settings().contains(QStringLiteral("tx_tune"))) {
                return Outcome::Unavailable;
            }
            tx->toggleTuneSignal(signal);
            return tx->note().isEmpty() ? Outcome::Ok : Outcome::Rejected;
        }
        if (action == "memory_up" || action == "memory_down") {
            // To the next assigned slot, wrapping around (for the Logitech keypad).
            // Starting point: the slot that currently applies, otherwise the last recalled one.
            const QJsonArray slots = memorySlots();
            std::vector<int> filled;
            for (int i = 0; i < slots.size(); ++i) {
                if (slots[i].isObject()) {
                    filled.push_back(i);
                }
            }
            if (filled.empty()) {
                return Outcome::Rejected;
            }
            const int active = activeMemory(slots);
            const int from = active >= 0 ? active : lastMemory_;
            const bool up = action == "memory_up";
            int next = up ? filled.front() : filled.back();
            for (std::size_t k = 0; k < filled.size(); ++k) {
                const int candidate = up ? filled[k] : filled[filled.size() - 1 - k];
                if (from < 0 || (up ? candidate > from : candidate < from)) {
                    next = candidate;
                    break;
                }
            }
            return this->recall(next);
        }
        if (action == "beacon_auto") {
            return rigCall([&] { radio_.unpinBeacon(); });
        }
        if (action == "tx_calibrate") {
            if (radio_.txCalibration().value(QStringLiteral("running")).toBool()) {
                radio_.abortTxCalibration();
                return Outcome::Ok;
            }
            radio_.startTxCalibration();
            return radio_.txCalibration().value(QStringLiteral("running")).toBool() ? Outcome::Ok : Outcome::Rejected;
        }
        if (action == "tx_calibrate_apply") {
            const QVariantMap cal = radio_.txCalibration();
            if (!cal.value(QStringLiteral("ok")).toBool() || cal.value(QStringLiteral("control")).toBool() ||
                cal.value(QStringLiteral("applied")).toBool()) {
                return Outcome::Rejected;
            }
            radio_.applyTxCalibration();
            return Outcome::Ok;
        }
        return Outcome::Unavailable;
    }

    // On QO-100 remember where it was last tuned - the band button "qo100" leads there.
    // Based on the frequency, not on band_: on a band change that arrives only after it.
    void noteFrequency() {
        const double hz = radio_.frequencyHz();
        if (radio_.connected() && hz >= qo100::kNbDownlinkLow && hz <= qo100::kNbDownlinkHigh) {
            lastQo100Hz_ = hz;
        }
    }

private:
    static std::pair<std::string, std::string> split(const std::string& key) {
        const std::size_t slash = key.find('/');
        if (slash == std::string::npos) {
            return {std::string(), key};
        }
        return {key.substr(0, slash), key.substr(slash + 1)};
    }

    // The memory buttons belong to the window (settings ui/memories, slots as a
    // JSON list of {hz, mode} and memoryRxKeys(), or null).
    static QJsonArray memorySlots() {
        return QJsonDocument::fromJson(QSettings().value(QStringLiteral("ui/memories/slots")).toString().toUtf8())
            .array();
    }

    // The slot (from 0) whose frequency and mode currently apply; -1 = none.
    int activeMemory(const QJsonArray& slots) const {
        if (!radio_.connected()) {
            return -1;
        }
        const std::int64_t hz = std::llround(radio_.frequencyHz());
        for (int i = 0; i < slots.size(); ++i) {
            if (!slots[i].isObject()) {
                continue;
            }
            const QJsonObject slot = slots[i].toObject();
            const QString mode = slot.value(QStringLiteral("mode")).toString();
            if (std::llround(slot.value(QStringLiteral("hz")).toDouble()) == hz &&
                (mode.isEmpty() || mode == radio_.mode())) {
                return i;
            }
        }
        return -1;
    }

    rigctld::Outcome recall(int index) {
        const QJsonArray slots = memorySlots();
        if (index < 0 || index >= slots.size() || !slots[index].isObject()) {
            return rigctld::Outcome::Rejected;
        }
        lastMemory_ = index;
        const QJsonObject slot = slots[index].toObject();
        const rigctld::Outcome tuned = rigCall(
            [&] { radio_.setFrequency(slot.value(QStringLiteral("hz")).toDouble(), true); });
        if (tuned != rigctld::Outcome::Ok) {
            return tuned;
        }
        const QString mode = slot.value(QStringLiteral("mode")).toString();
        if (!mode.isEmpty()) {
            radio_.keepMode();
        }
        if (!mode.isEmpty() && mode != radio_.mode()) {
            const rigctld::Outcome moded = rigCall([&] { radio_.setMode(mode); });
            if (moded != rigctld::Outcome::Ok) {
                return moded;
            }
        }
        // Filter and NR after the mode, like MemoryKeys.recall. Older buttons
        // without these entries leave them as they are; in the data modes the
        // rig manages them itself.
        rigctld::Outcome result = rigctld::Outcome::Ok;
        if (Radio::isDataMode(radio_.mode())) {
            return result;
        }
        for (const QString& key : memoryRxKeys()) {
            const QJsonValue value = slot.value(key);
            if (value.isUndefined() || value.isNull()) {
                continue;
            }
            if (rigCall([&] { radio_.setRx(key, value.toVariant()); }) != rigctld::Outcome::Ok) {
                result = rigctld::Outcome::Rejected;
            }
        }
        return result;
    }

    // Roger beep ("quindar") or CW ID on or off, by the rules of the buttons in
    // the window: neither with VOX, the CW ID only with a callsign.
    rigctld::Outcome setPeep(const QString& kind, bool on) {
        using rigctld::Outcome;
        Transmit* tx = radio_.transmit();
        const QVariantMap settings = tx->settings();
        const QString now = settings.value(QStringLiteral("roger_peep")).toString();
        if (now.isEmpty()) {
            return Outcome::Unavailable;
        }
        if (on == (now == kind)) {
            return Outcome::Ok;
        }
        const bool callsign = !settings.value(QStringLiteral("cw_id_text")).toString().isEmpty();
        if (on && (tx->vox() || (kind == QLatin1String("cw_id") && !callsign))) {
            return Outcome::Rejected;
        }
        tx->setTx(QStringLiteral("roger_peep"), on ? kind : QStringLiteral("off"));
        return tx->note().isEmpty() ? Outcome::Ok : Outcome::Rejected;
    }

    // A button of memory receiver index (from 0): only one the window shows, an
    // empty one can only take the VFO, one that is off has no audio.
    rigctld::Outcome memoryReceiver(int index, const QString& action) {
        const QVariantList receivers = radio_.memoryReceivers();
        if (index < 0 || index >= receivers.size()) {
            return rigctld::Outcome::Unavailable;
        }
        const bool store = action == QLatin1String("store");
        const bool tunes = store || action == QLatin1String("recall");
        const QVariantMap receiver = receivers[index].toMap();
        const bool silent = action == QLatin1String("audio") && !receiver.value(QStringLiteral("on")).toBool();
        if ((!store && receiver.isEmpty()) || silent || (tunes && !radio_.connected())) {
            return rigctld::Outcome::Rejected;
        }
        Q_EMIT radio_.memoryReceiverRequested(index, action);
        return rigctld::Outcome::Ok;
    }

    // What a memory button stores besides frequency and mode - in the order of
    // recall (the filter slot resets the width). Like rxKeys in
    // MemoryKeys.qml.
    static const QStringList& memoryRxKeys() {
        static const QStringList keys = {QStringLiteral("filter"),    QStringLiteral("filter_width"),
                                         QStringLiteral("nr_mode"),   QStringLiteral("nr_level"),
                                         QStringLiteral("squelch"),   QStringLiteral("squelch_mode"),
                                         QStringLiteral("squelch_on")};
        return keys;
    }

    // Frequency, mode, filter, NR and squelch onto a memory button (from 0), like a long press in the
    // window. The memory store belongs to the window: it fetches the list via memoriesStored.
    rigctld::Outcome store(int index) {
        if (index < 0 || index >= 50) {
            return rigctld::Outcome::Rejected;
        }
        QJsonArray slots = memorySlots();
        while (slots.size() <= index) {
            slots.append(QJsonValue());
        }
        QJsonObject slot;
        slot.insert(QStringLiteral("hz"), double(std::llround(radio_.frequencyHz())));
        slot.insert(QStringLiteral("mode"), radio_.mode());
        const QVariantMap rx = Radio::isDataMode(radio_.mode()) ? QVariantMap() : radio_.rx();
        for (const QString& key : memoryRxKeys()) {
            if (rx.contains(key)) {
                slot.insert(key, QJsonValue::fromVariant(rx.value(key)));
            }
        }
        slots[index] = slot;
        QSettings().setValue(QStringLiteral("ui/memories/slots"),
                             QString::fromUtf8(QJsonDocument(slots).toJson(QJsonDocument::Compact)));
        lastMemory_ = index;
        Q_EMIT radio_.memoriesStored();
        return rigctld::Outcome::Ok;
    }

    // A call to Radio: its error text tells whether it worked.
    rigctld::Outcome rigCall(const std::function<void()>& call) {
        call();
        return radio_.errorText().isEmpty() ? rigctld::Outcome::Ok : rigctld::Outcome::Rejected;
    }

    // The band buttons like Choices.bands(): the bands of the rig, then QO-100.
    std::vector<std::pair<QString, double>> bands() const {
        std::vector<std::pair<QString, double>> out;
        const QVariantMap info = radio_.band();
        for (const QVariant& entry : info.value(QStringLiteral("bands")).toList()) {
            const QVariantMap band = entry.toMap();
            out.emplace_back(band.value(QStringLiteral("key")).toString(),
                             band.value(QStringLiteral("start_hz")).toDouble());
        }
        if (info.contains(QStringLiteral("bands")) && info.value(QStringLiteral("qo100"), true).toBool()) {
            out.emplace_back(QStringLiteral("qo100"), lastQo100Hz_);
        }
        return out;
    }

    Radio& radio_;
    std::optional<std::int64_t> pendingHz_;
    std::chrono::steady_clock::time_point pendingAt_{};
    double lastQo100Hz_ = 10'489'750'000.0;
    int lastMemory_ = -1; // last recalled memory slot (from 0)
};

} // namespace

std::unique_ptr<rigctld::RigPort> makeRigctldPort(Radio& radio) {
    auto port = std::make_unique<RigctldPort>(radio);
    RigctldPort* rawPort = port.get();
    QObject::connect(&radio, &Radio::vfoChanged, &radio, [rawPort] { rawPort->noteFrequency(); });
    QObject::connect(&radio, &Radio::stateChanged, &radio, [rawPort] { rawPort->noteFrequency(); });
    return port;
}

} // namespace styxmtr::app
