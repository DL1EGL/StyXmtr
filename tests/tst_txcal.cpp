// TX offset calibration: the measuring signal, the search for its echo, the
// safety rules and the run against a fake device. All signals are generated,
// with fixed seeds.
#include <QtTest>
#include <QFile>
#include <QMap>

#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>

#include "dsp/types.h"
#include "dsp/beacontext.h"
#include "dsp/pskcal.h"
#include "txcal/safety.h"
#include "txcal/session.h"

using namespace styxmtr;
using namespace styxmtr::txcal;
namespace pk = styxmtr::dsp::pskcal;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kRate = 48'000.0;
constexpr const char* kCall = "DL1EGL";

struct Echo {
    double startS = 1.0;      // where the frame begins in the capture
    double offsetHz = 0.0;    // relative to expectedHz
    double cn0DbHz = 28.0;
    std::string callsign = kCall;
    int run = 3;
    double phaseNoiseRad = 0.0; // random walk per sample
};

struct Scene {
    double seconds = 8.0;
    double expectedHz = 1'500.0;
    std::vector<Echo> echoes;
    // A steady carrier and an SSB-like tone pair, both relative to expectedHz.
    std::optional<std::pair<double, double>> carrier; // (Hz, C/N0 in dBHz)
    std::optional<std::pair<double, double>> voice;   // (Hz, C/N0 in dBHz)
    unsigned seed = 1;
};

// Gaussian noise that is the same on every platform: std::mt19937 is fixed
// by the standard, std::normal_distribution is not (libstdc++, libc++ and
// MSVC draw different numbers from the same seed).
class Gauss {
public:
    Gauss(unsigned seed, double sigma) : gen_(seed), sigma_(sigma) {}
    double operator()() {
        if (haveSpare_) {
            haveSpare_ = false;
            return spare_;
        }
        // Box-Muller from two uniforms in (0, 1).
        const double u1 = (double(gen_()) + 0.5) / 4294967296.0;
        const double u2 = (double(gen_()) + 0.5) / 4294967296.0;
        const double r = sigma_ * std::sqrt(-2.0 * std::log(u1));
        spare_ = r * std::sin(2.0 * kPi * u2);
        haveSpare_ = true;
        return r * std::cos(2.0 * kPi * u2);
    }

private:
    std::mt19937 gen_;
    double sigma_;
    double spare_ = 0.0;
    bool haveSpare_ = false;
};

// Complex noise of power 1 per sample, so that C/N0 = amplitude^2 * kRate for
// a signal of mean power amplitude^2.
dsp::CVec render(const Scene& scene) {
    Gauss n(scene.seed, std::sqrt(0.5));
    const auto count = std::size_t(scene.seconds * kRate);
    std::vector<std::complex<double>> x(count);
    for (auto& v : x) {
        v = {n(), n()};
    }
    for (const Echo& e : scene.echoes) {
        const dsp::DVec base = pk::baseband(kRate, e.callsign, e.run);
        double power = 0.0;
        for (double v : base) {
            power += v * v;
        }
        power /= double(base.size());
        const double amplitude = std::sqrt(std::pow(10.0, e.cn0DbHz / 10.0) / kRate / power);
        // Signed: an echo of an earlier run may start before the capture, and
        // only its tail lies in it. A negative double cast to size_t is
        // undefined (0 on ARM, huge on x86).
        const auto start = std::int64_t(std::floor(e.startS * kRate));
        double drift = 0.0;
        for (std::size_t i = 0; i < base.size(); ++i) {
            drift += e.phaseNoiseRad * n();
            const std::int64_t at = start + std::int64_t(i);
            if (at < 0) {
                continue;
            }
            if (at >= std::int64_t(count)) {
                break;
            }
            const double t = double(at) / kRate;
            x[std::size_t(at)] += amplitude * base[i] *
                                  std::polar(1.0, 2.0 * kPi * (scene.expectedHz + e.offsetHz) * t + drift);
        }
    }
    if (scene.carrier) {
        const double a = std::sqrt(std::pow(10.0, scene.carrier->second / 10.0) / kRate);
        for (std::size_t i = 0; i < count; ++i) {
            x[i] += std::polar(a, 2.0 * kPi * (scene.expectedHz + scene.carrier->first) * double(i) / kRate);
        }
    }
    if (scene.voice) {
        const double a = std::sqrt(std::pow(10.0, scene.voice->second / 10.0) / kRate / 2.0);
        for (std::size_t i = 0; i < count; ++i) {
            const double t = double(i) / kRate;
            const double f = scene.expectedHz + scene.voice->first;
            // Two tones that wander slowly, like a voice.
            x[i] += std::polar(a, 2.0 * kPi * (f + 300.0 * std::sin(2.0 * kPi * 0.7 * t)) * t) +
                    std::polar(a, 2.0 * kPi * (f + 900.0) * t);
        }
    }
    dsp::CVec out(count);
    for (std::size_t i = 0; i < count; ++i) {
        out[i] = dsp::cf(float(x[i].real()), float(x[i].imag()));
    }
    return out;
}

