// The device layer against the reference values from plutotrx (the Python predecessor in the AdalmPluto
// project; tests/data/core_vectors.json, tools/make_core_vectors.py): configuration, beacons, LO plans,
// FIR, TX locks - plus backup and startup sequence on an in-memory Pluto.
#include <QFile>
#include <QOperatingSystemVersion>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <clocale>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <atomic>
#include <memory>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>

#include "base/threads.h"
#include "core/bands.h"
#include "core/bandplan.h"
#include "core/config.h"
#include "core/ed25519.h"
#include "core/licensing.h"
#include "core/numtext.h"
#include "core/paddle_keyer.h"
#include "core/send_clock.h"
#include "core/qo100.h"
#include "core/xo_clock.h"
#include "device/backend.h"
#include "device/calibrate.h"
#include "device/synth_backend.h"
#include "dsp/whisper_runtime.h"
#include "iq/measure.h"
#include "iq/recording.h"
#include "device/fir.h"
#include "device/safety.h"
#include "device/startup.h"
#include "device/switch_gate.h"
#include "memory_backend.h"
#include "service/server.h"
#include "wire/codec.h"
#include "wire/json.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

using namespace styxmtr;
using wire::Value;

namespace {

// A Pluto on which writing the TX power fails (connection lost),
// while the PTT switch keeps obeying.
class GainFails : public testing::MemoryBackend {
public:
    std::atomic<bool> failGain{false};
    void writeAttr(const std::string& dev, const std::string& attr, const std::string& value, const std::string& ch,
                   bool out) override {
        if (failGain && attr == "hardwaregain" && out) {
            throw device::DeviceError("Leitung zum Pluto weg");
        }
        testing::MemoryBackend::writeAttr(dev, attr, value, ch, out);
    }
};

// 2r2t firmware whose FPGA hands the TX samples to the other slot, as
// measured on Pluto .141: swapped until the rate has been written `healAfter`
// times. In the digital loopback RX sees the DDS tone of the TX slot with its
// own number, or of the other one while swapped.
class SwappedSlots : public testing::MemoryBackend {
public:
    explicit SwappedSlots(int healAfter) : healAfter_(healAfter) {
        enableTx2();
        for (int i = 0; i < 8; ++i) {
            const std::string ch = "altvoltage" + std::to_string(i);
            set(device::kTxDev, "scale", ch, true, "0.000000");
            set(device::kTxDev, "frequency", ch, true, "9279985");
            set(device::kTxDev, "phase", ch, true, i % 4 < 2 ? "90000" : "0");
            set(device::kTxDev, "raw", ch, true, "1");
        }
        debug["loopback"] = "0";
    }
    void writeAttr(const std::string& dev, const std::string& attr, const std::string& value, const std::string& ch,
                   bool out) override {
        if (dev == device::kPhy && attr == "sampling_frequency") {
            ++rateWrites;
        }
        testing::MemoryBackend::writeAttr(dev, attr, value, ch, out);
    }
    void writeDebugAttr(const std::string& dev, const std::string& attr, const std::string& value) override {
        if (attr == "loopback" && value == "1") {
            readsSinceLoopback = 0;
        }
        testing::MemoryBackend::writeDebugAttr(dev, attr, value);
    }
    device::Samples readRx() override {
        if (debug["loopback"] != "1") {
            return device::Samples(4096);
        }
        // Blocks queued before the loopback: the antenna, noise of staleLevel.
        if (readsSinceLoopback++ < staleBlocks || rateWrites < muddledUntilRateWrites) {
            return noise(staleLevel);
        }
        const bool swapped = rateWrites < healAfter_;
        const int slot = swapped ? 1 - rxPort_ : rxPort_;
        const double scale =
            numtext::parseDouble(attrs[key(device::kTxDev, "scale", "altvoltage" + std::to_string(4 * slot), true)]);
        return tone(scale, 8);
    }
    // A tone at rate/divisor, as the DDS sends it.
    static device::Samples tone(double level, int divisor) {
        device::Samples out(4096);
        for (std::size_t n = 0; n < out.size(); ++n) {
            const double turn = 2.0 * 3.14159265358979 * double(n) / divisor;
            out[n] = std::polar(static_cast<float>(level), static_cast<float>(turn));
        }
        return out;
    }
    // Noise of the given rms level, with a fixed seed.
    static device::Samples noise(double level) {
        device::Samples out(4096);
        std::uint32_t state = 12345;
        for (auto& v : out) {
            state = state * 1664525u + 1013904223u;
            v = std::polar(static_cast<float>(level), static_cast<float>(double(state) / 4294967296.0 * 6.283185307));
        }
        return out;
    }
    int rateWrites = 0;
    int readsSinceLoopback = 0;
    int staleBlocks = 0;
    int muddledUntilRateWrites = 0;
    double staleLevel = 0.016; // about -36 dBFS, .141 on 16.12.2026

private:
    int healAfter_;
};

// PTT via GPO1 of the Pluto (visible in MemoryBackend as gpoLevels).
Value gpoConfig() {
    Value data = Value::map();
    data.set("uri", Value::string("ip:192.168.2.1"));
    data.set("ptt_output", Value::string("gpo"));
    data.set("ptt_gpo_pin", Value::integer(1));
    return data;
}

// Read once and kept: a loop over `vectors().get(...).items()` would
// otherwise iterate over a value that has already been destroyed.
const Value& vectors() {
    static const Value data = [] {
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/core_vectors.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            qFatal("core_vectors.json fehlt");
        }
        return wire::parseJson(file.readAll().toStdString());
    }();
    return data;
}

// How many entries a section has - so that no test runs through empty.
std::size_t countOf(const char* section) {
    return vectors().get(section).items().size();
}

std::vector<std::string> strings(const Value& list) {
    std::vector<std::string> out;
    for (const Value& item : list.items()) {
        out.push_back(item.asString());
    }
    return out;
}

QString joined(const std::vector<std::string>& lines) {
    QStringList out;
    for (const auto& line : lines) {
        out << QString::fromStdString(line);
    }
    return out.join(QStringLiteral(" | "));
}

core::Config configWith(const Value& overrides) {
    return core::Config::fromDict(overrides);
}

} // namespace

