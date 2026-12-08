#include "pathcheck/run.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTextStream>

#include <cctype>
#include <cstdio>
#include <limits>
#include <stdexcept>

#include "pathcheck/align.h"
#include "pathcheck/analyze.h"
#include "pathcheck/speech.h"

namespace styxmtr::pathcheck {

namespace {

const double kNan = std::nan("");

DVec seg(const TestSignal& sig, const std::string& name, const DVec& arr) {
    const Segment& s = sig.segment(name);
    return slice(arr, s.start, s.stop);
}

// The middle of a segment: without the first and last `fraction`.
DVec middle(const DVec& x, double fraction) {
    const auto rand = std::size_t(fraction * double(x.size()));
    return slice(x, rand, x.size() - rand);
}

// x[int(0.1 n) : int(0.9 n)]: the silence without its edges, as in Python.
DVec tenToNinety(const DVec& x) {
    return slice(x, std::size_t(0.1 * double(x.size())), std::size_t(0.9 * double(x.size())));
}

class RunAnalysis {
public:
    RunAnalysis(const TestSignal& sig, const Profile& profile, DVec y)
        : sig_(sig), seq_(profile.sequence), profile_(profile), rate_(sig.rateHz), band_(profile.bandHz),
          x_(toDouble(sig.audio)), y_(std::move(y)) {
        for (const char* k : {"amplitude_dev_db", "group_delay_ripple_ms", "edge_low_hz", "edge_high_hz",
                              "coherence_min", "thd_percent", "imd3_db", "freq_error_hz", "pilot_dbfs", "linearity_db",
                              "compression_top_db", "snr_db", "speech_nsim", "speech_nsim_ideal", "speech_snr_db"}) {
            out_.values[k] = kNan;
        }
    }

    // Frequency error first, then remove it from the signal: otherwise the phase of
    // the cross spectra rotates and the averaging cancels everything out.
    void pilot() {
        if (!sig_.has("pilot")) {
            return;
        }
        const DVec p = middle(seg(sig_, "pilot", y_), 0.2);
        const auto [fPilot, level] = tonePeak(p, rate_, seq_.pilotHz);
        pPilot_ = level;
        out_.values["pilot_dbfs"] = level;
        const double abhebung = toneProminenceDb(p, rate_, seq_.pilotHz);
        out_.pilotProminenceDb = abhebung;
        if (abhebung >= kMinPilotProminenceDb) {
            const double err = fPilot - seq_.pilotHz;
            out_.values["freq_error_hz"] = err;
            if (std::abs(err) > 0.05) {
                y_ = shiftFrequency(y_, rate_, -err);
            }
        }
    }

    void speech() {
        std::vector<std::string> names;
        DVec noten;
        for (const Segment& s : sig_.segments) {
            if (!isSpeech(s.name)) {
                continue;
            }
            const SpeechNote note = speechNote(seg(sig_, s.name, x_), seg(sig_, s.name, y_), rate_, band_);
            out_.values[s.name + "_nsim"] = note.nsim;
            names.push_back(s.name);
            noten.push_back(note.nsim);
        }
        if (names.empty()) {
            return;
        }
        out_.values["speech_nsim"] = mean(noten);
        if (sig_.has("silence")) {
            speechIdeal(names);
        }
    }

    void snr() {
        if (sig_.has("silence") && std::isfinite(pPilot_)) {
            const double rausch = rmsDb(tenToNinety(seg(sig_, "silence", y_)));
            out_.values["snr_db"] = std::min(pPilot_ - 3.0103 - rausch, kSnrCapDb);
        }
    }

    void response() {
        Transfer tr;
        if (profile_.powerResponse && sig_.has("silence")) {
            tr = transferPower(seg(sig_, "noise", x_), middle(seg(sig_, "noise", y_), 0.1),
                               middle(seg(sig_, "silence", y_), 0.1), rate_);
        } else {
            tr = transferH1(seg(sig_, "noise", x_), seg(sig_, "noise", y_), rate_);
        }
        const Response rp = pathcheck::response(tr, band_, 1'000.0, profile_.minCoherence);
        out_.values["amplitude_dev_db"] = rp.amplitudeDevDb;
        out_.values["group_delay_ripple_ms"] = rp.groupDelayRippleMs;
        out_.values["edge_low_hz"] = rp.edgeLowHz.value_or(kNan);
        out_.values["edge_high_hz"] = rp.edgeHighHz.value_or(kNan);
        // Smallest coherence where something passes through.
        double kmin = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < tr.freqs.size(); ++i) {
            const bool imBand = tr.freqs[i] >= band_[0] && tr.freqs[i] <= band_[1];
            if (imBand && rp.levelDb[i] >= -kStopbandDb) {
                kmin = std::min(kmin, tr.coherence[i]);
            }
        }
        out_.values["coherence_min"] = std::isfinite(kmin) ? kmin : kNan;
    }