dsp::PskEchoOptions options(const Scene& scene, int run = 3) {
    dsp::PskEchoOptions o;
    o.expectedHz = scene.expectedHz;
    o.searchHz = 5'000.0;
    o.callsign = kCall;
    o.run = run;
    o.txStartS = 0.5;
    return o;
}

Snapshot flat(std::size_t bins, double level = 1.0) {
    return Snapshot{dsp::DVec(bins, level), 1.0};
}

// The fake device: time only moves in waitS; the echo lands errorHz off and
// arrives latencyS after keying.
class FakePort : public Port {
public:
    double t = 100.0;
    bool locked = true;
    double errorHz = 0.0;
    double latencyS = 0.8;
    double expectedHz = 0.0;
    double echoCn0DbHz = 28.0;
    std::string echoCallsign = kCall;
    double ownDensity = 0.05;  // own window, power per bin above the noise while keyed
    double beaconDensity = 5.0; // beacon, power per bin above the noise: -20 dB
    double busyPeak = 0.0;     // foreign signal while listening
    bool abortWhileKeyed = false;
    double abortAfterS = 1e9;
    bool throwInWait = false;
    std::vector<std::pair<double, bool>> keyed; // (time, on)
    std::vector<std::string> phases;
    double captureFrom = -1.0;
    bool capturing = false;
    int snapshotsDuringListen = 0;
    int run = 3;

    bool keyedNow() const { return !keyed.empty() && keyed.back().second; }

    bool beaconLocked() override { return locked; }
    double beaconDownlinkHz() override { return 10'489'750'000.0; }
    double binHz() override { return 50.0; }
    std::optional<Snapshot> snapshot(double downlinkHz, double widthHz, double) override {
        const auto bins = std::size_t(std::lround(widthHz / binHz()));
        Snapshot s = flat(bins);
        if (downlinkHz == beaconDownlinkHz()) {
            for (double& v : s.bins) {
                v += beaconDensity;
            }
            return s;
        }
        if (keyedNow()) {
            for (std::size_t i = bins / 2 - 15; i < bins / 2 + 15; ++i) {
                s.bins[i] += ownDensity;
            }
        } else if (!capturing && busyPeak > 0.0) {
            for (std::size_t i = 10; i < 20 && i < bins; ++i) {
                s.bins[i] += busyPeak;
            }
        }
        if (!capturing) {
            ++snapshotsDuringListen;
        }
        return s;
    }
    void transmit(bool on) override { keyed.emplace_back(t, on); }
    std::vector<std::string> traces;
    void trace(const std::string& line) override { traces.push_back(line); }
    void phase(const std::string& key) override { phases.push_back(key); }
    void startCapture() override {
        capturing = true;
        captureFrom = t;
    }
    Capture stopCapture() override {
        capturing = false;
        Scene scene;
        scene.seconds = t - captureFrom;
        scene.expectedHz = expectedHz;
        scene.seed = 11;
        for (const auto& [when, on] : keyed) {
            if (on && echoCn0DbHz > -50.0) {
                Echo e;
                e.startS = when - captureFrom + latencyS;
                e.offsetHz = errorHz;
                e.cn0DbHz = echoCn0DbHz;
                e.callsign = echoCallsign;
                e.run = run;
                scene.echoes.push_back(e);
            }
        }
        Capture c;
        c.rateHz = kRate;
        c.expectedHz = expectedHz;
        c.iq = render(scene);
        return c;
    }
    double nowS() override { return t; }
    void waitS(double seconds) override {
        if (throwInWait && keyedNow()) {
            throw std::runtime_error("Gerät weg");
        }
        t += seconds;
    }
    bool abortRequested() override { return abortWhileKeyed && keyedNow() && t - keyed.front().first >= abortAfterS; }
};

Request request(double currentOffsetHz = 0.0) {
    Request r;
    r.centreDownlinkHz = 10'489'700'000.0;
    r.currentOffsetHz = currentOffsetHz;
    r.callsign = kCall;
    r.run = 3;
    return r;
}

} // namespace

