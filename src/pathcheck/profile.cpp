#include "pathcheck/profile.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <stdexcept>
#include <utility>

namespace styxmtr::pathcheck {

namespace {

using DoubleField = std::pair<const char*, double Sequence::*>;

const std::vector<DoubleField>& sequenceDoubles() {
    static const std::vector<DoubleField> fields{
        {"rate_hz", &Sequence::rateHz},
        {"gap_s", &Sequence::gapS},
        {"fade_s", &Sequence::fadeS},
        {"lead_s", &Sequence::leadS},
        {"tail_s", &Sequence::tailS},
        {"chirp_s", &Sequence::chirpS},
        {"chirp_f1_hz", &Sequence::chirpF1Hz},
        {"chirp_f2_hz", &Sequence::chirpF2Hz},
        {"chirp_dbfs", &Sequence::chirpDbfs},
        {"pilot_s", &Sequence::pilotS},
        {"pilot_hz", &Sequence::pilotHz},
        {"pilot_dbfs", &Sequence::pilotDbfs},
        {"sweep_s", &Sequence::sweepS},
        {"sweep_f1_hz", &Sequence::sweepF1Hz},
        {"sweep_f2_hz", &Sequence::sweepF2Hz},
        {"sweep_dbfs", &Sequence::sweepDbfs},
        {"noise_s", &Sequence::noiseS},
        {"noise_f1_hz", &Sequence::noiseF1Hz},
        {"noise_f2_hz", &Sequence::noiseF2Hz},
        {"noise_dbfs_rms", &Sequence::noiseDbfsRms},
        {"twotone_s", &Sequence::twotoneS},
        {"twotone_dbfs_each", &Sequence::twotoneDbfsEach},
        {"stair_hz", &Sequence::stairHz},
        {"stair_from_dbfs", &Sequence::stairFromDbfs},
        {"stair_to_dbfs", &Sequence::stairToDbfs},
        {"stair_step_s", &Sequence::stairStepS},
        {"silence_s", &Sequence::silenceS},
        {"speech_peak_dbfs", &Sequence::speechPeakDbfs},
    };
    return fields;
}

using TargetField = std::pair<const char*, std::optional<double> Targets::*>;

const std::vector<TargetField>& targetFields() {
    static const std::vector<TargetField> fields{
        {"amplitude_db", &Targets::amplitudeDb},  {"group_delay_ms", &Targets::groupDelayMs},
        {"thd_percent", &Targets::thdPercent},    {"imd3_db", &Targets::imd3Db},
        {"freq_error_hz", &Targets::freqErrorHz}, {"linearity_db", &Targets::linearityDb},
        {"carrier_db", &Targets::carrierDb},      {"sideband_db", &Targets::sidebandDb},
        {"image_db", &Targets::imageDb},          {"snr_db", &Targets::snrDb},
        {"speech_nsim", &Targets::speechNsim},    {"latency_ms", &Targets::latencyMs},
        {"drift_ppm", &Targets::driftPpm},
    };
    return fields;
}

[[noreturn]] void unknownKey(const char* where, const QString& key) {
    throw std::invalid_argument(std::string(where) + ": unbekannter Schluessel " + key.toStdString());
}

void fillSequence(Sequence& seq, const QJsonObject& o) {
    for (auto it = o.begin(); it != o.end(); ++it) {
        const std::string key = it.key().toStdString();
        bool done = false;
        for (const auto& [name, member] : sequenceDoubles()) {
            if (key == name) {
                seq.*member = it.value().toDouble();
                done = true;
                break;
            }
        }
        if (done) {
            continue;
        }
        if (key == "noise_seed") {
            seq.noiseSeed = it.value().toInteger();
        } else if (key == "stair_steps") {
            seq.stairSteps = it.value().toInt();
        } else if (key == "speech_wav") {
            seq.speechWav = it.value().toString().toStdString();
        } else if (key == "twotone_hz") {
            const QJsonArray a = it.value().toArray();
            if (a.size() != 2) {
                throw std::invalid_argument("Sequence: twotone_hz braucht zwei Werte");
            }
            seq.twotoneHz = {a[0].toDouble(), a[1].toDouble()};
        } else if (key == "parts") {
            seq.parts.clear();
            for (const QJsonValue& v : it.value().toArray()) {
                seq.parts.push_back(v.toString().toStdString());
            }
        } else {
            unknownKey("Sequence", it.key());
        }
    }
}

void fillTargets(Targets& t, const QJsonObject& o) {
    for (auto it = o.begin(); it != o.end(); ++it) {
        const std::string key = it.key().toStdString();
        bool done = false;
        for (const auto& [name, member] : targetFields()) {
            if (key == name) {
                t.*member = it.value().isNull() ? std::nullopt : std::optional<double>(it.value().toDouble());
                done = true;
                break;
            }
        }
        if (!done) {
            unknownKey("Targets", it.key());
        }
    }
}

} // namespace

std::optional<double> Targets::byName(const std::string& name) const {
    for (const auto& [key, member] : targetFields()) {
        if (name == key) {
            return this->*member;
        }
    }
    return std::nullopt;
}

std::map<std::string, Targets> Profile::defaultTargets() {
    // Stricter on level A, because only our own code is measured there. An ideal
    // 300-3000 Hz channel reaches a speech score of 1.000.
    Targets a;
    a.amplitudeDb = 0.5;
    a.thdPercent = 0.1;
    a.speechNsim = 0.98;
    return {{"A", a}, {"B", Targets{}}, {"C", Targets{}}};
}

Profile profileFromJson(const std::string& text) {
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(text), &error);
    if (!doc.isObject()) {
        throw std::invalid_argument("Profil: kein JSON-Objekt (" + error.errorString().toStdString() + ")");
    }
    Profile p;
    const QJsonObject o = doc.object();
    for (auto it = o.begin(); it != o.end(); ++it) {
        const QString key = it.key();
        if (key == QLatin1String("name")) {
            p.name = it.value().toString().toStdString();
        } else if (key == QLatin1String("power_response")) {
            p.powerResponse = it.value().toBool();
        } else if (key == QLatin1String("min_coherence")) {
            p.minCoherence = it.value().toDouble();
        } else if (key == QLatin1String("sequence")) {
            fillSequence(p.sequence, it.value().toObject());
        } else if (key == QLatin1String("band_hz")) {
            const QJsonArray a = it.value().toArray();
            if (a.size() != 2) {
                throw std::invalid_argument("Profil: band_hz braucht zwei Werte");
            }
            p.bandHz = {a[0].toDouble(), a[1].toDouble()};
        } else if (key == QLatin1String("targets")) {
            const QJsonObject levels = it.value().toObject();
            for (auto lv = levels.begin(); lv != levels.end(); ++lv) {
                fillTargets(p.targets[lv.key().toStdString()], lv.value().toObject());
            }
        } else if (key == QLatin1String("safety")) {
            // Level C: not implemented here.
        } else {
            unknownKey("Profil", key);
        }
    }
    return p;
}

Profile loadProfile(const std::string& path) {
    if (path.empty()) {
        return Profile{};
    }
    QFile file(QString::fromStdString(path));
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::invalid_argument("Profil nicht lesbar: " + path);
    }
    return profileFromJson(file.readAll().toStdString());
}

} // namespace styxmtr::pathcheck