    void distortion() {
        if (sig_.has("sweep")) {
            out_.values["thd_percent"] = farinaThd(seg(sig_, "sweep", x_), seg(sig_, "sweep", y_), rate_,
                                                   seq_.sweepF1Hz, seq_.sweepF2Hz, seq_.sweepS, band_);
        }
        if (sig_.has("twotone")) {
            out_.values["imd3_db"] =
                imd3(seg(sig_, "twotone", y_), rate_, seq_.twotoneHz[0], seq_.twotoneHz[1], band_).at("imd3_db");
        }
        if (sig_.has("stair")) {
            const Linearity li = linearity(seg(sig_, "stair", y_), rate_, stairLevels(seq_), seq_.stairStepS);
            out_.values["linearity_db"] = li.deviationDb;
            out_.values["compression_top_db"] = li.compressionTopDb;
        }
    }

    Analysis take() { return std::move(out_); }

private:
    // Comparison: an ideal path with the noise of this run.
    void speechIdeal(const std::vector<std::string>& names) {
        const DVec stille = tenToNinety(seg(sig_, "silence", y_));
        double g = 0.0;
        if (sig_.has("noise")) {
            g = pathGain(seg(sig_, "noise", x_), seg(sig_, "noise", y_), stille, rate_, band_);
        } else {
            DVec gains;
            for (const std::string& n : names) {
                gains.push_back(pathGain(seg(sig_, n, x_), seg(sig_, n, y_), stille, rate_, band_));
            }
            g = mean(gains);
        }
        DVec nsims;
        DVec snrs;
        for (const std::string& n : names) {
            const auto [nsim, snrDb] = idealNote(seg(sig_, n, x_), stille, g, rate_, band_);
            nsims.push_back(nsim);
            snrs.push_back(snrDb);
        }
        out_.values["speech_nsim_ideal"] = mean(nsims);
        out_.values["speech_snr_db"] = std::min(mean(snrs), kSnrCapDb);
    }

