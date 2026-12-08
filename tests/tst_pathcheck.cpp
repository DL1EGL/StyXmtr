// Path checker against plutotrx (the Python predecessor in the AdalmPluto project):
// sequence, evaluation, layer A. Reference values from tools/make_pathcheck_vectors.py.
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <cstring>

#include "core/config.h"
#include "pathcheck/align.h"
#include "pathcheck/analyze.h"
#include "pathcheck/generator.h"
#include "pathcheck/run.h"
#include "pathcheck/speech.h"

using namespace styxmtr;
using namespace styxmtr::pathcheck;

namespace {

QString dataPath(const char* name) {
    return QStringLiteral(STYXMTR_TEST_DATA_DIR "/") + QLatin1String(name);
}

QJsonObject vectors() {
    QFile f(dataPath("pathcheck_vectors.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        qFatal("pathcheck_vectors.json fehlt");
    }
    return QJsonDocument::fromJson(f.readAll()).object();
}

DVec readF32(const char* name) {
    QFile f(dataPath(name));
    if (!f.open(QIODevice::ReadOnly)) {
        qFatal("%s fehlt", name);
    }
    const QByteArray raw = f.readAll();
    DVec out(std::size_t(raw.size()) / 4);
    for (std::size_t i = 0; i < out.size(); ++i) {
        float v = 0.0f;
        std::memcpy(&v, raw.constData() + 4 * i, 4);
        out[i] = double(v);
    }
    return out;
}

Profile shortProfile(const QJsonObject& v) {
    Profile p = profileFromJson(QJsonDocument(v.value("profile").toObject()).toJson().toStdString());
    p.sequence.speechWav = dataPath("pathcheck_speech.wav").toStdString();
    return p;
}

TestSignal shortSignal(const Profile& p) {
    return build(p.sequence, {{"noise", readF32("pathcheck_noise.f32")}});
}

double f32(double v) {
    return double(float(v));
}

// The synthetic path from make_pathcheck_vectors.py, step by step.
DVec syntheticPath(const DVec& x, const DVec& taps, double driftPpm) {
    DVec y(x.size(), 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) {
        double s = 0.0;
        for (std::size_t j = 0; j < taps.size() && j <= i; ++j) {
            s += x[i - j] * taps[j];
        }
        y[i] = 0.5 * s + 0.05 * s * s * s;
    }
    y = shiftFrequency(y, 48'000.0, 0.7);
    DVec z(2345, 0.0);
    z.insert(z.end(), y.begin(), y.end());
    z.insert(z.end(), 1000, 0.0);
    for (double& v : z) {
        v = f32(v);
    }
    if (driftPpm != 0.0) {
        DVec w(z.size(), 0.0);
        const double last = double(z.size() - 1);
        for (std::size_t i = 0; i < z.size(); ++i) {
            const double p = double(i) * (1.0 + driftPpm * 1e-6);
            if (p > last) {
                continue;
            }
            const auto j = std::size_t(p);
            w[i] = f32(p == last ? z.back() : (z[j + 1] - z[j]) * (p - double(j)) + z[j]);
        }
        z = w;
    }
    return z;
}

void compareValues(const Values& got, const QJsonObject& want, double absTol, double relTol) {
    for (auto it = want.begin(); it != want.end(); ++it) {
        const std::string key = it.key().toStdString();
        const auto g = got.find(key);
        QVERIFY2(g != got.end(), ("fehlt: " + key).c_str());
        if (it.value().isNull()) {
            QVERIFY2(!std::isfinite(g->second), ("sollte leer sein: " + key).c_str());
            continue;
        }
        const double w = it.value().toDouble();
        const double tol = absTol + relTol * std::abs(w);
        QVERIFY2(std::abs(g->second - w) <= tol,
                 (key + ": C++ " + std::to_string(g->second) + ", Python " + std::to_string(w)).c_str());
    }
}

} // namespace

class TestPathcheck : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() {
        Q_INIT_RESOURCE(pathcheck_data);
        Q_INIT_RESOURCE(core_resources);
    }

    void profileRejectsUnknownKeys() {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, profileFromJson(R"({"sequence": {"pilot_x": 1}})"));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, profileFromJson(R"({"lautstaerke": 1})"));
        const Profile p = profileFromJson(R"({"targets": {"A": {"thd_percent": 0.5, "snr_db": null}}})");
        QCOMPARE(*p.targets.at("A").thdPercent, 0.5);
        QCOMPARE(*p.targets.at("A").amplitudeDb, 0.5); // default of layer A stays
        QVERIFY(!p.targets.at("A").snrDb);
    }

    void numpyHelpers() {
        // np.convolve(x, ones(4)/4, "same") with even length
        const DVec x{1, 2, 3, 4, 5, 6};
        const DVec y = movingAverageSame(x, 4);
        const DVec want{0.75, 1.5, 2.5, 3.5, 4.5, 3.75};
        for (std::size_t i = 0; i < x.size(); ++i) {
            QCOMPARE(y[i], want[i]);
        }
        const DVec u = unwrap({0.0, 3.0, -3.0, 0.5});
        QVERIFY(std::abs(u[2] - (-3.0 + 2 * kPi)) < 1e-12);
        QVERIFY(std::abs(u[3] - 0.5) < 1e-12);
    }

    void builtinSpeechIsThere() {
        const DVec s = readSpeech(":/pathcheck/sprache_de.wav", 48'000.0);
        QCOMPARE(s.size(), std::size_t(384'000)); // 8.0 s
    }

    void ownNoiseIsDeterministic() {
        Sequence seq;
        seq.noiseS = 0.5;
        const DVec a = bandNoise(seq);
        const DVec b = bandNoise(seq);
        QCOMPARE(a, b);
        QVERIFY(std::abs(rmsDb(a) - seq.noiseDbfsRms) < 1e-9);
    }

    void signalMatchesPython() {
        const QJsonObject v = vectors();
        const QJsonObject want = v.value("signal").toObject();
        const TestSignal sig = shortSignal(shortProfile(v));
        QCOMPARE(qint64(sig.audio.size()), want.value("size").toInteger());
        const QJsonArray segs = want.value("segments").toArray();
        QCOMPARE(qsizetype(sig.segments.size()), segs.size());
        for (qsizetype i = 0; i < segs.size(); ++i) {
            const QJsonArray s = segs[i].toArray();
            const Segment& got = sig.segments[std::size_t(i)];
            QCOMPARE(QString::fromStdString(got.name), s[0].toString());
            QCOMPARE(qint64(got.start), s[1].toInteger());
            QCOMPARE(qint64(got.stop), s[2].toInteger());
        }
        const QJsonArray picks = want.value("picks").toArray();
        const QJsonArray values = want.value("values").toArray();
        for (qsizetype i = 0; i < picks.size(); ++i) {
            const double got = double(sig.audio[std::size_t(picks[i].toInteger())]);
            QVERIFY2(std::abs(got - values[i].toDouble()) <= 1.2e-7, qPrintable(QString::number(i)));
        }
        double s = 0.0;
        double sq = 0.0;
        for (float a : sig.audio) {
            s += a;
            sq += double(a) * a;
        }
        QVERIFY(std::abs(s - want.value("sum").toDouble()) < 1e-6);
        QVERIFY(std::abs(sq - want.value("sum_sq").toDouble()) < 1e-6 * want.value("sum_sq").toDouble());
    }

    void analysisMatchesPython_data() {
        QTest::addColumn<QString>("variant");
        QTest::addColumn<double>("drift");
        QTest::newRow("ohne Drift") << "path" << 0.0;
        QTest::newRow("60 ppm Drift") << "path_drift" << 60.0;
    }

    void analysisMatchesPython() {
        QFETCH(QString, variant);
        QFETCH(double, drift);
        const QJsonObject v = vectors();
        const Profile profile = shortProfile(v);
        const TestSignal sig = shortSignal(profile);
        DVec taps;
        for (const QJsonValue& t : v.value("taps").toArray()) {
            taps.push_back(t.toDouble());
        }
        const DVec rx = syntheticPath(toDouble(sig.audio), taps, drift);
        std::vector<std::string> notes;
        const Values got = alignAndMeasure(sig, profile, rx, nullptr, "USB", notes);
        const QJsonObject want = v.value(variant).toObject();
        compareValues(got, want.value("values").toObject(), 1e-6, 1e-6);
        QCOMPARE(qsizetype(notes.size()), want.value("notes").toArray().size());
    }

    // A complete run through the C++ chains. Not bit-identical with Python - the
    // chains compute in float32 -, what is compared is what characterises the chain.
    void levelAMatchesPython() {
        const QJsonObject want = vectors().value("level_a").toObject();
        Profile profile;
        profile.sequence.speechWav = ":/pathcheck/sprache_de.wav";
        QTemporaryDir dir;
        RunOptions options;
        options.dataDir = dir.path().toStdString();
        const RunResult r = run(profile, core::Config{}, options);
        const Values& g = r.values;
        auto w = [&](const char* key) { return want.value(key).toDouble(); };
        auto near = [&](const char* key, double tol) {
            QVERIFY2(std::abs(g.at(key) - w(key)) <= tol,
                     (std::string(key) + ": C++ " + std::to_string(g.at(key)) + ", Python " + std::to_string(w(key)))
                         .c_str());
        };
        near("edge_low_hz", 12.0);
        near("edge_high_hz", 12.0);
        near("latency_ms", 0.5);
        near("pilot_dbfs", 0.05);
        near("freq_error_hz", 0.01);
        near("group_delay_ripple_ms", 0.05);
        near("speech_nsim", 0.01);
        near("coherence_min", 0.05);
        QVERIFY(g.at("thd_percent") < 0.01);
        QVERIFY(g.at("imd3_db") < -100.0);
        QVERIFY(g.at("linearity_db") < 0.01);
        QVERIFY(g.at("carrier_db") > 100.0);
        QVERIFY(g.at("image_db") > 100.0);
        near("sideband_db", 3.0);
        QCOMPARE(r.runId, 1);
        QVERIFY(QFile::exists(QString::fromStdString(r.folder) + "/result.json"));
        QVERIFY(QFile::exists(QString::fromStdString(r.folder) + "/rx.wav"));
        QVERIFY(r.console.find("Sprachnote") != std::string::npos);
    }

    void otherLevelsAreRefused() {
        RunOptions options;
        options.level = "C";
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, run(Profile{}, core::Config{}, options));
    }
};

QTEST_GUILESS_MAIN(TestPathcheck)
#include "tst_pathcheck.moc"