class TestTxcal : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // -- The measuring signal ------------------------------------------------

    void codeIsAnMSequence() {
        const auto& c = pk::code();
        for (int shift = 0; shift < pk::kCodeChips; ++shift) {
            int sum = 0;
            for (int i = 0; i < pk::kCodeChips; ++i) {
                sum += c[std::size_t(i)] * c[std::size_t((i + shift) % pk::kCodeChips)];
            }
            QCOMPARE(sum, shift == 0 ? pk::kCodeChips : -1);
        }
    }

    void payloadRoundTrip() {
        const auto bits = pk::payloadBits("dl1egl/p", 9);
        QCOMPARE(int(bits.size()), pk::kPayloadBits);
        const auto p = pk::parsePayload(bits);
        QVERIFY(p);
        QCOMPARE(p->callsign, std::string("DL1EGL/P"));
        QCOMPARE(p->run, 9);
        auto broken = bits;
        broken[7] ^= 1U;
        QVERIFY(!pk::parsePayload(broken));
        QCOMPARE(pk::normalizeCallsign("vp2v/dl1egl-xyz!"), std::string("VP2V/DL1EG"));
    }

    // The values the manuals give for other developers (appendix "QTOC").
    void specVectors() {
        std::string chips;
        for (int c : pk::code()) {
            chips += c > 0 ? '+' : '-';
        }
        QCOMPARE(chips, std::string("-----++--+-++-++++-+-+---+--+++"));
        const std::string nine = "123456789";
        QCOMPARE(int(dsp::beacontext::crc16CcittFalse(std::vector<std::uint8_t>(nine.begin(), nine.end()))), 0x29B1);
        std::string hex;
        const auto bits = pk::payloadBits("DL1EGL", 3);
        for (std::size_t i = 0; i < bits.size(); i += 4) {
            hex += "0123456789ABCDEF"[(bits[i] << 3) | (bits[i + 1] << 2) | (bits[i + 2] << 1) | bits[i + 3]];
        }
        QCOMPARE(hex, std::string("10C7051CC00000032C6C"));
        std::string sync;
        const auto signs = pk::periodSigns("DL1EGL", 3);
        for (int i = pk::kPreamblePeriods; i < pk::kPreamblePeriods + pk::kSyncPeriods; ++i) {
            sync += signs[std::size_t(i)] > 0 ? '+' : '-';
        }
        QCOMPARE(sync, std::string("-+-+---+--++-"));
        // The waveform, as in the manual and tools/qtoc_reference.py.
        const auto wave = pk::audio(8'000.0, "DL1EGL", 3);
        QCOMPARE(int(wave.size()), 35032);
        double energy = 0.0;
        for (float v : wave) {
            energy += double(v) * double(v);
        }
        QVERIFY2(std::abs(energy - 8505.0258) < 0.01, qPrintable(QString::number(energy, 'f', 4)));
        const double expected[] = {-0.778686, -0.327081, 0.617219, 0.787136, 0.0, -0.696550};
        for (int i = 0; i < 6; ++i) {
            QVERIFY2(std::abs(double(wave[std::size_t(4000 + i)]) - expected[i]) < 2e-6,
                     qPrintable(QString::number(wave[std::size_t(4000 + i)], 'f', 6)));
        }
    }

    // QTOC-Decode: reads any callsign, without knowing what was sent.
    void decodeReadsAnyCallsign() {
        Scene scene;
        scene.echoes.push_back({1.3, -812.0, 30.0});
        dsp::PskEchoOptions o = options(scene);
        o.callsign.clear();
        o.run = 0;
        o.decode = true;
        const auto r = dsp::findPskEcho(render(scene), kRate, o);
        QVERIFY2(r.found, r.reason.c_str());
        QCOMPARE(r.callsign, std::string(kCall));
        QCOMPARE(r.run, 3);
        QVERIFY2(std::abs(r.offsetHz + 812.0) < 0.5, qPrintable(QString::number(r.offsetHz)));
    }

    void frameLengthAndSigns() {
        const auto signs = pk::periodSigns(kCall, 3);
        QCOMPARE(int(signs.size()), pk::kFramePeriods);
        for (int i = 0; i < pk::kPreamblePeriods; ++i) {
            QCOMPARE(signs[std::size_t(i)], 1);
        }
        QVERIFY(std::abs(pk::frameS() - 4.379) < 1e-9);
        QVERIFY(pk::frameS() + kTxTailS <= kMaxTxS);
    }

    // The audio stays in 750-2250 Hz and never exceeds full scale.
    void audioStaysInTheChannel() {
        const dsp::FVec a = pk::audio(kRate, kCall, 1);
        QCOMPARE(a.size(), std::size_t(std::lround(pk::frameS() * kRate)));
        double peak = 0.0;
        dsp::DVec x(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) {
            peak = std::max(peak, double(std::abs(a[i])));
            x[i] = a[i];
        }
        QVERIFY(std::abs(peak - 1.0) < 1e-6);
        const dsp::CDVec spectrum = dsp::rfft(x);
        double inside = 0.0;
        double total = 0.0;
        for (std::size_t k = 0; k < spectrum.size(); ++k) {
            const double f = double(k) * kRate / double(x.size());
            const double p = std::norm(spectrum[k]);
            total += p;
            if (f >= 700.0 && f <= 2'300.0) {
                inside += p;
            }
        }
        QVERIFY2(inside / total > 0.999, qPrintable(QString::number(inside / total)));
    }

    // -- The search ------------------------------------------------------------

    void findsCleanEcho() {
        Scene scene;
        scene.echoes.push_back({1.3, 137.4, 30.0});
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY2(r.found, r.reason.c_str());
        QVERIFY2(std::abs(r.offsetHz - 137.4) < 0.3, qPrintable(QString::number(r.offsetHz)));
        QCOMPARE(r.callsign, std::string(kCall));
        QCOMPARE(r.run, 3);
        QVERIFY2(std::abs(r.delayS - 0.8) < 0.01, qPrintable(QString::number(r.delayS)));
        QVERIFY2(std::abs(r.cn0DbHz - 30.0) < 2.0, qPrintable(QString::number(r.cn0DbHz)));
        QVERIFY(r.spreadHz < 1.0);
        QCOMPARE(int(r.quarterHz.size()), 4);
    }

    // Quarters further apart than allowed: refused with the limit, so the panel
    // can say in the user's language that the transmitter wandered.
    void refusesWanderingTransmitter() {
        Scene scene;
        scene.echoes.push_back({1.3, 137.4, 30.0});
        auto o = options(scene);
        o.maxSpreadHz = 1e-6;
        const auto r = dsp::findPskEcho(render(scene), kRate, o);
        QVERIFY(!r.found);
        QCOMPARE(r.driftLimitHz, 1e-6);
        QVERIFY2(r.reason.find("Messwert verworfen, bitte QTOC wiederholen") != std::string::npos, r.reason.c_str());
    }

    // A loud echo is spread, not narrow: the excision of carriers leaves it alone.
    // Very loud as well: shifted by the chip rate (1000 Hz) the code still
    // correlates, the detector must not take that neighbour.
    void findsLoudEcho() {
        for (const auto& [hz, cn0] :
             std::vector<std::pair<double, double>>{{812.0, 62.0}, {700.0, 70.0}, {-300.0, 75.0}}) {
            Scene scene;
            scene.echoes.push_back({1.0, hz, cn0});
            const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
            QVERIFY2(r.found, r.reason.c_str());
            QVERIFY2(std::abs(r.offsetHz - hz) < 0.3,
                     qPrintable(QStringLiteral("%1 Hz, %2 dBHz: %3").arg(hz).arg(cn0).arg(r.offsetHz)));
        }
    }

    // Spread so far that it lies below the noise in the waterfall and is still found.
    void findsEchoBelowTheNoise() {
        for (double cn0 : {28.0, 24.0, 22.0}) {
            Scene scene;
            scene.seed = unsigned(cn0);
            scene.echoes.push_back({1.0, -2'345.6, cn0});
            const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
            QVERIFY2(r.found, qPrintable(QStringLiteral("%1 dBHz: %2").arg(cn0).arg(QString::fromStdString(r.reason))));
            QVERIFY2(std::abs(r.offsetHz + 2'345.6) < 1.0, qPrintable(QString::number(r.offsetHz)));
        }
    }

    // Too weak to read without errors, but recognised by comparing the payload
    // with what was sent; another callsign is not recognised at the same level.
    void weakEchoIsRecognisedByComparison() {
        int compared = 0;
        for (unsigned seed = 1; seed <= 8; ++seed) {
            Scene scene;
            scene.seed = 300 + seed;
            scene.echoes.push_back({1.0, 432.1, 19.0});
            const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
            if (r.found) {
                QVERIFY(r.payloadMatches >= 64);
                QCOMPARE(r.callsign, std::string(kCall));
                // At C/N0 19 dB some seeds sit on the detection threshold: with the lean
                // decimator stages (17 Dec 2026) seed 3 is found at 431.093 Hz and seed 2 not,
                // before it was the other way round; the offsets of the others agree to 0.02 Hz.
                QVERIFY2(std::abs(r.offsetHz - 432.1) < 1.1, qPrintable(QString::number(r.offsetHz)));
                compared += r.payloadByCrc ? 0 : 1;
            } else {
                QVERIFY(r.payloadMatches < 64);
            }
            auto other = options(scene);
            other.callsign = "DK0SB";
            const auto o = dsp::findPskEcho(render(scene), kRate, other);
            QVERIFY(!o.found);
        }
        QVERIFY(compared >= 2);
    }

    // Measuring aid, only with STYXMTR_TXCAL_SWEEP (value: the threshold in dB): how often the frame is
    // found, read by CRC or recognised by comparison at low C/N0.
    void weakEchoSweep() {
        if (qEnvironmentVariableIsEmpty("STYXMTR_TXCAL_SWEEP")) {
            QSKIP("measuring aid");
        }
        for (double cn0 : {22.0, 20.0, 19.0, 18.0, 17.0, 16.0, 15.0, 14.0}) {
            int found = 0, crc = 0, compared = 0, coarse = 0;
            double prom = 0.0;
            for (unsigned seed = 1; seed <= 12; ++seed) {
                Scene scene;
                scene.seed = seed * 7 + unsigned(cn0);
                scene.echoes.push_back({1.0, -1'234.5, cn0});
                auto o = options(scene);
                o.minProminenceDb = qEnvironmentVariable("STYXMTR_TXCAL_SWEEP").toDouble();
                const auto r = dsp::findPskEcho(render(scene), kRate, o);
                prom += r.prominenceDb;
                coarse += r.payloadMatches >= 0 ? 1 : 0;
                found += r.found ? 1 : 0;
                crc += r.found && r.payloadByCrc ? 1 : 0;
                compared += r.found && !r.payloadByCrc ? 1 : 0;
            }
            qInfo("%.0f dBHz: prominence %.1f dB, frame %d/12, found %d (crc %d, compared %d)", cn0, prom / 12.0,
                  coarse, found, crc, compared);
        }
        // False alarms: noise alone, and a strong frame of another callsign.
        int falseNoise = 0, falseOther = 0, framesNoise = 0;
        for (unsigned seed = 1; seed <= 40; ++seed) {
            Scene scene;
            scene.seed = 1000 + seed;
            auto o = options(scene);
            o.minProminenceDb = qEnvironmentVariable("STYXMTR_TXCAL_SWEEP").toDouble();
            const auto r = dsp::findPskEcho(render(scene), kRate, o);
            falseNoise += r.found ? 1 : 0;
            framesNoise += r.payloadMatches >= 0 ? 1 : 0;
            Scene other = scene;
            other.echoes.push_back({1.0, 777.0, 20.0});
            auto oo = options(other);
            oo.minProminenceDb = o.minProminenceDb;
            oo.callsign = "DK0SB";
            falseOther += dsp::findPskEcho(render(other), kRate, oo).found ? 1 : 0;
        }
        qInfo("noise: frames %d/40, found %d/40; other callsign at 20 dBHz found %d/40", framesNoise, falseNoise,
              falseOther);
    }

    // A carrier whose phase wanders: about 0.3 rad within one bit, so that the
    // 1.5 s of the preamble are no longer coherent. C/N0 must still come out
    // right, and the frame must be found and read.
    void wanderingPhaseIsAnEcho() {
        for (double wander : {0.15, 0.3}) {
            Scene scene;
            scene.seed = 77;
            Echo e{1.0, -876.5, 35.0};
            e.phaseNoiseRad = wander / std::sqrt(kRate * pk::kPeriodS);
            scene.echoes.push_back(e);
            const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
            QVERIFY2(r.found,
                     qPrintable(QStringLiteral("%1 rad: %2").arg(wander).arg(QString::fromStdString(r.reason))));
            QVERIFY2(std::abs(r.cn0DbHz - 35.0) < 3.0, qPrintable(QString::number(r.cn0DbHz)));
            QVERIFY2(std::abs(r.offsetHz + 876.5) < 3.0, qPrintable(QString::number(r.offsetHz)));
        }
    }

    // Measuring aid, only with STYXMTR_TXCAL_FILE: runs the detector on a
    // capture that a failed run left in StyXmtr/qtoc (.cf32 with its .txt).
    void capturedFile() {
        const QString path = qEnvironmentVariable("STYXMTR_TXCAL_FILE");
        if (path.isEmpty()) {
            QSKIP("measuring aid");
        }
        QFile data(path);
        QVERIFY(data.open(QIODevice::ReadOnly));
        const QByteArray bytes = data.readAll();
        dsp::CVec iq(std::size_t(bytes.size()) / 8);
        const auto* f = reinterpret_cast<const float*>(bytes.constData());
        for (std::size_t i = 0; i < iq.size(); ++i) {
            iq[i] = {f[2 * i], f[2 * i + 1]};
        }
        QFile meta(QString(path).replace(QStringLiteral(".cf32"), QStringLiteral(".txt")));
        QVERIFY(meta.open(QIODevice::ReadOnly | QIODevice::Text));
        QMap<QString, QString> m;
        for (const QString& line : QString::fromUtf8(meta.readAll()).split(QLatin1Char('\n'))) {
            m.insert(line.section(QLatin1Char(' '), 0, 0), line.section(QLatin1Char(' '), 1));
        }
        dsp::PskEchoOptions o;
        o.expectedHz = m.value(QStringLiteral("expected_hz")).toDouble();
        o.searchHz = 5'000.0;
        o.callsign = m.value(QStringLiteral("callsign")).toStdString();
        o.run = m.value(QStringLiteral("run")).toInt();
        o.txStartS = m.value(QStringLiteral("tx_start_s")).toDouble();
        const double rate = m.value(QStringLiteral("rate_hz")).toDouble();
        if (!qEnvironmentVariableIsEmpty("STYXMTR_TXCAL_REF")) {
            const dsp::DVec base = pk::baseband(rate, o.callsign, o.run);
            QFile out(qEnvironmentVariable("STYXMTR_TXCAL_REF"));
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(reinterpret_cast<const char*>(base.data()), qint64(base.size() * sizeof(double)));
        }
        const auto r = dsp::findPskEcho(iq, rate, o);
        qInfo("found %d: %s", int(r.found), r.reason.c_str());
        qInfo("offset %.1f Hz, prominence %.1f dB, C/N0 %.1f dBHz, delay %.3f s, matches %d, call '%s' run %d",
              r.offsetHz, r.prominenceDb, r.cn0DbHz, r.delayS, r.payloadMatches, r.callsign.c_str(), r.run);
    }

    // The capture rate at 0.768 MS/s is 51.2 kHz, which no chain of whole
    // dividers turns into the 4 kHz of the detector. Found and read anyway,
    // with the delay right.
    void captureRateWithoutWholeDivider() {
        for (double rate : {51'199.9, 44'100.0}) {
            Scene scene;
            scene.echoes.push_back({1.3, 321.0, 30.0});
            const dsp::CVec at48 = render(scene);
            // Resample the 48 kHz scene to the other rate (linear interpolation
            // is enough at 30 dBHz and the narrow signal).
            const auto count = std::size_t(double(at48.size()) * rate / kRate);
            dsp::CVec iq(count);
            for (std::size_t i = 0; i < count; ++i) {
                const double t = double(i) * kRate / rate;
                const auto k = std::size_t(t);
                const double f = t - double(k);
                const auto a = at48[std::min(k, at48.size() - 1)];
                const auto b = at48[std::min(k + 1, at48.size() - 1)];
                iq[i] = a * float(1.0 - f) + b * float(f);
            }
            const auto r = dsp::findPskEcho(iq, rate, options(scene));
            QVERIFY2(r.found, qPrintable(QStringLiteral("%1 Hz: %2").arg(rate).arg(QString::fromStdString(r.reason))));
            QVERIFY2(std::abs(r.offsetHz - 321.0) < 1.0, qPrintable(QString::number(r.offsetHz)));
            QVERIFY2(r.payloadByCrc, "read by CRC");
            QVERIFY2(std::abs(r.delayS - 0.8) < 0.01, qPrintable(QString::number(r.delayS)));
            QVERIFY2(std::abs(r.cn0DbHz - 30.0) < 2.0, qPrintable(QString::number(r.cn0DbHz)));
        }
    }

    // As captured at the station: the last quarter second of the echo 10 dB
    // louder (the receiver recovers once transmitting stops) and the rotation
    // between periods wandering. The frame is still found where it begins.
    void louderTailAndWanderingRotation() {
        for (unsigned seed : {5U, 6U, 7U}) {
            Scene scene;
            scene.seed = seed;
            Echo e{1.0, 456.7, 29.0};
            e.phaseNoiseRad = 0.5 / std::sqrt(kRate * pk::kPeriodS);
            scene.echoes.push_back(e);
            dsp::CVec iq = render(scene);
            const double end = 1.0 + pk::frameS();
            for (auto i = std::size_t((end - 0.28) * kRate); i < std::size_t(end * kRate) && i < iq.size(); ++i) {
                iq[i] *= 3.16f;
            }
            const auto r = dsp::findPskEcho(iq, kRate, options(scene));
            QVERIFY2(r.found,
                     qPrintable(QStringLiteral("seed %1: %2").arg(seed).arg(QString::fromStdString(r.reason))));
            QVERIFY2(std::abs(r.delayS - 0.5) < 0.01, qPrintable(QString::number(r.delayS)));
            QCOMPARE(r.payloadMatches, 80);
        }
    }

    void searchesTheWholeWindow() {
        for (double off : {-4'950.0, -1'000.0, 0.0, 999.9, 3'210.0, 4'950.0}) {
            Scene scene;
            scene.echoes.push_back({1.0, off, 28.0});
            const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
            QVERIFY2(r.found, qPrintable(QStringLiteral("%1 Hz: %2").arg(off).arg(QString::fromStdString(r.reason))));
            QVERIFY2(std::abs(r.offsetHz - off) < 1.0, qPrintable(QString::number(r.offsetHz)));
        }
    }

    void noiseIsNotAnEcho() {
        Scene scene;
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY(!r.found);
        QVERIFY(!r.reason.empty());
    }

    // A steady carrier and a voice next to the echo do not move it.
    void foreignSignalsDoNotDisturb() {
        Scene scene;
        scene.echoes.push_back({1.0, 420.0, 26.0});
        scene.carrier = {{600.0, 45.0}};
        scene.voice = {{-1'800.0, 40.0}};
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY2(r.found, r.reason.c_str());
        QVERIFY2(std::abs(r.offsetHz - 420.0) < 1.0, qPrintable(QString::number(r.offsetHz)));
        // Without our echo the foreign signals are not taken for one.
        Scene foreign = scene;
        foreign.echoes.clear();
        QVERIFY(!dsp::findPskEcho(render(foreign), kRate, options(foreign)).found);
    }

    // Someone else's calibration signal is recognised as such.
    void otherCallsignIsRejected() {
        Scene scene;
        Echo e{1.0, 50.0, 30.0};
        e.callsign = "DK0XYZ";
        scene.echoes.push_back(e);
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY(!r.found);
        QCOMPARE(r.callsign, std::string("DK0XYZ"));
        QVERIFY2(r.reason.find("DK0XYZ") != std::string::npos, r.reason.c_str());
    }

    void otherRunIsRejected() {
        Scene scene;
        scene.echoes.push_back({1.0, 50.0, 30.0});
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene, 4));
        QVERIFY(!r.found);
        QVERIFY2(r.reason.find("Laufs") != std::string::npos, r.reason.c_str());
    }

    void echoTooEarlyIsRejected() {
        Scene scene;
        scene.echoes.push_back({0.52, 50.0, 30.0});
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY(!r.found);
        QVERIFY2(r.reason.find("Echo nach") != std::string::npos, r.reason.c_str());
    }

    void truncatedEchoIsNotFound() {
        Scene scene;
        scene.seconds = 5.0;
        scene.echoes.push_back({2.0, 50.0, 30.0});
        QVERIFY(!dsp::findPskEcho(render(scene), kRate, options(scene)).found);
    }

    // Phase noise of the LNB: a few hertz at most.
    void phaseNoiseStaysWithinAHertz() {
        Scene scene;
        Echo e{1.0, -88.0, 30.0};
        e.phaseNoiseRad = 0.0015;
        scene.echoes.push_back(e);
        const auto r = dsp::findPskEcho(render(scene), kRate, options(scene));
        QVERIFY2(r.found, r.reason.c_str());
        QVERIFY2(std::abs(r.offsetHz + 88.0) < 1.0, qPrintable(QString::number(r.offsetHz)));
    }

    // -- Safety ----------------------------------------------------------------

    void frequencyRules() {
        QVERIFY(!checkFrequency(10'489'700'000.0, 5'000.0));
        QVERIFY(checkFrequency(10'489'750'000.0, 5'000.0)); // on the middle beacon
        QVERIFY(checkFrequency(10'489'737'000.0, 5'000.0)); // window reaches into the beacon guard
        QVERIFY(checkFrequency(10'489'858'000.0, 200.0));   // news broadcast and emergency traffic
        // The range for digital modes, uplink 2400.080 to 2400.150 MHz.
        QVERIFY(!checkFrequency(10'489'615'000.0, 5'000.0));
        QVERIFY(checkFrequency(10'489'583'000.0, 5'000.0)); // window reaches below 10489.580
        QVERIFY(checkFrequency(10'489'648'000.0, 5'000.0)); // window reaches into the gap at 10489.650
        QVERIFY(checkFrequency(10'489'575'000.0, 200.0));   // narrowband digital, below the range
        const auto [low, high] = signalWindow(10'489'700'000.0, 5'000.0);
        QCOMPARE(high - low, 2.0 * (5'000.0 + kSignalReachHz));
    }

    void effectiveOnlyTightens() {
        Settings s;
        s.maxTxS = 30.0;
        s.listenS = 0.5;
        s.uncertaintyHz = 10.0;
        std::vector<std::string> notes;
        const Settings e = effective(s, &notes);
        QCOMPARE(e.maxTxS, kMaxTxS);
        QCOMPARE(e.listenS, kListenS);
        QCOMPARE(e.uncertaintyHz, kMinUncertaintyHz);
        QCOMPARE(int(notes.size()), 3);
    }

    void duration() {
        QVERIFY(!checkDuration(5.4, 10.0));
        QVERIFY(checkDuration(10.5, 10.0));
    }

    void listening() {
        const std::vector<Snapshot> quiet = {flat(40), flat(40)};
        const auto q = subbandExcessDb(quiet, 50.0);
        QVERIFY(q && std::abs(*q) < 1e-9);
        QVERIFY(!listenVerdict({q}, 2.0));
        std::vector<Snapshot> busy = quiet;
        for (Snapshot& s : busy) {
            for (std::size_t i = 10; i < 20; ++i) {
                s.bins[i] = 3.0;
            }
        }
        const auto b = subbandExcessDb(busy, 50.0);
        QVERIFY(b && *b > 4.0);
        QVERIFY(listenVerdict({b}, 2.0));
        QVERIFY(listenVerdict({std::nullopt}, 2.0)); // hearing nothing is not listening
        QVERIFY(!subbandExcessDb({}, 50.0));
    }

    void watchStopsForEveryReason() {
        Settings s;
        bool abort = false;
        bool locked = true;
        TxWatch w(s, [&] { return locked; }, [&] { return abort; }, 0.0);
        QVERIFY(!w.check(0.5));
        QVERIFY(!w.check(9.5));
        locked = false;
        QVERIFY(w.check(1.4));
        locked = true;
        abort = true;
        QVERIFY(w.check(1.5));
        abort = false;
        QVERIFY(w.check(10.5)); // transmit time
    }

    // -- The run ---------------------------------------------------------------

    void calibrationSuggestsOffset() {
        FakePort port;
        port.errorHz = 437.0;
        const Outcome out = runCalibration(port, request(-100.0));
        QVERIFY2(out.ok, out.reason.c_str());
        QVERIFY(out.transmitted);
        QVERIFY(!port.keyedNow());
        QVERIFY2(std::abs(out.echo.offsetHz - 437.0) < 0.5, qPrintable(QString::number(out.echo.offsetHz)));
        QVERIFY(std::abs(out.suggestedOffsetHz - (-537.0)) < 0.5);
        QVERIFY(std::abs(out.txSeconds - (pk::frameS() + kTxTailS)) < 0.11);
        QVERIFY(port.snapshotsDuringListen >= 8); // 2 s listening
        QVERIFY2(std::abs(out.echo.delayS - 0.8) < 0.05, qPrintable(QString::number(out.echo.delayS)));
        const std::vector<std::string> expected = {"beacon", "listen", "transmit", "echo", "evaluate"};
        QCOMPARE(port.phases, expected);
    }

    // XIT moves the frame, the search stays on the VFO: the echo lies XIT plus
    // the error away, and the suggestion is the same as without XIT, because
    // XIT goes into the offset (and is set to 0 on apply).
    void xitGoesIntoTheOffset() {
        FakePort port;
        port.errorHz = 437.0 + 300.0;
        Request r = request(-100.0);
        r.xitHz = 300.0;
        const Outcome out = runCalibration(port, r);
        QVERIFY2(out.ok, out.reason.c_str());
        QVERIFY2(std::abs(out.echo.offsetHz - 737.0) < 0.5, qPrintable(QString::number(out.echo.offsetHz)));
        QVERIFY2(std::abs(out.suggestedOffsetHz - (-537.0)) < 0.5, qPrintable(QString::number(out.suggestedOffsetHz)));
    }

    // Where the frame goes out with XIT must be permitted as well.
    void xitIntoForbiddenRangeIsRefused() {
        FakePort port;
        Request r = request();
        r.xitHz = 50'000.0; // the frame would land on the beacon
        const Outcome out = runCalibration(port, r);
        QVERIFY(!out.ok);
        QVERIFY(!out.transmitted);
        QCOMPARE(port.snapshotsDuringListen, 0);
    }

    void withoutCallsignNothingIsSent() {
        FakePort port;
        Request r = request();
        r.callsign = " !";
        const Outcome out = runCalibration(port, r);
        QVERIFY(!out.ok);
        QVERIFY(!out.transmitted);
        QVERIFY(out.reason.find("Rufzeichen") != std::string::npos);
    }

    void busyFrequencyIsNotUsed() {
        FakePort port;
        port.busyPeak = 2.0;
        const Outcome out = runCalibration(port, request());
        QVERIFY(!out.ok);
        QVERIFY(!out.transmitted);
        QVERIFY(out.reason.find("belegt") != std::string::npos);
    }

    void noBeaconNoTransmission() {
        FakePort port;
        port.locked = false;
        const Outcome out = runCalibration(port, request());
        QVERIFY(!out.ok);
        QVERIFY(!out.transmitted);
        QVERIFY(out.reason.find("Bake") != std::string::npos);
    }

    void forbiddenFrequencyIsRefusedFirst() {
        FakePort port;
        Request r = request();
        r.centreDownlinkHz = 10'489'750'000.0;
        const Outcome out = runCalibration(port, r);
        QVERIFY(!out.ok);
        QVERIFY(!out.transmitted);
        QCOMPARE(port.snapshotsDuringListen, 0);
    }

    // Two runs straight after another: no pause in between.
    void secondRunStartsAtOnce() {
        FakePort port;
        port.errorHz = 3.0;
        QVERIFY(runCalibration(port, request()).ok);
        port.phases.clear();
        const Outcome out = runCalibration(port, request());
        QVERIFY2(out.ok, out.reason.c_str());
        QCOMPARE(port.phases.front(), std::string("beacon"));
    }

    // The level of the own echo is not watched: even 10 dB above the beacon
    // the frame goes out whole and is evaluated.
    void loudEchoIsNotSwitchedOff() {
        FakePort port;
        port.ownDensity = 50.0; // +10 dB to the beacon
        const Outcome out = runCalibration(port, request());
        QVERIFY2(out.ok, out.reason.c_str());
        QVERIFY(!port.keyedNow());
        QVERIFY(std::abs(out.txSeconds - (pk::frameS() + kTxTailS)) < 0.11);
        QVERIFY(!port.traces.empty());
        QVERIFY(port.traces.front().find("TX-Abgleich hört: Spitze") != std::string::npos);
    }

    void abortSwitchesOff() {
        FakePort port;
        port.abortWhileKeyed = true;
        port.abortAfterS = 0.3;
        const Outcome out = runCalibration(port, request());
        QVERIFY(!out.ok);
        QVERIFY(!port.keyedNow());
        QVERIFY(out.reason.find("abgebrochen") != std::string::npos);
    }

    void deviceErrorSwitchesOff() {
        FakePort port;
        port.throwInWait = true;
        const Outcome out = runCalibration(port, request());
        QVERIFY(!out.ok);
        QVERIFY(out.transmitted);
        QVERIFY(!port.keyedNow());
        QVERIFY(!port.capturing);
        QVERIFY(out.reason.find("Gerät weg") != std::string::npos);
    }

    void noEchoNoSuggestion() {
        FakePort port;
        port.echoCn0DbHz = -99.0;
        const Outcome out = runCalibration(port, request());
        QVERIFY(!out.ok);
        QVERIFY(out.transmitted);
        QVERIFY2(out.reason.find("Kein Echo") != std::string::npos || out.reason.find("Rahmen") != std::string::npos,
                 out.reason.c_str());
        // The capture stays with the outcome, so it can be written out.
        QVERIFY(!out.capture.iq.empty());
        QVERIFY(out.capture.rateHz > 0.0);
    }
};

QTEST_GUILESS_MAIN(TestTxcal)
#include "tst_txcal.moc"