    const TestSignal& sig_;
    const Sequence& seq_;
    const Profile& profile_;
    double rate_;
    std::array<double, 2> band_;
    DVec x_;
    DVec y_;
    double pPilot_ = kNan;
    Analysis out_;
};

std::string fixed(double v, int digits) {
    if (!std::isfinite(v)) {
        return "-";
    }
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", digits, v);
    return buf;
}

std::string gNumber(double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%g", v);
    return buf;
}

// Length in characters, not in bytes (UTF-8).
std::size_t chars(const std::string& s) {
    std::size_t n = 0;
    for (unsigned char c : s) {
        n += (c & 0xC0) != 0x80 ? 1 : 0;
    }
    return n;
}

std::string padRight(const std::string& s, std::size_t w) {
    const std::size_t n = chars(s);
    return n >= w ? s : s + std::string(w - n, ' ');
}

std::string padLeft(const std::string& s, std::size_t w) {
    const std::size_t n = chars(s);
    return n >= w ? s : std::string(w - n, ' ') + s;
}

QJsonValue jsonNumber(double v) {
    return std::isfinite(v) ? QJsonValue(v) : QJsonValue(QJsonValue::Null);
}

QJsonObject valuesJson(const Values& v) {
    QJsonObject o;
    for (const auto& [k, x] : v) {
        o.insert(QString::fromStdString(k), jsonNumber(x));
    }
    return o;
}

Values valuesFrom(const QJsonObject& o) {
    Values v;
    for (auto it = o.begin(); it != o.end(); ++it) {
        v[it.key().toStdString()] = it.value().isDouble() ? it.value().toDouble() : kNan;
    }
    return v;
}

QJsonObject stagesJson(const Stages& s) {
    return QJsonObject{
        {"mode", QString::fromStdString(s.mode)},
        {"tbw", QString::fromStdString(s.tbw)},
        {"comp_level", s.compLevel},
        {"clip_db", s.clipDb},
        {"presence_db", s.presenceDb},
        {"highpass_hz", s.highpassHz},
        {"alc", s.alc},
        {"drive_dbfs", s.driveDbfs},
        {"rx_agc", QString::fromStdString(s.rxAgc)},
        {"rx_filter", QString::fromStdString(s.rxFilter)},
        {"rx_nr", QString::fromStdString(s.rxNr)},
        {"tx_rate_hz", s.txRateHz},
    };
}

QJsonObject profileJson(const Profile& p, const std::string& level) {
    const Sequence& s = p.sequence;
    QJsonArray parts;
    for (const std::string& n : s.parts) {
        parts.append(QString::fromStdString(n));
    }
    const QJsonObject seq{
        {"rate_hz", s.rateHz},
        {"gap_s", s.gapS},
        {"fade_s", s.fadeS},
        {"lead_s", s.leadS},
        {"tail_s", s.tailS},
        {"chirp_s", s.chirpS},
        {"chirp_f1_hz", s.chirpF1Hz},
        {"chirp_f2_hz", s.chirpF2Hz},
        {"chirp_dbfs", s.chirpDbfs},
        {"pilot_s", s.pilotS},
        {"pilot_hz", s.pilotHz},
        {"pilot_dbfs", s.pilotDbfs},
        {"sweep_s", s.sweepS},
        {"sweep_f1_hz", s.sweepF1Hz},
        {"sweep_f2_hz", s.sweepF2Hz},
        {"sweep_dbfs", s.sweepDbfs},
        {"noise_s", s.noiseS},
        {"noise_f1_hz", s.noiseF1Hz},
        {"noise_f2_hz", s.noiseF2Hz},
        {"noise_dbfs_rms", s.noiseDbfsRms},
        {"noise_seed", s.noiseSeed},
        {"noise_generator", "splitmix64-boxmuller"},
        {"twotone_s", s.twotoneS},
        {"twotone_hz", QJsonArray{s.twotoneHz[0], s.twotoneHz[1]}},
        {"twotone_dbfs_each", s.twotoneDbfsEach},
        {"stair_hz", s.stairHz},
        {"stair_from_dbfs", s.stairFromDbfs},
        {"stair_to_dbfs", s.stairToDbfs},
        {"stair_steps", s.stairSteps},
        {"stair_step_s", s.stairStepS},
        {"silence_s", s.silenceS},
        {"speech_wav", QString::fromStdString(s.speechWav)},
        {"speech_peak_dbfs", s.speechPeakDbfs},
        {"parts", parts},
    };
    QJsonObject targets;
    const Targets& t = p.targets.at(level);
    for (const char* name :
         {"amplitude_db", "group_delay_ms", "thd_percent", "imd3_db", "freq_error_hz", "linearity_db", "carrier_db",
          "sideband_db", "image_db", "snr_db", "speech_nsim", "latency_ms", "drift_ppm"}) {
        const auto v = t.byName(name);
        targets.insert(name, v ? QJsonValue(*v) : QJsonValue(QJsonValue::Null));
    }
    return QJsonObject{
        {"name", QString::fromStdString(p.name)},
        {"sequence", seq},
        {"band_hz", QJsonArray{p.bandHz[0], p.bandHz[1]}},
        {"min_coherence", p.minCoherence},
        {"power_response", p.powerResponse},
        {"targets", QJsonObject{{QString::fromStdString(level), targets}}},
    };
}

std::string gitCommit() {
#ifdef STYXMTR_SOURCE_DIR
    QProcess git;
    git.setWorkingDirectory(QStringLiteral(STYXMTR_SOURCE_DIR));
    git.start(QStringLiteral("git"), {QStringLiteral("rev-parse"), QStringLiteral("--short"), QStringLiteral("HEAD")});
    if (git.waitForFinished(5000) && git.exitStatus() == QProcess::NormalExit && git.exitCode() == 0) {
        return git.readAllStandardOutput().trimmed().toStdString();
    }
#endif
    return {};
}

struct HistoryEntry {
    int id = 0;
    bool baseline = false;
    std::string level;
    std::string mode;
    Values values;
};

std::vector<HistoryEntry> readHistory(const QString& path) {
    std::vector<HistoryEntry> out;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return out;
    }
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        if (o.isEmpty()) {
            continue;
        }
        out.push_back({o.value("id").toInt(), o.value("baseline").toBool(), o.value("level").toString().toStdString(),
                       o.value("mode").toString().toStdString(), valuesFrom(o.value("values").toObject())});
    }
    return out;
}