class TestCore : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }

    // Ed25519 against LogRunner's ed25519.py (tools/make_license_vectors.py).
    void ed25519WiePython() {
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/license_vectors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Value data = wire::parseJson(file.readAll().toStdString());
        const auto hex = [](const Value& v) {
            return QByteArray::fromHex(QByteArray::fromStdString(v.asString())).toStdString();
        };
        const std::string pk = hex(data.get("public"));
        QCOMPARE(pk.size(), std::size_t(32));
        QVERIFY(data.get("signatures").items().size() >= 9);
        for (const Value& v : data.get("signatures").items()) {
            const std::string msg = hex(v.get("message"));
            QVERIFY2(ed25519::verify(pk, msg, hex(v.get("signature"))), v.get("message").asString().c_str());
            QCOMPARE(ed25519::verify(pk, msg, hex(v.get("bad_signature"))), v.get("bad_signature_ok").asBool());
            QVERIFY(!ed25519::verify(pk, hex(v.get("bad_message")), hex(v.get("signature"))));
        }
        // RFC 8032, test 1: empty message.
        const Value& rfc = data.get("rfc8032_test1");
        QVERIFY(ed25519::verify(hex(rfc.get("public")), "", hex(rfc.get("signature"))));
        QVERIFY(!ed25519::verify(hex(rfc.get("public")), "x", hex(rfc.get("signature"))));
        QVERIFY(!ed25519::verify(pk.substr(1), "", hex(rfc.get("signature")))); // wrong length
    }

    void registrierung() {
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/license_vectors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Value data = wire::parseJson(file.readAll().toStdString());
        const std::string pk =
            QByteArray::fromHex(QByteArray::fromStdString(data.get("public").asString())).toStdString();
        const Value& keys = data.get("keys");
        const auto keyText = [&](const char* name) { return keys.get(name).asString(); };
        const licensing::Key good = licensing::parseKey(keyText("good"), pk);
        QCOMPARE(QString::fromStdString(good.callsign), QStringLiteral("DL1EGL"));
        QCOMPARE(QString::fromStdString(good.id), QStringLiteral("PT-0001"));
        QCOMPARE(good.issued, QDate(2026, 11, 14));
        QCOMPARE(QString::fromStdString(licensing::parseKey(keyText("spaced"), pk).id), QStringLiteral("PT-0001"));
        QCOMPARE(QString::fromStdString(licensing::parseKey(keyText("lower_prefix"), pk).id),
                 QStringLiteral("PT-0001"));
        const auto codeOf = [&](const char* name) {
            try {
                licensing::parseKey(keyText(name), pk);
            } catch (const licensing::InvalidKey& error) {
                return QString::fromStdString(error.code());
            }
            return QStringLiteral("ok");
        };
        // One license server, several applications: only "app" in the
        // signed part separates them, the prefix can be swapped.
        QCOMPARE(codeOf("wrong_prefix"), QStringLiteral("app"));
        QCOMPARE(codeOf("logrunner_key"), QStringLiteral("app"));
        QCOMPARE(codeOf("logrunner_renamed"), QStringLiteral("app"));
        QCOMPARE(codeOf("logrunner_v2_renamed"), QStringLiteral("app"));
        QCOMPARE(codeOf("without_app"), QStringLiteral("app"));
        QCOMPARE(codeOf("broken_base64"), QStringLiteral("format"));
        QCOMPARE(codeOf("tampered_payload"), QStringLiteral("signature"));
        QCOMPARE(codeOf("tampered_signature"), QStringLiteral("signature"));
        QCOMPARE(codeOf("incomplete"), QStringLiteral("content"));
        // The real issuer never signed this key.
        QVERIFY_THROWS_EXCEPTION(licensing::InvalidKey, licensing::parseKey(keyText("good")));

        QCOMPARE(QString::fromStdString(licensing::baseCallsign("oe/dl1egl/p")), QStringLiteral("DL1EGL"));
        QCOMPARE(QString::fromStdString(licensing::baseCallsign("DL1EGL/MM")), QStringLiteral("DL1EGL"));
        QVERIFY(licensing::isPrerelease("0.1.0b1"));
        QVERIFY(licensing::isPrerelease("1.0rc2"));
        QVERIFY(!licensing::isPrerelease("1.0.0"));

        const QDateTime now(QDate(2026, 11, 14), QTime(12, 0), QTimeZone::UTC);
        Value state = Value::map();
        // Beta: 90 days from build, reminder 14 days before, then it stops.
        licensing::Status st = licensing::evaluate("0.1.0b1", now, state, "", QDate(2026, 11, 1), pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("beta"));
        QVERIFY(st.usable && !st.remind);
        QCOMPARE(st.daysLeft, 77);
        st = licensing::evaluate("0.1.0b1", now, state, "", QDate(2026, 8, 25), pk);
        QVERIFY(st.usable && st.remind);
        st = licensing::evaluate("0.1.0b1", now, state, "", QDate(2026, 8, 1), pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("beta_expired"));
        QVERIFY(!st.usable);
        state.set("key", Value::string(keyText("good")));
        QVERIFY(!licensing::evaluate("0.1.0b1", now, state, "", QDate(2026, 8, 1), pk)
                     .usable); // a key does not extend a beta
        // Full version: locked without a trial start and without a key.
        state = Value::map();
        st = licensing::evaluate("1.0.0", now, state, "", std::nullopt, pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("expired"));
        QCOMPARE(QString::fromStdString(st.problem), QStringLiteral("trial_over"));
        state.set("trial_started", Value::string("2026-11-01T10:00:00Z"));
        st = licensing::evaluate("1.0.0", now, state, "", std::nullopt, pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("trial"));
        QCOMPARE(st.daysLeft, 17);
        state.set("trial_started", Value::string("2026-10-01T10:00:00Z"));
        QVERIFY(!licensing::evaluate("1.0.0", now, state, "", std::nullopt, pk).usable);
        // With key: registered, matching the callsign (prefix/suffix do not matter).
        state.set("key", Value::string(keyText("good")));
        st = licensing::evaluate("1.0.0", now, state, "DL1EGL/P", std::nullopt, pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("registered"));
        QCOMPARE(QString::fromStdString(st.holder), QStringLiteral("Robert"));
        st = licensing::evaluate("1.0.0", now, state, "", std::nullopt, pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("registered")); // without a callsign the key is valid
        st = licensing::evaluate("1.0.0", now, state, "DK0XYZ", std::nullopt, pk);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("expired"));
        QCOMPARE(QString::fromStdString(st.problem), QStringLiteral("callsign"));
        // Clock set back: the calculation uses the last day seen.
        state = Value::map();
        state.set("trial_started", Value::string("2026-11-01T10:00:00Z"));
        state.set("last_seen", Value::string("2026-12-20T10:00:00Z"));
        QVERIFY(!licensing::evaluate("1.0.0", now, state, "", std::nullopt, pk).usable);

        // check() writes trial start and last_seen; installKey stores only valid keys.
        QTemporaryDir dir;
        const std::string path = dir.filePath(QStringLiteral("act/styxmtr-activation.json")).toStdString();
        st = licensing::check(path, "1.0.0", "", std::nullopt, now);
        QCOMPARE(QString::fromStdString(st.mode), QStringLiteral("trial"));
        QCOMPARE(st.daysLeft, 30);
        QVERIFY(!licensing::readState(path).get("trial_started").isNull());
        QVERIFY_THROWS_EXCEPTION(licensing::InvalidKey, licensing::installKey(path, keyText("tampered_signature"), pk));
        QVERIFY(licensing::readState(path).get("key").isNull());
        licensing::installKey(path, keyText("spaced"), pk);
        QCOMPARE(QString::fromStdString(licensing::readState(path).get("key").asString()),
                 QString::fromStdString(keyText("good")));
    }

    // I/Q file and measurements against plutotrx (tools/make_iq_vectors.py).
    void iqAufnahmeWiePython() {
        QFile vectorsFile(QStringLiteral(STYXMTR_TEST_DATA_DIR "/iq_vectors.json"));
        QVERIFY(vectorsFile.open(QIODevice::ReadOnly));
        const Value want = wire::parseJson(vectorsFile.readAll().toStdString());
        const std::string base = STYXMTR_TEST_DATA_DIR "/iq_sample";
        // Read what Python wrote.
        const iq::IqReader reader(base + ".iq.json");
        QCOMPARE(reader.meta().sampleRateHz, want.get("rate_hz").asDouble());
        QCOMPARE(reader.meta().loHz, want.get("lo_hz").asDouble());
        QCOMPARE(reader.meta().rxGainDb.value_or(0.0), 40.0);
        QCOMPARE(reader.meta().samples, want.get("samples").asInt());
        QCOMPARE(QString::fromStdString(reader.meta().note), QStringLiteral("Sollwerte 6c"));
        const dsp::CVec data = reader.readAll();
        QCOMPARE(std::int64_t(data.size()), want.get("samples").asInt());

        // Level and noise floor as in Python.
        const iq::LevelReport levels = iq::measureLevels(data);
        const Value& wl = want.get("levels");
        QVERIFY2(std::abs(levels.rmsDbfs - wl.get("rms_dbfs").asDouble()) < 1e-6,
                 qPrintable(QString::number(levels.rmsDbfs - wl.get("rms_dbfs").asDouble(), 'g', 6)));
        QVERIFY(std::abs(levels.peakDbfs - wl.get("peak_dbfs").asDouble()) < 1e-9);
        QCOMPARE(levels.clippedFraction, wl.get("clipped_fraction").asDouble());
        QVERIFY(std::abs(levels.dcDbfs - wl.get("dc_dbfs").asDouble()) < 1e-6);
        for (const char* section : {"noise", "noise_whole"}) {
            const Value& wn = want.get(section);
            const bool inBand = std::string(section) == "noise";
            const iq::NoiseFloor floor = iq::measureNoiseFloor(data, reader.meta(), 40.0, iq::kDefaultNfft, 8.0, 6,
                                                               inBand);
            QVERIFY2(std::abs(floor.dbfsPerHz - wn.get("dbfs_per_hz").asDouble()) < 1e-6,
                     qPrintable(QString::number(floor.dbfsPerHz, 'f', 9)));
            QVERIFY(std::abs(floor.rejected - wn.get("rejected").asDouble()) < 1e-12);
            QCOMPARE(QString::fromStdString(floor.region), QString::fromStdString(wn.get("region").asString()));
        }

        // From the same input C++ writes the same .iq byte for byte - including clipping.
        QFile input(QStringLiteral(STYXMTR_TEST_DATA_DIR "/iq_sample_input.c64"));
        QVERIFY(input.open(QIODevice::ReadOnly));
        const QByteArray raw = input.readAll();
        dsp::CVec block(std::size_t(raw.size()) / sizeof(dsp::cf));
        std::memcpy(block.data(), raw.constData(), block.size() * sizeof(dsp::cf));
        QTemporaryDir dir;
        const std::string target = dir.filePath(QStringLiteral("neu")).toStdString();
        {
            iq::IqMeta fresh = reader.meta();
            fresh.samples = 0; // the writer keeps counting, as in Python
            iq::IqWriter writer(target, fresh);
            QCOMPARE(writer.write(block), std::int64_t(block.size()));
        }
        QFile mine(dir.filePath(QStringLiteral("neu.iq")));
        QFile theirs(QString::fromStdString(base + ".iq"));
        QVERIFY(mine.open(QIODevice::ReadOnly) && theirs.open(QIODevice::ReadOnly));
        QVERIFY(mine.readAll() == theirs.readAll());
        const iq::IqReader again(dir.filePath(QStringLiteral("neu.iq.json")).toStdString());
        QCOMPARE(again.meta().samples, std::int64_t(block.size()));
        // Names with and without extension refer to the same recording.
        QCOMPARE(iq::pathsFor("a/b.iq").second, iq::pathsFor("a/b.iq.json").second);
        QCOMPARE(iq::pathsFor("a/b").first, iq::pathsFor("a/b.iq").first);
    }

    // The profile text: written and read back, looked up between and beyond the
    // values, and anything broken gives no profile.
    void rauschprofilText() {
        core::NoiseProfile profile;
        profile.startHz = 1000.0;
        profile.stepHz = 10.0;
        profile.db = {-1.0, 0.0, 0.5};
        const std::string text = profile.text();
        QCOMPARE(text, std::string("1000:10:-1,0,0.5"));
        const core::NoiseProfile back = core::NoiseProfile::parse(text);
        QCOMPARE(back.db, profile.db);
        QCOMPARE(*back.at(1005.0), -0.5);
        QCOMPARE(*back.at(1000.0), -1.0);
        QCOMPARE(*back.at(995.0), -1.0);   // within one step before: the end value
        QCOMPARE(*back.at(1025.0), 0.5);   // within one step after
        QVERIFY(!back.at(985.0));          // further out: nothing
        QVERIFY(!back.at(1035.0));
        QVERIFY(core::NoiseProfile::parse("").empty());
        QVERIFY(core::NoiseProfile::parse("1000:0:1,2").empty());
        QVERIFY(core::NoiseProfile::parse("1000:10:1;2").empty());
        QVERIFY(core::NoiseProfile::parse("Unsinn").empty());
    }

    // White noise with a strong carrier in the middle of the transponder: the
    // profile stays flat, the carrier does not lift its section.
    void rauschprofilIgnoriertSignale() {
        iq::IqMeta meta;
        meta.sampleRateHz = 1'344'000.0;
        meta.lnbLoHz = qo100::kLnbLoNominal;
        meta.loHz = 10'489'750'000.0 - qo100::kLnbLoNominal;
        const double carrier = 10'489'702'500.0 - meta.lnbLoHz - meta.loHz; // in a section's middle
        std::mt19937 random(3);
        std::normal_distribution<float> noise(0.0f, 1e-3f);
        dsp::CVec block(static_cast<std::size_t>(meta.sampleRateHz * 1.0));
        for (std::size_t i = 0; i < block.size(); ++i) {
            const double phase = 2.0 * dsp::kPi * carrier * double(i) / meta.sampleRateHz;
            block[i] = dsp::cf(noise(random) + 0.01f * float(std::cos(phase)),
                               noise(random) + 0.01f * float(std::sin(phase)));
        }
        const iq::NoiseFloor floor = iq::measureNoiseFloor(block, meta, 40.0);
        QCOMPARE(floor.region, std::string("Transponder"));
        QCOMPARE(floor.profile.db.size(), std::size_t(97));
        for (const double db : floor.profile.db) {
            QVERIFY2(std::abs(db) < 0.3, qPrintable(QString::fromStdString(floor.profile.text())));
        }
    }

    // Calibration on the synthetic device: staggering, selection, runs, verdict.
    void kalibrierungAmSynth() {
        device::SynthBackend backend(device::beaconSignals(), 0.01, false);
        Value values = Value::map();
        values.set("rx_sample_rate_hz", Value::number(1'344'000.0));
        const core::Config config = core::Config::fromDict(values);
        device::CalibrationOptions options;
        options.gainsDb = {30.0, 40.0};
        options.runs = 2;
        options.seconds = 0.2;
        std::vector<std::string> said;
        options.progress = [&](const std::string& text) { said.push_back(text); };
        const device::Calibration result = device::calibrate(backend, config, options);
        QCOMPARE(result.steps.size(), std::size_t(2));
        QCOMPARE(result.runs.size(), std::size_t(2));
        QCOMPARE(result.rateHz, 1'344'000.0);
        QVERIFY(result.noiseDbfsPerHz < -60.0 && result.noiseDbfsPerHz > -140.0);
        QVERIFY(!said.empty());
        const Value written = device::applyCalibration(values, result);
        QCOMPARE(written.get("rx_gain_mode").asString(), std::string("manual"));
        QCOMPARE(written.get("noise_floor_rate_hz").asDouble(), 1'344'000.0);
        QCOMPARE(written.get("rx_sample_rate_hz").asDouble(), 1'344'000.0); // the rest stays
        QCOMPARE(result.asValue().get("steps").items().size(), std::size_t(2));
        // The headroom verdict the settings page turns into a translated note.
        const double off = result.chosenHeadroomDb - device::kPeakHeadroomDb;
        QCOMPARE(result.headroomMiss, std::string(off > 3.0 ? "weak" : off < -3.0 ? "strong" : ""));
        QCOMPARE(result.asValue().get("headroom_miss").asString(), result.headroomMiss);
        QCOMPARE(result.asValue().get("headroom_target_db").asDouble(), device::kPeakHeadroomDb);
        QCOMPARE(result.asValue().get("scatter_limit_db").asDouble(), device::kScatterLimitDb);
        QCOMPARE(result.notes.empty(), result.headroomMiss.empty() && result.usable);
        // The noise along the transponder is measured and stored. Its shape is
        // not checked here: the synthetic beacons have wide skirts
        // (rauschprofilIgnoriertSignale checks the shape on plain noise).
        QCOMPARE(result.profile.db.size(), std::size_t(97)); // 10489.505 to 10489.990 in 5 kHz
        QCOMPARE(result.profile.startHz, qo100::kNbDownlinkLow);
        const core::NoiseProfile stored = core::NoiseProfile::parse(written.get("noise_floor_profile").asString());
        QCOMPARE(stored.db.size(), result.profile.db.size());
        QCOMPARE(result.asValue().get("noise_profile").asString(), written.get("noise_floor_profile").asString());
        // Fixed setting: no staggering.
        options.gainDb = 35.0;
        const device::Calibration fixed = device::calibrate(backend, config, options);
        QVERIFY(fixed.steps.empty());
        QCOMPARE(fixed.gainDb, 35.0);
    }

    // The direct bands against plutotrx/bands.py: which band, TX lock
    // per mode, LO positions and texts.
    void baender_wie_python() {
        const Value& data = vectors().get("bands");
        // Python says "PlutoTRX", the C++ version "StyXmtr" - otherwise word for word.
        const auto own = [](std::string text) {
            const std::string from = "PlutoTRX";
            for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from)) {
                text.replace(at, from.size(), "StyXmtr");
            }
            return text;
        };
        // Up-converter on QO-100: only oscillators that put the whole uplink on
        // 2 m or 70 cm; the LO of the Pluto lies that much lower.
        for (const double mhz : {0.0, 1968.0, 1967.998, 2256.0}) {
            QVERIFY2(!bands::txConverterVeto(mhz * 1e6), QByteArray::number(mhz));
            Value converter = Value::map();
            converter.set("tx_converter_lo_hz", Value::number(mhz * 1e6));
            const core::Config config = core::Config::fromDict(converter);
            QVERIFY(config.problemsPtt().empty());
            QVERIFY(std::abs(core::Config().effectiveTxLoHz() - config.effectiveTxLoHz() - mhz * 1e6) < 0.5);
        }
        for (const double mhz : {-1968.0, 432.0, 1104.0, 1971.0, 2257.0, 2400.0, 2832.0}) {
            QVERIFY2(bands::txConverterVeto(mhz * 1e6).has_value(), QByteArray::number(mhz));
            Value converter = Value::map();
            converter.set("tx_converter_lo_hz", Value::number(mhz * 1e6));
            QCOMPARE(core::Config::fromDict(converter).problemsPtt().size(), std::size_t(1));
        }
        const auto keyOf = [](const std::optional<bands::DirectBand>& band) {
            return band ? Value::string(band->key) : Value::null();
        };
        QVERIFY(data.get("cases").items().size() > 10);
        for (const Value& c : data.get("cases").items()) {
            const double hz = c.get("hz").asDouble();
            const QByteArray where = QByteArray::number(hz, 'f', 0);
            QVERIFY2(keyOf(bands::directBand(hz)) == c.get("direct"), where);
            // The predecessor knew only the bands it transmits on; the others were "general" to it.
            const auto receive = bands::receiveBand(hz);
            const bool more = receive && !bands::directBand(hz) && receive->key != "general";
            QVERIFY2(more ? c.get("receive").asString() == "general" : keyOf(receive) == c.get("receive"), where);
            QCOMPARE(bands::isQo100(hz), c.get("qo100").asBool());
            for (const std::string mode : {"USB", "LSB", "CW", "AM", "FM", "RADE", "XYZ"}) {
                const Value& want = c.get("veto").get(mode);
                const std::optional<std::string> mine = bands::txVeto(hz, mode);
                QVERIFY2(want.isNull() == !mine.has_value(), where + " " + QByteArray(mode.c_str()));
                if (mine) {
                    QCOMPARE(QString::fromStdString(*mine), QString::fromStdString(own(want.asString())));
                }
            }
        }
        // The other amateur bands: to receive only, with the edges of IARU Region 1.
        const bands::Reach hf = bands::reachOf("airspyhf:0");
        const auto keyAt = [&](double hz) {
            const auto band = bands::receiveBand(hz, hf);
            return QString::fromStdString(band ? band->key : std::string("-"));
        };
        QCOMPARE(keyAt(3'499'999.0), QStringLiteral("general"));
        QCOMPARE(keyAt(3'500'000.0), QStringLiteral("80m"));
        QCOMPARE(keyAt(3'800'000.0), QStringLiteral("80m"));
        QCOMPARE(keyAt(3'800'001.0), QStringLiteral("general"));
        QCOMPARE(keyAt(145e6), QStringLiteral("2m"));
        QCOMPARE(keyAt(45e6), QStringLiteral("-"));
        QCOMPARE(keyAt(499.0), QStringLiteral("-"));
        QCOMPARE(keyAt(432e6), QStringLiteral("70cm")); // the rig checks the range of the radio
        QVERIFY(!bands::receiveBand(3.6e6)); // not with a Pluto
        for (const bands::DirectBand& band : bands::receiveOnlyBands()) {
            QVERIFY(band.contains(double(band.startHz)));
            QVERIFY(!bands::directBand(double(band.startHz)));
            QVERIFY2(bands::txVeto(double(band.startHz), "CW").has_value(), band.key.c_str());
        }
        QCOMPARE(hf.startHz(500.0), 500.0);
        QCOMPARE(hf.startHz(0.0), 500.0);
        QCOMPARE(hf.startHz(40e6), 60e6);
        QCOMPARE(hf.startHz(144e6), 144e6);
        // Turning passes over the gap, both ways, and goes on from its edge.
        QCOMPARE(hf.turnedHz(31e6, 31.001e6), 60e6);
        QCOMPARE(hf.turnedHz(60e6, 59.999e6), 31e6);
        QCOMPARE(hf.turnedHz(60.4e6, 59.4e6), 31e6);
        QCOMPARE(hf.turnedHz(25e6, 35e6), 60e6);
        QCOMPARE(hf.turnedHz(31e6, 30e6), 30e6);
        QCOMPARE(hf.turnedHz(60e6, 61e6), 61e6);
        QCOMPARE(hf.turnedHz(20e6, 120e6), 120e6);
        QCOMPARE(bands::reachOf("ip:192.0.2.1").turnedHz(80e6, 70e6), 70e6);
        QVERIFY(data.get("lo").items().size() > 50);
        for (const Value& c : data.get("lo").items()) {
            const std::string key = c.get("band").asString();
            const bands::DirectBand& band = key == "general" ? bands::generalCoverage() : bands::bandByKey(key);
            const double hz = c.get("hz").asDouble();
            const double rate = c.get("rate_hz").asDouble();
            QCOMPARE(bands::planLo(hz, band, rate), c.get("plan").asDouble());
            const auto [first, other] = bands::loChoices(hz, band, rate);
            QCOMPARE(first, c.get("choices").items()[0].asDouble());
            QCOMPARE(other, c.get("choices").items()[1].asDouble());
        }
        for (const Value& c : data.get("fits").items()) {
            QCOMPARE(bands::loFits(c.get("hz").asDouble(), c.get("lo").asDouble(), c.get("rate_hz").asDouble(),
                                   c.get("guard_hz").asDouble()),
                     c.get("fits").asBool());
        }
        const auto& labels = data.get("labels").items();
        QCOMPARE(labels.size(), bands::directBands().size() + 1);
        for (std::size_t i = 0; i < bands::directBands().size(); ++i) {
            QCOMPARE(QString::fromStdString(bands::directBands()[i].label()),
                     QString::fromStdString(labels[i].asString()));
        }
        QCOMPARE(QString::fromStdString(bands::generalCoverage().label()),
                 QString::fromStdString(labels.back().asString()));
        QCOMPARE(QString::fromStdString(bands::knownBandsText()), QString::fromStdString(data.get("known").asString()));
        QCOMPARE(QString::fromStdString(bands::receiveRangeText()),
                 QString::fromStdString(data.get("receive_range").asString()));
        for (const std::string mode : {"USB", "LSB", "CW", "AM", "FM", "RADE", "XYZ"}) {
            const auto [below, above] = bands::occupiedHz(mode);
            QCOMPARE(below, data.get("occupied").get(mode).items()[0].asDouble());
            QCOMPARE(above, data.get("occupied").get(mode).items()[1].asDouble());
        }
        QVERIFY_THROWS_EXCEPTION(std::out_of_range, bands::bandByKey("6m"));
    }

    // Over the network at least 2 ms between two refills, over USB never
    // (late blocks on the Pluto in the case).
    void abstand_zwischen_refill_nur_im_netz() {
        using device::refillWaitMs;
        QCOMPARE(refillWaitMs(0.0, true), device::kNetRefillGapMs);
        QCOMPARE(refillWaitMs(0.5, true), device::kNetRefillGapMs - 0.5);
        QCOMPARE(refillWaitMs(device::kNetRefillGapMs, true), 0.0);
        QCOMPARE(refillWaitMs(30.0, true), 0.0);
        QCOMPARE(refillWaitMs(0.0, false), 0.0);
        QCOMPARE(refillWaitMs(-1.0, true), 0.0);
    }

    // On a German Pi, snprintf wrote "0,600" and stod read "0.5" as 0.
    // First check that the trap is armed here, then that numtext still
    // works with a dot.
    void zahlen_mit_punkt_auch_bei_deutscher_sprache() {
        const std::string before = std::setlocale(LC_NUMERIC, nullptr);
        const char* german = std::setlocale(LC_NUMERIC, "de_DE.UTF-8");
        for (const char* name : {"de_DE@euro", "de_DE", "de-DE"}) { // Pi, other Linux, Windows
            if (german == nullptr) {
                german = std::setlocale(LC_NUMERIC, name);
            }
        }
        if (german == nullptr) {
            QSKIP("keine deutsche Spracheinstellung auf diesem Rechner");
        }
        char probe[32];
        std::snprintf(probe, sizeof probe, "%.3f", 0.6);
        const std::string comma = probe;
        const std::string fixed = numtext::fixed(0.6, 3);
        const std::string general = numtext::general(2.5e-7);
        const double parsed = numtext::parseDouble("0.5");
        std::size_t used = 0;
        const double withUnit = numtext::parseDouble("  +42.25 dB", &used);
        const std::string device = device::fixed(10489.4, 3);
        std::setlocale(LC_NUMERIC, before.c_str());

        QCOMPARE(comma, std::string("0,600")); // the trap is armed
        QCOMPARE(fixed, std::string("0.600"));
        QCOMPARE(general, std::string("2.5e-07"));
        QCOMPARE(parsed, 0.5);
        QCOMPARE(withUnit, 42.25);
        QCOMPARE(used, std::size_t(8));
        QCOMPARE(device, std::string("10489.400"));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, numtext::parseDouble("dB"));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, numtext::parseDouble("+"));
    }

    void die_werkseinstellung_ist_die_von_plutotrx() {
        const core::Config config;
        QCOMPARE(config.number("tx_power_dbm"), -20.0);
        QCOMPARE(config.number("ptt_off_dbm"), -40.0);
        QCOMPARE(config.text("ptt_output"), std::string("power"));
        QVERIFY(config.values().size() >= 70);
    }

    // StyXmtr's own value: 15 minutes. The old defaults 180 s and 600 s in a saved file
    // (shared with LogRunner) count as the default; anything else stays.
    void sendewaechter_fuenfzehn_minuten() {
        QCOMPARE(core::Config().number("watchdog_s"), 900.0);
        Value saved = Value::map();
        saved.set("watchdog_s", Value::number(180.0));
        QCOMPARE(core::Config::fromDict(saved).number("watchdog_s"), 900.0);
        saved.set("watchdog_s", Value::number(600.0));
        QCOMPARE(core::Config::fromDict(saved).number("watchdog_s"), 900.0);
        saved.set("watchdog_s", Value::number(300.0));
        QCOMPARE(core::Config::fromDict(saved).number("watchdog_s"), 300.0);
    }

    void bandplan_modes() {
        const auto at = [](double hz) {
            const bandplan::Piece* piece = bandplan::pieceAt(hz);
            return piece == nullptr ? std::string("none") : piece->mode;
        };
        QCOMPARE(at(10'489'502'000.0), std::string("CW"));
        QCOMPARE(at(10'489'539'999.0), std::string("CW"));
        QCOMPARE(at(10'489'540'000.0), std::string("USB-D")); // an edge belongs to the upper piece
        QCOMPARE(at(10'489'630'000.0), std::string("USB-D"));
        QCOMPARE(at(10'489'650'000.0), std::string("USB"));
        QCOMPARE(at(10'489'750'000.0), std::string());
        QCOMPARE(at(10'489'800'000.0), std::string("USB"));
        QCOMPARE(at(10'489'900'000.0), std::string());
        QCOMPARE(at(144'050'000.0), std::string("CW"));
        QCOMPARE(at(144'174'000.0), std::string("USB-D"));
        QCOMPARE(at(144'300'000.0), std::string("USB"));
        QCOMPARE(at(144'800'000.0), std::string("FM"));
        QCOMPARE(at(145'500'000.0), std::string("FM"));
        QCOMPARE(at(145'900'000.0), std::string());
        QCOMPARE(at(432'200'000.0), std::string("USB"));
        QCOMPARE(at(1'298'500'000.0), std::string("FM"));
        QCOMPARE(at(2'320'200'000.0), std::string("USB"));
        QCOMPARE(at(7'074'000.0), std::string("none"));
        QVERIFY(bandplan::planFor("general").empty());
        QVERIFY(bandplan::suits("CW-R", "CW") && bandplan::suits("RADE2", "USB-D") && bandplan::suits("RADE", "USB"));
        QVERIFY(bandplan::suits("AM", ""));
        QVERIFY(!bandplan::suits("USB", "USB-D") && !bandplan::suits("LSB", "USB") && !bandplan::suits("RADE", "CW"));
    }

    void die_baken_wie_in_python() {
        const Value expected = vectors().get("beacons");
        QCOMPARE(expected.items().size(), qo100::beacons().size());
        for (std::size_t i = 0; i < expected.items().size(); ++i) {
            const Value& b = expected.items()[i];
            const auto& mine = qo100::beacons()[i];
            QCOMPARE(mine.key, b.get("key").asString());
            QCOMPARE(mine.name, b.get("name").asString());
            QCOMPARE(mine.downlinkHz, b.get("downlink_hz").asDouble());
            QCOMPARE(mine.bandwidthHz, b.get("bandwidth_hz").asDouble());
            QCOMPARE(mine.allocatedLowHz, b.get("allocated_low_hz").asDouble());
            QCOMPARE(mine.allocatedHighHz, b.get("allocated_high_hz").asDouble());
        }
    }

    void rx_lo_plaene_wie_in_python() {
        int checked = 0;
        for (const Value& entry : vectors().get("rx_lo_plans").items()) {
            const Value& plan = entry.get("plan");
            try {
                const auto mine = qo100::planRxLo(entry.get("rate_hz").asDouble(), qo100::kLnbLoNominal, 0.0, 50'000.0,
                                                  0.8, entry.get("side").asString());
                QVERIFY2(plan.find("error") == nullptr, "C++ plant, Python lehnt ab");
                QCOMPARE(mine.loHz, plan.get("lo_hz").asDouble());
                QCOMPARE(mine.spanLowHz, plan.get("span_low_hz").asDouble());
                QCOMPARE(mine.spanHighHz, plan.get("span_high_hz").asDouble());
                QCOMPARE(mine.side, plan.get("side").asString());
            } catch (const std::invalid_argument& error) {
                QVERIFY2(plan.find("error") != nullptr, error.what());
                QCOMPARE(std::string(error.what()), plan.get("error").asString());
            }
            ++checked;
        }
        QVERIFY(checked >= 28);
    }

    // The receive LO follows the LNB only when a reserve is nearly used up,
    // and then to the position planned with the measured offset.
    void rx_lo_folgt_dem_lnb() {
        const double rate = 1'344'000.0;
        const double lnb = qo100::kLnbLoNominal;
        const double lo = qo100::planRxLo(rate, lnb, 0.0, 25'000.0, 0.8, "below").loHz;
        // Upper reserve 12.6 kHz: 9 kHz drift stays, 10 kHz moves the LO.
        QVERIFY(!qo100::rxLoRecenter(lo, rate, lnb, -9'000.0, 25'000.0, "auto"));
        const std::optional<double> up = qo100::rxLoRecenter(lo, rate, lnb, -10'000.0, 25'000.0, "auto");
        QVERIFY(up.has_value());
        QCOMPARE(*up, qo100::planRxLo(rate, lnb, -10'000.0, 25'000.0, 0.8, "below").loHz);
        QCOMPARE(*up - lo, 10'000.0);
        // Towards the LO: 25 kHz distance, 22 kHz stays, 22.5 kHz moves it.
        QVERIFY(!qo100::rxLoRecenter(lo, rate, lnb, 22'000.0, 25'000.0, "auto"));
        QVERIFY(qo100::rxLoRecenter(lo, rate, lnb, 22'500.0, 25'000.0, "auto").has_value());
        // Once moved, the same drift no longer moves it.
        QVERIFY(!qo100::rxLoRecenter(*up, rate, lnb, -10'000.0, 25'000.0, "auto"));
        // Inside the transponder (low rate) and at a rate too low: never.
        QVERIFY(!qo100::rxLoRecenter(lo, 768'000.0, lnb, -40'000.0, 25'000.0, "auto"));
        QVERIFY(!qo100::rxLoRecenter(lo, 768'000.0, lnb, -40'000.0, 25'000.0, "below"));
    }

    void tx_lo_plaene_wie_in_python() {
        int checked = 0;
        for (const Value& entry : vectors().get("tx_lo_plans").items()) {
            const Value& plan = entry.get("plan");
            std::optional<double> uplink;
            if (!entry.get("uplink_hz").isNull()) {
                uplink = entry.get("uplink_hz").asDouble();
            }
            try {
                const auto mine = qo100::planTxLo(entry.get("rate_hz").asDouble(), 25'000.0, 0.8,
                                                  entry.get("side").asString(), uplink);
                QVERIFY2(plan.find("error") == nullptr, "C++ plant, Python lehnt ab");
                QCOMPARE(mine.loHz, plan.get("lo_hz").asDouble());
                QCOMPARE(mine.spanLowHz, plan.get("span_low_hz").asDouble());
                QCOMPARE(mine.spanHighHz, plan.get("span_high_hz").asDouble());
                QCOMPARE(mine.side, plan.get("side").asString());
            } catch (const std::invalid_argument& error) {
                QVERIFY2(plan.find("error") != nullptr, error.what());
                QCOMPARE(std::string(error.what()), plan.get("error").asString());
            }
            ++checked;
        }
        QVERIFY(checked >= 48);
    }

    // Reported by OH8EJW: at 0.768 MS/s the LO jumped back and forth at the middle beacon.
    void sende_lo_bleibt_an_der_mittleren_bake() {
        const double rate = 768'000.0;
        const double guard = 25'000.0;
        const auto below = qo100::planTxLo(rate, guard, 0.8, "below");
        const auto above = qo100::planTxLo(rate, guard, 0.8, "above");
        const double beacon = qo100::downlinkToUplink(10'489'750'000.0);
        // Both sides reach the beacon: whoever is already there stays.
        QVERIFY(qo100::keepTxLo(rate, guard, 0.8, below.loHz, beacon + 20'000.0));
        QVERIFY(qo100::keepTxLo(rate, guard, 0.8, above.loHz, beacon - 20'000.0));
        QCOMPARE(qo100::keepTxLo(rate, guard, 0.8, below.loHz, beacon)->side, std::string("below"));
        QCOMPARE(qo100::keepTxLo(rate, guard, 0.8, above.loHz, beacon)->side, std::string("above"));
        // Out of reach (with margin): switch.
        QVERIFY(!qo100::keepTxLo(rate, guard, 0.8, below.loHz, below.spanHighHz - 1'000.0));
        QVERIFY(!qo100::keepTxLo(rate, guard, 0.8, above.loHz, above.spanLowHz + 1'000.0));
        QVERIFY(qo100::keepTxLo(rate, guard, 0.8, below.loHz, below.spanHighHz - 6'000.0));
        // At the band edge no margin applies.
        QVERIFY(qo100::keepTxLo(rate, guard, 0.8, below.loHz, qo100::kNbUplinkLow));
        QVERIFY(qo100::keepTxLo(rate, guard, 0.8, above.loHz, qo100::kNbUplinkHigh));
        // A foreign LO (set by hand) is not held on to.
        QVERIFY(!qo100::keepTxLo(rate, guard, 0.8, 2'400'100'000.0, beacon));
    }

    void sendesperren_wie_in_python() {
        QCOMPARE(countOf("uplink_veto"), std::size_t(10));
        for (const Value& entry : vectors().get("uplink_veto").items()) {
            const auto mine = qo100::uplinkVeto(entry.get("downlink_hz").asDouble());
            if (entry.get("veto").isNull()) {
                QVERIFY2(!mine, mine ? mine->c_str() : "");
            } else {
                QVERIFY(mine.has_value());
                QCOMPARE(*mine, entry.get("veto").asString());
            }
        }
    }

    void fir_koeffizienten_bitgleich_mit_python() {
        QCOMPARE(countOf("fir"), std::size_t(14));
        for (const Value& entry : vectors().get("fir").items()) {
            const auto fir = device::fir::design(entry.get("rate_hz").asDouble(),
                                                 static_cast<int>(entry.get("tx_gain_db").asInt()));
            QCOMPARE(fir.factor, static_cast<int>(entry.get("factor").asInt()));
            std::vector<int> expected;
            for (const Value& c : entry.get("coefficients").items()) {
                expected.push_back(static_cast<int>(c.asInt()));
            }
            QCOMPARE(fir.coefficients, expected);
            if (fir.factor != 4) {
                QVERIFY(fir.txCoefficients.empty());
                QCOMPARE(fir.text(), entry.get("text").asString());
                continue;
            }
            // Factor 4: RX column as in Python, TX column with double the
            // sum, so that each phase carries 32768.
            QCOMPARE(fir.txCoefficients.size(), expected.size());
            long long sum = 0;
            long long phase[4] = {0, 0, 0, 0};
            for (std::size_t i = 0; i < expected.size(); ++i) {
                sum += fir.txCoefficients[i];
                phase[i % 4] += fir.txCoefficients[i];
                // quantise distributes the rounding remainder onto the largest values.
                QVERIFY2(
                    std::abs(fir.txCoefficients[i] - 2 * expected[i]) <= 8,
                    qPrintable(
                        QStringLiteral("%1: %2 statt etwa %3").arg(i).arg(fir.txCoefficients[i]).arg(2 * expected[i])));
            }
            QCOMPARE(sum, 131072LL);
            for (long long p : phase) {
                QVERIFY(std::llabs(p - 32768) <= 8);
            }
            const QStringList lines = QString::fromStdString(fir.text()).split(QLatin1Char('\n'));
            const QStringList python = QString::fromStdString(entry.get("text").asString()).split(QLatin1Char('\n'));
            QCOMPARE(lines.size(), python.size());
            for (int i = 0; i < lines.size(); ++i) {
                if (!lines[i].contains(QLatin1Char(',')) || lines[i].startsWith(QLatin1Char('#'))) {
                    QCOMPARE(lines[i], python[i]);
                } else {
                    QCOMPARE(lines[i].section(QLatin1Char(','), 1), python[i].section(QLatin1Char(','), 1));
                }
            }
        }
    }

    void kaiser_beta_wie_in_python() {
        QCOMPARE(countOf("kaiser_beta"), std::size_t(4));
        for (const Value& entry : vectors().get("kaiser_beta").items()) {
            QCOMPARE(device::fir::kaiserBeta(entry.get("db").asDouble()), entry.get("beta").asDouble());
        }
    }

    void pruefungen_der_konfiguration_wie_in_python() {
        QCOMPARE(countOf("config"), std::size_t(21));
        for (const Value& entry : vectors().get("config").items()) {
            const core::Config config = configWith(entry.get("overrides"));
            const QString name = QString::fromStdString(wire::writeJson(entry.get("overrides")));
            auto ptt = config.problemsPtt();
            const auto output = config.problemsPttOutput();
            ptt.insert(ptt.end(), output.begin(), output.end());
            QCOMPARE(joined(ptt), joined(strings(entry.get("problems"))));
            QCOMPARE(joined(config.problemsConnection()), joined(strings(entry.get("connection"))));
            QCOMPARE(joined(config.warningsTxPower()), joined(strings(entry.get("warnings_tx_power"))));
            QVERIFY2(device::idleHardwaregain(config) == entry.get("idle_hardwaregain").asDouble(), qPrintable(name));
            QCOMPARE(config.clampedTxPowerDbm(), entry.get("clamped_tx_power_dbm").asDouble());
            QCOMPARE(config.mqttHost(), entry.get("mqtt_host").asString());
        }
    }

    void startablauf_setzt_sollwerte_und_laedt_den_fir() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("rx_sample_rate_hz", Value::number(768'000.0));
        const auto config = core::Config::fromDict(data);
        const auto report = device::bringUp(backend, config);
        QCOMPARE(backend.readAttr(device::kPhy, "ensm_mode", "", false), std::string("fdd"));
        QCOMPARE(backend.readAttr(device::kPhy, "gain_control_mode", "voltage0", false), std::string("manual"));
        QCOMPARE(backend.txGain(), -40.0); // was at -10 dB
        QVERIFY(backend.firOn());
        QCOMPARE(backend.firFactor(), 4);
        QVERIFY(backend.ownFir != nullptr);
        QVERIFY2(report.errors.empty(), qPrintable(QString::fromStdString(report.text())));
        // After that the working rate works.
        QCOMPARE(backend.negotiateRate(768'000.0), 768'000.0);
    }

    // Another program can leave the RX synthesizer powered down; without it the
    // receiver delivers only noise. Startup switches it on and does not touch the TX LO.
    void startablauf_schaltet_den_rx_lo_ein() {
        testing::MemoryBackend backend;
        backend.set(device::kPhy, "powerdown", device::kRxLoChannel, true, "1");
        backend.set(device::kPhy, "powerdown", device::kTxLoChannel, true, "1");
        const auto report = device::bringUp(backend, core::Config());
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", device::kRxLoChannel, true), std::string("0"));
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", device::kTxLoChannel, true), std::string("1"));
        QVERIFY2(report.errors.empty(), qPrintable(QString::fromStdString(report.text())));
        // Already on: nothing is written.
        testing::MemoryBackend running;
        device::bringUp(running, core::Config());
        const std::string key = testing::MemoryBackend::key(device::kPhy, "powerdown", device::kRxLoChannel, true);
        for (const std::string& write : running.writes) {
            QVERIFY2(write.rfind(key, 0) != 0, write.c_str());
        }
    }

    // Firmware 2r2t: after booting, TX2 was at -10 dB on the
    // TX LO. Startup closes it; without TX2 nothing happens.
    void startablauf_dreht_tx2_zu() {
        testing::MemoryBackend backend;
        backend.set(device::kPhy, "hardwaregain", "voltage1", true, "-10.000000 dB");
        device::bringUp(backend, core::Config());
        QCOMPARE(numtext::parseDouble(backend.readAttr(device::kPhy, "hardwaregain", "voltage1", true)), -89.75);
        QCOMPARE(backend.txGain(), -40.0); // TX1 stays at the idle value
        QVERIFY(backend.holdOtherTxClosed());
        testing::MemoryBackend single;
        QVERIFY(single.holdOtherTxClosed()); // no TX2: nothing to do
    }

    // Measured 16.12.2026 on Pluto .141 (2r2t): after rate and FIR changes the
    // TX samples sometimes land on the other transmitter; only writing the rate
    // again repairs it. The slot check finds it with the loopback and repairs it,
    // closed and with the LO off, and puts everything back.
    void kanalpruefung_findet_vertauschte_sendedaten() {
        using Outcome = device::TxSlotCheck::Outcome;
        const double rate = 3'072'000.0;
        auto prepared = [](SwappedSlots& backend) {
            backend.set(device::kPhy, "hardwaregain", "voltage0", true, "-40.000000 dB");
            backend.set(device::kTxDev, "scale", "altvoltage4", true, "0.250000");
        };
        {
            SwappedSlots backend(0);
            prepared(backend);
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::Right));
            QCOMPARE(result.attempts, 1);
            QCOMPARE(backend.rateWrites, 0); // nothing to repair, rate untouched
            QVERIFY(result.loopbackDbfs > -30.0);
            // Everything as before: loopback off, DDS, LO, power.
            QCOMPARE(backend.debug["loopback"], std::string("0"));
            QCOMPARE(backend.readAttr(device::kTxDev, "scale", "altvoltage0", true), std::string("0.000000"));
            QCOMPARE(backend.readAttr(device::kTxDev, "scale", "altvoltage4", true), std::string("0.250000"));
            QCOMPARE(backend.readAttr(device::kTxDev, "frequency", "altvoltage0", true), std::string("9279985"));
            QCOMPARE(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("0"));
            QCOMPARE(backend.txGain(), -40.0);
            // During the check nothing could leave the antenna.
            bool closed = false;
            bool loOff = false;
            for (const std::string& w : backend.writes) {
                closed = closed || w == "ad9361-phy|voltage0|out|hardwaregain=-89.75";
                loOff = loOff || w == "ad9361-phy|altvoltage1|out|powerdown=1";
            }
            QVERIFY(closed);
            QVERIFY(loOff);
        }
        {
            SwappedSlots backend(2);
            prepared(backend);
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::Repaired));
            QCOMPARE(result.attempts, 3);
            QCOMPARE(backend.rateWrites, 2);
            QCOMPARE(backend.debug["loopback"], std::string("0"));
        }
        {
            SwappedSlots backend(99);
            prepared(backend);
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::StillSwapped));
            QCOMPARE(result.attempts, device::kTxSlotAttempts);
            QCOMPARE(backend.txGain(), -40.0);
        }
        {
            // Receiving on RX2, transmitting on TX1: in the loopback RX2 must stay silent.
            SwappedSlots right(0);
            right.enableRx2();
            right.switchRxPort(1);
            QCOMPARE(int(right.checkTxSlot(rate).outcome), int(Outcome::Right));
            SwappedSlots swapped(1);
            swapped.enableRx2();
            swapped.switchRxPort(1);
            QCOMPARE(int(swapped.checkTxSlot(rate).outcome), int(Outcome::Repaired));
        }
        {
            // Cold Pluto (.141 after power-up, 16.12.2026): the first blocks
            // still carry the antenna. The check reads on until two agree.
            SwappedSlots backend(1);
            backend.staleBlocks = 3;
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::Repaired));
            QCOMPARE(result.attempts, 2);
            QVERIFY2(result.blocks.find("-36") != std::string::npos, result.blocks.c_str());
        }
        {
            // A strong antenna under slow AGC (DL2MDQ and another tester with b84,
            // 17.12.2026): the stale blocks lie above -30 dBFS. Two of them in a
            // row must not count as the test tone, or a swapped TX1 passes as right.
            SwappedSlots backend(1);
            backend.staleBlocks = 3;
            backend.staleLevel = 0.15; // about -16 dBFS
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::Repaired));
            QCOMPARE(result.attempts, 2);
            QVERIFY2(result.blocks.find("-16*") != std::string::npos, result.blocks.c_str());
        }
        {
            // What counts as the test tone: loud, pure and at rate/8.
            QVERIFY(device::lookAtLoopback(SwappedSlots::tone(0.5, 8)).isTone);
            QVERIFY(device::lookAtLoopback(SwappedSlots::tone(0.5, -8)).isTone); // the other sideband
            QVERIFY(!device::lookAtLoopback(SwappedSlots::tone(0.5, 4)).isTone);
            QVERIFY(!device::lookAtLoopback(SwappedSlots::tone(0.01, 8)).isTone);
            QVERIFY(!device::lookAtLoopback(SwappedSlots::noise(0.3)).isTone);
            QVERIFY(!device::lookAtLoopback(device::Samples(4096, {0.3f, 0.0f})).isTone); // DC
            QVERIFY(device::lookAtLoopback(device::Samples(4096)).dbfs < -80.0);
        }
        {
            // No verdict at all on the first attempt: the rate is written again anyway.
            SwappedSlots backend(1);
            backend.muddledUntilRateWrites = 1;
            const auto result = backend.checkTxSlot(rate);
            QCOMPARE(int(result.outcome), int(Outcome::Repaired));
            QCOMPARE(backend.rateWrites, 1);
            SwappedSlots never(0);
            never.muddledUntilRateWrites = 99;
            const auto stuck = never.checkTxSlot(rate);
            QCOMPARE(int(stuck.outcome), int(Outcome::Unclear));
            QCOMPARE(stuck.attempts, device::kTxSlotAttempts);
            QCOMPARE(never.debug["loopback"], std::string("0"));
        }
        {
            testing::MemoryBackend single; // 1r1t: only one slot
            QCOMPARE(int(single.checkTxSlot(rate).outcome), int(Outcome::NotNeeded));
            QVERIFY(single.writes.empty());
        }
    }

    void fremder_fir_wird_bei_hoher_rate_ausgeschaltet() {
        testing::MemoryBackend backend;
        backend.set(device::kPhy, "voltage_filter_fir_en", "out", false, "1");
        Value data = Value::map();
        data.set("rx_sample_rate_hz", Value::number(3'072'000.0));
        device::bringUp(backend, core::Config::fromDict(data));
        QVERIFY(!backend.firOn());
    }

    void ohne_freigabe_wird_nicht_getastet() {
        testing::MemoryBackend backend;
        device::TxGuard guard(backend, core::Config());
        guard.mute();
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.keyOn());
        QCOMPARE(backend.txGain(), -40.0);
    }

    // Channel change next to a running stream: the stream thread takes the
    // lock again right after each block. A change from another thread still
    // waits at most for the current block (previously up to 1.7 s).
    void kanalwechsel_hat_vorfahrt_vor_dem_naechsten_block() {
        device::SwitchGate gate;
        std::atomic<bool> stop{false};
        std::atomic<int> blocks{0};
        std::atomic<double> longestBlock{0.0}; // ms, as long as a block really took
        std::thread stream([&] {
            while (!stop) {
                const auto block = gate.enterBlock();
                const auto begin = std::chrono::steady_clock::now();
                std::this_thread::sleep_for(std::chrono::milliseconds(40)); // one refill
                const double took =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
                if (took > longestBlock) {
                    longestBlock = took;
                }
                ++blocks;
            }
        });
        double worst = 0.0;
        for (int i = 0; i < 12; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(23 + 7 * i));
            const auto start = std::chrono::steady_clock::now();
            auto lock = gate.claim(std::chrono::seconds(2));
            const double ms =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            QVERIFY(lock.owns_lock());
            worst = std::max(worst, ms);
            std::this_thread::sleep_for(std::chrono::milliseconds(5)); // the reconfiguration
        }
        stop = true;
        stream.join();
        qInfo() << "Kanalwechsel wartete hoechstens" << worst << "ms bei 40-ms-Bloecken (laengster" << longestBlock.load()
                << "ms)," << blocks.load() << "Bloecke";
        // At most about one block. On a loaded machine (shared CI runner) a 40 ms
        // sleep takes longer, so the limit grows with the longest block measured;
        // waiting behind several blocks (up to 1.7 s before) still fails.
        const double limit = std::max(150.0, 2.0 * longestBlock.load() + 50.0);
        QVERIFY2(worst < limit, qPrintable(QStringLiteral("%1 ms, Grenze %2 ms").arg(worst).arg(limit)));
        QVERIFY(blocks.load() > 12); // the stream kept running
    }

    // Antenna selection while transmitting: the guard switches only when
    // not keyed; afterwards idle value on the new transmitter, the old one fully
    // closed, and keying raises only the new one.
    void waechter_schaltet_den_sender_nur_ungetastet() {
        testing::MemoryBackend backend;
        backend.enableTx2();
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        data.set("tx_power_dbm", Value::number(-20.0));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.mute();
        guard.switchPort(1);
        QCOMPARE(backend.txPort(), 1);
        QCOMPARE(backend.txGainOf(1), -40.0);
        QCOMPARE(backend.txGainOf(0), -89.75);
        guard.allowTransmit(10'489'620'000.0);
        guard.keyOn();
        QCOMPARE(backend.txGainOf(1), -20.0);
        QCOMPARE(backend.txGainOf(0), -89.75);
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.switchPort(0));
        QCOMPARE(backend.txPort(), 1);
        guard.keyOff();
        guard.switchPort(0);
        QCOMPARE(backend.txGainOf(0), -40.0);
        QCOMPARE(backend.txGainOf(1), -89.75);
        QCOMPARE(backend.txPortSwitches, std::vector<int>({1, 0}));
        testing::MemoryBackend single;
        device::TxGuard plain(single, core::Config());
        QVERIFY_THROWS_EXCEPTION(device::DeviceError, plain.switchPort(1));
        QCOMPARE(single.txGain(), -40.0);
    }

    void tasten_hebt_die_leistung_und_loslassen_senkt_sie() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        data.set("tx_power_dbm", Value::number(5.0)); // above the limit -10
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.mute();
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("1"));
        guard.allowTransmit(10'489'620'000.0);
        guard.keyOn();
        QCOMPARE(backend.txGain(), -10.0); // capped at tx_power_dbm_limit
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("0"));
        guard.keyOff();
        QCOMPARE(backend.txGain(), -40.0);
        QVERIFY(guard.isMuted());
        // The oscillator turns off only after the power amplifier (beep).
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("0"));
        QTRY_COMPARE_WITH_TIMEOUT(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("1"),
                                  2000);
        // Keyed again before it is off: it stays on.
        guard.keyOn();
        guard.keyOff();
        guard.keyOn();
        QTest::qWait(400);
        QCOMPARE(backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true), std::string("0"));
        guard.keyOff();
    }

    // A frequency goes to the TX LO only while it runs; afterwards it is off again.
    void sende_lo_laeuft_beim_frequenzwechsel() {
        testing::MemoryBackend backend;
        const std::string pd = testing::MemoryBackend::key(device::kPhy, "powerdown", "altvoltage1", true);
        const std::string freq = testing::MemoryBackend::key(device::kPhy, "frequency", "altvoltage1", true);
        backend.setTxLoPowerdown(true);
        backend.writes.clear();
        backend.setLoHz(2'400'515'000.0, true);
        QCOMPARE(backend.writes, std::vector<std::string>({pd + "=0", freq + "=2400515000", pd + "=1"}));
        backend.setTxLoPowerdown(false);
        backend.writes.clear();
        backend.setLoHz(2'400'600'000.0, true);
        QCOMPARE(backend.writes, std::vector<std::string>({freq + "=2400600000"}));
    }

    void taktkorrektur_in_ppm() {
        using namespace core::xo;
        QCOMPARE(nominalHz(40'000'049.0, false), 40e6);
        QCOMPARE(nominalHz(40'000'049.0, std::nullopt), 40e6);
        QCOMPARE(nominalHz(10'000'003.0, true), 10e6); // external 10 MHz reference
        QCOMPARE(hzFor(1.234, 40e6), 40'000'049.0); // whole Hertz
        QCOMPARE(hzFor(-99.999, 40e6), 39'996'000.0);
        QVERIFY(std::abs(ppmOf(40'000'049.0, 40e6) - 1.225) < 1e-9);
        QVERIFY(ppmAllowed(-100.0) && ppmAllowed(99.999));
        QVERIFY(!ppmAllowed(100.001) && !ppmAllowed(std::nan("")));
    }

    void taktkorrektur_beim_verbinden() {
        testing::MemoryBackend backend;
        backend.debug["adi,xo-disable-use-ext-refclk-enable"] = "0";
        backend.set(device::kPhy, "xo_correction", "", false, "40000060"); // left by another program
        Value data = Value::map();
        // Without the switch the Pluto keeps what is in it.
        device::applyClockCorrection(backend, core::Config::fromDict(data));
        QCOMPARE(backend.readAttr(device::kPhy, "xo_correction", "", false), std::string("40000060"));
        data.set("xo_correction_write", Value::boolean(true));
        data.set("xo_correction_ppm", Value::number(-2.5));
        const std::string line = device::applyClockCorrection(backend, core::Config::fromDict(data));
        QCOMPARE(backend.readAttr(device::kPhy, "xo_correction", "", false), std::string("39999900"));
        QVERIFY2(line.find("39999900") != std::string::npos, line.c_str());
        // 0 is written too: it removes a correction from elsewhere.
        data.set("xo_correction_ppm", Value::number(0.0));
        device::applyClockCorrection(backend, core::Config::fromDict(data));
        QCOMPARE(backend.readAttr(device::kPhy, "xo_correction", "", false), std::string("40000000"));
        // Outside the range nothing is written.
        data.set("xo_correction_ppm", Value::number(150.0));
        device::applyClockCorrection(backend, core::Config::fromDict(data));
        QCOMPARE(backend.readAttr(device::kPhy, "xo_correction", "", false), std::string("40000000"));
    }

    void taktkorrektur_bei_externer_referenz() {
        testing::MemoryBackend backend; // external reference on
        backend.set(device::kPhy, "xo_correction", "", false, "10000000");
        Value data = Value::map();
        data.set("xo_correction_write", Value::boolean(true));
        data.set("xo_correction_ppm", Value::number(1.0));
        device::applyClockCorrection(backend, core::Config::fromDict(data));
        QCOMPARE(backend.readAttr(device::kPhy, "xo_correction", "", false), std::string("10000010"));
        // An external 10 MHz is no reason to refuse transmitting.
        data.set("uri", Value::string("ip:192.168.2.1"));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.allowTransmit(10'489'620'000.0);
    }

    void falscher_takt_sperrt_das_senden() {
        testing::MemoryBackend backend;
        backend.debug["adi,xo-disable-use-ext-refclk-enable"] = "0";
        backend.set(device::kPhy, "xo_correction", "", false, "25000000");
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.mute();
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.allowTransmit(10'489'620'000.0));
        // Not allowed means not keyed: the transmitter stays at rest.
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.keyOn());
        QVERIFY(!guard.keyed());
        QVERIFY(guard.isMuted());
        // 100 ppm is still a correction.
        backend.set(device::kPhy, "xo_correction", "", false, "40004000");
        guard.allowTransmit(10'489'620'000.0);
    }

    void auf_der_bake_wird_nicht_gesendet() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.allowTransmit(10'489'750'000.0));
    }

    void ohne_herzschlag_faellt_die_ptt() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        data.set("heartbeat_timeout_s", Value::number(0.3));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.allowTransmit(10'489'620'000.0);
        guard.keyOn();
        QCOMPARE(backend.txGain(), -20.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        QCOMPARE(backend.txGain(), -40.0);
        QVERIFY(!guard.keyed());
    }

    void gpo_ptt_tastet_den_pin_mit() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        data.set("ptt_output", Value::string("gpo"));
        data.set("ptt_gpo_pin", Value::integer(1));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.allowTransmit(10'489'620'000.0);
        guard.keyOn();
        QCOMPARE(backend.gpoLevels, 2);
        guard.keyOff();
        QCOMPARE(backend.gpoLevels, 0);
    }

    // The PTT relay must drop even when the power cannot be lowered; it used
    // to stay pulled in.
    void schalter_faellt_auch_wenn_die_leistung_klemmt() {
        const auto loOff = [](GainFails& backend) {
            return backend.readAttr(device::kPhy, "powerdown", "altvoltage1", true) == "1";
        };
        // mute(), e.g. from the guard or on exit
        {
            GainFails backend;
            device::TxGuard guard(backend, core::Config::fromDict(gpoConfig()));
            guard.allowTransmit(10'489'620'000.0);
            guard.keyOn();
            QCOMPARE(backend.gpoLevels, 2);
            backend.failGain = true;
            QVERIFY_THROWS_EXCEPTION(device::DeviceError, guard.mute());
            QCOMPARE(backend.gpoLevels, 0);
            QVERIFY(loOff(backend));
            QVERIFY(!guard.keyed());
            backend.failGain = false;
        }
        // keyOff(), the normal release
        {
            GainFails backend;
            device::TxGuard guard(backend, core::Config::fromDict(gpoConfig()));
            guard.allowTransmit(10'489'620'000.0);
            guard.keyOn();
            backend.failGain = true;
            QVERIFY_THROWS_EXCEPTION(device::DeviceError, guard.keyOff());
            QCOMPARE(backend.gpoLevels, 0);
            QVERIFY(loOff(backend));
            QVERIFY(!guard.keyed());
            backend.failGain = false;
        }
        // keyOn(): the switch pulls in first, then the power fails.
        {
            GainFails backend;
            device::TxGuard guard(backend, core::Config::fromDict(gpoConfig()));
            guard.allowTransmit(10'489'620'000.0);
            backend.failGain = true;
            QVERIFY_THROWS_EXCEPTION(device::DeviceError, guard.keyOn());
            QCOMPARE(backend.gpoLevels, 0);
            QVERIFY(!guard.keyed());
            backend.failGain = false;
        }
        // The guard on a missing heartbeat
        {
            GainFails backend;
            Value data = gpoConfig();
            data.set("heartbeat_timeout_s", Value::number(0.3));
            device::TxGuard guard(backend, core::Config::fromDict(data));
            guard.allowTransmit(10'489'620'000.0);
            guard.keyOn();
            backend.failGain = true;
            QTRY_COMPARE_WITH_TIMEOUT(backend.gpoLevels, 0, 2000);
            QVERIFY(!guard.keyed());
            backend.failGain = false;
        }
    }

    // Test the relay while the guard holds the switch.
    void schalterpruefung_tastet_nur_den_schalter() {
        testing::MemoryBackend backend;
        Value data = Value::map();
        data.set("uri", Value::string("ip:192.168.2.1"));
        data.set("ptt_output", Value::string("gpo"));
        data.set("ptt_gpo_pin", Value::integer(1));
        device::TxGuard guard(backend, core::Config::fromDict(data));
        guard.mute();
        std::atomic<int> seen{-1};
        std::thread probe([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            seen = backend.gpoLevels;
        });
        guard.testSwitch(0.4);
        probe.join();
        QCOMPARE(seen.load(), 2); // pulled in during the test
        QCOMPARE(backend.gpoLevels, 0); // released again afterwards
        QCOMPARE(backend.txGain(), -40.0); // no power
        QVERIFY(!guard.keyed());
        // No test while transmitting.
        guard.allowTransmit(10'489'620'000.0);
        guard.keyOn();
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.testSwitch(0.1));
        QCOMPARE(backend.gpoLevels, 2);
        guard.keyOff();
    }

    void schalterpruefung_ohne_schalter_lehnt_ab() {
        testing::MemoryBackend backend;
        device::TxGuard guard(backend, core::Config());
        QVERIFY_THROWS_EXCEPTION(device::SafetyError, guard.testSwitch(0.1));
    }

    // -- Paddles and straight key on the PC (CW key) -----------------------------

    // Plays back inputs: events = (time in us, dit, dah), computed
    // every stepUs and at each event. Returns the edges.
    static std::vector<core::PaddleKeyer::Edge>
    playPaddles(const core::PaddleKeyer::Settings& settings,
                const std::vector<std::tuple<std::int64_t, bool, bool>>& events, std::int64_t endUs,
                std::int64_t stepUs, std::int64_t startUs = 1'000'000) {
        core::PaddleKeyer keyer;
        std::vector<core::PaddleKeyer::Edge> edges;
        bool dit = false;
        bool dah = false;
        std::size_t next = 0;
        for (std::int64_t t = 0; t <= endUs;) {
            while (next < events.size() && std::get<0>(events[next]) <= t) {
                dit = std::get<1>(events[next]);
                dah = std::get<2>(events[next]);
                ++next;
            }
            for (const auto& e : keyer.advance(startUs + t, dit, dah, settings)) {
                edges.push_back({e.down, e.atUs - startUs});
            }
            std::int64_t step = t + stepUs;
            if (next < events.size()) {
                step = std::min(step, std::get<0>(events[next]));
            }
            t = step;
        }
        return edges;
    }

    static QString edgeText(const std::vector<core::PaddleKeyer::Edge>& edges) {
        QStringList out;
        for (const auto& e : edges) {
            out << QStringLiteral("%1%2").arg(e.down ? QLatin1Char('v') : QLatin1Char('^')).arg(e.atUs / 1000.0);
        }
        return out.join(QLatin1Char(' '));
    }

    // Squeeze at 20 WPM (dit 60 ms): both paddles at 0, both released at 100 ms,
    // i.e. in the gap after the dit. Iambic B still sends the dah, A does not.
    // The same edges whether computed every 1 ms or only every 15 ms.
    void paddleKeyerIambicAundB() {
        core::PaddleKeyer::Settings b;
        const std::vector<std::tuple<std::int64_t, bool, bool>> squeeze = {{0, true, true}, {100'000, false, false}};
        QCOMPARE(edgeText(playPaddles(b, squeeze, 600'000, 1'000)), QStringLiteral("v0 ^60 v120 ^300"));
        QCOMPARE(edgeText(playPaddles(b, squeeze, 600'000, 15'000)), QStringLiteral("v0 ^60 v120 ^300"));
        core::PaddleKeyer::Settings a;
        a.mode = 1;
        QCOMPARE(edgeText(playPaddles(a, squeeze, 600'000, 1'000)), QStringLiteral("v0 ^60"));
        // Dah held: dahs in rhythm, 180 on, 60 gap.
        QCOMPARE(edgeText(playPaddles(b, {{0, false, true}, {400'000, false, false}}, 800'000, 1'000)),
                 QStringLiteral("v0 ^180 v240 ^420"));
        // Reversed: the dit paddle (CTS) gives dahs.
        core::PaddleKeyer::Settings r;
        r.reverse = true;
        QCOMPARE(edgeText(playPaddles(r, {{0, true, false}, {100'000, false, false}}, 600'000, 1'000)),
                 QStringLiteral("v0 ^180"));
        // Weight 75: dit 90 ms, gap 30 ms.
        core::PaddleKeyer::Settings w;
        w.weight = 75;
        QCOMPARE(edgeText(playPaddles(w, {{0, true, false}, {150'000, false, false}}, 600'000, 1'000)),
                 QStringLiteral("v0 ^90 v120 ^210"));
    }

    // Straight key with bounce: the first change counts immediately, for 3 ms
    // afterwards the input is deaf. Bug: dah by hand, dits automatic.
    void paddleKeyerHandtasteUndPrellen() {
        core::PaddleKeyer::Settings s;
        s.mode = 0;
        const std::vector<std::tuple<std::int64_t, bool, bool>> bouncy = {
            {0, true, false},       {500, false, false},   {1'000, true, false},
            {80'000, false, false}, {80'700, true, false}, {81'500, false, false}};
        QCOMPARE(edgeText(playPaddles(s, bouncy, 200'000, 250)), QStringLiteral("v0 ^80"));
        // The dah paddle keys the same way in straight-key mode.
        QCOMPARE(edgeText(playPaddles(s, {{0, false, true}, {50'000, false, false}}, 200'000, 1'000)),
                 QStringLiteral("v0 ^50"));
        core::PaddleKeyer::Settings bug;
        bug.mode = 3;
        QCOMPARE(edgeText(playPaddles(bug, {{0, false, true}, {300'000, false, false}}, 500'000, 1'000)),
                 QStringLiteral("v0 ^300"));
        QCOMPARE(edgeText(playPaddles(bug, {{0, true, false}, {150'000, false, false}}, 500'000, 1'000)),
                 QStringLiteral("v0 ^60 v120 ^180"));
    }

    // Across the 32-bit overflow of the firmware clock (every 71 minutes) and
    // busy(): compute while something is running, afterwards only on change.
    void paddleKeyerUeberlaufUndRuhe() {
        core::PaddleKeyer::Settings s;
        const std::int64_t start = (std::int64_t(1) << 32) - 100'000; // 100 ms before the overflow
        QCOMPARE(edgeText(playPaddles(s, {{0, true, false}, {250'000, false, false}}, 600'000, 1'000, start)),
                 QStringLiteral("v0 ^60 v120 ^180 v240 ^300"));
        core::PaddleKeyer keyer;
        QVERIFY(!keyer.busy(0, s));
        keyer.advance(0, true, false, s);
        QVERIFY(keyer.busy(1'000, s));
        keyer.advance(20'000, false, false, s);
        QVERIFY(keyer.busy(100'000, s)); // dit until 60, gap until 120
        keyer.advance(130'000, false, false, s);
        QVERIFY(!keyer.busy(300'000, s));
        // Unplugged while the key is down: one edge upwards.
        keyer.advance(400'000, true, false, s);
        QVERIFY(keyer.key());
        const auto released = keyer.release(410'000);
        QCOMPARE(released.size(), std::size_t(1));
        QVERIFY(!released[0].down);
        QVERIFY(!keyer.key());
        QVERIFY(keyer.release(420'000).empty());
    }

    // The remote side's clock. The offset of the fastest edge in the window
    // counts as transit time; whatever an edge is above that, it waited in the network.
    // The clocks of both sides may be arbitrarily far apart.
    void sendClockNimmtDieSchnellste() {
        core::SendClock clock(10'000'000);
        const std::int64_t apart = 7'000'000'000; // clock there vs. here
        QCOMPARE(clock.lateness(apart + 1'020'000, 1'000'000), std::int64_t(0)); // 20 ms in transit
        QCOMPARE(clock.lateness(apart + 1'180'000, 1'100'000), std::int64_t(60'000)); // 80 ms: waited 60 ms
        QCOMPARE(clock.lateness(apart + 1'215'000, 1'200'000), std::int64_t(0)); // 15 ms: new fastest
        QCOMPARE(clock.lateness(apart + 1'340'000, 1'300'000), std::int64_t(25'000));
        // After the window the old fastest no longer counts.
        QCOMPARE(clock.lateness(apart + 12'000'000, 11'950'000), std::int64_t(0)); // 50 ms
        QCOMPARE(clock.lateness(apart + 12'100'000, 12'040'000), std::int64_t(10'000));
        clock.reset();
        QCOMPARE(clock.lateness(apart + 13'000'000, 12'900'000), std::int64_t(0));
    }

    // The network service survives broken frames before and after login.
    // Previously an exception escaped from the Qt slot and terminated the
    // whole process without releasing the PTT.
    void dienstUeberlebtKaputteRahmen() {
        service::ServerSettings settings;
        settings.net = true;
        settings.host = QHostAddress::LocalHost;
        settings.token = "geheim";
        settings.forceFake = true;
        service::Server server(settings);
        QString error;
        const quint16 port = server.listen(&error);
        QVERIFY2(port != 0, qPrintable(error));

        const auto frame = [](const std::string& head) {
            std::string out;
            for (const std::size_t n : {head.size(), std::size_t(1)}) {
                for (int shift = 24; shift >= 0; shift -= 8) {
                    out += static_cast<char>((n >> shift) & 0xFF);
                }
            }
            return QByteArray::fromStdString(out + head + "a");
        };
        const auto hello = [] {
            Value header = Value::map();
            header.set("op", Value::string("hello"));
            header.set("id", Value::integer(0));
            header.set("token", Value::string("geheim"));
            return QByteArray::fromStdString(wire::pack(header, {}));
        };
        const auto connected = [port](QTcpSocket& socket) {
            socket.connectToHost(QHostAddress::LocalHost, port);
            return socket.waitForConnected(3000);
        };

        // Before login: broken lengths, JSON nested too deep.
        for (const std::string& head : {std::string(R"({"blobs":["x"]})"), std::string(R"({"blobs":[1,-1]})"),
                                        std::string(R"({"blobs":[1e300]})"), std::string(200, '[')}) {
            QTcpSocket socket;
            QVERIFY(connected(socket));
            socket.write(frame(head));
            QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::UnconnectedState, 3000);
        }

        // A login that never completes must not grow without bound.
        {
            QTcpSocket socket;
            QVERIFY(connected(socket));
            QByteArray head("\x00\x10\x00\x00\x00\x00\x00\x00", 8); // 1 MiB header announced
            socket.write(head + QByteArray(int(service::kMaxHelloBytes) + 1024, ' '));
            QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::UnconnectedState, 3000);
        }

        // Only as many connections without login as allowed.
        {
            std::vector<std::unique_ptr<QTcpSocket>> silent;
            for (int i = 0; i < service::kMaxPendingHellos; ++i) {
                silent.push_back(std::make_unique<QTcpSocket>());
                QVERIFY(connected(*silent.back()));
            }
            QTest::qWait(200);
            QTcpSocket extra;
            QVERIFY(connected(extra));
            QTRY_COMPARE_WITH_TIMEOUT(extra.state(), QAbstractSocket::UnconnectedState, 3000);
            for (const auto& socket : silent) {
                QCOMPARE(socket->state(), QAbstractSocket::ConnectedState);
            }
        }
        QTest::qWait(200); // the silent connections are closed, their slots free

        // After login: a field of the wrong kind ends the session,
        // not the process.
        QTcpSocket socket;
        QVERIFY(connected(socket));
        socket.write(hello());
        QTRY_VERIFY_WITH_TIMEOUT(socket.bytesAvailable() > 0, 3000);
        socket.readAll();
        Value bad = Value::map();
        bad.set("op", Value::string("ping"));
        bad.set("id", Value::integer(1));
        bad.set("nr", Value::string("x"));
        socket.write(QByteArray::fromStdString(wire::pack(bad, {})));
        QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::UnconnectedState, 5000);
        server.stop();
    }

    // On Windows the system must really report the priority; elsewhere it stays Normal.
    void thread_prioritaeten() {
        using threads::Priority;
        std::thread([] {
#ifdef _WIN32
            for (const Priority wanted :
                 {Priority::Stream, Priority::Processing, Priority::Background, Priority::Normal}) {
                threads::setPriority(wanted);
                QVERIFY(threads::priority() == wanted);
            }
            threads::setPriority(Priority::Processing);
            {
                const threads::BackgroundScope scope;
                QVERIFY(threads::priority() == Priority::Background);
            }
            QVERIFY(threads::priority() == Priority::Processing);
            {
                const threads::BackgroundScope off(false);
                QVERIFY(threads::priority() == Priority::Processing);
            }
            try {
                const threads::BackgroundScope scope;
                throw std::runtime_error("x");
            } catch (const std::runtime_error&) {
            }
            QVERIFY(threads::priority() == Priority::Processing);
#else
            threads::setPriority(Priority::Stream);
            QVERIFY(threads::priority() == Priority::Normal);
#endif
        }).join();
    }

    // Windows must report both kinds of throttling as switched off, also after fineTimer().
    void keine_drosselung_im_hintergrund() {
        threads::noPowerThrottling();
        threads::fineTimer();
#ifdef _WIN32
        PROCESS_POWER_THROTTLING_STATE state{};
        state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        if (!GetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state))) {
            QSKIP("this Windows does not report the setting");
        }
        QVERIFY((state.ControlMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED) != 0);
        QCOMPARE(state.StateMask, ULONG(0));
        if (QOperatingSystemVersion::current() >= QOperatingSystemVersion::Windows11) {
            QVERIFY((state.ControlMask & PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION) != 0);
        }
#endif
    }

    void spracherkennung_laesst_einen_echten_kern_frei() {
        const int cores = threads::physicalCores();
        QVERIFY(cores >= 1);
        QVERIFY(cores <= std::max(1, int(std::thread::hardware_concurrency())));
        QCOMPARE(dsp::whisper::defaultThreads(), std::clamp(cores - 1, 1, 8));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