void writeJson(const QString& path, const QJsonObject& o) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) < 0) {
        throw std::runtime_error(path.toStdString() + ": nicht schreibbar");
    }
}

} // namespace

Analysis analyzeRun(const TestSignal& sig, const Profile& profile, DVec y) {
    RunAnalysis a(sig, profile, std::move(y));
    a.pilot();
    a.speech();
    a.snr();
    if (sig.has("noise")) {
        a.response();
        a.distortion();
    }
    return a.take();
}

Values alignAndMeasure(const TestSignal& sig, const Profile& profile, const DVec& rx, const IqTap* tap,
                       const std::string& mode, std::vector<std::string>& notes) {
    const Sequence& seq = profile.sequence;
    const Alignment ausr = align(sig.audio.size(), rx, chirp(seq), sig.segment("chirp_start").start,
                                 sig.segment("chirp_end").start, seq.rateHz, 2.0);
    if (!ausr.driftTrusted) {
        notes.push_back("Zweiter Chirp nicht plausibel (Drift über " + fixed(kMaxDriftPpm, 0) +
                        " ppm) - nur nach dem ersten ausgerichtet, ohne Driftkorrektur");
    }
    if (ausr.match < 0.5) {
        notes.push_back("Chirp kaum wiedergefunden (Übereinstimmung " + fixed(ausr.match, 2) + ") - Messung fraglich");
    }
    Analysis an = analyzeRun(sig, profile, ausr.aligned);
    if (std::isfinite(an.pilotProminenceDb) && an.pilotProminenceDb < kMinPilotProminenceDb) {
        notes.push_back("Pilot nur " + fixed(an.pilotProminenceDb, 1) + " dB über seinem Umfeld (nötig " +
                        fixed(kMinPilotProminenceDb, 0) + " dB) - Frequenzfehler nicht bestimmt, nicht korrigiert");
    }
    Values v = std::move(an.values);
    v["latency_ms"] = ausr.latencyS * 1e3;
    v["drift_ppm"] = ausr.driftPpm;
    if (tap != nullptr) {
        const IqMeasure m = measureIq(*tap, mode, seq.pilotHz, seq.pilotS);
        v["carrier_db"] = m.wantedDb - m.carrierDb;
        v["sideband_db"] = m.wantedDb - m.sidebandDb;
        v["image_db"] = m.wantedDb - m.imageDb;
    } else {
        v["carrier_db"] = v["sideband_db"] = v["image_db"] = kNan;
    }
    return v;
}

const std::vector<Metric>& metrics() {
    static const std::vector<Metric> list{
        {"amplitude_dev_db", "Amplitudengang (Abweichung)", "dB", "amplitude_db", "max", 2},
        {"group_delay_ripple_ms", "Gruppenlaufzeit-Welligkeit", "ms", "group_delay_ms", "max", 2},
        {"thd_percent", "Klirrfaktor (THD)", "%", "thd_percent", "max", 3},
        {"imd3_db", "Intermodulation (IMD3)", "dB", "imd3_db", "max_signed", 1},
        {"freq_error_hz", "Frequenzfehler", "Hz", "freq_error_hz", "max", 3},
        {"linearity_db", "Pegellinearität", "dB", "linearity_db", "max", 2},
        {"carrier_db", "Trägerrest (Abstand)", "dB", "carrier_db", "min", 1},
        {"sideband_db", "Gegenseitenband (Abstand)", "dB", "sideband_db", "min", 1},
        {"image_db", "I/Q-Spiegel (Abstand)", "dB", "image_db", "min", 1},
        {"edge_low_hz", "untere Bandkante (-3 dB)", "Hz", "", "max", 0},
        {"edge_high_hz", "obere Bandkante (-3 dB)", "Hz", "", "max", 0},
        {"latency_ms", "Latenz", "ms", "", "max", 1},
        {"drift_ppm", "Drift", "ppm", "", "max", 2},
        {"snr_db", "Signal-Rausch-Abstand", "dB", "", "max", 1},
        {"speech_nsim", "Sprachnote (NSIM, 0-1)", "", "speech_nsim", "min", 3},
        {"speech_de_nsim", "  davon deutsch (150 Hz)", "", "", "max", 3},
        {"speech_nsim_ideal", "  idealer Weg, gleiches Rauschen", "", "", "max", 3},
        {"speech_snr_db", "  Sprach-Rausch-Abstand", "dB", "", "max", 1},
        {"coherence_min", "Kohärenz, kleinste im Band", "", "", "max", 3},
    };
    return list;
}

std::string verdict(const Metric& m, std::optional<double> value, const Targets& targets) {
    const std::optional<double> target = *m.target ? targets.byName(m.target) : std::nullopt;
    if (!target || !value || !std::isfinite(*value)) {
        return "info";
    }
    const std::string rule = m.rule;
    if (rule == "min") {
        return *value >= *target ? "gruen" : (*value >= *target - 5.0 ? "gelb" : "rot");
    }
    if (rule == "max_signed") {
        return *value <= *target ? "gruen" : (*value <= *target + 5.0 ? "gelb" : "rot");
    }
    const double betrag = std::abs(*value);
    return betrag <= *target ? "gruen" : (betrag <= 1.5 * *target ? "gelb" : "rot");
}

std::string consoleTable(const Values& values, const Targets& targets, const Values* previous, const Values* baseline) {
    const std::map<std::string, std::string> zeichen{
        {"gruen", "[ok]"}, {"gelb", "[~ ]"}, {"rot", "[!!]"}, {"info", "    "}};
    std::string out = std::string(5, ' ') + padRight("Messwert", 32) + padLeft("Wert", 12) + "  " +
                      padLeft("Ziel", 10) + "  " + padLeft("Δ letzter", 10) + "  " + padLeft("Δ Basis", 10) + "\n" +
                      std::string(86, '-') + "\n";
    for (const Metric& m : metrics()) {
        const auto it = values.find(m.key);
        const std::optional<double> v = it == values.end() ? std::nullopt : std::optional<double>(it->second);
        const std::optional<double> t = *m.target ? targets.byName(m.target) : std::nullopt;
        std::string zt = "-";
        if (t) {
            const double tv = t.value_or(0.0); // otherwise GCC considers *t possibly uninitialized
            const std::string rule = m.rule;
            const std::string key = m.key;
            if (rule == "max_signed") {
                zt = "≤ " + gNumber(tv);
            } else if (rule == "min") {
                zt = "≥ " + gNumber(tv);
            } else if (key == "amplitude_dev_db" || key == "freq_error_hz") {
                zt = "±" + gNumber(tv);
            } else {
                zt = "< " + gNumber(tv);
            }
        }
        auto delta = [&](const Values* alt) -> std::string {
            if (alt == nullptr || !v) {
                return "-";
            }
            const auto a = alt->find(m.key);
            if (a == alt->end()) {
                return "-";
            }
            const double d = *v - a->second;
            if (!std::isfinite(d)) {
                return "-";
            }
            char buf[64];
            std::snprintf(buf, sizeof buf, "%+.*f", m.digits, d);
            return buf;
        };
        out += zeichen.at(verdict(m, v, targets)) + " " + padRight(m.label, 32) +
               padLeft(v ? fixed(*v, m.digits) : "-", 9) + " " + padRight(m.unit, 3) + padLeft(zt, 10) + "  " +
               padLeft(delta(previous), 10) + "  " + padLeft(delta(baseline), 10) + "\n";
    }
    return out;
}

std::string defaultDataDir() {
    const QByteArray env = qgetenv("LOGRUNNER_HOME");
    const QString home = env.isEmpty() ? QDir::home().filePath(QStringLiteral("LogRunner"))
                                       : QString::fromLocal8Bit(env);
    return QDir(home).filePath(QStringLiteral("styxmtr/pathcheck")).toStdString();
}

RunResult run(const Profile& profile, const core::Config& cfg, const RunOptions& options) {
    std::string level = options.level;
    for (char& c : level) {
        c = char(std::toupper(static_cast<unsigned char>(c)));
    }
    if (level != "A") {
        throw std::invalid_argument("Ebene " + level +
                                    " gibt es in StyXmtr noch nicht - gebaut ist A (Software-Loopback). "
                                    "B und C brauchen den Pluto und laufen bis dahin mit plutotrx.");
    }
    const Sequence& seq = profile.sequence;
    const TestSignal sig = build(seq, options.overrides);
    std::vector<std::string> notes = sig.notes;
    const core::Config kette = options.asConfigured ? cfg : neutralConfig(cfg);

    const QString dataDir = QString::fromStdString(options.dataDir.empty() ? defaultDataDir() : options.dataDir);
    const QDateTime jetzt = QDateTime::currentDateTimeUtc();
    const QString runDir = QDir(dataDir).filePath(QStringLiteral("runs/%1_%2_%3")
                                                      .arg(jetzt.toString(QStringLiteral("yyyyMMdd-HHmmss")),
                                                           QString::fromStdString(level),
                                                           QString::fromStdString(options.mode)));
    if (!QDir().mkpath(runDir)) {
        throw std::runtime_error(runDir.toStdString() + ": nicht anlegbar");
    }

    std::vector<Values> laeufe;
    DVec ersterRx;
    Stages stufen;
    for (int i = 0; i < std::max(1, options.runs); ++i) {
        LevelARun lauf = runLevelA(sig.audio, kette, options.mode, options.downlinkHz, options.tbw, seq.pilotHz);
        if (i == 0) {
            ersterRx = lauf.audio;
        }
        stufen = lauf.stages;
        laeufe.push_back(alignAndMeasure(sig, profile, lauf.audio, lauf.tap.get(), options.mode, notes));
    }
    // Median of each measurement across the runs.
    Values measured;
    for (const auto& [key, first] : laeufe.front()) {
        (void)first;
        DVec gut;
        for (const Values& v : laeufe) {
            const auto it = v.find(key);
            if (it != v.end() && std::isfinite(it->second)) {
                gut.push_back(it->second);
            }
        }
        measured[key] = gut.empty() ? kNan : median(gut);
    }
    if (options.runs > 1) {
        notes.emplace_back("Ebene A ist deterministisch - mehrere Läufe ergeben dasselbe");
    }

    // History: read the previous run and the baseline run before adding the entry.
    const QString historyPath = QDir(dataDir).filePath(QStringLiteral("history.jsonl"));
    const std::vector<HistoryEntry> history = readHistory(historyPath);
    const HistoryEntry* previous = nullptr;
    const HistoryEntry* bezug = nullptr;
    int runId = 1;
    for (const HistoryEntry& e : history) {
        runId = std::max(runId, e.id + 1);
        if (e.level == level && e.mode == options.mode) {
            previous = &e;
            if (e.baseline) {
                bezug = &e;
            }
        }
    }
    const std::string commit = gitCommit();
    const QJsonObject stagesO = stagesJson(stufen);
    const QJsonObject entry{
        {"id", runId},
        {"started_at", jetzt.toString(Qt::ISODate)},
        {"level", QString::fromStdString(level)},
        {"mode", QString::fromStdString(options.mode)},
        {"profile", QString::fromStdString(profile.name)},
        {"git_commit", QString::fromStdString(commit)},
        {"baseline", options.baseline},
        {"folder", runDir},
        {"values", valuesJson(measured)},
        {"stages", stagesO},
    };
    QFile hist(historyPath);
    if (!hist.open(QIODevice::Append | QIODevice::Text) ||
        hist.write(QJsonDocument(entry).toJson(QJsonDocument::Compact) + "\n") < 0) {
        throw std::runtime_error(historyPath.toStdString() + ": nicht schreibbar");
    }
    hist.close();

    const Targets& ziele = profile.targets.count(level) ? profile.targets.at(level) : Targets{};
    RunResult result;
    result.runId = runId;
    result.folder = runDir.toStdString();
    result.values = measured;
    result.console = consoleTable(measured, ziele, previous ? &previous->values : nullptr,
                                  bezug ? &bezug->values : nullptr);
    result.notes = notes;

    writeWav(QDir(runDir).filePath(QStringLiteral("tx.wav")).toStdString(), sig.audio, seq.rateHz);
    writeWav(QDir(runDir).filePath(QStringLiteral("rx.wav")).toStdString(), ersterRx, seq.rateHz);
    QJsonArray notesJ;
    for (const std::string& n : notes) {
        notesJ.append(QString::fromStdString(n));
    }
    writeJson(QDir(runDir).filePath(QStringLiteral("result.json")),
              QJsonObject{
                  {"run_id", runId},
                  {"started_at", jetzt.toString(Qt::ISODate)},
                  {"level", QString::fromStdString(level)},
                  {"mode", QString::fromStdString(options.mode)},
                  {"git_commit", QString::fromStdString(commit)},
                  {"program", QStringLiteral("StyXmtr " STYXMTR_VERSION)},
                  {"profile", profileJson(profile, level)},
                  {"chain", QJsonObject{{"as_configured", options.asConfigured}, {"stages", stagesO}}},
                  {"device", QJsonObject{{"name", QStringLiteral("keines (Ebene A, Software-Loopback)")}}},
                  {"values", valuesJson(measured)},
                  {"notes", notesJ},
              });
    return result;
}

} // namespace styxmtr::pathcheck
