// The real rig on the synthetic transponder - chain, waterfall,
// audio and settings, without a device.
//
// The reference values here are properties, not Python bytes: the tone sits at
// the frequency given by the carrier; the carrier sits in the waterfall in the
// column given by its frequency. tst_dsp checks the bytes themselves.
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <functional>
#include <map>
#include <chrono>
#include <mutex>
#include <complex>
#include <cmath>
#include <numbers>
#include <random>
#include <thread>

#include "dsp/pskcal.h"
#include "core/config.h"
#include "core/qo100.h"
#include "base/log.h"
#include "device/iio_backend.h"
#include "device/synth_backend.h"
#include "device/relay_switch.h"
#include "device/usb_relay.h"
#include "iq/measure.h"
#include "iq/recording.h"
#include "iq/wav_iq.h"
#include "dsp/detail.h"
#include "dsp/rade.h"
#include "dsp/rx_chain.h"
#include "dsp/txchain.h"
#include "rig/fake_rig.h"
#include "rig/iq_stream.h"
#include "rig/pluto_rig.h"
#include "wire/json.h"

using namespace styxmtr;
using wire::Value;

namespace {

const double kDial = qo100::beaconMiddle().downlinkHz + 50'000.0; // like open()
constexpr double kToneHz = 1000.0;

Value call(rig::Rig& r, const std::string& name, std::vector<Value> args = {}) {
    const Value list = Value::list(std::move(args));
    const Value kw = Value::map();
    try {
        return r.call(name, rig::Args(list, kw));
    } catch (const rig::RigException& error) {
        if (name == "open") {
            qWarning("%s: %s %s", name.c_str(), error.type().c_str(), error.what());
        }
        throw;
    } catch (const std::exception& error) {
        // Otherwise QtTest only reports "unhandled exception" without text.
        qWarning("%s: %s", name.c_str(), error.what());
        throw;
    }
}

std::vector<double> samplesOf(const std::string& pcm) {
    std::vector<double> out(pcm.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto lo = static_cast<unsigned char>(pcm[2 * i]);
        const auto hi = static_cast<unsigned char>(pcm[2 * i + 1]);
        out[i] = static_cast<std::int16_t>(static_cast<std::uint16_t>(lo | (hi << 8U))) / 32768.0;
    }
    return out;
}

// The strongest frequency between 200 and 3000 Hz, in 10 Hz steps.
double strongestHz(const std::vector<double>& x, double rate) {
    double best = 0.0;
    double bestPower = -1.0;
    for (double f = 200.0; f <= 3000.0; f += 10.0) {
        double re = 0.0;
        double im = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double phase = 2.0 * std::numbers::pi * f * double(i) / rate;
            re += x[i] * std::cos(phase);
            im -= x[i] * std::sin(phase);
        }
        const double power = re * re + im * im;
        if (power > bestPower) {
            bestPower = power;
            best = f;
        }
    }
    return best;
}

double rms(const std::vector<double>& x) {
    double sum = 0.0;
    for (double v : x) {
        sum += v * v;
    }
    return x.empty() ? 0.0 : std::sqrt(sum / double(x.size()));
}

// Speech for RADE: STYX_SPEECH (WAV, 16 kHz mono, 16 bit), otherwise 8 s of
// artificial vowels with changing pitch and pauses.
std::vector<std::int16_t> speechSample() {
    const QString path = qEnvironmentVariable("STYX_SPEECH");
    if (!path.isEmpty()) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray data = file.readAll();
            const qsizetype at = data.indexOf("data");
            if (at >= 0) {
                std::vector<std::int16_t> out;
                for (qsizetype i = at + 8; i + 1 < data.size(); i += 2) {
                    out.push_back(std::int16_t(quint16(quint8(data[i])) | quint16(quint8(data[i + 1])) << 8));
                }
                return out;
            }
        }
    }
    std::vector<std::int16_t> out(8 * 16'000);
    double phase = 0.0;
    for (std::size_t n = 0; n < out.size(); ++n) {
        const double t = double(n) / 16'000.0;
        const double syllable = std::fmod(t, 0.5);
        const double envelope = syllable < 0.35 ? std::sin(std::numbers::pi * syllable / 0.35) : 0.0;
        const double pitch = 110.0 + 30.0 * std::sin(2.0 * std::numbers::pi * 0.7 * t);
        phase += 2.0 * std::numbers::pi * pitch / 16'000.0;
        const double f1 = 500.0 + 300.0 * std::sin(2.0 * std::numbers::pi * 1.3 * t);
        const double f2 = 1500.0 + 600.0 * std::sin(2.0 * std::numbers::pi * 0.9 * t);
        double v = 0.0;
        for (int h = 1; h * pitch < 3800.0; ++h) {
            const double hz = h * pitch;
            const double weight = std::exp(-std::pow((hz - f1) / 150.0, 2)) +
                                  0.6 * std::exp(-std::pow((hz - f2) / 200.0, 2)) + 0.05;
            v += weight * std::sin(double(h) * phase);
        }
        out[n] = std::int16_t(std::clamp(4000.0 * envelope * v, -32000.0, 32000.0));
    }
    return out;
}

// How well speech arrived - the same measure as radecheck.py in PlutoTRX (cross-check
// result 0.985): 16 kHz, window 512 (Hann), hop 10 ms, energy in 24
// geometric bands up to 8 kHz in dB; offset via the level envelope (limited to 50 dB
// below the peak), correlation over the frames above the
// 40th percentile of the reference. Both sequences at 16 kHz.
double alignedCorrelation(const std::vector<double>& a, const std::vector<double>& b) {
    constexpr int kFrame = 512;
    constexpr int kHop = 160;
    std::vector<int> edges;
    for (int i = 0; i <= 24; ++i) {
        const int edge = int(std::lround(3.0 * std::pow(256.0 / 3.0, double(i) / 24.0)));
        if (edges.empty() || edges.back() != edge) {
            edges.push_back(edge);
        }
    }
    std::vector<double> window(kFrame);
    for (int n = 0; n < kFrame; ++n) {
        window[std::size_t(n)] = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * n / (kFrame - 1));
    }
    std::vector<std::complex<double>> twiddle(kFrame);
    for (int k = 0; k < kFrame; ++k) {
        twiddle[std::size_t(k)] = std::polar(1.0, -2.0 * std::numbers::pi * k / kFrame);
    }
    const auto energies = [&](const std::vector<double>& x) {
        const std::size_t count = x.size() < std::size_t(kFrame) ? 1 : 1 + (x.size() - kFrame) / kHop;
        std::vector<std::vector<double>> out(count, std::vector<double>(edges.size() - 1));
        std::vector<double> frame(kFrame);
        std::vector<double> power(kFrame / 2 + 1);
        for (std::size_t f = 0; f < count; ++f) {
            for (int n = 0; n < kFrame; ++n) {
                const std::size_t at = f * kHop + std::size_t(n);
                frame[std::size_t(n)] = (at < x.size() ? x[at] : 0.0) * window[std::size_t(n)];
            }
            for (int k = 0; k <= kFrame / 2; ++k) {
                std::complex<double> acc(0.0, 0.0);
                for (int n = 0; n < kFrame; ++n) {
                    acc += frame[std::size_t(n)] * twiddle[std::size_t((k * n) % kFrame)];
                }
                power[std::size_t(k)] = std::norm(acc);
            }
            for (std::size_t band = 0; band + 1 < edges.size(); ++band) {
                double sum = 0.0;
                for (int k = edges[band]; k < edges[band + 1]; ++k) {
                    sum += power[std::size_t(k)];
                }
                out[f][band] = 10.0 * std::log10(sum + 1e-12);
            }
        }
        return out;
    };
    const auto level = [](const std::vector<std::vector<double>>& e) {
        std::vector<double> out(e.size());
        for (std::size_t f = 0; f < e.size(); ++f) {
            double sum = 0.0;
            for (double v : e[f]) {
                sum += std::pow(10.0, v / 10.0);
            }
            out[f] = 10.0 * std::log10(sum + 1e-12);
        }
        return out;
    };
    const auto floored = [](std::vector<double> l) {
        const double top = *std::max_element(l.begin(), l.end());
        for (double& v : l) {
            v = std::max(v, top - 50.0);
        }
        return l;
    };
    const auto ea = energies(a);
    const auto eb = energies(b);
    const std::vector<double> la = level(ea);
    const std::vector<double> fa = floored(la);
    const std::vector<double> fb = floored(level(eb));
    long lag = 0;
    double best = -2.0;
    for (long l = 0; l + long(fa.size()) / 2 < long(fb.size()); ++l) {
        double xy = 0.0, xx = 0.0, yy = 0.0, mx = 0.0, my = 0.0;
        const std::size_t n = std::min(fa.size(), fb.size() - std::size_t(l));
        for (std::size_t i = 0; i < n; ++i) {
            mx += fa[i];
            my += fb[i + std::size_t(l)];
        }
        mx /= double(n);
        my /= double(n);
        for (std::size_t i = 0; i < n; ++i) {
            const double x = fa[i] - mx;
            const double y = fb[i + std::size_t(l)] - my;
            xy += x * y;
            xx += x * x;
            yy += y * y;
        }
        const double c = xx > 0.0 && yy > 0.0 ? xy / std::sqrt(xx * yy) : -2.0;
        if (c > best) {
            best = c;
            lag = l;
        }
    }
    std::vector<double> sorted = la;
    std::sort(sorted.begin(), sorted.end());
    const double p40 = sorted[std::size_t(0.4 * double(sorted.size() - 1))];
    std::vector<double> xs;
    std::vector<double> ys;
    for (std::size_t f = 0; f < ea.size(); ++f) {
        const std::size_t g = f + std::size_t(lag);
        if (la[f] <= p40 || g >= eb.size()) {
            continue;
        }
        xs.insert(xs.end(), ea[f].begin(), ea[f].end());
        ys.insert(ys.end(), eb[g].begin(), eb[g].end());
    }
    double mx = 0.0, my = 0.0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        mx += xs[i];
        my += ys[i];
    }
    mx /= double(std::max<std::size_t>(xs.size(), 1));
    my /= double(std::max<std::size_t>(ys.size(), 1));
    double xy = 0.0, xx = 0.0, yy = 0.0;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        xy += (xs[i] - mx) * (ys[i] - my);
        xx += (xs[i] - mx) * (xs[i] - mx);
        yy += (ys[i] - my) * (ys[i] - my);
    }
    return xx > 0.0 && yy > 0.0 ? xy / std::sqrt(xx * yy) : 0.0;
}

// The audio of the chain (48 kHz, already limited below 7 kHz) to 16 kHz.
std::vector<double> to16k(const std::vector<double>& x48) {
    std::vector<double> out;
    out.reserve(x48.size() / 3 + 1);
    for (std::size_t i = 0; i < x48.size(); i += 3) {
        out.push_back(x48[i]);
    }
    return out;
}
struct Fixture {
    std::atomic<int> sweeps{0};
    std::mutex mutex;
    Value lastSweep;
    std::shared_ptr<rig::PlutoRig> rig;
    // Additional signals, to be set before open() (e.g. on 2 m).
    std::vector<device::SynthSignal> extra;
    // A Pluto with RX2 (firmware 2r2t), to be set before open(); backend points
    // to the fake while the rig is open.
    bool rx2 = false;
    bool tx2 = false;
    device::SynthBackend* backend = nullptr;
    // A USB relay, to be set before open().
    rig::RelayFactory relays;

    // What the TX thread sends: blocks with content, the last values of them.
    std::mutex txMutex;
    std::int64_t txBlocks = 0;
    std::int64_t txLoud = 0;
    std::vector<std::complex<float>> txLast;
    // On request the whole transmission, block by block (RADE end of over).
    bool recordTx = false;
    std::vector<std::complex<float>> txAll;

    explicit Fixture(double toneSnrDb = 45.0, double lnbErrorHz = 0.0, bool allowTx = false, double rateHz = 0.0,
                     const std::vector<std::pair<std::string, double>>& numbers = {},
                     const std::vector<std::pair<std::string, std::string>>& strings = {}) {
        Value config = Value::map();
        config.set("uri", Value::string("synth:"));
        // The antenna tests need the 2R2T mode; {"mode_2r2t", 0} switches it off.
        config.set("mode_2r2t", Value::boolean(true));
        for (const auto& [key, value] : numbers) {
            config.set(key, Value::number(value));
        }
        for (const auto& [key, value] : strings) {
            config.set(key, Value::string(value));
        }
        if (rateHz > 0.0) {
            config.set("rx_sample_rate_hz", Value::number(rateHz));
            config.set("tx_sample_rate_hz", Value::number(rateHz));
        }
        rig = std::make_shared<rig::PlutoRig>(
            core::Config::fromDict(config), allowTx,
            [this](Value sweep) {
                std::lock_guard lock(mutex);
                lastSweep = std::move(sweep);
                ++sweeps;
            },
            [this, toneSnrDb, lnbErrorHz](const core::Config&) -> std::unique_ptr<device::Backend> {
                auto signals = device::beaconSignals();
                device::SynthSignal tone;
                tone.downlinkHz = kDial + kToneHz;
                tone.snrDb = toneSnrDb;
                signals.push_back(tone);
                signals.insert(signals.end(), extra.begin(), extra.end());
                auto backend = std::make_unique<device::SynthBackend>(signals, 0.01, true,
                                                                      qo100::kLnbLoNominal + lnbErrorHz);
                if (rx2) {
                    backend->enableRx2();
                }
                if (tx2) {
                    backend->enableTx2();
                }
                this->backend = backend.get();
                backend->txTap = [this](const device::Samples& block) {
                    float peak = 0.0f;
                    for (const auto& v : block) {
                        peak = std::max(peak, std::abs(v));
                    }
                    std::lock_guard lock(txMutex);
                    ++txBlocks;
                    if (recordTx) {
                        txAll.insert(txAll.end(), block.begin(), block.end());
                    }
                    if (peak > 1e-6f) {
                        ++txLoud;
                        txLast.assign(block.begin(), block.end());
                    }
                };
                return backend;
            },
            [this](const core::Config& c) { return relays ? relays(c) : device::relaySwitchFor(c); });
    }
    ~Fixture() { rig->close(); }

    Value sweep() {
        std::lock_guard lock(mutex);
        return lastSweep;
    }
};

// The last TX block that carries the fed tone all through. Under load the thread
// feeding the audio may lag a moment: the last block is then the residue of
// silence (power about 1e-12, peak just above the fixture's 1e-6), and the first
// one after it holds the tone only in part. So a block counts only when an
// earlier block already had the tone.
std::vector<std::complex<float>> lastToneBlock(Fixture& f) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    std::optional<std::int64_t> loudSince; // block counter when the tone was there
    while (true) {
        std::vector<std::complex<float>> block;
        std::int64_t count = 0;
        {
            std::lock_guard lock(f.txMutex);
            block = f.txLast;
            count = f.txBlocks;
        }
        double power = 0.0;
        for (const auto& v : block) {
            power += std::norm(std::complex<double>(v));
        }
        const bool tone = !block.empty() && power / double(block.size()) > 1e-6;
        if (!tone) {
            loudSince.reset();
        } else if (!loudSince) {
            loudSince = count;
        } else if (count > *loudSince) {
            return block;
        }
        if (std::chrono::steady_clock::now() > until) {
            return block;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}

// Plays back an I/Q recording (start_iq_recording: int16 I/Q, .json next to it) at
// the device's pace instead of computing (RADE test on QO-100). The
// pace comes from the SynthBackend, the values from the file.
class ReplayBackend : public device::SynthBackend {
public:
    ReplayBackend(const QString& path, double fullScale)
        : SynthBackend({}, 0.0, true), file_(path), scale_(float(fullScale)) {
        if (!file_.open(QIODevice::ReadOnly)) {
            throw device::DeviceError("Aufnahme fehlt: " + path.toStdString());
        }
    }
    device::Samples readRx() override {
        device::Samples block = SynthBackend::readRx(); // pace and counter
        const QByteArray raw = file_.read(qint64(block.size()) * 4);
        const auto* v = reinterpret_cast<const std::int16_t*>(raw.constData());
        const std::size_t have = std::size_t(raw.size()) / 4;
        for (std::size_t i = 0; i < block.size(); ++i) {
            block[i] = i < have ? std::complex<float>(float(v[2 * i]) / scale_, float(v[2 * i + 1]) / scale_)
                                : std::complex<float>(0.0f, 0.0f);
        }
        samples_ += std::int64_t(block.size());
        return block;
    }
    std::atomic<std::int64_t> samples_{0};

private:
    QFile file_;
    float scale_;
};

std::vector<double> listen(rig::Audio& audio, double seconds) {
    std::string pcm;
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        pcm += audio.readRx(0.1);
    }
    return samplesOf(pcm);
}

// One slot of aux_status, and what an auxiliary receiver delivers in `seconds` (48 kHz).
Value auxSlot(rig::Rig& r, int slot) {
    return call(r, "aux_status").items().at(std::size_t(slot));
}

// `seconds` of an I/Q stream, all with the same centre.
std::vector<std::complex<double>> iqListen(rig::Rig& r, std::int64_t id, double seconds, double* centreHz = nullptr) {
    std::vector<std::complex<double>> out;
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    double rate = 0.0;
    while ((rate == 0.0 || double(out.size()) < seconds * rate) && std::chrono::steady_clock::now() < until) {
        const Value got = call(r, "iq_stream_read", {Value::integer(id), Value::number(0.5)});
        rate = got.get("rate_hz").asDouble();
        if (centreHz != nullptr) {
            *centreHz = got.get("centre_hz").asDouble();
        }
        const std::vector<double> v = samplesOf(got.get("iq").asString());
        for (std::size_t i = 0; i + 1 < v.size(); i += 2) {
            out.emplace_back(v[i], v[i + 1]);
        }
    }
    return out;
}

// Level of the last 8192 values at `hz` against the centre (Hann window), in dBFS.
double iqLevelDb(const std::vector<std::complex<double>>& x, double hz, double rate) {
    constexpr std::size_t kSize = 8192;
    if (x.size() < kSize) {
        return -999.0;
    }
    std::complex<double> sum;
    for (std::size_t i = 0; i < kSize; ++i) {
        const double w = 1.0 - std::cos(2.0 * std::numbers::pi * double(i) / kSize);
        sum += w * x[x.size() - kSize + i] * std::polar(1.0, -2.0 * std::numbers::pi * hz * double(i) / rate);
    }
    return 20.0 * std::log10(std::abs(sum) / kSize + 1e-12);
}

std::vector<double> auxListen(rig::Rig& r, int slot, double seconds) {
    std::string pcm;
    const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    while (std::chrono::steady_clock::now() < until) {
        pcm += call(r, "aux_read_audio", {Value::integer(slot), Value::number(0.2)}).asString();
    }
    return samplesOf(pcm);
}

} // namespace

class TestRig : public QObject {
    Q_OBJECT

private:
    QTemporaryDir configDir_;

private Q_SLOTS:
    // Reported by a user: "192.168.178.20" without
    // "ip:" gave ENOSYS ("Function not implemented") with libiio 0.x.
    void adresseOhneVerfahrenBekommtIp() {
        using device::IioBackend;
        QCOMPARE(IioBackend::normalizeUri("192.168.178.20"), std::string("ip:192.168.178.20"));
        QCOMPARE(IioBackend::normalizeUri("  pluto.local "), std::string("ip:pluto.local"));
        QCOMPARE(IioBackend::normalizeUri("ip:192.168.2.1"), std::string("ip:192.168.2.1"));
        QCOMPARE(IioBackend::normalizeUri("IP:192.168.2.1"), std::string("ip:192.168.2.1"));
        QCOMPARE(IioBackend::normalizeUri("usb:1.4.5"), std::string("usb:1.4.5"));
        QCOMPARE(IioBackend::normalizeUri("local:"), std::string("local:"));
        QCOMPARE(IioBackend::normalizeUri("synth:"), std::string("synth:"));
        QCOMPARE(IioBackend::normalizeUri(""), std::string());
        QCOMPARE(IioBackend::normalizeUri("replay:/tmp/a.iq"), std::string("replay:/tmp/a.iq"));
        QCOMPARE(IioBackend::normalizeUri("tcp:1.2.3.4"), std::string("tcp:1.2.3.4"));
        QCOMPARE(IioBackend::normalizeUri("pluto.local:30431"), std::string("ip:pluto.local:30431"));

        // Transmitting: the TX check (TxGuard via Config::problems)
        // and the MQTT host for PTT "mio" read the address without ip: and
        // rejected it, although reception worked.
        Value data = Value::map();
        data.set("uri", Value::string("192.168.178.20"));
        const core::Config config = core::Config::fromDict(data);
        QCOMPARE(config.uri(), std::string("ip:192.168.178.20"));
        QCOMPARE(config.mqttHost(), std::string("192.168.178.20"));
        QCOMPARE(config.redactedUri(), std::string("ip:<adresse>"));
        for (const std::string& problem : config.problemsConnection()) {
            QVERIFY2(problem.find("uri") == std::string::npos, problem.c_str());
        }
    }

    // "Function not implemented" read like a network error. On
    // ENOSYS the text now names the method and the foreign libiio.
    void enosysExplainsTheMissingBackend() {
        using device::IioBackend;
        const std::string text = IioBackend::openFailureText("ip:192.168.178.20", ENOSYS, "Function not implemented");
        QVERIFY2(text.rfind("Pluto unter ip:<adresse> nicht erreichbar: ", 0) == 0, text.c_str());
        QVERIFY2(text.find("Verfahren \"ip:\"") != std::string::npos, text.c_str());
        QVERIFY2(text.find("(Function not implemented)") != std::string::npos, text.c_str());
        QVERIFY2(text.find("fremde libiio") != std::string::npos, text.c_str());
        QVERIFY2(text.find("192.168.178.20") == std::string::npos, text.c_str());

        // Other errors stay as libiio reports them.
        QCOMPARE(IioBackend::openFailureText("ip:192.168.178.20", ETIMEDOUT, "Connection timed out"),
                 std::string("Pluto unter ip:<adresse> nicht erreichbar: Connection timed out"));
    }

    // The device state in the error report: one line per value, tables cut
    // to their first line, overlong values shortened.
    void reportValueKeepsOneLine() {
        using device::IioBackend;
        QCOMPARE(IioBackend::reportValue("2400515000\n"), std::string("2400515000"));
        QCOMPARE(IioBackend::reportValue("<gaintable AD9361 type=FULL>\n-3, 0x00\n-2, 0x01\n"),
                 std::string("<gaintable AD9361 type=FULL> (3 Zeilen)"));
        const std::string text = IioBackend::reportValue(std::string(250, 'x'));
        QVERIFY2(text.rfind(std::string(200, 'x') + "…", 0) == 0, text.c_str());
        QVERIFY2(text.find("(250 Zeichen)") != std::string::npos, text.c_str());
        QCOMPARE(IioBackend::reportValue(""), std::string());
    }

    void synthBackendPlacesTheCarrier() {
        // Without noise: a carrier 1 kHz above the LO rotates at 1 kHz.
        device::SynthSignal tone;
        device::SynthBackend backend({}, 0.0, false);
        device::StreamPlan plan;
        plan.sampleRateHz = 1'000'000.0;
        plan.loHz = 739'000'000.0;
        plan.bufferSamples = 1000;
        tone.downlinkHz = 9'750'000'000.0 + plan.loHz + 1000.0;
        tone.snrDb = 0.0;
        device::SynthBackend withTone({tone}, 0.0, false);
        withTone.startRx(plan);
        const device::Samples a = withTone.readRx();
        const device::Samples b = withTone.readRx();
        QCOMPARE(a.size(), std::size_t(1000));
        // Continuous across the block boundary: value 1000 follows value 999.
        const auto step = std::arg(std::complex<double>(b[0]) / std::complex<double>(a[999]));
        QVERIFY(std::abs(step - 2.0 * std::numbers::pi * 1000.0 / 1e6) < 1e-4);
        QVERIFY(std::abs(std::abs(a[0]) - 0.01f) < 1e-4f); // REFERENCE_RMS at 0 dB
    }

    void initTestCase() {
        Q_INIT_RESOURCE(core_resources);
        Q_INIT_RESOURCE(fake_defaults); // FakeRig's answers
        // The multimedia beacon's storage lives next to the configuration - in the
        // test in its own folder, never in the user's.
        QVERIFY(configDir_.isValid());
        qputenv("PLUTOTRX_CONFIG", QDir(configDir_.path()).filePath(QStringLiteral("config.json")).toLocal8Bit());
    }

    void openNamesAndState() {
        Fixture f;
        const rig::Names names = f.rig->names();
        for (const char* name : {"read_sweep", "set_rx", "set_scope", "read_detail_view", "rx_settings"}) {
            QVERIFY2(std::find(names.methods.begin(), names.methods.end(), name) != names.methods.end(), name);
        }
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "read_state"));
        call(*f.rig, "open");
        const Value state = call(*f.rig, "read_state");
        QCOMPARE(state.get("freq_hz").asInt(), static_cast<std::int64_t>(kDial));
        QCOMPARE(state.get("rig_mode").asString(), std::string("USB"));
        call(*f.rig, "close");
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "read_state"));
    }

    void audioCarriesTheTone() {
        Fixture f;
        call(*f.rig, "open");
        auto audio = f.rig->openAudio(16'000);
        QCOMPARE(audio->txRate(), 16'000);
        listen(*audio, 1.0); // let the AGC settle
        const std::vector<double> heard = listen(*audio, 1.0);
        // One second of audio at 16 kHz - the reader thread keeps up.
        QVERIFY2(heard.size() > 12'000 && heard.size() < 20'000, std::to_string(heard.size()).c_str());
        const std::vector<double> tail(heard.end() - 8000, heard.end());
        QCOMPARE(strongestHz(tail, 16'000.0), kToneHz);
        QVERIFY(rms(tail) > 0.05);

        // AF gain only for readers with volume: StyXmtr itself asks
        // without and applies it after the tap for recording. Both readers
        // at the same time, so that fluctuations of the signal do not count.
        {
            auto plain = f.rig->openAudio(16'000, true);
            auto scaled = f.rig->openAudio(16'000);
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(10.0)});
            plain->readRx(0.2);
            scaled->readRx(0.2);
            std::this_thread::sleep_for(std::chrono::milliseconds(800));
            const std::vector<double> a = samplesOf(plain->readRx(0.1));
            const std::vector<double> b = samplesOf(scaled->readRx(0.1));
            const std::size_t n = std::min(a.size(), b.size());
            QVERIFY2(n > 4000, std::to_string(n).c_str());
            const std::vector<double> ta(a.end() - std::ptrdiff_t(n / 2), a.end());
            const std::vector<double> tb(b.end() - std::ptrdiff_t(n / 2), b.end());
            QVERIFY2(rms(ta) > 0.05, std::to_string(rms(ta)).c_str()); // without volume: unchanged
            const double db = 20.0 * std::log10(rms(tb) / rms(ta));
            QVERIFY2(std::abs(db + 40.0) < 1.5, std::to_string(db).c_str()); // 10 % = 0.01 = -40 dB
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(100.0)});
            plain->close();
            scaled->close();
        }
        // LSB: the carrier is now on the wrong side - much quieter.
        call(*f.rig, "set_rig_mode", {Value::string("LSB")});
        listen(*audio, 1.5);
        const std::vector<double> lsb = listen(*audio, 0.5);
        QVERIFY2(rms(lsb) < rms(tail) / 3.0, (std::to_string(rms(lsb)) + " / " + std::to_string(rms(tail))).c_str());
        QVERIFY_THROWS_EXCEPTION(rig::RigException, f.rig->openAudio(14'000));
        audio->close();
        const Value status = call(*f.rig, "stream_status");
        QVERIFY(status.get("buffers").asInt() > 10);
    }

    // Auxiliary receivers (memory receive windows): a second carrier 20 kHz up,
    // heard in slot 0 while the main reception keeps its own tone.
    void auxReceiverHearsItsOwnFrequency() {
        const double kAuxDial = kDial + 20'000.0;
        constexpr double kAuxToneHz = 1500.0;
        Fixture f;
        device::SynthSignal other;
        other.downlinkHz = kAuxDial + kAuxToneHz;
        other.snrDb = 45.0;
        f.extra.push_back(other);
        call(*f.rig, "open");
        auto audio = f.rig->openAudio(48'000, true);
        QCOMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("off"));
        const Value opened = call(*f.rig, "aux_open",
                                  {Value::integer(0), Value::integer(std::int64_t(kAuxDial)), Value::string("USB")});
        QCOMPARE(opened.get("open").asBool(), true);
        QCOMPARE(opened.get("freq_hz").asInt(), std::int64_t(kAuxDial));
        auxListen(*f.rig, 0, 1.0); // let the AGC settle
        listen(*audio, 0.1);
        const std::vector<double> heard = auxListen(*f.rig, 0, 1.0);
        const std::vector<double> main = listen(*audio, 0.5);
        QVERIFY2(heard.size() > 36'000 && heard.size() < 60'000, std::to_string(heard.size()).c_str());
        const std::vector<double> tail(heard.end() - 24'000, heard.end());
        QCOMPARE(strongestHz(tail, 48'000.0), kAuxToneHz);
        QVERIFY(rms(tail) > 0.05);
        QVERIFY2(main.size() > 12'000, std::to_string(main.size()).c_str());
        const std::vector<double> mainTail(main.end() - 12'000, main.end());
        QCOMPARE(strongestHz(mainTail, 48'000.0), kToneHz); // the main reception stays where it was
        const Value slot = auxSlot(*f.rig, 0);
        QCOMPARE(slot.get("state").asString(), std::string("receiving"));
        QCOMPARE(slot.get("audio").asBool(), true);
        QVERIFY(!slot.get("snr_db").isNull());
        // The IF view around the slot's frequency.
        Value view;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (view.isNull() && std::chrono::steady_clock::now() < until) {
            view = call(*f.rig, "aux_detail", {Value::integer(0), Value::number(6000.0)});
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        QVERIFY(!view.isNull());
        // Closed: no state, no audio.
        call(*f.rig, "aux_close", {Value::integer(0)});
        QCOMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("off"));
        QVERIFY(call(*f.rig, "aux_read_audio", {Value::integer(0), Value::number(0.3)}).asString().empty());
        audio->close();
    }

    // The squelch stored in a memory receiver mutes its audio: on a free frequency closed,
    // the same without squelch lets the noise through, and a strong carrier opens it.
    void auxReceiverHasItsOwnSquelch() {
        const double kAuxDial = kDial + 20'000.0;
        Fixture f;
        device::SynthSignal other;
        other.downlinkHz = kAuxDial + 1500.0;
        other.snrDb = 45.0;
        f.extra.push_back(other);
        call(*f.rig, "open");
        const auto open = [&](int slot, double hz, bool on) {
            call(*f.rig, "aux_open",
                 {Value::integer(slot), Value::integer(std::int64_t(hz)), Value::string("USB"), Value::null(),
                  Value::null(), Value::null(), Value::number(50.0), Value::boolean(on), Value::number(50.0),
                  Value::string("level")});
        };
        const auto level = [&](int slot) {
            auxListen(*f.rig, slot, 1.5);
            const std::vector<double> heard = auxListen(*f.rig, slot, 0.5);
            return heard.empty() ? -1.0 : rms(heard);
        };
        open(0, kAuxDial + 40'000.0, false);
        const double noise = level(0);
        open(0, kAuxDial + 40'000.0, true);
        const double closed = level(0);
        QVERIFY2(noise > 1e-3, std::to_string(noise).c_str());
        QVERIFY2(closed >= 0.0 && closed < 1e-6, std::to_string(closed).c_str());
        open(0, kAuxDial, true);
        auxListen(*f.rig, 0, 0.5);
        const double carrier = rms(auxListen(*f.rig, 0, 0.5));
        QVERIFY2(carrier > 0.05, std::to_string(carrier).c_str());
        // The main receiver's own squelch stays as it was.
        QVERIFY(!call(*f.rig, "rx_settings").get("squelch_on").asBool());
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "aux_open",
                                      {Value::integer(0), Value::integer(std::int64_t(kAuxDial)), Value::string("USB"),
                                       Value::null(), Value::null(), Value::null(), Value::number(50.0),
                                       Value::boolean(true), Value::number(50.0), Value::string("xyz")}));
    }

    // A memory receiver nobody listens to only measures (17 Dec 2026): S/N, level and
    // IF view as before, but no audio path. Fetching its audio switches that on again.
    // The S/N is compared after 1.5 s with a receiver heard from the start: later the
    // noise estimate swallows the steady synthetic tone in both cases.
    void auxReceiverUnheardOnlyMeasures() {
        const double kAuxDial = kDial + 20'000.0;
        constexpr double kAuxToneHz = 1500.0;
        auto snrAfter = [&](bool heard, Fixture& f) {
            device::SynthSignal other;
            other.downlinkHz = kAuxDial + kAuxToneHz;
            other.snrDb = 45.0;
            f.extra.push_back(other);
            call(*f.rig, "open");
            call(*f.rig, "aux_open",
                 {Value::integer(0), Value::integer(std::int64_t(kAuxDial)), Value::string("USB")});
            if (heard) {
                auxListen(*f.rig, 0, 1.5);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1'500));
            }
            const Value slot = auxSlot(*f.rig, 0);
            const bool ok = slot.get("state").asString() == "receiving" && !slot.get("snr_db").isNull();
            return ok ? slot.get("snr_db").asDouble() : std::nan("");
        };
        Fixture heardRig;
        const double heardSnr = snrAfter(true, heardRig);
        Fixture f;
        const double quietSnr = snrAfter(false, f);
        QVERIFY(!std::isnan(heardSnr) && !std::isnan(quietSnr));
        QVERIFY2(std::abs(heardSnr - quietSnr) < 1.0, qPrintable(QStringLiteral("%1 / %2").arg(quietSnr).arg(heardSnr)));
        Value view;
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (view.isNull() && std::chrono::steady_clock::now() < until) {
            view = call(*f.rig, "aux_detail", {Value::integer(0), Value::number(6000.0)});
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        QVERIFY(!view.isNull());
        // Nothing was computed for the speaker while nobody listened.
        QVERIFY(call(*f.rig, "aux_read_audio", {Value::integer(0), Value::number(0.0)}).asString().empty());
        const std::vector<double> heard = auxListen(*f.rig, 0, 1.5);
        QVERIFY2(heard.size() > 48'000, std::to_string(heard.size()).c_str());
        const std::vector<double> tail(heard.end() - 24'000, heard.end());
        QCOMPARE(strongestHz(tail, 48'000.0), kAuxToneHz);
        QVERIFY(rms(tail) > 0.05);
    }

    void auxReceiverOutsideTheWindowWaits() {
        Fixture f;
        call(*f.rig, "open");
        // 2 MHz above: far beyond the sampled window.
        call(*f.rig, "aux_open", {Value::integer(1), Value::integer(std::int64_t(kDial + 2e6)), Value::string("USB")});
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (auxSlot(*f.rig, 1).get("state").asString() == "waiting" && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        QCOMPARE(auxSlot(*f.rig, 1).get("state").asString(), std::string("out_of_range"));
        QVERIFY(call(*f.rig, "aux_read_audio", {Value::integer(1), Value::number(0.3)}).asString().empty());
        QVERIFY(call(*f.rig, "aux_detail", {Value::integer(1)}).isNull());
    }

    // Stored anew with another mode after a jump of the VFO to another band: the chain of the
    // slot was still tuned to QO-100, the change of mode threw and closed the slot (31 Dec 2026,
    // RTL-SDR on the FM broadcast band). Outside the amateur bands as on them.
    void auxReceiverFollowsToAnotherBand() {
        Fixture f(45.0, 0.0, false, 2'304'000.0);
        call(*f.rig, "open");
        const auto stateAt = [&](double hz, const char* mode) {
            call(*f.rig, "aux_open", {Value::integer(0), Value::integer(std::int64_t(hz)), Value::string(mode)});
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            std::string state = "waiting";
            while (state == "waiting" && std::chrono::steady_clock::now() < until) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                state = auxSlot(*f.rig, 0).get("state").asString();
            }
            return state;
        };
        QCOMPARE(stateAt(kDial, "CW"), std::string("receiving"));
        const std::pair<double, const char*> steps[] = {{89.3036e6, "USB"},  {435.4e6, "FM"}, {335.4e6, "AM"},
                                                        {145.5e6, "USB"},    {1'000.4e6, "USB"}, {99.4e6, "FM"},
                                                        {kDial, "USB"}};
        for (const auto& [hz, mode] : steps) {
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(hz))});
            // By hand it takes a while from tuning to storing: the slot has seen the new LO.
            QTRY_COMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("out_of_range"));
            const std::string state = stateAt(hz, mode);
            QVERIFY2(state == "receiving", (std::to_string(hz) + " " + mode + ": " + state).c_str());
        }
        // The VFO moves on, further than the sampled window: only then it is outside, and
        // back again it receives.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(89'300'000))});
        QTRY_COMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("out_of_range"));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        QTRY_COMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("receiving"));
    }

    // Tuned away and back in steps: within 1.38 MHz of the VFO (60 % of 2.304 MS/s) the
    // memory receiver receives on the way out and on the way back, on either side.
    void auxReceiverComesBackWithTheVfo() {
        Fixture f(45.0, 0.0, false, 2'304'000.0);
        call(*f.rig, "open");
        const double at = 145.4e6;
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(at))});
        call(*f.rig, "aux_open", {Value::integer(0), Value::integer(std::int64_t(at)), Value::string("USB")});
        QTRY_COMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("receiving"));
        const auto expect = [&](double away) {
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(at + away))});
            const std::string wanted = std::abs(away) <= 1.36e6 ? "receiving" : "out_of_range";
            return QTest::qWaitFor([&] { return auxSlot(*f.rig, 0).get("state").asString() == wanted; }, 3000);
        };
        for (const double side : {1.0, -1.0}) {
            for (const double away : {0.5e6, 1.0e6, 1.3e6, 2.0e6, 1.3e6, 1.0e6, 2.0e6, 1.0e6, 0.5e6, 0.0}) {
                QVERIFY2(expect(side * away), std::to_string(side * away).c_str());
            }
        }
        // Switched off, tuned back and switched on again without moving the VFO.
        QVERIFY(expect(3.0e6));
        call(*f.rig, "aux_close", {Value::integer(0)});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(at + 2.3e6))});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(at + 1.3e6))});
        call(*f.rig, "aux_open", {Value::integer(0), Value::integer(std::int64_t(at)), Value::string("USB")});
        QTRY_COMPARE(auxSlot(*f.rig, 0).get("state").asString(), std::string("receiving"));
    }

    void auxReceiverModesAndSlots() {
        Fixture f;
        call(*f.rig, "open");
        // WFM has no auxiliary receiver, RADE no audio.
        call(*f.rig, "aux_open", {Value::integer(2), Value::integer(std::int64_t(kDial)), Value::string("WFM")});
        QCOMPARE(auxSlot(*f.rig, 2).get("state").asString(), std::string("unsupported"));
        QCOMPARE(auxSlot(*f.rig, 2).get("audio").asBool(), false);
        call(*f.rig, "aux_open", {Value::integer(3), Value::integer(std::int64_t(kDial)), Value::string("RADE")});
        QCOMPARE(auxSlot(*f.rig, 3).get("audio").asBool(), false);
        // Filter and NR as a memory key stores them.
        const Value cw = call(*f.rig, "aux_open",
                              {Value::integer(2), Value::integer(std::int64_t(kDial)), Value::string("CW"),
                               Value::string("fil3"), Value::null(), Value::string("omlsa"), Value::number(30.0)});
        QCOMPARE(cw.get("mode").asString(), std::string("CW"));
        // Only slots 0 to 7, only known modes and filters.
        QVERIFY_THROWS_EXCEPTION(
            rig::RigException, call(*f.rig, "aux_open", {Value::integer(8), Value::integer(1), Value::string("USB")}));
        QVERIFY_THROWS_EXCEPTION(
            rig::RigException, call(*f.rig, "aux_open", {Value::integer(0), Value::integer(1), Value::string("XYZ")}));
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "aux_close", {Value::integer(-1)}));
        QCOMPARE(call(*f.rig, "aux_status").items().size(), std::size_t(8));
        // Slots outlive a close of the rig and receive again after opening.
        call(*f.rig, "close");
        QCOMPARE(auxSlot(*f.rig, 3).get("open").asBool(), true);
    }

    // Every sample rate of the device to every rate of the protocol: flat over the
    // section, nothing folded into it, the exact number of samples in any block size.
    void rationalDecimatorIsFlatAndClean() {
        for (const std::int64_t in : {768'000, 1'344'000, 2'304'000, 3'072'000}) {
            for (const std::int64_t out : rig::IqStreams::kRatesHz) {
                const auto level = [&](double hz, double seen) {
                    rig::RationalDecimator down(in, out);
                    std::vector<std::complex<double>> got;
                    std::int64_t n = 0;
                    std::size_t size = 1'000;
                    while (got.size() < 10'000) {
                        dsp::CVec block(size);
                        for (dsp::cf& v : block) {
                            v = dsp::cf(std::polar(1.0, 2.0 * std::numbers::pi * hz * double(n++) / double(in)));
                        }
                        size = size * 7 % 9'973 + 1; // any size, also shorter than the filter
                        for (const dsp::cf& v : down(block)) {
                            got.emplace_back(v);
                        }
                    }
                    if (std::abs(double(got.size()) - double(n) * double(out) / double(in)) > 1.0) {
                        return -888.0;
                    }
                    return iqLevelDb(got, seen, double(out));
                };
                const auto rate = double(out);
                const std::string at = std::to_string(in) + " -> " + std::to_string(out);
                for (const double part : {0.0, 0.1, -0.41}) {
                    const double db = level(part * rate, part * rate);
                    QVERIFY2(std::abs(db) < 0.1, (at + ": " + std::to_string(db)).c_str());
                }
                if (0.6 * rate < double(in) / 2.0) {
                    const double db = level(0.6 * rate, -0.4 * rate);
                    QVERIFY2(db < -75.0, (at + " gefaltet: " + std::to_string(db)).c_str());
                }
            }
        }
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig::RationalDecimator(96'000, 192'000));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, rig::RationalDecimator(768'001, 48'000));
    }

    // I/Q for other programs: the tone lies where its frequency says, above the centre
    // as a positive frequency, at every rate, also with the LNB off its frequency.
    void iqStreamShowsTheWindow() {
        const double kSignal = kDial + kToneHz;
        for (const double device : {768'000.0, 1'344'000.0}) {
            Fixture f(45.0, 3'000.0, false, device);
            QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "iq_stream_open",
                                                             {Value::integer(48'000), Value::number(kSignal)}));
            call(*f.rig, "open");
            QTRY_VERIFY_WITH_TIMEOUT(call(*f.rig, "beacon_status").get("locked").asBool(), 20'000);
            for (const int rate : rig::IqStreams::kRatesHz) {
                const double centre = kSignal - 10'000.0;
                const std::int64_t id =
                    call(*f.rig, "iq_stream_open", {Value::integer(rate), Value::number(centre)}).asInt();
                double real = 0.0;
                const auto began = std::chrono::steady_clock::now();
                std::vector<std::complex<double>> x = iqListen(*f.rig, id, 1.0, &real);
                const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
                const std::string at = std::to_string(int(device)) + " -> " + std::to_string(rate);
                QCOMPARE(real, centre);
                QVERIFY2(took > 0.7 && took < 2.0, (at + ": " + std::to_string(took) + " s").c_str());
                const double there = iqLevelDb(x, 10'000.0, rate);
                const double mirrored = iqLevelDb(x, -10'000.0, rate);
                QVERIFY2(there > -60.0 && there > mirrored + 25.0,
                         (at + ": " + std::to_string(there) + " gegen " + std::to_string(mirrored)).c_str());
                // Another centre: nothing from before it.
                call(*f.rig, "iq_stream_tune", {Value::integer(id), Value::number(kSignal + 5'000.0)});
                x = iqListen(*f.rig, id, 0.3, &real);
                QCOMPARE(real, kSignal + 5'000.0);
                QVERIFY2(std::abs(iqLevelDb(x, -5'000.0, rate) - there) < 3.0, at.c_str());
                call(*f.rig, "iq_stream_close", {Value::integer(id)});
                QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "iq_stream_read", {Value::integer(id)}));
            }
            // Beyond the sampled window: the section stays inside and says where it is.
            const std::int64_t id =
                call(*f.rig, "iq_stream_open", {Value::integer(384'000), Value::number(kSignal + 5e6)}).asInt();
            double real = 0.0;
            const std::vector<std::complex<double>> x = iqListen(*f.rig, id, 0.5, &real);
            QVERIFY(real < kSignal + device / 2.0 && real > kSignal - device / 2.0);
            if (std::abs(kSignal - real) < 160'000.0) {
                QVERIFY(iqLevelDb(x, kSignal - real, 384'000.0) > -60.0);
            }
        }
    }

    // At most four, the rates of the protocol, and one nobody fetches from closes itself.
    void iqStreamLimitsAndLeavesNothingBehind() {
        Fixture f;
        call(*f.rig, "open");
        const auto open = [&](int rate) {
            return call(*f.rig, "iq_stream_open", {Value::integer(rate), Value::number(kDial)}).asInt();
        };
        QVERIFY_THROWS_EXCEPTION(rig::RigException, open(44'100));
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "iq_stream_open",
                                                         {Value::integer(48'000), Value::number(-1.0)}));
        const std::int64_t kept = open(48'000);
        const std::int64_t left = open(96'000);
        open(96'000);
        open(96'000);
        QVERIFY_THROWS_EXCEPTION(rig::RigException, open(48'000));
        iqListen(*f.rig, kept, rig::IqStreams::kAbandonedS + 1.0);
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "iq_stream_read", {Value::integer(left)}));
        QVERIFY(open(48'000) > kept);
        call(*f.rig, "close");
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "iq_stream_read", {Value::integer(kept)}));
    }

    // The fake answers the aux calls like PlutoRig: same names, same entries, same refusals.
    void fakeRigKeepsAuxSlots() {
        rig::FakeRig fake(false, {});
        const rig::Names names = fake.names();
        for (const char* name : {"aux_open", "aux_close", "aux_status", "aux_detail", "aux_read_audio"}) {
            QVERIFY2(std::find(names.methods.begin(), names.methods.end(), name) != names.methods.end(), name);
        }
        const Value opened = call(fake, "aux_open", {Value::integer(1), Value::integer(std::int64_t(kDial)),
                                                     Value::string("LSB")});
        QCOMPARE(opened.get("state").asString(), std::string("waiting")); // not open yet
        call(fake, "open");
        Fixture f;
        const std::vector<std::string> keys = call(*f.rig, "aux_status").items().at(0).keys();
        const Value entry = auxSlot(fake, 1);
        QCOMPARE(entry.keys(), keys);
        QCOMPARE(entry.get("state").asString(), std::string("receiving"));
        QCOMPARE(entry.get("mode").asString(), std::string("LSB"));
        QCOMPARE(call(fake, "aux_status").items().size(), std::size_t(8));
        QVERIFY(call(fake, "aux_detail", {Value::integer(1)}).isNull());
        QVERIFY(call(fake, "aux_read_audio", {Value::integer(1)}).asString().empty());
        call(fake, "aux_open", {Value::integer(2), Value::integer(std::int64_t(kDial)), Value::string("WFM")});
        QCOMPARE(auxSlot(fake, 2).get("state").asString(), std::string("unsupported"));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(fake, "aux_open", {Value::integer(8), Value::integer(1), Value::string("USB")}));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(fake, "aux_open", {Value::integer(0), Value::integer(1), Value::string("XYZ")}));
        call(fake, "aux_close", {Value::integer(1)});
        QCOMPARE(auxSlot(fake, 1).get("state").asString(), std::string("off"));
        call(fake, "close");
    }

    void sweepShowsTheCarrierWhereItIs() {
        Fixture f;
        call(*f.rig, "open");
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (f.sweeps < 5 && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        QVERIFY2(f.sweeps >= 5, std::to_string(f.sweeps).c_str());
        // Fixed display edge1: from the lower to the upper beacon.
        Value sweep = f.sweep();
        const auto [low, high] = qo100::nbEdges("edge1");
        QCOMPARE(sweep.get("center_hz").asDouble(), (low + high) / 2.0);
        const std::string& points = sweep.get("points").asString();
        QCOMPARE(points.size(), std::size_t(2000));
        const auto peak = std::max_element(points.begin(), points.end(),
                                           [](char a, char b) { return (unsigned char)a < (unsigned char)b; });
        const double hzPerPoint = (high - low) / 2000.0;
        const double expected = (kDial + kToneHz - low) / hzPerPoint;
        QVERIFY2(std::abs(double(peak - points.begin()) - expected) <= 2.0,
                 (std::to_string(peak - points.begin()) + " statt " + std::to_string(expected)).c_str());
        // read_sweep fetches the latest one and clears it.
        QVERIFY(!call(*f.rig, "read_sweep").isNull());
        QVERIFY(call(*f.rig, "read_sweep").isNull());

        // Centre: 10 kHz around the VFO; the carrier 1 kHz right of centre.
        call(*f.rig, "set_scope", {Value::string("scope_mode"), Value::string("center")});
        // ±500 kHz: almost the whole sampled window of ±537.6 kHz.
        call(*f.rig, "set_scope", {Value::string("scope_span"), Value::string("s500")});
        {
            const int wide = f.sweeps;
            while (f.sweeps < wide + 3) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            const Value w = f.sweep();
            QVERIFY2(std::abs(w.get("span_hz").asDouble() - 500'000.0) < 1.0,
                     std::to_string(w.get("span_hz").asDouble()).c_str());
        }
        // ±2.5 kHz: the narrowest span, around the VFO.
        call(*f.rig, "set_scope", {Value::string("scope_span"), Value::string("s2_5")});
        {
            const int narrowed = f.sweeps;
            while (f.sweeps < narrowed + 3) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            const Value z = f.sweep();
            QVERIFY2(std::abs(z.get("span_hz").asDouble() - 2'500.0) < 1.0,
                     std::to_string(z.get("span_hz").asDouble()).c_str());
            QCOMPARE(z.get("center_hz").asDouble(), kDial);
        }
        call(*f.rig, "set_scope", {Value::string("scope_span"), Value::string("s5")});
        const int before = f.sweeps;
        while (f.sweeps < before + 3) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        sweep = f.sweep();
        QCOMPARE(sweep.get("center_hz").asDouble(), kDial);
        QCOMPARE(sweep.get("span_hz").asDouble(), 5000.0); // half width
        const std::string& near = sweep.get("points").asString();
        // Here the FFT bin (1.344 MS/s / 8192 = 164 Hz) is wider
        // than one column (5 Hz): the peak is a plateau of ~33 columns.
        // Its centre is checked, to within half a bin.
        const auto topValue = *std::max_element(near.begin(), near.end(),
                                                [](char a, char b) { return (unsigned char)a < (unsigned char)b; });
        double sum = 0.0;
        int count = 0;
        for (std::size_t i = 0; i < near.size(); ++i) {
            if (near[i] == topValue) {
                sum += double(i);
                ++count;
            }
        }
        const double plateau = sum / count;
        const double nearExpected = (kToneHz + 5000.0) / (10'000.0 / 2000.0);
        const double binColumns = 1'344'000.0 / 8192.0 / 5.0;
        QVERIFY2(std::abs(plateau - nearExpected) <= binColumns / 2.0 + 1.0,
                 (std::to_string(plateau) + " statt " + std::to_string(nearExpected)).c_str());

        // Hold: no new sweeps.
        call(*f.rig, "set_scope", {Value::string("scope_hold"), Value::boolean(true)});
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const int held = f.sweeps;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        QCOMPARE(int(f.sweeps), held);
    }

    // An LNB 20 kHz off cuts off the band's upper end (reserve 12.6 kHz at
    // 1.344 MS/s). As soon as the beacon has locked, the receive LO follows,
    // the beacon stays locked at the same offset, and 10490.000 MHz is reachable.
    void empfangsLoFolgtDemLnb() {
        constexpr double kLnbError = -20'000.0;
        constexpr double kTop = 10'490'000'000.0;
        Fixture f(45.0, kLnbError);
        call(*f.rig, "open");
        const double loBefore = call(*f.rig, "iq_status").get("center_hz").asDouble();
        const auto start = std::chrono::steady_clock::now();
        auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
        double lo = loBefore;
        while (elapsed() < 30.0 && std::abs(lo - loBefore) < 1.0) {
            QTest::qWait(200);
            lo = call(*f.rig, "iq_status").get("center_hz").asDouble();
        }
        QVERIFY2(std::abs(lo - loBefore - 20'000.0) < 1.0,
                 qPrintable(QStringLiteral("LO um %1 Hz statt 20000 Hz versetzt").arg(lo - loBefore)));
        Value status;
        while (elapsed() < 40.0) {
            status = call(*f.rig, "beacon_status");
            if (status.get("locked").asBool()) {
                break;
            }
            QTest::qWait(100);
        }
        QVERIFY2(status.get("locked").asBool(), "Bake rastet nach dem Nachsetzen nicht wieder ein");
        QVERIFY2(std::abs(status.get("offset_hz").asDouble() - kLnbError) < 2.0,
                 qPrintable(QStringLiteral("Versatz %1").arg(status.get("offset_hz").asDouble())));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kTop))});
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), static_cast<std::int64_t>(kTop));
        // It stays there: the same drift does not move the LO again.
        QTest::qWait(4'000);
        QCOMPARE(call(*f.rig, "iq_status").get("center_hz").asDouble(), lo);
    }

    // The beacon in the rig - lock, glide into reception, PLL,
    // S-meter, beacon picture and fixing by click (rig_parts/beacon.py).
    void bakeImRig() {
        constexpr double kLnbError = 1234.5;
        Fixture f(45.0, kLnbError);
        call(*f.rig, "open");
        const auto start = std::chrono::steady_clock::now();
        auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
        Value status;
        while (elapsed() < 20.0) {
            status = call(*f.rig, "beacon_status");
            if (status.get("locked").asBool()) {
                break;
            }
            QTest::qWait(100);
        }
        QVERIFY2(status.get("locked").asBool(), "Bake rastet nicht ein");
        const double lockS = elapsed();
        QVERIFY2(
            std::abs(status.get("offset_hz").asDouble() - kLnbError) < 2.0,
            qPrintable(QStringLiteral("Versatz %1 statt %2").arg(status.get("offset_hz").asDouble()).arg(kLnbError)));
        QCOMPARE(status.get("beacon_key").asString(), std::string("middle"));
        QVERIFY(status.get("checked").asBool());
        // Beacon S/N for the S-plot: one value when locked, rounded to 0.1 dB.
        QVERIFY2(status.get("snr_db").isNumber(), "snr_db fehlt");
        QVERIFY2(status.get("snr_db").asDouble() > 10.0, std::to_string(status.get("snr_db").asDouble()).c_str());
        QCOMPARE(std::round(status.get("snr_db").asDouble() * 10.0) / 10.0, status.get("snr_db").asDouble());
        QVERIFY(status.get("pll").asBool());
        QVERIFY(call(*f.rig, "beacon_status").get("locked").asBool());
        QCOMPARE(f.rig->get("beacon_downlink_hz").asDouble(), qo100::beaconMiddle().downlinkHz);

        // The loop locks behind the measurement, the gliding brings the
        // offset into reception. Wait until both have settled, not a fixed
        // time: on the Pi 5 the loop reported "locked" at times 0.5 s after
        // the measurement while its offset still stood 2.2 Hz off (1 to 7 of 12
        // runs, 19 Dec 2026).
        const auto settled = [&](const Value& s) {
            return s.get("pll_locked").asBool() && std::abs(s.get("pll_offset_hz").asDouble() - kLnbError) < 2.0 &&
                   s.get("applied_offset_hz").isNumber() &&
                   std::abs(s.get("applied_offset_hz").asDouble() - kLnbError) < 2.0;
        };
        status = call(*f.rig, "beacon_status");
        while (elapsed() < lockS + 8.0 && !settled(status)) {
            QTest::qWait(100);
            status = call(*f.rig, "beacon_status");
        }
        QVERIFY2(status.get("pll_locked").asBool(), "Schleife rastet nicht ein");
        QVERIFY2(std::abs(status.get("pll_offset_hz").asDouble() - kLnbError) < 2.0,
                 qPrintable(QStringLiteral("PLL-Versatz %1 statt %2")
                                .arg(status.get("pll_offset_hz").asDouble())
                                .arg(kLnbError)));
        QVERIFY(!status.get("applied_offset_hz").isNull());
        QVERIFY2(std::abs(status.get("applied_offset_hz").asDouble() - kLnbError) < 2.0,
                 qPrintable(QStringLiteral("Angewandter Versatz %1 statt %2")
                                .arg(status.get("applied_offset_hz").asDouble())
                                .arg(kLnbError)));

        // S-meter at the beacon: the tone stands 20 dB above it.
        Value meter;
        while (elapsed() < lockS + 8.0 && (meter = call(*f.rig, "s_meter")).isNull()) {
            QTest::qWait(100);
        }
        QVERIFY2(!meter.isNull(), "kein S-Meter");
        QCOMPARE(meter.get("beacon").asString(), std::string("middle"));
        QVERIFY(meter.get("s").asDouble() >= 1.0 && meter.get("s").asDouble() <= 9.0);
        QVERIFY(!call(*f.rig, "level_vs_beacon_db", {Value::number(kDial + kToneHz), Value::number(500.0)}).isNull());

        // The beacon picture: only the request wakes it up.
        Value view = call(*f.rig, "read_beacon_view");
        while (elapsed() < lockS + 12.0 && (view = call(*f.rig, "read_beacon_view")).isNull()) {
            QTest::qWait(100);
        }
        QVERIFY2(!view.isNull(), "kein Bakenbild");
        QCOMPARE(view.get("points").asString().size(), std::size_t(4000));
        // +-25 kHz around the beacon.
        QVERIFY(std::abs(view.get("high_hz").asDouble() - view.get("low_hz").asDouble() - 50'000.0) < 1.0);
        QCOMPARE(view.get("beacon_hz").asDouble(), qo100::beaconMiddle().downlinkHz);

        // Fixing: a click next to the picture is no hint at the beacon.
        QVERIFY_THROWS_EXCEPTION(
            rig::RigException, call(*f.rig, "pin_beacon", {Value::number(view.get("high_hz").asDouble() + 10'000.0)}));
        // Click exactly on the beacon, as the picture shows it: offset stays.
        const double frame = view.get("offset_hz").asDouble();
        const double pinned = call(*f.rig, "pin_beacon",
                                   {Value::number(qo100::beaconMiddle().downlinkHz), Value::number(frame)})
                                  .asDouble();
        QVERIFY(std::abs(pinned - frame) < 1e-6);
        QVERIFY(call(*f.rig, "beacon_status").get("pinned").asBool());
        QVERIFY(std::abs(call(*f.rig, "beacon_pin_offset").asDouble() - pinned) < 2.0);
        call(*f.rig, "unpin_beacon");
        QVERIFY(call(*f.rig, "beacon_pin_offset").isNull());
        QVERIFY(call(*f.rig, "stream_status").get("beacon_dropped").isNumber());
        // Beacon text: the fake sends random data - clock yes, frames no.
        const Value text = call(*f.rig, "beacon_text");
        QVERIFY(text.get("frames_uncoded").isNumber());
        QVERIFY(text.get("latest").isNull());
        // Multimedia beacon: when locked, the receiver runs along.
        const Value mm = call(*f.rig, "multimedia_beacon");
        QVERIFY(mm.get("qo100").asBool());
        QVERIFY(mm.get("blocks").isNumber());
        QVERIFY(mm.get("frames").isNumber());
        QCOMPARE(mm.get("files").kind(), Value::Kind::List);
        qInfo("Bake eingerastet nach %.1f s, Versatz %.2f Hz, S %.1f", lockS,
              call(*f.rig, "beacon_status").get("offset_hz").asDouble(), meter.get("s").asDouble());
    }

    // 17 Dec 2026: LNB entered 324 kHz off at 0.768 MS/s. After the beacon locked,
    // the corrected frequency lay outside the sampled window, the NCO refused it in
    // the beacon thread and StyXmtr ended (abort). Here: LNB 224 kHz off, the VFO
    // near the top of the band, so that the correction pushes it out of reach.
    // The beacon is pinned 1 kHz beside its true offset, so the coarse search looks
    // in a narrow window and skips the pattern search. 224 kHz off, several beacons
    // of the pattern lie outside the window, and whether two searches agree depends
    // on the synth noise from std::normal_distribution, which differs between MSVC,
    // libstdc++ and libc++: unpinned, Windows locked after about 10 s, Linux Mint
    // after 31.8 s and the Mac not within 90 s.
    void beaconCorrectionOutOfReachKeepsRunning() {
        Fixture f(45.0, -23'882.0, false, 768'000.0, {{"lnb_lo_hz", 9'750'200'000.0}});
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(10'489'990'000))});
        call(*f.rig, "pin_beacon_offset", {Value::number(-222'882.0)});
        const auto start = std::chrono::steady_clock::now();
        const auto elapsed = [&] {
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        };
        while (elapsed() < 20.0 && !call(*f.rig, "beacon_status").get("locked").asBool()) {
            QTest::qWait(100);
        }
        const Value status = call(*f.rig, "beacon_status");
        QVERIFY2(status.get("locked").asBool(), "Bake rastet nicht ein");
        QVERIFY(std::abs(status.get("offset_hz").asDouble() + 223'882.0) < 50.0);
        // The correction has to reach the chain: it did, and threw.
        const double lockS = elapsed();
        qInfo("Bake eingerastet nach %.1f s", lockS);
        while (elapsed() < lockS + 3.0) {
            QTest::qWait(100);
        }
        QVERIFY(!call(*f.rig, "beacon_status").get("applied_offset_hz").isNull());
    }

    // With the beacon locked, the dial frequency may not lie anywhere in the
    // middle beacon's allocation (10 489,745 to 10 489,755 MHz), only outside it.
    void txRefusedOnTheMiddleBeacon() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        const auto& middle = qo100::beaconMiddle();
        const auto refusedAt = [&](double hz) {
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(hz))});
            try {
                call(*f.rig, "set_ptt", {Value::boolean(true)});
            } catch (const rig::RigException& error) {
                return error.type() == "RigRefused" &&
                       std::string(error.what()).find("mittleren Bake") != std::string::npos;
            }
            for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            const bool sent = f.rig->transmitting();
            call(*f.rig, "set_ptt", {Value::boolean(false)});
            return !sent;
        };
        // Before the lock only the beacon itself (±400 Hz) is closed.
        QVERIFY(!call(*f.rig, "beacon_status").get("locked").asBool());
        QVERIFY(qo100::lockedBeaconVeto(middle.downlinkHz - 2000.0).has_value());
        QVERIFY(!refusedAt(middle.downlinkHz - 2000.0));
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(20) &&
               !call(*f.rig, "beacon_status").get("locked").asBool()) {
            QTest::qWait(100);
        }
        QVERIFY2(call(*f.rig, "beacon_status").get("locked").asBool(), "Bake rastet nicht ein");
        // Locked: the edges and everything between them are closed, just outside is open.
        QVERIFY(refusedAt(middle.allocatedLowHz));
        QVERIFY(refusedAt(middle.downlinkHz - 2000.0));
        QVERIFY(refusedAt(middle.allocatedHighHz));
        QVERIFY(!f.rig->transmitting());
        QVERIFY(!refusedAt(middle.allocatedLowHz - 1000.0));
        QVERIFY(!refusedAt(middle.allocatedHighHz + 1000.0));
    }

    // TX offset calibration end to end: the fake sends the frame back through
    // the transponder, 700 Hz off; the job finds it, suggests the offset and
    // releases the transmitter on every path.
    void txAbgleichImRig() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        const double dial = kDial + 20'000.0; // the test tone stays outside the channel
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
        const auto start = std::chrono::steady_clock::now();
        const auto elapsed = [&] {
            return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        };
        while (elapsed() < 20.0 && !call(*f.rig, "beacon_status").get("locked").asBool()) {
            QTest::qWait(100);
        }
        QVERIFY2(call(*f.rig, "beacon_status").get("locked").asBool(), "Bake rastet nicht ein");
        constexpr double kError = 700.0;
        // Loud on purpose: the level of the own echo is not watched.
        f.backend->setTransponderEcho(0.2, 0.27, kError);

        // Without the beacon correction nothing is sent either.
        call(*f.rig, "set_beacon_correction", {Value::boolean(false)});
        {
            bool refusedUncorrected = false;
            try {
                Value options = Value::map();
                options.set("callsign", Value::string("DL1EGL"));
                call(*f.rig, "tx_calibrate_start", {options});
            } catch (const rig::RigException& error) {
                refusedUncorrected = error.type() == "RigRefused";
            }
            QVERIFY(refusedUncorrected);
            QVERIFY(!f.rig->transmitting());
        }
        call(*f.rig, "set_beacon_correction", {Value::boolean(true)});
        // Without a callsign nothing is sent.
        bool refusedWithout = false;
        try {
            Value options = Value::map();
            options.set("callsign", Value::string(""));
            call(*f.rig, "tx_calibrate_start", {options});
        } catch (const rig::RigException& error) {
            refusedWithout = error.type() == "RigRefused";
        }
        QVERIFY(refusedWithout);
        QVERIFY(!f.rig->transmitting());

        // QTOC-Decode on: it reads the frame of this run from the echo as well.
        // The receiver sits on a voice channel as most do: plain USB with
        // OM-LSA. QTOC-Decode takes the I/Q before demodulator, filter, NR and
        // AGC, so neither matters.
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        call(*f.rig, "set_rx", {Value::string("nr_mode"), Value::string("omlsa")});
        QCOMPARE(call(*f.rig, "rx_settings").get("nr_mode").asString(), std::string("omlsa"));
        QVERIFY(call(*f.rig, "qtoc_decode_set", {Value::boolean(true)}).get("on").asBool());
        // Two-tone chosen last: the run must not show it as on air.
        call(*f.rig, "set_tx", {Value::string("tx_tune_signal"), Value::string("twotone")});
        Value options = Value::map();
        options.set("callsign", Value::string("DL1EGL"));
        Value status = call(*f.rig, "tx_calibrate_start", {options});
        QVERIFY(status.get("running").asBool());
        // While it runs: no PTT, no frequency change, no tune.
        for (const auto& [name, args] : std::vector<std::pair<std::string, std::vector<Value>>>{
                 {"set_ptt", {Value::boolean(true)}},
                 {"set_frequency", {Value::integer(std::int64_t(dial + 1000.0))}},
                 {"set_tx", {Value::string("tx_tune"), Value::boolean(true)}}}) {
            bool refusedNow = false;
            try {
                call(*f.rig, name, args);
            } catch (const rig::RigException& error) {
                refusedNow = error.type() == "RigRefused";
            }
            QVERIFY2(refusedNow, name.c_str());
        }
        bool sawTransmit = false;
        while (elapsed() < 60.0 && (status = call(*f.rig, "tx_calibrate_status")).get("running").asBool()) {
            if (f.rig->transmitting()) {
                sawTransmit = true;
                const Value tx = call(*f.rig, "tx_settings");
                QVERIFY(!tx.get("tx_tune").asBool());
                QCOMPARE(tx.get("tx_tune_left_s").asDouble(), 0.0);
            }
            QTest::qWait(50);
        }
        QVERIFY(sawTransmit);
        QVERIFY(status.get("done").asBool());
        QVERIFY2(status.get("ok").asBool(), status.get("reason").asString().c_str());
        QVERIFY2(std::abs(status.get("offset_hz").asDouble() - kError) < 3.0,
                 qPrintable(QString::number(status.get("offset_hz").asDouble())));
        QVERIFY(std::abs(status.get("suggested_offset_hz").asDouble() + kError) < 3.0);
        QCOMPARE(status.get("callsign_heard").asString(), std::string("DL1EGL"));
        {
            Value heard;
            while (elapsed() < 75.0) {
                heard = call(*f.rig, "qtoc_decode_status").get("heard");
                if (heard.size() > 0) {
                    break;
                }
                QTest::qWait(200);
            }
            QVERIFY2(heard.size() == 1, "QTOC-Decode hat nichts gelesen");
            QCOMPARE(heard.items().at(0).get("callsign").asString(), std::string("DL1EGL"));
            const double centre = dial + dsp::pskcal::kSubcarrierHz + kError;
            QVERIFY2(std::abs(heard.items().at(0).get("hz").asDouble() - centre) < 5.0,
                     qPrintable(QString::number(heard.items().at(0).get("hz").asDouble() - centre)));
            QVERIFY(!call(*f.rig, "qtoc_decode_set", {Value::boolean(false)}).get("on").asBool());
        }
        // The transponder's 0.27 s plus what lies in the TX buffers.
        const double delay = status.get("delay_s").asDouble();
        QVERIFY2(delay > 0.25 && delay < 1.3, qPrintable(QString::number(delay)));
        for (int i = 0; i < 40 && f.rig->transmitting(); ++i) {
            QTest::qWait(25);
        }
        QVERIFY(!f.rig->transmitting());
        QCOMPARE(call(*f.rig, "tx_settings").get("tx_tune").asBool(), false);

        // Abort: the second run, straight after the first, stops on air; the transmitter is free.
        options.set("control", Value::boolean(true));
        call(*f.rig, "tx_calibrate_start", {options});
        QTest::qWait(300);
        call(*f.rig, "tx_calibrate_abort");
        while (elapsed() < 90.0 && call(*f.rig, "tx_calibrate_status").get("running").asBool()) {
            QTest::qWait(50);
        }
        QVERIFY(!call(*f.rig, "tx_calibrate_status").get("ok").asBool());
        QVERIFY(!f.rig->transmitting());

        // Closing during a run releases as well.
        options.set("control", Value::boolean(false));
        f.backend->setTransponderEcho(0.0, 0.0, 0.0);
        call(*f.rig, "tx_calibrate_start", {options});
        while (elapsed() < 120.0 && !f.rig->transmitting()) {
            QTest::qWait(20);
        }
        QVERIFY(f.rig->transmitting());
        f.rig->close();
        QVERIFY(!f.rig->transmitting());
    }

    // Transmitting with the fake - tuning aid and speech audio go out
    // as a tone at the right place, only zeros when not keyed.
    void sendenMitDerAttrappe() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        Value tx = call(*f.rig, "tx_settings");
        QCOMPARE(tx.get("tbw").asString(), std::string("mid"));
        QCOMPARE(tx.get("tx_tune").asBool(), false);
        QCOMPARE(tx.get("tx_highpass").asString(), std::string("200"));
        bool refusedKey = false;
        try {
            call(*f.rig, "set_tx", {Value::string("gibt_es_nicht"), Value::integer(1)});
        } catch (const rig::RigException& error) {
            refusedKey = error.type() == "RigRefused";
        }
        QVERIFY(refusedKey);
        call(*f.rig, "set_tx", {Value::string("comp_level"), Value::number(12.4)});
        QCOMPARE(call(*f.rig, "tx_settings").get("comp_level").asDouble(), 10.0);
        // CW ID (19 Dec 2026): kind "cw_id", own level, callsign and speed from the application.
        call(*f.rig, "set_tx", {Value::string("roger_peep"), Value::string("cw_id")});
        call(*f.rig, "set_tx", {Value::string("cw_id_level"), Value::number(-70.0)});
        call(*f.rig, "set_tx", {Value::string("cw_id_text"), Value::string("dl1egl")});
        call(*f.rig, "set_tx", {Value::string("cw_id_wpm"), Value::number(99.0)});
        tx = call(*f.rig, "tx_settings");
        QCOMPARE(tx.get("roger_peep").asString(), std::string("cw_id"));
        QCOMPARE(tx.get("cw_id_level").asDouble(), -60.0);
        QCOMPARE(tx.get("cw_id_text").asString(), std::string("DL1EGL"));
        QCOMPARE(tx.get("cw_id_wpm").asInt(), std::int64_t(60));
        QCOMPARE(tx.get("roger_level").asDouble(), -10.0); // its own level
        bool tooLong = false;
        try {
            call(*f.rig, "set_tx", {Value::string("cw_id_text"), Value::string("ABCDEFGHIJKLMNOPQ")});
        } catch (const rig::RigException& error) {
            tooLong = error.type() == "RigRefused";
        }
        QVERIFY(tooLong);
        call(*f.rig, "set_tx", {Value::string("roger_peep"), Value::string("off")});
        call(*f.rig, "set_tx", {Value::string("tbw"), Value::string("narrow")});
        const Value edges = call(*f.rig, "tx_passband_now");
        QCOMPARE(edges.items()[0].asDouble(), 500.0);
        QCOMPARE(edges.items()[1].asDouble(), 2500.0);
        call(*f.rig, "set_tx", {Value::string("rf_power"), Value::number(50.0)});
        const double half = call(*f.rig, "tx_power_dbm_now").asDouble();
        call(*f.rig, "set_tx", {Value::string("rf_power"), Value::number(100.0)});
        QVERIFY(call(*f.rig, "tx_power_dbm_now").asDouble() > half);

        // Not keyed: only zeros.
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        {
            std::lock_guard lock(f.txMutex);
            QVERIFY(f.txBlocks > 0);
            QCOMPARE(f.txLoud, std::int64_t(0));
        }
        QVERIFY(!f.rig->transmitting());

        // Tuning aid, like QTOC only on a free channel. On the dial the fixture's
        // tone stands 1 kHz above, inside the USB channel: StyXmtr listens and does not key.
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(true)});
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune_listening").asBool());
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune").asBool()); // the second press aborts
        Value listened;
        for (int i = 0; i < 200 && (listened = call(*f.rig, "tx_settings")).get("tx_tune_listening").asBool(); ++i) {
            QVERIFY(!f.rig->transmitting());
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(!f.rig->transmitting());
        QVERIFY(!listened.get("tx_tune").asBool());
        QVERIFY2(listened.get("tx_tune_note").asString().find("belegt") != std::string::npos,
                 listened.get("tx_tune_note").asString().c_str());
        // A second press while listening aborts without keying.
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(true)});
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune_note").asString().empty());
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(false)});
        std::this_thread::sleep_for(std::chrono::milliseconds(2'600));
        QVERIFY(!f.rig->transmitting());
        QVERIFY(!call(*f.rig, "tx_settings").get("tx_tune").asBool());

        // PTT diagnosis: one line shortly after keying, one balance at release.
        std::mutex linesMutex;
        std::vector<std::string> lines;
        const int sink = log::addSink([&](int, const std::string&, const std::string& text) {
            if (text.rfind("PTT-", 0) == 0) {
                std::lock_guard lock(linesMutex);
                lines.push_back(text);
            }
        });

        // 20 kHz higher the channel is free: after listening, the tone goes out 1 kHz above the display.
        const double dial = kDial + 20'000.0;
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(true)});
        for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune_note").asString().empty());
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        const Value meter = call(*f.rig, "tx_meter");
        QVERIFY2(meter.get("peak").asDouble() > 0.1, qPrintable(QString::number(meter.get("peak").asDouble())));
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune_left_s").asDouble() > 80.0);
        std::vector<std::complex<float>> block;
        {
            std::lock_guard lock(f.txMutex);
            QVERIFY(f.txLoud > 0);
            block = f.txLast;
        }
        // Where the tone sits in baseband: uplink + 1 kHz minus TX LO.
        const double rate = 1'344'000.0;
        const double lo = core::Config().effectiveTxLoHz();
        const double expected = qo100::downlinkToUplink(dial) + 1'000.0 - lo;
        const auto power = [&](double hz) {
            std::complex<double> acc(0.0, 0.0);
            for (std::size_t n = 0; n < block.size(); ++n) {
                acc += std::complex<double>(block[n]) *
                       std::polar(1.0, -2.0 * std::numbers::pi * hz * double(n) / rate);
            }
            return std::norm(acc) / double(block.size() * block.size());
        };
        double total = 0.0;
        for (const auto& v : block) {
            total += std::norm(std::complex<double>(v));
        }
        total /= double(block.size());
        const double share = power(expected) / total;
        QVERIFY2(share > 0.9, qPrintable(QStringLiteral("Anteil bei %1 Hz: %2").arg(expected).arg(share)));
        QVERIFY(power(expected + 2'000.0) / total < 0.01);

        // A PTT from outside ends the tune aid: the tone stops, the PTT keys again
        // with speech power. CW key alike (cw_key down).
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        QCOMPARE(call(*f.rig, "tx_settings").get("tx_tune").asBool(), false);
        for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        QVERIFY(!f.rig->transmitting());
        log::removeSink(sink);
        {
            std::lock_guard lock(linesMutex);
            const auto has = [&](const std::string& part) {
                return std::any_of(lines.begin(), lines.end(),
                                   [&](const std::string& line) { return line.find(part) != std::string::npos; });
            };
            QVERIFY2(has("PTT-Diagnose nach 0,4 s: DAC 0x0418="), lines.empty() ? "" : lines.front().c_str());
            QVERIFY(has("Synthesizer 0x0284="));
            QVERIFY(has("PTT-Bilanz: "));
            QVERIFY(has(" dBFS, Spitze "));
        }
        // While tune is still listening, the PTT aborts the listening.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(true)});
        QVERIFY(call(*f.rig, "tx_settings").get("tx_tune_listening").asBool());
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        QVERIFY(!call(*f.rig, "tx_settings").get("tx_tune_listening").asBool());
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        std::this_thread::sleep_for(std::chrono::milliseconds(2'600));
        QVERIFY(!f.rig->transmitting());
        QVERIFY(!call(*f.rig, "tx_settings").get("tx_tune").asBool());
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});

        // Off: the PTT drops, zeros go out again.
        call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(false)});
        QVERIFY(!f.rig->transmitting());
        QCOMPARE(call(*f.rig, "tx_settings").get("tx_tune").asBool(), false);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::int64_t loudBefore = 0;
        {
            std::lock_guard lock(f.txMutex);
            loudBefore = f.txLoud;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        {
            std::lock_guard lock(f.txMutex);
            QCOMPARE(f.txLoud, loudBefore);
        }

        // Speech audio from outside: 16 kHz, 1.5 kHz tone, via the PTT.
        std::atomic<bool> feeding{true};
        // At the pace of the clock like a sound card, with 100 ms lead - a
        // source that delivers slower than real time lets the handover run dry.
        std::thread feeder([&] {
            std::int64_t n = 0;
            auto due = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++n) {
                    const auto v = static_cast<std::int16_t>(
                        8000.0 * std::sin(2.0 * std::numbers::pi * 1500.0 * double(n) / 16000.0));
                    pcm[2 * i] = char(v & 0xFF);
                    pcm[2 * i + 1] = char((v >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        std::this_thread::sleep_for(std::chrono::milliseconds(900));
        {
            std::lock_guard lock(f.txMutex);
            block = f.txLast;
        }
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        feeding = false;
        feeder.join();
        total = 0.0;
        for (const auto& v : block) {
            total += std::norm(std::complex<double>(v));
        }
        total /= double(block.size());
        const double speech = power(qo100::downlinkToUplink(dial) + 1'500.0 - lo) / total;
        QVERIFY2(speech > 0.8, qPrintable(QString::number(speech)));
        const Value status = call(*f.rig, "stream_status");
        qInfo("Senden: Abstimmton %.3f, Sprechton %.3f im Ziel, Spitze %.2f, Laeufe Kette %lld", share, speech,
              meter.get("peak").asDouble(), (long long)status.get("tx_chain_underruns").asInt());
    }

    // CW ID at release (21 Dec 2026): the PTT stays on until the callsign has passed
    // the Pluto's buffers. Before, it dropped a fixed time after the release and the
    // last character was cut.
    void cwIdLastCharacterComplete() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial + 20'000.0))});
        call(*f.rig, "set_tx", {Value::string("roger_peep"), Value::string("cw_id")});
        call(*f.rig, "set_tx", {Value::string("cw_id_text"), Value::string("T")});
        call(*f.rig, "set_tx", {Value::string("cw_id_wpm"), Value::number(20.0)});
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const double toneS = 3.0 * 1.2 / 20.0; // "T": one dash
        const double expected = toneS + f.rig->txInFlightS();
        const auto released = std::chrono::steady_clock::now();
        call(*f.rig, "set_ptt", {Value::boolean(false), Value::boolean(true)});
        QVERIFY(f.rig->transmitting());
        for (int i = 0; i < 400 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        QVERIFY(!f.rig->transmitting());
        const double held = std::chrono::duration<double>(std::chrono::steady_clock::now() - released).count();
        QVERIFY2(held >= expected - 0.02,
                 qPrintable(QStringLiteral("PTT %1 s gehalten, erwartet mindestens %2 s").arg(held).arg(expected)));
    }

    // RADE in the rig - both versions selectable, the receiver in the
    // chain, modem tone between 1 and 2 kHz is transmitted, and on release
    // the end-of-over frame goes out first, then the PTT drops.
    // StyXmtr's PTT timer (ptt_timer_s) takes the place of watchdog_s: a value
    // ends the transmission after that long, 0 switches the time limit off.
    void pttTimer() {
        const double dial = kDial + 20'000.0;
        const auto keyed = [](Fixture& f, int ms) {
            for (int i = 0; i < ms / 25 && !f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            return f.rig->transmitting();
        };
        {
            Fixture f(45.0, 0.0, true, 0.0, {{"ptt_timer_s", 1.0}});
            call(*f.rig, "open");
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
            call(*f.rig, "set_ptt", {Value::boolean(true)});
            QVERIFY(keyed(f, 5000));
            for (int i = 0; i < 120 && f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            QVERIFY(!f.rig->transmitting());
            call(*f.rig, "set_ptt", {Value::boolean(false)});
        }
        {
            Fixture f(45.0, 0.0, true, 0.0, {{"ptt_timer_s", 0.0}, {"watchdog_s", 1.0}});
            call(*f.rig, "open");
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
            call(*f.rig, "set_ptt", {Value::boolean(true)});
            QVERIFY(keyed(f, 5000));
            std::this_thread::sleep_for(std::chrono::milliseconds(2'000));
            QVERIFY(f.rig->transmitting()); // watchdog_s does not apply any more
            call(*f.rig, "set_ptt", {Value::boolean(false)});
            QVERIFY(!f.rig->transmitting());
        }
        {
            // Changed in the settings while transmitting: set_ptt_timer acts on
            // the running transmission, without reconnecting.
            Fixture f(45.0, 0.0, true, 0.0, {{"ptt_timer_s", 0.0}});
            call(*f.rig, "open");
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
            call(*f.rig, "set_ptt", {Value::boolean(true)});
            QVERIFY(keyed(f, 5000));
            std::this_thread::sleep_for(std::chrono::milliseconds(1'500));
            QVERIFY(f.rig->transmitting());
            call(*f.rig, "set_ptt_timer", {Value::number(1.0)});
            for (int i = 0; i < 40 && f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            QVERIFY(!f.rig->transmitting()); // already longer than 1 s on the air
            call(*f.rig, "set_ptt", {Value::boolean(false)});
        }
    }

    // RADE V2 sends the callsign from the configuration (rade_callsign) along
    // and reads it back from the own downlink through the transponder echo.
    void radeV2RufzeichenImRig() {
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        Fixture f(45.0, 0.0, true, 0.0, {}, {{"rade_callsign", "DL1EGL"}});
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial + 20'000.0))});
        f.backend->setTransponderEcho(0.05, 0.27, 0.0);
        call(*f.rig, "set_rig_mode", {Value::string("RADE2")});
        auto audio = f.rig->openAudio(48'000);
        const std::vector<std::int16_t> speech = speechSample();
        std::atomic<bool> feeding{true};
        std::thread feeder([&] {
            std::size_t at = 0;
            auto due = std::chrono::steady_clock::now();
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++at) {
                    const std::int16_t v = speech[at % speech.size()];
                    pcm[2 * i] = char(v & 0xFF);
                    pcm[2 * i + 1] = char((v >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        const auto start = std::chrono::steady_clock::now();
        std::string heard;
        double heardS = 0.0;
        while (heard.empty() && std::chrono::steady_clock::now() - start < std::chrono::seconds(25)) {
            listen(*audio, 0.2);
            heard = call(*f.rig, "rade_status").get("callsign").asString();
            heardS = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        }
        const Value st = call(*f.rig, "rade_status");
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        for (int i = 0; i < 100 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        feeding = false;
        feeder.join();
        audio->close();
        qInfo("RADE V2 im Rig: Rufzeichen \"%s\" nach %.1f s, SNR %.1f dB", heard.c_str(), heardS,
              st.get("snr_db").asDouble());
        QCOMPARE(heard, std::string("DL1EGL"));
        QVERIFY(st.get("callsign_count").asInt() >= 1);
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
    }

    // The catching aid of RADE V2 in the whole receive path: the own downlink
    // comes back 50 Hz off. Without the aid nothing locks; with it the reception
    // jumps, while VFO and transmit frequency stay.
    void radeFanghilfeImRig() {
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        Fixture f(45.0, 0.0, true, 0.0, {}, {{"rade_callsign", "DL1EGL"}});
        call(*f.rig, "open");
        const std::int64_t dial = std::int64_t(kDial + 20'000.0);
        call(*f.rig, "set_frequency", {Value::integer(dial)});
        f.backend->setTransponderEcho(0.05, 0.27, 50.0);
        call(*f.rig, "set_rig_mode", {Value::string("RADE2")});
        auto audio = f.rig->openAudio(48'000);
        const std::vector<std::int16_t> speech = speechSample();
        std::atomic<bool> feeding{true};
        std::thread feeder([&] {
            std::size_t at = 0;
            auto due = std::chrono::steady_clock::now();
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++at) {
                    const std::int16_t v = speech[at % speech.size()];
                    pcm[2 * i] = char(v & 0xFF);
                    pcm[2 * i + 1] = char((v >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        const double uplink = call(*f.rig, "tx_frequency_hz").asDouble();
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        const auto status = [&](const char* key) { return call(*f.rig, "rade_status").get(key); };
        const auto waitFor = [&](double seconds, const auto& done) {
            const auto start = std::chrono::steady_clock::now();
            while (!done() && std::chrono::steady_clock::now() - start < std::chrono::duration<double>(seconds)) {
                listen(*audio, 0.1);
            }
            return done();
        };
        const bool hinted = waitFor(10.0, [&] { return status("mistune").asInt() == 1; });
        listen(*audio, 1.0);
        const bool syncOff = status("sync").asBool();
        call(*f.rig, "set_rade_catch", {Value::boolean(true)});
        const auto start = std::chrono::steady_clock::now();
        const bool syncOn = waitFor(10.0, [&] { return status("sync").asBool(); });
        const double lockS = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        listen(*audio, 1.0);
        const double offset = status("freq_offset_hz").asDouble();
        const double caught = status("catch_hz").asDouble();
        const bool heard = waitFor(15.0, [&] { return status("callsign").asString() == "DL1EGL"; });
        const double uplinkAfter = call(*f.rig, "tx_frequency_hz").asDouble();
        const std::int64_t dialAfter = call(*f.rig, "read_state").get("freq_hz").asInt();
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        for (int i = 0; i < 100 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        feeding = false;
        feeder.join();
        audio->close();
        qInfo("Fanghilfe im Rig: Sync %.1f s nach dem Einschalten, Ablage %.1f Hz", lockS, offset);
        QVERIFY(hinted);
        QVERIFY(!syncOff);
        QVERIFY(syncOn);
        QCOMPARE(caught, 60.0);
        QVERIFY2(std::abs(offset - 50.0) < 5.0, qPrintable(QString::number(offset)));
        QVERIFY(heard);
        QCOMPARE(uplinkAfter, uplink);
        QCOMPARE(dialAfter, dial);
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
    }

    void radeImRig() {
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        QCOMPARE(call(*f.rig, "rade_status").get("active").asBool(), false);
        call(*f.rig, "set_rig_mode", {Value::string("RADE2")});
        QCOMPARE(call(*f.rig, "rade_status").get("version").asInt(), std::int64_t(2));
        // Nothing received yet: no callsign, none decoded.
        QCOMPARE(call(*f.rig, "rade_status").get("callsign").asString(), std::string());
        QCOMPARE(call(*f.rig, "rade_status").get("callsign_count").asInt(), std::int64_t(0));
        call(*f.rig, "set_rig_mode", {Value::string("RADE")});
        Value st = call(*f.rig, "rade_status");
        QVERIFY(st.get("active").asBool());
        QCOMPARE(st.get("version").asInt(), std::int64_t(1));
        // Audio keeps running (silence as long as nothing is locked).
        auto audio = f.rig->openAudio(48'000);
        QVERIFY(!listen(*audio, 0.5).empty());
        // Diagnostics: blocks at the receiver input, without dropouts.
        st = call(*f.rig, "rade_status");
        QVERIFY2(st.get("blocks").asInt() > 0, std::to_string(st.get("blocks").asInt()).c_str());
        QVERIFY(st.get("block_min").asInt() > 0);
        QVERIFY(st.get("block_max").asInt() >= st.get("block_min").asInt());
        QCOMPARE(st.get("gaps").asInt(), std::int64_t(0));
        QVERIFY(st.get("longest_pause_ms").asDouble() > 0.0);
        // RADE needs 16 kHz.
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "submit_tx_audio",
                                                         {Value::bytes(std::string(640, '\0')), Value::integer(8000)}));

        std::atomic<bool> feeding{true};
        std::thread feeder([&] {
            std::int64_t n = 0;
            auto due = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++n) {
                    const double t = double(n) / 16000.0;
                    const double v = 6000.0 * std::sin(2.0 * std::numbers::pi * 220.0 * t) *
                                     (0.6 + 0.4 * std::sin(2.0 * std::numbers::pi * 3.0 * t));
                    const auto s16 = static_cast<std::int16_t>(v);
                    pcm[2 * i] = char(s16 & 0xFF);
                    pcm[2 * i + 1] = char((s16 >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        std::vector<std::complex<float>> block;
        {
            std::lock_guard lock(f.txMutex);
            block = f.txLast;
        }
        QVERIFY(!block.empty());
        // Where the modem tone lies: uplink + 1062 to 1875 Hz minus TX LO.
        const double rate = 1'344'000.0;
        const double lo = core::Config().effectiveTxLoHz();
        const double base = qo100::downlinkToUplink(kDial) - lo;
        std::vector<std::complex<double>> x(block.begin(), block.end());
        double total = 0.0;
        for (const auto& v : x) {
            total += std::norm(v);
        }
        const auto band = [&](double from, double to) {
            double sum = 0.0;
            for (double hz = from; hz <= to; hz += 25.0) {
                std::complex<double> acc(0.0, 0.0);
                for (std::size_t n = 0; n < x.size(); ++n) {
                    acc += x[n] * std::polar(1.0, -2.0 * std::numbers::pi * (base + hz) * double(n) / rate);
                }
                sum += std::norm(acc);
            }
            return sum;
        };
        // The carriers lie between 1062 and 1875 Hz; next to them, equally wide, almost nothing.
        const double inside = band(1'050.0, 1'900.0);
        const double beside = band(2'600.0, 3'450.0) + band(-1'000.0, -150.0);
        const double inBand = inside / std::max(beside, 1e-30);
        // A block is only 12 ms; depending on the position in the OFDM frame 30 to 150 times.
        QVERIFY2(inBand > 10.0, qPrintable(QString::number(inBand)));
        QVERIFY(total > 0.0);
        // Release: the PTT does not drop immediately, only after the end-of-over frame.
        const auto released = std::chrono::steady_clock::now();
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        QVERIFY(f.rig->transmitting());
        for (int i = 0; i < 100 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        const double fallS = std::chrono::duration<double>(std::chrono::steady_clock::now() - released).count();
        feeding = false;
        feeder.join();
        QVERIFY(!f.rig->transmitting());
        QVERIFY2(fallS > 0.1 && fallS < 4.0, qPrintable(QString::number(fallS)));
        qInfo("RADE im Rig: Modemton im Band %.0f-fach ueber daneben, PTT faellt %.2f s nach dem Loslassen", inBand,
              fallS);
        audio->close();
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        QCOMPARE(call(*f.rig, "rade_status").get("active").asBool(), false);
    }

    // Does the end-of-over frame (EOO) get out completely before the PTT
    // drops? The transmission is recorded and sent through an RX chain
    // with RADE decoder. Reason: via the satellite the EOO was missing on the PC
    // (decoder SNR -3 to -10 dB), on the Pi at -3 dB it was not. Result:
    // without noise it always arrives. With STYX_EOO_SWEEP=1 a noise series
    // runs: the EOO flips at a decoder SNR of about -3 dB, locking
    // holds down to about -5 dB - a limit of RADE, not a bug here.
    void radeEndOfOverReachesAir() {
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        call(*f.rig, "set_rig_mode", {Value::string("RADE")});
        std::atomic<bool> feeding{true};
        std::thread feeder([&] {
            std::int64_t n = 0;
            auto due = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++n) {
                    const double t = double(n) / 16000.0;
                    const double v = 6000.0 * std::sin(2.0 * std::numbers::pi * 220.0 * t) *
                                     (0.6 + 0.4 * std::sin(2.0 * std::numbers::pi * 3.0 * t));
                    const auto s16 = static_cast<std::int16_t>(v);
                    pcm[2 * i] = char(s16 & 0xFF);
                    pcm[2 * i + 1] = char((s16 >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = true;
        }
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        feeding = false;
        feeder.join();
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        for (int i = 0; i < 100 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        QVERIFY(!f.rig->transmitting());
        std::vector<std::complex<float>> air;
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = false;
            air.swap(f.txAll);
        }
        QVERIFY(!air.empty());
        // Then one second of silence, as reception via the satellite continues.
        const double rate = 1'344'000.0;
        air.resize(air.size() + std::size_t(rate), std::complex<float>(0.0f, 0.0f));

        const core::Config cfg;
        const double base = qo100::downlinkToUplink(kDial) - cfg.effectiveTxLoHz();
        double power = 0.0;
        std::size_t loud = 0;
        for (const auto& v : air) {
            if (std::norm(v) > 0.0f) {
                power += double(std::norm(v));
                ++loud;
            }
        }
        power /= double(std::max<std::size_t>(loud, 1));
        // Noise over the whole rate; in the 3 kHz channel the ratio is 26.5 dB higher.
        const std::vector<double> snrs = qEnvironmentVariableIsSet("STYX_EOO_SWEEP")
                                             ? std::vector<double>{99.0,  -24.0, -28.0, -30.0, -31.0,
                                                                   -32.0, -33.0, -34.0, -36.0}
                                             : std::vector<double>{99.0};
        int eooClean = 0;
        bool syncClean = false;
        for (double snr : snrs) {
            std::mt19937 gen(7);
            std::normal_distribution<float> nd(0.0f, 1.0f);
            const float sigma = snr > 90.0 ? 0.0f : float(std::sqrt(power / std::pow(10.0, snr / 10.0) / 2.0));
            dsp::RxChain chain(rate, qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - base, cfg, "RADE");
            chain.tune(kDial, 0.0);
            auto decoder = std::make_shared<dsp::rade::RadeReceiver>(48'000, 1);
            chain.setVoiceDecoder([decoder](const dsp::FVec& a) { return (*decoder)(a); });
            bool synced = false;
            double snrSum = 0.0;
            int snrCount = 0;
            const std::size_t step = 16'128; // 12 ms
            for (std::size_t i = 0; i < air.size(); i += step) {
                dsp::CVec blk(air.begin() + std::ptrdiff_t(i),
                              air.begin() + std::ptrdiff_t(std::min(air.size(), i + step)));
                if (sigma > 0.0f) {
                    for (auto& v : blk) {
                        v += std::complex<float>(sigma * nd(gen), sigma * nd(gen));
                    }
                }
                chain(blk);
                const dsp::rade::Status s = decoder->status();
                if (s.sync) {
                    synced = true;
                    if (s.snrDb != 0.0) {
                        snrSum += s.snrDb;
                        ++snrCount;
                    }
                }
            }
            const dsp::rade::Status st = decoder->status();
            qInfo("RADE-Abschluss bei %+.0f dB (Kanal %+.1f dB): eingerastet %d, SNR im Mittel %.1f dB, EOO %d", snr,
                  snr + 26.5, int(synced), snrCount ? snrSum / snrCount : 0.0, st.eooCount);
            if (snr > 90.0) {
                eooClean = st.eooCount;
                syncClean = synced;
            }
        }
        QVERIFY(syncClean);
        QVERIFY2(eooClean >= 1, "Abschlussrahmen nicht erkannt");
    }

    // Speech quality like the cross-check in PlutoTRX (correlation 0.985):
    // the same speech once only through RADE (reference), once through transmitter, air
    // and RX chain of the rig. Reported: "RADE cannot be
    // understood". Runs with factory settings and with the user's TX settings
    // (compressor, clipping 9 dB, presence 9 dB, high-pass 300 Hz); in addition,
    // what noise reduction and AGC in reception would do.
    // STYX_SPEECH=<wav, 16 kHz mono> takes real speech instead of the artificial one.
    // Cross-check with PlutoTRX: STYX_RADE_FROM=<folder> with
    // py_tx_v1/v2.cf32 and .json (transmission from PlutoTRX). The RX chain
    // of StyXmtr listens to it as in the rig.
    // RADE test on QO-100: on the Mac the RADE receiver locked 12 s after
    // the signal and reported the end of over 12 s too late, although the
    // I/Q recording shows the signal on time. STYX_RADE_REPLAY=<recording.iq>,
    // STYX_RADE_REPLAY_DIAL=<Hz>, STYX_RADE_REPLAY_S=<seconds>: the recording
    // at pace through the whole rig, and per quarter second what the receiver reports.
    // STYX_RADE_REPLAY_TX=<from>,<to> (recording seconds): in between the
    // rig itself transmits RADE as on the Mac (full duplex). STYX_RADE_REPLAY_WAV=<file>:
    // the received audio (48 kHz) as WAV. STYX_RADE_REPLAY_CAL=<gain_db>,<noise_dbfs_per_hz>:
    // the calibration as in the app (applyStation). STYX_RADE_REPLAY_RX=
    // key=value,...: RX settings as in the INI ([rx_settings]).
    void radeReplay() {
        const QString path = qEnvironmentVariable("STYX_RADE_REPLAY");
        if (path.isEmpty()) {
            QSKIP("STYX_RADE_REPLAY nicht gesetzt");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFile metaFile(path + QStringLiteral(".json"));
        QVERIFY(metaFile.open(QIODevice::ReadOnly));
        const QJsonObject meta = QJsonDocument::fromJson(metaFile.readAll()).object();
        const double rate = meta.value(QStringLiteral("sample_rate_hz")).toDouble();
        const double dial = qEnvironmentVariable("STYX_RADE_REPLAY_DIAL").toDouble();
        const double seconds = qEnvironmentVariable("STYX_RADE_REPLAY_S", QStringLiteral("110")).toDouble();
        const QStringList txWindow = qEnvironmentVariable("STYX_RADE_REPLAY_TX").split(QLatin1Char(','));
        const bool withTx = txWindow.size() == 2;
        const double txFrom = withTx ? txWindow[0].toDouble() : 0.0;
        const double txTo = withTx ? txWindow[1].toDouble() : 0.0;
        ReplayBackend* replay = nullptr;
        Value config = Value::map();
        config.set("uri", Value::string("synth:"));
        // STYX_RADE_REPLAY_CONFIG='{"rx_sample_rate_hz": 768000, ...}': further configuration.
        {
            const QJsonObject extra =
                QJsonDocument::fromJson(qEnvironmentVariable("STYX_RADE_REPLAY_CONFIG").toUtf8()).object();
            for (auto it = extra.begin(); it != extra.end(); ++it) {
                config.set(it.key().toStdString(), it.value().isString()
                                                       ? Value::string(it.value().toString().toStdString())
                                                       : Value::number(it.value().toDouble()));
            }
        }
        if (const QStringList cal = qEnvironmentVariable("STYX_RADE_REPLAY_CAL").split(QLatin1Char(','));
            cal.size() == 2) {
            config.set("rx_gain_db", Value::number(cal[0].toDouble()));
            config.set("rx_gain_mode", Value::string("manual"));
            config.set("noise_floor_dbfs_per_hz", Value::number(cal[1].toDouble()));
            config.set("noise_floor_gain_db", Value::number(cal[0].toDouble()));
            config.set("noise_floor_rate_hz", Value::number(rate));
        }
        auto rig = std::make_shared<rig::PlutoRig>(
            core::Config::fromDict(config), withTx, [](Value) {},
            [&](const core::Config&) -> std::unique_ptr<device::Backend> {
                auto b = std::make_unique<ReplayBackend>(path, meta.value(QStringLiteral("full_scale")).toDouble());
                replay = b.get();
                return b;
            });
        call(*rig, "open");
        call(*rig, "set_frequency", {Value::integer(std::int64_t(dial))});
        call(*rig, "set_rig_mode", {Value::string("RADE")});
        for (const QString& pair :
             qEnvironmentVariable("STYX_RADE_REPLAY_RX").split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString key = pair.section(QLatin1Char('='), 0, 0);
            const QString value = pair.section(QLatin1Char('='), 1);
            bool number = false;
            const double v = value.toDouble(&number);
            call(*rig, "set_rx",
                 {Value::string(key.toStdString()), number ? Value::number(v) : Value::string(value.toStdString())});
        }
        qInfo("Empfang: %s", wire::writeJson(call(*rig, "rx_settings")).c_str());
        QVERIFY(replay != nullptr);
        auto audio = rig->openAudio(48'000);
        // Transmit in its own thread, at the 20 ms pace like the app's microphone.
        std::atomic<bool> stop{false};
        std::thread sender;
        if (withTx) {
            sender = std::thread([&] {
                const std::vector<std::int16_t> speech = speechSample();
                std::size_t at = 0;
                bool keyed = false;
                auto due = std::chrono::steady_clock::now();
                while (!stop) {
                    const double t = double(replay->samples_.load()) / rate;
                    const bool want = t >= txFrom && t < txTo;
                    if (want != keyed) {
                        call(*rig, "set_ptt", {Value::boolean(want)});
                        keyed = want;
                        qInfo("Aufnahme %6.2f s: PTT %d", t, int(want));
                    }
                    if (keyed) {
                        std::string pcm;
                        for (int k = 0; k < 320; ++k) {
                            const std::int16_t v = speech[at++ % speech.size()];
                            pcm.push_back(char(v & 0xFF));
                            pcm.push_back(char((v >> 8) & 0xFF));
                        }
                        call(*rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                    }
                    due += std::chrono::milliseconds(20);
                    std::this_thread::sleep_until(due);
                }
                if (keyed) {
                    call(*rig, "set_ptt", {Value::boolean(false)});
                }
            });
        }
        std::string heard;
        bool sync = false;
        std::int64_t eoo = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        auto next = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() < end) {
            heard += audio->readRx(0.05);
            if (std::chrono::steady_clock::now() < next) {
                continue;
            }
            next += std::chrono::milliseconds(250);
            const Value st = call(*rig, "rade_status");
            const double t = double(replay->samples_.load()) / rate;
            const bool s = st.get("sync").asBool();
            const std::int64_t e = st.get("eoo_count").asInt();
            if (s != sync || e != eoo) {
                qInfo("Aufnahme %6.2f s: Sync %d, EOO %lld, SNR %.1f dB, Ablage %.1f Hz, FIFO %.0f ms", t, int(s),
                      static_cast<long long>(e), st.get("snr_db").asDouble(), st.get("freq_offset_hz").asDouble(),
                      st.get("fifo_ms").asDouble());
                sync = s;
                eoo = e;
            }
        }
        stop = true;
        if (sender.joinable()) {
            sender.join();
        }
        if (const QString wav = qEnvironmentVariable("STYX_RADE_REPLAY_WAV"); !wav.isEmpty()) {
            QFile out(wav);
            QVERIFY(out.open(QIODevice::WriteOnly));
            QByteArray head("RIFF");
            const auto le32 = [](quint32 v) { return QByteArray(reinterpret_cast<const char*>(&v), 4); };
            const auto le16 = [](quint16 v) { return QByteArray(reinterpret_cast<const char*>(&v), 2); };
            head += le32(quint32(36 + heard.size())) + "WAVEfmt " + le32(16) + le16(1) + le16(1) + le32(48000) +
                    le32(96000) + le16(2) + le16(16) + "data" + le32(quint32(heard.size()));
            out.write(head);
            out.write(heard.data(), qint64(heard.size()));
        }
        const Value st = call(*rig, "stream_status");
        qInfo("Strom: spaete RX-Bloecke %lld, TX-Unterlaeufe %lld, TX-Luecken %lld, DSP verworfen %lld",
              static_cast<long long>(st.get("late_buffers").asInt()),
              static_cast<long long>(
                  st.get("tx_underflows").kind() == Value::Kind::Int ? st.get("tx_underflows").asInt() : -1),
              static_cast<long long>(
                  st.get("tx_gaps_device").kind() == Value::Kind::Int ? st.get("tx_gaps_device").asInt() : -1),
              static_cast<long long>(st.get("dsp_dropped").kind() == Value::Kind::Int ? st.get("dsp_dropped").asInt()
                                                                                      : -1));
        const Value bs = call(*rig, "beacon_status");
        qInfo("Ende bei Aufnahme %.1f s; Bake: %s", double(replay->samples_.load()) / rate,
              bs.get("locked").kind() == Value::Kind::Bool && bs.get("locked").asBool() ? "eingerastet"
                                                                                        : "nicht eingerastet");
        rig->close();
    }

    void radeFromPlutoTrx() {
        const QByteArray dir = qgetenv("STYX_RADE_FROM");
        if (dir.isEmpty()) {
            QSKIP("STYX_RADE_FROM nicht gesetzt");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        for (int version : {1, 2}) {
            const QString stem = QString::fromLocal8Bit(dir) + QStringLiteral("/py_tx_v%1").arg(version);
            QFile meta(stem + QStringLiteral(".json"));
            QFile data(stem + QStringLiteral(".cf32"));
            if (!meta.open(QIODevice::ReadOnly) || !data.open(QIODevice::ReadOnly)) {
                continue;
            }
            const QJsonObject m = QJsonDocument::fromJson(meta.readAll()).object();
            const double rate = m.value(QStringLiteral("rate_hz")).toDouble();
            const double zero = m.value(QStringLiteral("usb_zero_hz")).toDouble();
            const double dial = m.value(QStringLiteral("dial_hz")).toDouble();
            const QByteArray raw = data.readAll();
            dsp::CVec iq(std::size_t(raw.size()) / sizeof(dsp::cf));
            std::memcpy(iq.data(), raw.constData(), iq.size() * sizeof(dsp::cf));
            const core::Config cfg;
            dsp::RxChain chain(rate, qo100::downlinkToIf(dial, cfg.number("lnb_lo_hz")) - zero, cfg,
                               version == 2 ? "RADE2" : "RADE");
            chain.tune(dial, 0.0);
            auto decoder = std::make_shared<dsp::rade::RadeReceiver>(48'000, version);
            chain.setVoiceDecoder([decoder](const dsp::FVec& a) { return (*decoder)(a); });
            bool synced = false;
            std::size_t loud = 0;
            for (std::size_t i = 0; i < iq.size(); i += 16'128) {
                const dsp::CVec blk(iq.begin() + std::ptrdiff_t(i),
                                    iq.begin() + std::ptrdiff_t(std::min(iq.size(), i + 16'128)));
                for (float v : chain(blk)) {
                    loud += std::abs(v) > 1e-4f ? 1 : 0;
                }
                synced = synced || decoder->status().sync;
            }
            qInfo("PlutoTRX-Aussendung V%d durch die Empfangskette von StyXmtr: Sync %d, EOO %d, hoerbar %.2f s",
                  version, int(synced), decoder->status().eooCount, double(loud) / 48'000.0);
        }
    }

    void radeSpeechThroughRig_data() {
        QTest::addColumn<int>("version");
        QTest::addColumn<bool>("userTx");
        QTest::newRow("V1 Werk") << 1 << false;
        QTest::newRow("V1 Sendeeinstellungen Nutzer") << 1 << true;
        QTest::newRow("V2 Werk") << 2 << false;
    }
    void radeSpeechThroughRig() {
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(int, version);
        QFETCH(bool, userTx);
        const std::vector<std::int16_t> speech = speechSample();
        // Reference: only RADE, without rig and without air.
        std::vector<double> reference;
        {
            dsp::rade::RadeTx tx(version);
            dsp::FVec modem = tx.speech(speech);
            const dsp::FVec tail = tx.finish();
            modem.insert(modem.end(), tail.begin(), tail.end());
            modem.resize(modem.size() + 8'000, 0.0f);
            dsp::rade::RadeRx rx(version);
            for (std::size_t i = 0; i < modem.size(); i += 960) {
                const dsp::FVec part(modem.begin() + std::ptrdiff_t(i),
                                     modem.begin() + std::ptrdiff_t(std::min(modem.size(), i + 960)));
                for (float v : rx.process(part)) {
                    reference.push_back(v);
                }
            }
        }
        QVERIFY(reference.size() > 16'000);
        // Step by step: (a) the same modem tone decoded directly once more, (b) brought to
        // 48 kHz and through the chain's receiver (RadeReceiver).
        {
            dsp::rade::RadeTx tx(version);
            dsp::FVec modem = tx.speech(speech);
            const dsp::FVec tail = tx.finish();
            modem.insert(modem.end(), tail.begin(), tail.end());
            modem.resize(modem.size() + 8'000, 0.0f);
            std::vector<double> again;
            dsp::rade::RadeRx rx(version);
            for (std::size_t i = 0; i < modem.size(); i += 960) {
                const dsp::FVec part(modem.begin() + std::ptrdiff_t(i),
                                     modem.begin() + std::ptrdiff_t(std::min(modem.size(), i + 960)));
                for (float v : rx.process(part)) {
                    again.push_back(v);
                }
            }
            dsp::Interpolator up(8'000.0, 6, 3'500.0);
            dsp::CVec m(modem.size());
            for (std::size_t i = 0; i < modem.size(); ++i) {
                m[i] = dsp::cf(modem[i], 0.0f);
            }
            const dsp::CVec m48 = up(m);
            dsp::rade::RadeReceiver receiver(48'000, version);
            std::vector<double> viaReceiver;
            for (std::size_t i = 0; i < m48.size(); i += 576) {
                dsp::FVec part;
                for (std::size_t k = i; k < std::min(m48.size(), i + 576); ++k) {
                    part.push_back(m48[k].real());
                }
                const dsp::FVec out = receiver(part);
                viaReceiver.insert(viaReceiver.end(), out.begin(), out.end());
            }
            // The same speech started a bit (20 ms) later: framed differently.
            {
                const std::vector<std::int16_t> later(speech.begin() + 320, speech.end());
                dsp::rade::RadeTx tx2(version);
                dsp::FVec modem2 = tx2.speech(later);
                const dsp::FVec tail2 = tx2.finish();
                modem2.insert(modem2.end(), tail2.begin(), tail2.end());
                modem2.resize(modem2.size() + 8'000, 0.0f);
                std::vector<double> shifted;
                dsp::rade::RadeRx rx2(version);
                for (std::size_t i = 0; i < modem2.size(); i += 960) {
                    const dsp::FVec part(modem2.begin() + std::ptrdiff_t(i),
                                         modem2.begin() + std::ptrdiff_t(std::min(modem2.size(), i + 960)));
                    for (float v : rx2.process(part)) {
                        shifted.push_back(v);
                    }
                }
                qInfo("RADE V%d Stufen: 20 ms spaeter angefangen (anders gerahmt) %.3f", version,
                      alignedCorrelation(reference, shifted));
            }
            qInfo("RADE V%d Stufen: zweimal direkt %.3f, ueber RadeReceiver (48 kHz) %.3f", version,
                  alignedCorrelation(reference, again), alignedCorrelation(reference, to16k(viaReceiver)));
        }

        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        call(*f.rig, "set_rig_mode", {Value::string(version == 2 ? "RADE2" : "RADE")});
        if (userTx) {
            call(*f.rig, "set_tx", {Value::string("compressor"), Value::boolean(true)});
            call(*f.rig, "set_tx", {Value::string("comp_level"), Value::integer(6)});
            call(*f.rig, "set_tx", {Value::string("tx_clip"), Value::integer(9)});
            call(*f.rig, "set_tx", {Value::string("tx_presence"), Value::number(9.0)});
            call(*f.rig, "set_tx", {Value::string("tx_highpass"), Value::string("300")});
        }
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = true;
        }
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        // Only speak once the rig transmits: before that it discards the audio, and the
        // encoder framed the speech differently from the reference (20 ms later: 0.85).
        for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        QVERIFY(f.rig->transmitting());
        // transmitting() holds from keyOn; the rig accepts speech only after radeNewOver.
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        auto due = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < speech.size(); i += 320) {
            std::string pcm;
            for (std::size_t k = i; k < std::min(speech.size(), i + 320); ++k) {
                pcm.push_back(char(speech[k] & 0xFF));
                pcm.push_back(char((speech[k] >> 8) & 0xFF));
            }
            call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
            due += std::chrono::milliseconds(20);
            std::this_thread::sleep_until(due);
        }
        {
            const Value st = call(*f.rig, "stream_status");
            std::string line;
            for (std::size_t k = 0; k < st.keys().size(); ++k) {
                const std::string& key = st.keys()[k];
                if (key.find("tx") != std::string::npos && st.items()[k].isNumber()) {
                    line += key + "=" + std::to_string(st.items()[k].asDouble()) + " ";
                }
            }
            qInfo("RADE V%d Sendestrom: %s", version, line.c_str());
        }
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        for (int i = 0; i < 100 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::vector<std::complex<float>> air;
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = false;
            air.swap(f.txAll);
        }
        QVERIFY(!air.empty());
        const double rate = 1'344'000.0;
        air.resize(air.size() + std::size_t(rate), std::complex<float>(0.0f, 0.0f));
        const core::Config cfg;
        const double base = qo100::downlinkToUplink(kDial) - cfg.effectiveTxLoHz();
        // Gaps in the transmission: stretches of nothing but zeros between start and end.
        {
            std::size_t first = air.size(), last = 0;
            for (std::size_t i = 0; i < air.size(); ++i) {
                if (std::norm(air[i]) > 0.0f) {
                    first = std::min(first, i);
                    last = i;
                }
            }
            int gaps = 0;
            std::size_t run = 0, longest = 0;
            std::string where;
            for (std::size_t i = first; i <= last && i < air.size(); ++i) {
                if (std::norm(air[i]) == 0.0f) {
                    ++run;
                } else {
                    if (run >= 20) {
                        ++gaps;
                        if (gaps <= 30) {
                            where += QString::number(double(i - run - first) / rate, 'f', 3).toStdString() + "s/" +
                                     std::to_string(run) + " ";
                        }
                    }
                    longest = std::max(longest, run);
                    run = 0;
                }
            }
            qInfo("RADE V%d Aussendung: %.2f s, Luecken ab 20 Werten: %d, laengste %.1f ms: %s", version,
                  double(last - first) / rate, gaps, 1000.0 * double(longest) / rate, where.c_str());
        }
        // Cross-check with PlutoTRX: STYX_RADE_DUMP=<folder> stores the
        // transmission as complex64, plus rate and position of USB zero. Python
        // then listens to it with its RX chain.
        if (const QByteArray dir = qgetenv("STYX_RADE_DUMP"); !dir.isEmpty() && !userTx) {
            const QString stem = QString::fromLocal8Bit(dir) + QStringLiteral("/cpp_tx_v%1").arg(version);
            QFile data(stem + QStringLiteral(".cf32"));
            QVERIFY(data.open(QIODevice::WriteOnly));
            data.write(reinterpret_cast<const char*>(air.data()), qint64(air.size() * sizeof(air[0])));
            QFile meta(stem + QStringLiteral(".json"));
            QVERIFY(meta.open(QIODevice::WriteOnly));
            meta.write(QStringLiteral(R"({"rate_hz": %1, "usb_zero_hz": %2, "version": %3, "dial_hz": %4})")
                           .arg(rate, 0, 'f', 1)
                           .arg(base, 0, 'f', 3)
                           .arg(version)
                           .arg(double(kDial), 0, 'f', 0)
                           .toUtf8());
        }
        // Counter-check reception: the same modem tone put cleanly on the air (without transmitter).
        if (!userTx) {
            dsp::rade::RadeTx tx(version);
            dsp::FVec modem = tx.speech(speech);
            const dsp::FVec tail = tx.finish();
            modem.insert(modem.end(), tail.begin(), tail.end());
            modem.resize(modem.size() + 8'000, 0.0f);
            dsp::CVec m(modem.size());
            for (std::size_t i = 0; i < modem.size(); ++i) {
                m[i] = dsp::cf(modem[i], 0.0f);
            }
            dsp::Interpolator to48(8'000.0, 6, 3'500.0);
            dsp::Interpolator toRf(48'000.0, 28, 4'000.0);
            const dsp::CVec rf = toRf(to48(m));
            std::vector<std::complex<float>> clean(rf.size());
            for (std::size_t n = 0; n < rf.size(); ++n) {
                clean[n] = rf[n] *
                           std::complex<float>(std::polar(1.0, 2.0 * std::numbers::pi * base * double(n) / rate));
            }
            dsp::RxChain chain(rate, qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - base, cfg,
                               version == 2 ? "RADE2" : "RADE");
            chain.tune(kDial, 0.0);
            auto decoder = std::make_shared<dsp::rade::RadeReceiver>(48'000, version);
            chain.setVoiceDecoder([decoder](const dsp::FVec& a) { return (*decoder)(a); });
            std::vector<double> heard;
            for (std::size_t i = 0; i < clean.size(); i += 16'128) {
                dsp::CVec blk(clean.begin() + std::ptrdiff_t(i),
                              clean.begin() + std::ptrdiff_t(std::min(clean.size(), i + 16'128)));
                const dsp::FVec out = chain(blk);
                heard.insert(heard.end(), out.begin(), out.end());
            }
            qInfo("RADE V%d Gegenprobe: sauberer Modemton durch die Empfangskette %.3f", version,
                  alignedCorrelation(reference, to16k(heard)));
            // TX chain alone (without rig, without real time): like TxAudioFeed at 48 kHz,
            // then dsp::TxChain in USB with the data passband, then the RX chain.
            dsp::Interpolator feedUp(8'000.0, 6, 3'400.0);
            const dsp::CVec m48 = feedUp(m);
            dsp::TxChain txc(rate, cfg.effectiveTxLoHz(), "USB", cfg);
            txc.setPassband(100.0, 2'800.0, "wide");
            txc.audio().setCompLevel(0);
            txc.audio().setClip(0.0);
            txc.audio().setPresence(0.0);
            txc.tune(kDial);
            std::vector<std::complex<float>> sent;
            // STYX_TX_RAGGED=1: changing chunk sizes as in the rig (txDemand).
            const bool ragged = qEnvironmentVariableIsSet("STYX_TX_RAGGED");
            std::mt19937 sizes(3);
            for (std::size_t i = 0; i < m48.size();) {
                const std::size_t len = ragged ? std::size_t(96 * (1 + sizes() % 12)) : 576;
                dsp::FVec part;
                for (std::size_t k = i; k < std::min(m48.size(), i + len); ++k) {
                    part.push_back(m48[k].real());
                }
                i += len;
                const dsp::CVec iq = txc(part);
                sent.insert(sent.end(), iq.begin(), iq.end());
            }
            sent.resize(sent.size() + std::size_t(rate), std::complex<float>(0.0f, 0.0f));
            dsp::RxChain chain2(rate, qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - base, cfg,
                                version == 2 ? "RADE2" : "RADE");
            chain2.tune(kDial, 0.0);
            auto decoder2 = std::make_shared<dsp::rade::RadeReceiver>(48'000, version);
            chain2.setVoiceDecoder([decoder2](const dsp::FVec& a) { return (*decoder2)(a); });
            std::vector<double> heard2;
            for (std::size_t i = 0; i < sent.size(); i += 16'128) {
                dsp::CVec blk(sent.begin() + std::ptrdiff_t(i),
                              sent.begin() + std::ptrdiff_t(std::min(sent.size(), i + 16'128)));
                const dsp::FVec out = chain2(blk);
                heard2.insert(heard2.end(), out.begin(), out.end());
            }
            qInfo("RADE V%d Gegenprobe: Sendekette allein, dann Empfang %.3f (ALC %s)", version,
                  alignedCorrelation(reference, to16k(heard2)), txc.alc() ? "an" : "aus");
        }

        // Reception as in the rig in RADE: noise reduction off (DATA_MEMO) - and for
        // comparison with noise reduction, as after restoring remembered USB values.
        for (const bool nrOn : {false, true}) {
            if (nrOn && userTx) {
                break;
            }
            dsp::RxChain chain(rate, qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - base, cfg,
                               version == 2 ? "RADE2" : "RADE");
            chain.tune(kDial, 0.0);
            chain.setNr(nrOn ? 50.0 : 0.0);
            auto decoder = std::make_shared<dsp::rade::RadeReceiver>(48'000, version);
            chain.setVoiceDecoder([decoder](const dsp::FVec& a) { return (*decoder)(a); });
            std::vector<double> heard;
            const std::size_t step = 16'128;
            bool wasSync = false;
            std::string syncLog;
            for (std::size_t i = 0; i < air.size(); i += step) {
                dsp::CVec blk(air.begin() + std::ptrdiff_t(i),
                              air.begin() + std::ptrdiff_t(std::min(air.size(), i + step)));
                const dsp::FVec out = chain(blk);
                heard.insert(heard.end(), out.begin(), out.end());
                const bool sync = decoder->status().sync;
                if (sync != wasSync) {
                    syncLog += (sync ? "+" : "-") + QString::number(double(i) / rate, 'f', 2).toStdString() + "s ";
                    wasSync = sync;
                }
            }
            const double corr = alignedCorrelation(reference, to16k(heard));
            qInfo("RADE V%d %s, Empfang %s: Korrelation mit dem Bezug %.3f, EOO %d, Sync %s", version,
                  userTx ? "mit Sendeeinstellungen des Nutzers" : "Werkseinstellung",
                  nrOn ? "mit NR 50 %" : "wie im Rig", corr, decoder->status().eooCount, syncLog.c_str());
            // Even with noise reduction set: in RADE it does not run.
            QVERIFY2(corr > 0.9, qPrintable(QString::number(corr)));
        }
    }

    // In the data modes the noise reduction never runs: a modem tone
    // (here three tones with noise) comes out the same with and without NR; in USB not.
    void dataModesSkipNoiseReduction() {
        const core::Config cfg;
        const double rate = 1'344'000.0;
        const double lo = qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - 100'000.0;
        const double base = qo100::downlinkToIf(kDial, cfg.number("lnb_lo_hz")) - lo;
        std::mt19937 gen(5);
        std::normal_distribution<float> noise(0.0f, 0.02f);
        std::vector<std::complex<float>> air(std::size_t(rate * 1.5));
        for (std::size_t n = 0; n < air.size(); ++n) {
            const double t = double(n) / rate;
            std::complex<double> v(0.0, 0.0);
            for (const double hz : {700.0, 1500.0, 2100.0}) {
                v += 0.05 * std::polar(1.0, 2.0 * std::numbers::pi * (base + hz) * t);
            }
            air[n] = std::complex<float>(v) + std::complex<float>(noise(gen), noise(gen));
        }
        const auto run = [&](const char* mode, double nr) {
            dsp::RxChain chain(rate, lo, cfg, mode);
            chain.tune(kDial, 0.0);
            chain.setNr(nr);
            std::vector<float> out;
            for (std::size_t i = 0; i < air.size(); i += 16'128) {
                const dsp::CVec blk(air.begin() + std::ptrdiff_t(i),
                                    air.begin() + std::ptrdiff_t(std::min(air.size(), i + 16'128)));
                const dsp::FVec a = chain(blk);
                out.insert(out.end(), a.begin(), a.end());
            }
            return out;
        };
        for (const char* mode : {"USB-D", "LSB-D", "CW-D", "CW-R-D"}) {
            QVERIFY2(run(mode, 80.0) == run(mode, 0.0), mode);
        }
        QVERIFY(run("USB", 80.0) != run("USB", 0.0));
    }

    // Start and end of the filter around the VFO for the detail view.
    void filterEdgesAroundVfo() {
        Fixture f;
        call(*f.rig, "open");
        const auto edges = [&] {
            const Value rx = call(*f.rig, "rx_settings");
            return std::make_pair(rx.get("filter_low").asInt(), rx.get("filter_high").asInt());
        };
        using P = std::pair<std::int64_t, std::int64_t>;
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil2")});
        QCOMPARE(edges(), P(200, 2600));
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil0")});
        QCOMPARE(edges(), P(100, 3600));
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil3")});
        QCOMPARE(edges(), P(300, 2100));
        call(*f.rig, "set_rx", {Value::string("filter_width"), Value::integer(1000)});
        QCOMPARE(edges(), P(300, 1300)); // the lower edge stays
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil2")});
        call(*f.rig, "set_rig_mode", {Value::string("LSB")});
        QCOMPARE(edges(), P(-2600, -200));
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil2")});
        QCOMPARE(edges(), P(-125, 125)); // around the VFO, not around the tone
        call(*f.rig, "set_rig_mode", {Value::string("AM")});
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil2")});
        QCOMPARE(edges(), P(-3000, 3000));
        call(*f.rig, "set_rig_mode", {Value::string("FM")});
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil3")});
        QCOMPARE(edges(), P(-3500, 3500));
    }

    // Antenna selection: without RX2 no choice, with RX2 remembered per band.
    void rxAntennaNeedsRx2() {
        Fixture f;
        call(*f.rig, "open");
        QVERIFY(call(*f.rig, "rx_settings").get("antenna").isNull());
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(2)}));
        call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(1)});
        QVERIFY(f.backend->rxPortSwitches.empty());
    }

    void rxAntennaFollowsTheBand() {
        Fixture f;
        f.rx2 = true;
        call(*f.rig, "open");
        QCOMPARE(call(*f.rig, "rx_settings").get("antenna").asInt(), std::int64_t(1));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(3)}));
        call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(2)});
        Value rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("antenna").asInt(), std::int64_t(2));
        QCOMPARE(rx.get("antennas").asString(), std::string("qo100:2"));
        QCOMPARE(f.backend->rxPortSwitches, std::vector<int>({1}));
        QCOMPARE(f.backend->rxGainChannel(), std::string("voltage1"));
        // 2 m has nothing remembered: RX1. Back to QO-100: RX2 again.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(144'300'000))});
        QCOMPARE(call(*f.rig, "rx_settings").get("antenna").asInt(), std::int64_t(1));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        QCOMPARE(call(*f.rig, "rx_settings").get("antenna").asInt(), std::int64_t(2));
        QCOMPARE(f.backend->rxPortSwitches, std::vector<int>({1, 0, 1}));
    }

    // Bug report: when changing the mode, ANT RX1 jumped to RX2.
    void rxAntennaStaysOnModeChange() {
        Fixture f(45.0, 0.0, true);
        f.rx2 = true;
        f.tx2 = true;
        call(*f.rig, "open");
        call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(2)});
        call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(1)});
        for (const char* mode : {"LSB", "USB-D", "USB", "CW", "AM", "FM", "WFM", "CW-D", "USB", "LSB-D", "USB"}) {
            call(*f.rig, "set_rig_mode", {Value::string(mode)});
            const Value rx = call(*f.rig, "rx_settings");
            QVERIFY2(rx.get("antenna").asInt() == 1, mode);
            QVERIFY2(f.backend->rxPort() == 0, mode);
            QVERIFY2(f.backend->rxGainChannel() == "voltage0", mode);
        }
        QCOMPARE(f.backend->rxPortSwitches, std::vector<int>({1, 0}));
    }

    // 2R2T mode off (Settings > Radio): even with RX2 and TX2
    // there is no antenna selection, and RX1 and TX1 apply, regardless of what is remembered per band.
    void antennasNeed2r2tMode() {
        Fixture f(45.0, 0.0, true, 0.0, {{"mode_2r2t", 0.0}}, {{"rx_antenna", "qo100:2"}, {"tx_antenna", "qo100:2"}});
        f.rx2 = true;
        f.tx2 = true;
        call(*f.rig, "open");
        QVERIFY(call(*f.rig, "rx_settings").get("antenna").isNull());
        QVERIFY(call(*f.rig, "tx_settings").get("antenna").isNull());
        QCOMPARE(f.backend->rxPort(), 0);
        QCOMPARE(f.backend->rxGainChannel(), std::string("voltage0"));
        QVERIFY(f.backend->rxPortSwitches.empty());
        QVERIFY(f.backend->txPortSwitches.empty());
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_rx", {Value::string("antenna"), Value::integer(2)}));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_tx", {Value::string("antenna"), Value::integer(2)}));
    }

    // Antenna selection when transmitting: only with TX2 and transmitting allowed.
    void txAntennaNeedsTx2() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        QVERIFY(call(*f.rig, "tx_settings").get("antenna").isNull());
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_tx", {Value::string("antenna"), Value::integer(2)}));
        QCOMPARE(f.backend->txGainOf(0), -40.0);
    }

    void txAntennaPerBand() {
        Fixture f(45.0, 0.0, true);
        f.tx2 = true;
        call(*f.rig, "open");
        QCOMPARE(call(*f.rig, "tx_settings").get("antenna").asInt(), std::int64_t(1));
        QCOMPARE(f.backend->txGainOf(1), -89.75); // TX2 closed
        call(*f.rig, "set_tx", {Value::string("antenna"), Value::integer(2)});
        Value tx = call(*f.rig, "tx_settings");
        QCOMPARE(tx.get("antenna").asInt(), std::int64_t(2));
        QCOMPARE(tx.get("antennas").asString(), std::string("qo100:2"));
        QCOMPARE(f.backend->txPortSwitches, std::vector<int>({1}));
        QCOMPARE(f.backend->txGainOf(0), -89.75);
        QCOMPARE(f.backend->txGainOf(1), -40.0);
        // 2 m has nothing remembered: TX1 shown, switching happens only on keying.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(144'300'000))});
        QCOMPARE(call(*f.rig, "tx_settings").get("antenna").asInt(), std::int64_t(1));
        QCOMPARE(f.backend->txPortSwitches, std::vector<int>({1}));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        QCOMPARE(call(*f.rig, "tx_settings").get("antenna").asInt(), std::int64_t(2));
    }

        // When remembered, the choice comes via rx_antenna; broken values do not count.
    void rxAntennaFromConfig() {
        Value config = Value::map();
        config.set("uri", Value::string("synth:"));
        config.set("rx_antenna", Value::string("2m:2,70cm:x,:1,qo100:1"));
        rig::PlutoRig rig(core::Config::fromDict(config), false, {});
        QCOMPARE(call(rig, "rx_settings").get("antennas").asString(), std::string("2m:2,qo100:1"));
    }

    // The AGC of the receive chain by hand: goes on with the gain it had, belongs to the
    // mode like the other values of reception, and the modes without a choice keep it on.
    void dspAgcByHand() {
        Fixture f;
        call(*f.rig, "open");
        const auto rx = [&](const char* key) { return call(*f.rig, "rx_settings").get(key); };
        const auto set = [&](const char* key, const Value& value) {
            call(*f.rig, "set_rx", {Value::string(key), value});
        };
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        QCOMPARE(rx("dsp_agc").asString(), std::string("auto"));
        QVERIFY(!rx("dsp_agc_fixed").asBool());
        auto audio = f.rig->openAudio(16'000);
        listen(*audio, 1.0);
        const std::int64_t before = rx("dsp_gain").asInt();
        set("dsp_agc", Value::string("off"));
        const std::int64_t taken = rx("dsp_gain").asInt();
        qInfo("gain %lld dB, taken over %lld dB", (long long)before, (long long)taken);
        QVERIFY(before != 30 && std::abs(taken - before) <= 3); // not the value from before
        listen(*audio, 1.0);
        QCOMPARE(rx("dsp_gain").asInt(), taken); // stands still
        set("dsp_gain", Value::number(99.0));    // capped
        QCOMPARE(rx("dsp_gain").asInt(), std::int64_t(60));
        set("dsp_gain", Value::number(-99.0));
        QCOMPARE(rx("dsp_gain").asInt(), std::int64_t(-20));
        set("dsp_gain", Value::number(12.0));
        listen(*audio, 0.5);
        QCOMPARE(call(*f.rig, "stream_status").get("dsp_gain").asInt(), std::int64_t(12));
        for (const char* mode : {"FM", "WFM"}) {
            call(*f.rig, "set_rig_mode", {Value::string(mode)});
            QVERIFY2(rx("dsp_agc_fixed").asBool(), mode);
            QCOMPARE(rx("dsp_agc").asString(), std::string("auto"));
        }
        // In the data modes it starts with the AGC and can be switched off there, too.
        call(*f.rig, "set_rig_mode", {Value::string("USB-D")});
        QCOMPARE(rx("dsp_agc").asString(), std::string("auto"));
        set("dsp_agc", Value::string("off"));
        set("dsp_gain", Value::number(20.0));
        QCOMPARE(rx("dsp_gain").asInt(), std::int64_t(20));
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        QCOMPARE(rx("dsp_agc").asString(), std::string("off"));
        QCOMPARE(rx("dsp_gain").asInt(), std::int64_t(12));
        // It stays set when the radio is opened again.
        call(*f.rig, "close");
        call(*f.rig, "open");
        QCOMPARE(rx("dsp_agc").asString(), std::string("off"));
        QCOMPARE(rx("dsp_gain").asInt(), std::int64_t(12));
        set("dsp_agc", Value::string("auto"));
        QCOMPARE(rx("dsp_agc").asString(), std::string("auto"));
    }

    void settingsRoundTrip() {
        Fixture f;
        call(*f.rig, "open");
        Value rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("filter").asString(), std::string("fil2"));
        // FM deviation: +-2.5 kHz per DARC band plan, switchable to +-5 kHz.
        QCOMPARE(rx.get("fm_deviation").asInt(), std::int64_t(2500));
        call(*f.rig, "set_rx", {Value::string("fm_deviation"), Value::integer(5000)});
        QCOMPARE(call(*f.rig, "rx_settings").get("fm_deviation").asInt(), std::int64_t(5000));
        call(*f.rig, "set_rx", {Value::string("fm_deviation"), Value::integer(2500)});
        call(*f.rig, "set_rx", {Value::string("filter_width"), Value::integer(1800)});
        QCOMPARE(call(*f.rig, "rx_settings").get("filter_width").asInt(), std::int64_t(1800));
        call(*f.rig, "set_rx", {Value::string("filter_width"), Value::integer(99'999)}); // capped
        QCOMPARE(call(*f.rig, "rx_settings").get("filter_width").asInt(), std::int64_t(3500));
        call(*f.rig, "set_rx", {Value::string("filter"), Value::string("fil3")});
        QCOMPARE(call(*f.rig, "rx_settings").get("filter_width").asInt(), std::int64_t(1800)); // ssb_eng
        call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(250.0)});
        QCOMPARE(call(*f.rig, "rx_settings").get("af_gain").asInt(), std::int64_t(200));
        call(*f.rig, "set_rx", {Value::string("nr_mode"), Value::string("omlsa")});
        call(*f.rig, "set_rx", {Value::string("auto_notch"), Value::boolean(true)});
        rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("nr_mode").asString(), std::string("omlsa"));
        QVERIFY(rx.get("auto_notch").asBool());
        // Data: settings set aside, back afterwards - also a width turned
        // by hand (400 Hz came along from CW to RADE).
        call(*f.rig, "set_rx", {Value::string("filter_width"), Value::integer(1200)});
        call(*f.rig, "set_rig_mode", {Value::string("USB-D")});
        rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("filter").asString(), std::string("fil0"));
        QCOMPARE(rx.get("filter_width").asInt(), std::int64_t(3500)); // ssb_weit, not 1200
        QCOMPARE(rx.get("nr_mode").asString(), std::string("off"));
        QCOMPARE(rx.get("af_gain").asInt(), std::int64_t(100));
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("filter").asString(), std::string("fil3"));
        QCOMPARE(rx.get("filter_width").asInt(), std::int64_t(1200));
        QCOMPARE(rx.get("nr_mode").asString(), std::string("omlsa"));
        QCOMPARE(rx.get("af_gain").asInt(), std::int64_t(200));
        QCOMPARE(rx.get("af_gain_max").asInt(), std::int64_t(200));
        // RADE and RADE2 up to 200 % (requested by the author, 13 Dec 2026): the voice
        // decoder runs before volume and limiter. USB-D, LSB-D, CW-D and CW-R-D stay at
        // 100 %, also when coming from RADE with more; the slider gets the top.
        // RADE only where the voice codec is built in; without it the data modes
        // start from USB at 200 %.
        const bool rade = dsp::rade::available();
        for (const char* voice : {"RADE", "RADE2"}) {
            if (!rade) {
                break;
            }
            call(*f.rig, "set_rig_mode", {Value::string(voice)});
            rx = call(*f.rig, "rx_settings");
            QCOMPARE(rx.get("af_gain").asInt(), std::int64_t(200));
            QCOMPARE(rx.get("af_gain_max").asInt(), std::int64_t(200));
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(150.0)});
            QCOMPARE(call(*f.rig, "rx_settings").get("af_gain").asInt(), std::int64_t(150));
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(200.0)});
        }
        if (rade) {
            call(*f.rig, "set_rig_mode", {Value::string("RADE")});
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(160.0)});
        }
        for (const char* data : {"USB-D", "LSB-D", "CW-D", "CW-R-D"}) {
            call(*f.rig, "set_rig_mode", {Value::string(data)});
            rx = call(*f.rig, "rx_settings");
            QVERIFY2(rx.get("af_gain").asInt() <= 100, data);
            QCOMPARE(rx.get("af_gain_max").asInt(), std::int64_t(100));
            call(*f.rig, "set_rx", {Value::string("af_gain"), Value::number(180.0)});
            QCOMPARE(call(*f.rig, "rx_settings").get("af_gain").asInt(), std::int64_t(100));
        }
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        rx = call(*f.rig, "rx_settings");
        QCOMPARE(rx.get("af_gain").asInt(), std::int64_t(200)); // the one from before the data modes
        QCOMPARE(rx.get("af_gain_max").asInt(), std::int64_t(200));

        for (const auto& [key, value] :
             std::vector<std::pair<std::string, Value>>{{"filter", Value::string("fil9")},
                                                        {"filter_width", Value::string("breit")},
                                                        {"agc", Value::string("turbo")},
                                                        {"dsp_agc", Value::string("manual")},
                                                        {"fm_deviation", Value::integer(3000)},
                                                        {"nonsense", Value::integer(1)}}) {
            try {
                call(*f.rig, "set_rx", {Value::string(key), value});
                QFAIL(("angenommen: " + key).c_str());
            } catch (const rig::RigException& error) {
                QCOMPARE(error.type(), std::string("RigRefused"));
            }
        }
        Value scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_edge").asString(), std::string("edge1"));
        call(*f.rig, "set_scope", {Value::string("scope_ref"), Value::number(50.0)});
        call(*f.rig, "set_scope", {Value::string("scope_resolution"), Value::string("fine")});
        scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_ref").asDouble(), 40.0);
        QCOMPARE(scope.get("scope_resolution").asString(), std::string("fine"));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_scope", {Value::string("scope_edge"), Value::string("edge9")}));
        // A mode that does not exist.
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_rig_mode", {Value::string("SSTV")}));
        call(*f.rig, "set_rig_mode", {Value::string("WFM")});
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_frequency", {Value::number(10'488'500'000.0)}));
    }

    // A fixed number of passes per second at every sample rate (requested by the
    // author, 20 Dec 2026): a higher rate averages more FFTs per pass, a pass lasts
    // as long as at 0.768 MS/s (8 x 8192 samples there).
    void bandscopePassesPerSecondFixed() {
        for (const double rate : {768'000.0, 1'344'000.0}) {
            Fixture f(45.0, 0.0, false, rate);
            call(*f.rig, "open");
            const auto start = std::chrono::steady_clock::now();
            while (f.sweeps < 3 && std::chrono::steady_clock::now() - start < std::chrono::seconds(10)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            QVERIFY(f.sweeps >= 3);
            const double seconds = f.sweep().get("frame_s").asDouble();
            QVERIFY2(std::abs(seconds - 65536.0 / 768'000.0) < 0.02 * seconds,
                     (std::to_string(rate) + ": " + std::to_string(seconds)).c_str());
            call(*f.rig, "close");
        }
    }

    // Zoom in the large band scope: only in
    // FIX, section around the VFO, position 0..1, the VFO may run outside.
    void zoomImGrossenBandscope() {
        Fixture f;
        call(*f.rig, "open");
        const auto waitSweeps = [&](int n) {
            const int seen = f.sweeps;
            const auto start = std::chrono::steady_clock::now();
            while (f.sweeps < seen + n && std::chrono::steady_clock::now() - start < std::chrono::seconds(10)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            QVERIFY(f.sweeps >= seen + n);
        };
        const auto [low, high] = qo100::nbEdges("edge1");
        Value scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_mode").asString(), std::string("fixed"));
        QCOMPARE(scope.get("scope_zoom").asString(), std::string("1x"));
        QCOMPARE(scope.get("scope_zooms").items().back().asString(), std::string("16x"));

        // Every pass says how long its samples last (frame_s, smoothing per time).
        waitSweeps(2);
        const double plainFrame = f.sweep().get("frame_s").asDouble();
        QVERIFY2(plainFrame > 0.0, std::to_string(plainFrame).c_str());
        call(*f.rig, "set_scope", {Value::string("scope_zoom"), Value::string("8x")});
        scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_zoom").asString(), std::string("8x"));
        QVERIFY(std::abs(scope.get("scope_zoom_pos").asDouble() - (kDial - low) / (high - low)) < 1e-9);
        waitSweeps(4);
        Value sweep = f.sweep();
        QVERIFY(std::abs(sweep.get("width_hz").asDouble() - (high - low) / 8.0) < 1.0);
        QVERIFY(std::abs((sweep.get("low_hz").asDouble() + sweep.get("high_hz").asDouble()) / 2.0 - kDial) < 1.0);
        // The zoom keeps the passes per second, so the same duration.
        QVERIFY2(std::abs(sweep.get("frame_s").asDouble() - plainFrame) <= 0.15 * plainFrame,
                 std::to_string(sweep.get("frame_s").asDouble()).c_str());
        // The tone 1 kHz above the VFO is the brightest column.
        {
            const std::string points = sweep.get("points").asString();
            const auto top = std::max_element(points.begin(), points.end(),
                                              [](char a, char b) { return (unsigned char)a < (unsigned char)b; });
            const double hz = sweep.get("low_hz").asDouble() +
                              (double(top - points.begin()) + 0.5) * sweep.get("hz_per_point").asDouble();
            QVERIFY2(std::abs(hz - (kDial + kToneHz)) < 100.0, std::to_string(hz).c_str());
        }

        // The position goes from edge to edge and stays within the edge pair.
        call(*f.rig, "set_scope", {Value::string("scope_zoom_pos"), Value::number(-3.0)});
        QCOMPARE(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble(), 1.0 / 16.0);
        waitSweeps(4);
        QVERIFY(std::abs(f.sweep().get("low_hz").asDouble() - low) < 1.0);
        call(*f.rig, "set_scope", {Value::string("scope_zoom_pos"), Value::number(1.0)});
        waitSweeps(4);
        QVERIFY(std::abs(f.sweep().get("high_hz").asDouble() - high) < 1.0);

        // Tuning does not move the section (a deliberate decision).
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial - 20'000.0))});
        waitSweeps(4);
        QVERIFY(std::abs(f.sweep().get("high_hz").asDouble() - high) < 1.0);

        // Double-click on the bar: back to the VFO.
        call(*f.rig, "set_scope", {Value::string("scope_zoom_vfo"), Value::boolean(true)});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() -
                         (kDial - 20'000.0 - low) / (high - low)) < 1e-9);
        waitSweeps(4);
        QVERIFY(std::abs((f.sweep().get("low_hz").asDouble() + f.sweep().get("high_hz").asDouble()) / 2.0 -
                         (kDial - 20'000.0)) < 1.0);

        // A VFO button is a jump: if the VFO then lies outside the section, the
        // section follows it (8 Dec 2026). VFO B starts at the frequency of A.
        const double vfoHz = kDial - 20'000.0;
        const double vfoPos = (vfoHz - low) / (high - low);
        call(*f.rig, "set_scope", {Value::string("scope_zoom_pos"), Value::number(1.0)});
        waitSweeps(4);
        QVERIFY(f.sweep().get("low_hz").asDouble() > vfoHz); // VFO outside, to the left
        call(*f.rig, "set_vfo", {Value::string("vfo_b")});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() - vfoPos) < 1e-9);
        waitSweeps(4);
        QVERIFY(std::abs((f.sweep().get("low_hz").asDouble() + f.sweep().get("high_hz").asDouble()) / 2.0 - vfoHz) <
                1.0);
        // Still inside: the section stays where it is.
        const double shifted = vfoPos + 1.0 / 8.0 / 4.0;
        call(*f.rig, "set_scope", {Value::string("scope_zoom_pos"), Value::number(shifted)});
        call(*f.rig, "set_vfo", {Value::string("vfo_a")});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() - shifted) < 1e-9);

        // A memory recall (set_frequency with jump) is a jump too; without jump
        // the section stays, as for tuning.
        const double memoryHz = kDial + 30'000.0;
        const double memoryPos = (memoryHz - low) / (high - low);
        call(*f.rig, "set_scope", {Value::string("scope_zoom_pos"), Value::number(0.0)});
        const double leftPos = call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble();
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(memoryHz))});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() - leftPos) < 1e-9);
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(vfoHz)), Value::boolean(true)});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(memoryHz)), Value::boolean(true)});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() - memoryPos) < 1e-9);
        waitSweeps(4);
        QVERIFY(std::abs((f.sweep().get("low_hz").asDouble() + f.sweep().get("high_hz").asDouble()) / 2.0 -
                         memoryHz) < 1.0);
        // Inside the section: it stays.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(memoryHz + 1'000.0)), Value::boolean(true)});
        QVERIFY(std::abs(call(*f.rig, "scope_settings").get("scope_zoom_pos").asDouble() - memoryPos) < 1e-9);

        // Dragging the bar: coarse for the time being, the chosen resolution stays
        // and the image keeps coming.
        call(*f.rig, "set_scope", {Value::string("scope_resolution"), Value::string("fine")});
        call(*f.rig, "set_scope", {Value::string("scope_moving"), Value::boolean(true)});
        QCOMPARE(call(*f.rig, "scope_settings").get("scope_resolution").asString(), std::string("fine"));
        waitSweeps(4);
        call(*f.rig, "set_scope", {Value::string("scope_moving"), Value::boolean(false)});
        QCOMPARE(call(*f.rig, "scope_settings").get("scope_resolution").asString(), std::string("fine"));
        waitSweeps(2);

        // In CENT the zoom does not apply, the requested zoom stays remembered.
        call(*f.rig, "set_scope", {Value::string("scope_mode"), Value::string("center")});
        scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_zoom").asString(), std::string("8x"));
        waitSweeps(4);
        QVERIFY(std::abs(f.sweep().get("width_hz").asDouble() - 200'000.0) < 1.0);
        call(*f.rig, "set_scope", {Value::string("scope_mode"), Value::string("fixed")});

        // edge5 is 20 kHz wide: at most 4x (5 kHz), the requested 8x becomes 4x.
        call(*f.rig, "set_scope", {Value::string("scope_edge"), Value::string("edge5")});
        scope = call(*f.rig, "scope_settings");
        QCOMPARE(scope.get("scope_zooms").items().size(), std::size_t(3));
        QCOMPARE(scope.get("scope_zoom").asString(), std::string("4x"));
        waitSweeps(4);
        QVERIFY(std::abs(f.sweep().get("width_hz").asDouble() - 5'000.0) < 1.0);

        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_scope", {Value::string("scope_zoom"), Value::string("3x")}));
    }

    // Selectable sample rate: every
    // offered step supports reception on QO-100 and 2 m and the TX stream.
    void sampleRatesCarryTheChain() {
        constexpr double k2m = 144'300'000.0;
        for (const double rate : {768'000.0, 1'344'000.0, 2'304'000.0, 3'072'000.0}) {
            const std::string at = std::to_string(int(rate));
            Fixture f(45.0, 0.0, true, rate);
            device::SynthSignal tone;
            tone.downlinkHz = k2m + kToneHz;
            tone.snrDb = 45.0;
            f.extra.push_back(tone);
            call(*f.rig, "open");
            QVERIFY2(call(*f.rig, "stream_status").get("rate_hz").asDouble() == rate, at.c_str());
            // The beacon locks at every rate (previously it did not at 2.304 MS/s).
            {
                const auto start = std::chrono::steady_clock::now();
                const auto seconds = [&] {
                    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                };
                while (seconds() < 20.0 && !call(*f.rig, "beacon_status").get("locked").asBool()) {
                    QTest::qWait(100);
                }
                const double lockS = seconds();
                const std::int64_t atLock = call(*f.rig, "stream_status").get("beacon_dropped").asInt();
                QTest::qWait(5000);
                const Value st = call(*f.rig, "stream_status");
                const std::int64_t later = st.get("beacon_dropped").asInt() - atLock;
                qInfo("%s Hz: Bake nach %.1f s, beacon_dropped bis dahin %lld, in 5 s danach %lld, dsp_dropped %lld",
                      at.c_str(), lockS, static_cast<long long>(atLock), static_cast<long long>(later),
                      static_cast<long long>(st.get("dsp_dropped").asInt()));
                // When locked the beacon no longer loses blocks (up to 1 for the timing).
                QVERIFY2(later <= 1, ("Bake verliert Bloecke bei " + at).c_str());
                QVERIFY2(call(*f.rig, "beacon_status").get("locked").asBool(), ("Bake " + at).c_str());
            }
            auto audio = f.rig->openAudio(16'000);
            listen(*audio, 1.0);
            std::vector<double> heard = listen(*audio, 1.0);
            std::vector<double> tail(heard.end() - 8000, heard.end());
            QVERIFY2(strongestHz(tail, 16'000.0) == kToneHz && rms(tail) > 0.05, ("QO-100 " + at).c_str());
            // From about 1.31 MS/s the LO fits 25 kHz below the transponder (also at the
            // default rate 1.344 MS/s), below that it sits in a gap between the beacons.
            const double centre = call(*f.rig, "iq_status").get("center_hz").asDouble();
            qInfo("%s Hz: LO %.0f", at.c_str(), centre);
            QVERIFY2((centre < qo100::beacons().front().downlinkHz) == (rate >= 1'344'000.0), at.c_str());
            const std::int64_t before = [&] {
                std::lock_guard lock(f.txMutex);
                return f.txBlocks;
            }();
            call(*f.rig, "set_ptt", {Value::boolean(true)});
            std::this_thread::sleep_for(std::chrono::milliseconds(600));
            call(*f.rig, "set_ptt", {Value::boolean(false)});
            {
                std::lock_guard lock(f.txMutex);
                QVERIFY2(f.txBlocks > before, ("Senden " + at).c_str());
            }
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(k2m))});
            listen(*audio, 1.0);
            heard = listen(*audio, 1.0);
            tail.assign(heard.end() - 8000, heard.end());
            QVERIFY2(strongestHz(tail, 16'000.0) == kToneHz && rms(tail) > 0.05, ("2 m " + at).c_str());
            // Span: what fits into ±40 % of the rate is offered. The
            // requested ±1 MHz becomes the widest fitting span.
            const std::map<double, std::pair<std::string, double>> widest = {{768'000.0, {"s250", 250'000.0}},
                                                                             {1'344'000.0, {"s500", 500'000.0}},
                                                                             {2'304'000.0, {"s750", 750'000.0}},
                                                                             {3'072'000.0, {"s1000", 1'000'000.0}}};
            call(*f.rig, "set_scope", {Value::string("scope_mode"), Value::string("center")});
            call(*f.rig, "set_scope", {Value::string("scope_span"), Value::string("s1000")});
            const Value scope = call(*f.rig, "scope_settings");
            QCOMPARE(scope.get("scope_span").asString(), widest.at(rate).first);
            QCOMPARE(scope.get("scope_spans").items().back().asString(), widest.at(rate).first);
            QCOMPARE(scope.get("scope_spans").items().front().asString(), std::string("s2_5"));
            {
                const int seen = f.sweeps;
                while (f.sweeps < seen + 3) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
                const double span = f.sweep().get("span_hz").asDouble();
                QVERIFY2(std::abs(span - widest.at(rate).second) < 1.0, (at + ": " + std::to_string(span)).c_str());
            }
            const Value status = call(*f.rig, "stream_status");
            qInfo("%s Hz: %s", at.c_str(), wire::writeJson(status).c_str());
            audio->close();
        }
    }

    // The frequency determines the band. On 2 m the chain computes without
    // LNB, the LO sits next to the frequency and follows, the beacon rests.
    void direkteBaenderUndVfo() {
        constexpr double k2m = 144'300'000.0;
        Fixture f;
        device::SynthSignal tone;
        tone.downlinkHz = k2m + kToneHz;
        tone.snrDb = 45.0;
        f.extra.push_back(tone);
        call(*f.rig, "open");
        Value info = call(*f.rig, "band_info");
        QCOMPARE(info.get("band").asString(), std::string("qo100"));
        QCOMPARE(info.get("direct").asBool(), false);
        QCOMPARE(info.get("bands").items().size(), std::size_t(7)); // with 4 m, 9 cm and 6 cm to receive only
        QCOMPARE(info.get("bands").items()[1].get("start_hz").asInt(), std::int64_t(144'300'000));

        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(k2m))});
        info = call(*f.rig, "band_info");
        QCOMPARE(info.get("band").asString(), std::string("2m"));
        QCOMPARE(info.get("direct").asBool(), true);
        Value range = call(*f.rig, "tuning_range_hz");
        const double middle = (range.items()[0].asDouble() + range.items()[1].asDouble()) / 2.0;
        // The LO sits one fifth of the rate below the frequency, on whole kHz.
        QVERIFY2(middle < k2m - 20'000.0 && middle > k2m - 1'000'000.0, std::to_string(middle).c_str());
        QCOMPARE(std::fmod(middle, 1000.0), 0.0);
        QVERIFY(call(*f.rig, "beacon_status").items().empty());
        QVERIFY(call(*f.rig, "read_beacon_view").isNull());
        bool refusedPin = false;
        try {
            call(*f.rig, "pin_beacon", {Value::number(qo100::beaconMiddle().downlinkHz)});
        } catch (const rig::RigException& error) {
            refusedPin = error.type() == "RigRefused" &&
                         std::string(error.what()).find("nur auf QO-100") != std::string::npos;
        }
        QVERIFY(refusedPin);

        // The tone 1 kHz above the display arrives - computed without LNB.
        auto audio = f.rig->openAudio(16'000);
        listen(*audio, 1.0);
        const std::vector<double> heard = listen(*audio, 1.0);
        const std::vector<double> tail(heard.end() - 8000, heard.end());
        QCOMPARE(strongestHz(tail, 16'000.0), kToneHz);
        QVERIFY(rms(tail) > 0.05);

        // Within the window the LO stays put, far away it follows.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(k2m + 50'000.0))});
        range = call(*f.rig, "tuning_range_hz");
        QCOMPARE((range.items()[0].asDouble() + range.items()[1].asDouble()) / 2.0, middle);
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'900'000))});
        range = call(*f.rig, "tuning_range_hz");
        QVERIFY((range.items()[0].asDouble() + range.items()[1].asDouble()) / 2.0 != middle);
        // Outside the amateur bands reception only: band "general".
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(100'000'000))});
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("general"));
        // Neither Pluto nor QO-100 window: rejected, and everything stays.
        bool refusedFar = false;
        try {
            call(*f.rig, "set_frequency", {Value::number(8'000'000'000.0)});
        } catch (const rig::RigException& error) {
            refusedFar = std::string(error.what()).find("erreicht StyXmtr nicht") != std::string::npos;
        }
        QVERIFY(refusedFar);
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(100'000'000));

        // VFO B starts at the current frequency and goes to QO-100.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(k2m))});
        call(*f.rig, "set_vfo", {Value::string("vfo_b")});
        Value vfo = call(*f.rig, "vfo_settings");
        QCOMPARE(vfo.get("vfo").asString(), std::string("b"));
        QCOMPARE(vfo.get("freq_b_hz").asInt(), std::int64_t(k2m));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("qo100"));
        QVERIFY(!call(*f.rig, "beacon_status").items().empty());
        // Back to A: 2 m again, reception jumps along.
        call(*f.rig, "set_vfo", {Value::string("vfo_a")});
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(k2m));
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("2m"));
        // Split: transmission on B, with XIT plus offset.
        call(*f.rig, "set_vfo", {Value::string("split"), Value::boolean(true)});
        QCOMPARE(call(*f.rig, "tx_frequency_hz").asInt(), std::int64_t(kDial));
        call(*f.rig, "set_vfo", {Value::string("xit_offset"), Value::number(500.4)});
        call(*f.rig, "set_vfo", {Value::string("xit"), Value::boolean(true)});
        QCOMPARE(call(*f.rig, "tx_frequency_hz").asInt(), std::int64_t(kDial) + 500);
        call(*f.rig, "set_vfo", {Value::string("split"), Value::boolean(false)});
        call(*f.rig, "set_vfo", {Value::string("xit"), Value::boolean(false)});
        QCOMPARE(call(*f.rig, "tx_frequency_hz").asInt(), std::int64_t(k2m));
        // The other VFO by name: reception stays, with split the transmission follows.
        call(*f.rig, "set_vfo_frequency", {Value::string("b"), Value::number(kDial + 2000.0)});
        QCOMPARE(call(*f.rig, "vfo_settings").get("freq_b_hz").asInt(), std::int64_t(kDial) + 2000);
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(k2m));
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("2m"));
        call(*f.rig, "set_vfo", {Value::string("split"), Value::boolean(true)});
        QCOMPARE(call(*f.rig, "tx_frequency_hz").asInt(), std::int64_t(kDial) + 2000);
        call(*f.rig, "set_vfo_frequency", {Value::string("b"), Value::number(kDial)});
        QCOMPARE(call(*f.rig, "tx_frequency_hz").asInt(), std::int64_t(kDial));
        call(*f.rig, "set_vfo", {Value::string("split"), Value::boolean(false)});
        // By the name of the active one it is ordinary tuning.
        call(*f.rig, "set_vfo_frequency", {Value::string("a"), Value::number(k2m + 1000.0)});
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(k2m) + 1000);
        call(*f.rig, "set_vfo_frequency", {Value::string("a"), Value::number(k2m)});
        // Out of reach, a wrong name and the lock: refused, nothing changes.
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_vfo_frequency",
                                                         {Value::string("b"), Value::number(10'600'000'000.0)}));
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_vfo_frequency", {Value::string("c"), Value::number(kDial)}));
        call(*f.rig, "set_vfo", {Value::string("vfo_lock"), Value::boolean(true)});
        QVERIFY_THROWS_EXCEPTION(
            rig::RigException, call(*f.rig, "set_vfo_frequency", {Value::string("b"), Value::number(kDial + 1000.0)}));
        call(*f.rig, "set_vfo", {Value::string("vfo_lock"), Value::boolean(false)});
        QCOMPARE(call(*f.rig, "vfo_settings").get("freq_b_hz").asInt(), std::int64_t(kDial));
        // A <-> B: A now hears what was on B.
        call(*f.rig, "set_vfo", {Value::string("vfo_swap")});
        vfo = call(*f.rig, "vfo_settings");
        QCOMPARE(vfo.get("freq_a_hz").asInt(), std::int64_t(kDial));
        QCOMPARE(vfo.get("freq_b_hz").asInt(), std::int64_t(k2m));
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("qo100"));
        // A = B: B takes over A.
        call(*f.rig, "set_vfo", {Value::string("vfo_equalize")});
        QCOMPARE(call(*f.rig, "vfo_settings").get("freq_b_hz").asInt(), std::int64_t(kDial));
        // B = A, the other direction: A takes over B, and reception on A jumps along.
        call(*f.rig, "set_vfo", {Value::string("vfo_b")});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(k2m))});
        call(*f.rig, "set_vfo", {Value::string("vfo_a")});
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(kDial));
        call(*f.rig, "set_vfo", {Value::string("vfo_b_to_a")});
        QCOMPARE(call(*f.rig, "vfo_settings").get("freq_a_hz").asInt(), std::int64_t(k2m));
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(k2m));
        QCOMPARE(call(*f.rig, "band_info").get("band").asString(), std::string("2m"));
        // Offsets limited, unknown setting rejected, lock holds the knob.
        call(*f.rig, "set_vfo", {Value::string("rit_offset"), Value::number(9000.0)});
        QCOMPARE(call(*f.rig, "vfo_settings").get("rit_offset").asDouble(), 2500.0);
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_vfo", {Value::string("vfo_c"), Value::null()}));
        call(*f.rig, "set_vfo", {Value::string("vfo_lock"), Value::boolean(true)});
        QVERIFY_THROWS_EXCEPTION(rig::RigException,
                                 call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial + 1000))}));
        call(*f.rig, "set_vfo", {Value::string("vfo_b")}); // buttons work despite the lock
        audio->close();
    }

    // CW on 2 m: the PTT keys the carrier, after release it stays up for
    // 0.8 s; a new character keys again immediately. AM and NFM work
    // on 2 m, not on QO-100. Only on the synthetic device.
    void cwAufZweiMeter() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_rig_mode", {Value::string("FM")});
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_ptt", {Value::boolean(true)}));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        for (int i = 0; i < 80 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        {
            std::lock_guard lock(f.txMutex);
            QVERIFY(f.txLoud > 0);
        }
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        QVERIFY(f.rig->transmitting()); // hold time
        call(*f.rig, "set_ptt", {Value::boolean(true)}); // new character
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        QVERIFY(f.rig->transmitting());
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        std::this_thread::sleep_for(std::chrono::milliseconds(1300));
        QVERIFY(!f.rig->transmitting());
        // Beyond the band edge the TX chain refuses.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(146'000'100))});
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_ptt", {Value::boolean(true)}));
        QVERIFY(!f.rig->transmitting());
    }

    // CW ramp on a hard PTT off: if the PTT drops without hold time
    // while the carrier is up (a client drops away, PTT released with the tuning aid
    // running), it decays with the ramp. Previously the I/Q values dropped
    // to zero at full height: a key click.
    void cwRampeBeimHartenPttAus() {
        const double rate = 1'344'000.0;
        for (const bool viaTune : {false, true}) {
            Fixture f(45.0, 0.0, true);
            call(*f.rig, "open");
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
            call(*f.rig, "set_rig_mode", {Value::string("CW")});
            if (viaTune) {
                call(*f.rig, "set_tx", {Value::string("tx_tune"), Value::boolean(true)});
            } else {
                call(*f.rig, "set_ptt", {Value::boolean(true)});
            }
            for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            QVERIFY(f.rig->transmitting());
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            {
                std::lock_guard lock(f.txMutex);
                f.txAll.clear();
                f.recordTx = true;
            }
            if (viaTune) {
                // PTT released with the tuning aid running: no hold time, straight to pttOff.
                call(*f.rig, "set_ptt", {Value::boolean(false)});
            } else {
                f.rig->releasePtt();
            }
            QVERIFY(!f.rig->transmitting());
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            std::vector<float> envelope;
            {
                std::lock_guard lock(f.txMutex);
                f.recordTx = false;
                for (const auto& v : f.txAll) {
                    envelope.push_back(std::abs(v));
                }
            }
            const float peak = envelope.empty() ? 0.0f : *std::max_element(envelope.begin(), envelope.end());
            QVERIFY(peak > 0.01f);
            const auto lastAbove = [&](float share) {
                for (std::size_t i = envelope.size(); i-- > 0;) {
                    if (envelope[i] > share * peak) {
                        return double(i);
                    }
                }
                return -1.0;
            };
            // From 90 % to 1 % the cosine ramp (5 ms) needs a good 3.6 ms.
            const double fallS = (lastAbove(0.01f) - lastAbove(0.9f)) / rate;
            const std::string at = std::string(viaTune ? "Tune" : "releasePtt") + ": " + std::to_string(fallS * 1e3) +
                                   " ms";
            QVERIFY2(fallS > 0.0025, at.c_str());
            QVERIFY2(fallS < 0.010, at.c_str());
        }
    }

    // Timestamped edges through the whole TX thread. The
    // PTT is up (keys the carrier), then cwKeyAt gives "C" at 20 WPM. Every
    // element and every pause arrives at the Pluto accurate to 0.5 ms, no edge
    // too late. Previously every edge snapped to the block boundary (12.2 ms).
    void cwFlankenMitZeitstempelImSendefaden() {
        const double rate = 1'344'000.0;
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        for (int i = 0; i < 80 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        std::this_thread::sleep_for(std::chrono::milliseconds(300)); // collect anchors
        {
            std::lock_guard lock(f.txMutex);
            f.txAll.clear();
            f.recordTx = true;
        }
        // Carrier up; first released, then -.-. with dit 60 ms, at the end down again.
        const auto start = std::chrono::steady_clock::now() + std::chrono::milliseconds(20);
        auto t = start;
        bool down = false;
        f.rig->cwKeyAt(false, t);
        for (const double length : {0.060, 0.180, 0.060, 0.060, 0.060, 0.180, 0.060, 0.060}) {
            t += std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(length));
            down = !down;
            f.rig->cwKeyAt(down, t);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1'300));
        std::vector<float> envelope;
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = false;
            for (const auto& v : f.txAll) {
                envelope.push_back(std::abs(v));
            }
        }
        QCOMPARE(f.rig->cwLateEdges(), std::int64_t(0));
        QVERIFY(!envelope.empty());
        const float peak = *std::max_element(envelope.begin(), envelope.end());
        std::vector<double> crossings;
        bool high = envelope.front() >= 0.5f * peak;
        for (std::size_t i = 0; i < envelope.size(); ++i) {
            const bool now = envelope[i] >= 0.5f * peak;
            if (now != high) {
                crossings.push_back(double(i) / rate);
                high = now;
            }
        }
        // Released, then 8 changes: 9 edges, in between the 8 lengths.
        QVERIFY2(crossings.size() == 9, std::to_string(crossings.size()).c_str());
        const std::vector<double> want = {0.060, 0.180, 0.060, 0.060, 0.060, 0.180, 0.060, 0.060};
        for (std::size_t i = 0; i < want.size(); ++i) {
            const double got = crossings[i + 1] - crossings[i];
            QVERIFY2(std::abs(got - want[i]) < 5e-4,
                     ("Abschnitt " + std::to_string(i) + ": " + std::to_string(got * 1e3) + " ms").c_str());
        }
        call(*f.rig, "set_ptt", {Value::boolean(false)});
    }

    // The CW key keys without PTT. The first edge switches the
    // PTT, the first character comes out in full length despite the lead time (previously
    // ptt_lead_s shortened it by 50 ms or swallowed it). After the last release the
    // PTT drops by itself after delay plus hold time.
    void cwTasteTastetOhnePtt() {
        const double rate = 1'344'000.0;
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        {
            std::lock_guard lock(f.txMutex);
            f.txAll.clear();
            f.recordTx = true;
        }
        // "C" at 20 WPM: -.-. , dah, pause, dit, pause, dah, pause, dit.
        const std::vector<double> lengths = {0.180, 0.060, 0.060, 0.060, 0.180, 0.060, 0.060};
        using Clock = std::chrono::steady_clock;
        const auto span = [](double sec) {
            return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(sec));
        };
        auto t = Clock::now();
        bool down = true;
        f.rig->cwKey(true, t);
        QVERIFY(f.rig->cwKeying());
        for (const double length : lengths) {
            t += span(length);
            std::this_thread::sleep_until(t);
            down = !down;
            f.rig->cwKey(down, t);
        }
        QVERIFY(!down); // the last dit has ended
        const auto lastUp = t;
        std::this_thread::sleep_until(lastUp + span(f.rig->cwSessionDelayS() + 0.5));
        QVERIFY(f.rig->transmitting()); // hold time 0.8 s still running
        for (int i = 0; i < 80 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(!f.rig->transmitting());
        QVERIFY(!f.rig->cwKeying());
        const double fell = std::chrono::duration<double>(Clock::now() - lastUp).count();
        const double expected = f.rig->cwSessionDelayS() + 0.8;
        QVERIFY2(fell > expected - 0.05 && fell < expected + 0.4, std::to_string(fell).c_str());
        std::vector<float> envelope;
        {
            std::lock_guard lock(f.txMutex);
            f.recordTx = false;
            for (const auto& v : f.txAll) {
                envelope.push_back(std::abs(v));
            }
        }
        QCOMPARE(f.rig->cwLateEdges(), std::int64_t(0));
        QVERIFY(!envelope.empty());
        const float peak = *std::max_element(envelope.begin(), envelope.end());
        std::vector<double> crossings;
        bool high = false;
        for (std::size_t i = 0; i < envelope.size(); ++i) {
            const bool now = envelope[i] >= 0.5f * peak;
            if (now != high) {
                crossings.push_back(double(i) / rate);
                high = now;
            }
        }
        const std::vector<double>& want = lengths;
        QVERIFY2(crossings.size() == want.size() + 1, std::to_string(crossings.size()).c_str());
        for (std::size_t i = 0; i < want.size(); ++i) {
            const double got = crossings[i + 1] - crossings[i];
            QVERIFY2(std::abs(got - want[i]) < 5e-4,
                     ("Abschnitt " + std::to_string(i) + ": " + std::to_string(got * 1e3) + " ms").c_str());
        }
    }

    // What the CW key must not do. On QO-100 and outside CW it
    // refuses; while it transmits, the PTT does not key, but releases immediately. On the
    // wire it is called cw_key (with age_us).
    void cwTasteSperren() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        // QO-100 stays locked (deliberate decision).
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "cw_key", {Value::boolean(true)}));
        QVERIFY(!f.rig->cwKeying());
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "cw_key", {Value::boolean(true)}));
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        call(*f.rig, "cw_key", {Value::boolean(true), Value::number(2'000.0)});
        QVERIFY(f.rig->cwKeying());
        for (int i = 0; i < 80 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "set_ptt", {Value::boolean(true)}));
        call(*f.rig, "set_ptt", {Value::boolean(false)}); // releases immediately, with ramp
        QVERIFY(!f.rig->cwKeying());
        QVERIFY(!f.rig->transmitting());
        // A release without a session does no harm; the PTT keys again as before.
        call(*f.rig, "cw_key", {Value::boolean(false)});
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        for (int i = 0; i < 80 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        // While the PTT is up, the key refuses.
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "cw_key", {Value::boolean(true)}));
        f.rig->releasePtt();
        QVERIFY(!f.rig->transmitting());
    }

    // Dead-man timer (10 s). A key that stays down
    // is released by StyXmtr; it keys again only after a release.
    void cwTasteTotmann() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        f.rig->cwKey(true, start);
        std::this_thread::sleep_for(std::chrono::milliseconds(9'500));
        QVERIFY(f.rig->transmitting());
        for (int i = 0; i < 120 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(!f.rig->transmitting());
        const double fell = std::chrono::duration<double>(Clock::now() - start).count();
        QVERIFY2(fell > 10.0 && fell < 11.5, std::to_string(fell).c_str());
        f.rig->cwKey(true, Clock::now()); // not released yet: nothing
        QVERIFY(!f.rig->cwKeying());
        f.rig->cwKey(false, Clock::now());
        f.rig->cwKey(true, Clock::now());
        QVERIFY(f.rig->cwKeying());
        f.rig->cwKey(false, Clock::now());
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        QVERIFY(!f.rig->cwKeying());
    }

    // Offset compensation: on a direct band the centre of
    // reception moves by the RX offset. On QO-100 StyXmtr plans the LO with the offset, the
    // centre stays on the transponder (rxOffsetKeepsTheWholeTransponder).
    void rxOffsetShiftsReception() {
        double plain = 0.0;
        double direct = 0.0;
        for (const double offset : {0.0, 500.0}) {
            Fixture f(45.0, 0.0, false, 0.0, {{"rx_offset_hz", offset}});
            call(*f.rig, "open");
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
            const double centre = call(*f.rig, "iq_status").get("center_hz").asDouble();
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
            const double centreDirect = call(*f.rig, "iq_status").get("center_hz").asDouble();
            if (offset == 0.0) {
                plain = centre;
                direct = centreDirect;
            } else {
                QVERIFY2(std::abs(centre - plain) < 1.0, std::to_string(centre - plain).c_str());
                QCOMPARE(centreDirect - direct, offset);
            }
        }
    }

    // Reported: with an RX offset entered, the waterfall slid to the
    // side, the transponder was no longer fully visible - the RX LO was
    // planned without the offset. Here the LNB deviates by the offset, and the
    // offset compensates it: edge1 complete, the carrier in its place.
    void rxOffsetKeepsTheWholeTransponder() {
        const auto [low, high] = qo100::nbEdges("edge1");
        double plainSpan = 0.0;
        for (const double offset : {0.0, -40'000.0, 40'000.0}) {
            Fixture f(45.0, offset, false, 0.0, {{"rx_offset_hz", offset}});
            call(*f.rig, "open");
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            while (f.sweeps < 5 && std::chrono::steady_clock::now() < until) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            QVERIFY(f.sweeps >= 5);
            const Value sweep = f.sweep();
            const std::string at = std::to_string(offset);
            QVERIFY2(std::abs(sweep.get("center_hz").asDouble() - (low + high) / 2.0) < 1.0,
                     (at + ": Mitte " + std::to_string(sweep.get("center_hz").asDouble())).c_str());
            if (offset == 0.0) {
                plainSpan = sweep.get("span_hz").asDouble();
            }
            QVERIFY2(std::abs(sweep.get("span_hz").asDouble() - plainSpan) < 1.0,
                     (at + ": Breite " + std::to_string(sweep.get("span_hz").asDouble())).c_str());
            const std::string& points = sweep.get("points").asString();
            const auto peak = std::max_element(points.begin(), points.end(),
                                               [](char a, char b) { return (unsigned char)a < (unsigned char)b; });
            const double expected = (kDial + kToneHz - low) / ((high - low) / double(points.size()));
            QVERIFY2(
                std::abs(double(peak - points.begin()) - expected) <= 2.0,
                (at + ": Traeger bei " + std::to_string(peak - points.begin()) + " statt " + std::to_string(expected))
                    .c_str());
        }
    }

    // Beacon correction off (GPS-locked stations): the beacon is still measured,
    // S-meter and status run, but none of it goes into reception. Back on,
    // the correction glides to the offset without reconnecting.
    void beaconCorrectionOff() {
        constexpr double kLnbError = 1234.5;
        Fixture f(45.0, kLnbError);
        call(*f.rig, "open");
        call(*f.rig, "set_beacon_correction", {Value::boolean(false)});
        const auto start = std::chrono::steady_clock::now();
        auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
        Value status;
        while (elapsed() < 20.0 && !(status = call(*f.rig, "beacon_status")).get("pll_locked").asBool()) {
            QTest::qWait(100);
        }
        QVERIFY2(status.get("locked").asBool(), "Bake rastet nicht ein");
        QVERIFY(std::abs(status.get("offset_hz").asDouble() - kLnbError) < 2.0);
        QVERIFY(!status.get("correction").asBool());
        QTest::qWait(1500);
        status = call(*f.rig, "beacon_status");
        QVERIFY2(status.get("applied_offset_hz").isNull(), "Korrektur wirkt trotz aus");
        Value meter;
        while (elapsed() < 30.0 && (meter = call(*f.rig, "s_meter")).isNull()) {
            QTest::qWait(100);
        }
        QVERIFY2(!meter.isNull(), "kein S-Meter ohne Bakenkorrektur");

        call(*f.rig, "set_beacon_correction", {Value::boolean(true)});
        const double on = elapsed();
        while (elapsed() < on + 10.0) {
            status = call(*f.rig, "beacon_status");
            if (!status.get("applied_offset_hz").isNull() &&
                std::abs(status.get("applied_offset_hz").asDouble() - kLnbError) < 2.0) {
                break;
            }
            QTest::qWait(100);
        }
        QVERIFY(status.get("correction").asBool());
        QVERIFY2(!status.get("applied_offset_hz").isNull() &&
                     std::abs(status.get("applied_offset_hz").asDouble() - kLnbError) < 2.0,
                 "Korrektur kommt nach dem Einschalten nicht an");

        call(*f.rig, "set_beacon_correction", {Value::boolean(false)});
        QVERIFY(call(*f.rig, "beacon_status").get("applied_offset_hz").isNull());
    }

    // The TX offset moves the carrier by exactly as much (CW-D: carrier on the display).
    void txOffsetShiftsTheCarrier() { checkTxOffset(300.0, std::nullopt); }

    // set_tx_offset applies immediately, without reopening,
    // and replaces the value from the configuration.
    void txOffsetAppliesWithoutReconnect() { checkTxOffset(300.0, -450.0); }

    // The beacon guard applies where the signal lands, the displayed frequency,
    // not where the TX offset makes the Pluto tune to: with +10 kHz the Pluto
    // tunes to 10489.750 for a display of 10489.740, and the signal lands on
    // 10489.740, next to the middle beacon (DK1WP, b57).
    void txOffsetBeaconGuardUsesDisplayedFrequency() {
        Fixture f(45.0, 0.0, true, 0.0, {{"tx_offset_hz", 10'000.0}});
        call(*f.rig, "open");
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        call(*f.rig, "set_frequency", {Value::integer(10'489'740'000)});
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        // And the other way round: on the beacon itself it is refused, even if
        // the offset tunes the Pluto away from it.
        call(*f.rig, "set_tx_offset", {Value::number(-10'000.0)});
        call(*f.rig, "set_frequency", {Value::integer(10'489'750'000)});
        bool refused = false;
        try {
            call(*f.rig, "set_ptt", {Value::boolean(true)});
        } catch (const std::exception&) {
            refused = true;
        }
        if (!refused) {
            call(*f.rig, "set_ptt", {Value::boolean(false)});
        }
        QVERIFY(refused);
    }

    // The receive range of a radio holds at the device: QO-100 arrives behind the LNB
    // at about 740 MHz, so 400 to 800 MHz lets it and 70 cm in and keeps 23 cm out.
    void receiveRangeHoldsAtTheDevice() {
        const auto refused = [](Fixture& f, double hz) {
            try {
                call(*f.rig, "set_frequency", {Value::integer(std::int64_t(hz))});
            } catch (const rig::RigException& error) {
                return std::string(error.what()).find("Frequenzbereichs dieses Radios") != std::string::npos;
            }
            return false;
        };
        // The band selection offers what the range reaches.
        const auto offered = [](Fixture& f) {
            const Value info = call(*f.rig, "band_info");
            QStringList out;
            for (const Value& band : info.get("bands").items()) {
                out << QString::fromStdString(band.get("key").asString());
            }
            if (info.get("qo100").asBool()) {
                out << QStringLiteral("qo100");
            }
            return out.join(QLatin1Char(' '));
        };
        {
            Fixture f(45.0, 0.0, false, 0.0, {{"rx_range_low_hz", 400e6}, {"rx_range_high_hz", 800e6}});
            call(*f.rig, "open");
            QVERIFY(!refused(f, 432'200'000.0));
            QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(432'200'000));
            QVERIFY(refused(f, 1'296'200'000.0));
            QVERIFY(refused(f, 144'300'000.0));
            QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(432'200'000));
            QVERIFY(!refused(f, 10'489'800'000.0));
            QCOMPARE(offered(f), QStringLiteral("70cm qo100"));
            call(*f.rig, "close");
        }
        Fixture f(45.0, 0.0, false, 0.0, {{"rx_range_low_hz", 100e6}, {"rx_range_high_hz", 200e6}});
        call(*f.rig, "open");
        QVERIFY(!refused(f, 144'300'000.0));
        QVERIFY(refused(f, 10'489'700'000.0));
        QCOMPARE(offered(f), QStringLiteral("2m"));
        call(*f.rig, "close");
    }

    // QO-100 through an up-converter: the display keeps the downlink, the Pluto
    // transmits on the uplink minus the oscillator. A direct band stays direct,
    // also where its LO would suit the other one (13 cm holds the uplink itself).
    void txConverterMovesOnlyThePluto_data() {
        QTest::addColumn<double>("converterMhz");
        QTest::addColumn<double>("rateHz");
        QTest::newRow("70 cm") << 1968.0 << 1'344'000.0;
        QTest::newRow("2 m") << 2256.0 << 1'344'000.0;
        // Here the LO changes sides within the transponder.
        QTest::newRow("70 cm, kleine Rate") << 1968.0 << 768'000.0;
    }
    void txConverterMovesOnlyThePluto() {
        QFETCH(double, converterMhz);
        QFETCH(double, rateHz);
        const double converter = converterMhz * 1e6;
        Fixture f(45.0, 0.0, true, rateHz, {{"tx_converter_lo_hz", converter}});
        call(*f.rig, "open");
        const std::vector<std::pair<double, double>> steps = {
            {10'489'700'000.0, 2'400'200'000.0 - converter}, {432'200'000.0, 432'200'000.0},
            {10'489'700'000.0, 2'400'200'000.0 - converter}, {2'400'200'000.0, 2'400'200'000.0},
            {10'489'960'000.0, 2'400'460'000.0 - converter}, {10'489'600'000.0, 2'400'100'000.0 - converter},
        };
        // A refusal names its step instead of ending the program.
        std::string refusal;
        const auto step = [&](const char* name, std::vector<Value> args) {
            try {
                call(*f.rig, name, std::move(args));
            } catch (const std::exception& error) {
                refusal += std::string(name) + ": " + error.what() + "; ";
            }
        };
        for (const auto& [dial, atPluto] : steps) {
            step("set_frequency", {Value::integer(std::int64_t(dial))});
            step("set_rig_mode", {Value::string("USB")});
            QCOMPARE(double(call(*f.rig, "tx_frequency_hz").asInt()), dial);
            {
                std::lock_guard lock(f.txMutex);
                f.txLast.clear();
            }
            // PTT first: the tone then comes at once. On its own TX tune listens before
            // transmitting, and right after a band change it still hears the old band.
            step("set_ptt", {Value::boolean(true)});
            step("set_tx", {Value::string("tx_tune"), Value::boolean(true)});
            for (int i = 0; i < 200 && !f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            QVERIFY2(f.rig->transmitting(),
                     (std::to_string(dial) + " " + refusal + call(*f.rig, "tx_settings").get("tx_tune_note").asString()).c_str());
            QVERIFY2(refusal.empty(), (std::to_string(dial) + " " + refusal).c_str());
            const std::vector<std::complex<float>> block = lastToneBlock(f);
            const double lo = f.backend->loHz(true);
            step("set_tx", {Value::string("tx_tune"), Value::boolean(false)});
            step("set_ptt", {Value::boolean(false)});
            for (int i = 0; i < 200 && f.rig->transmitting(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
            }
            QVERIFY2(refusal.empty(), (std::to_string(dial) + " " + refusal).c_str());
            QVERIFY(!f.rig->transmitting());
            QVERIFY(!block.empty());
            // The tune tone sits 1 kHz above the carrier.
            std::complex<double> acc(0.0, 0.0);
            double total = 0.0;
            for (std::size_t n = 0; n < block.size(); ++n) {
                acc += std::complex<double>(block[n]) *
                       std::polar(1.0, -2.0 * std::numbers::pi * (atPluto + 1'000.0 - lo) * double(n) / rateHz);
                total += std::norm(std::complex<double>(block[n]));
            }
            const double share = std::norm(acc) / double(block.size()) / total;
            QVERIFY2(share > 0.9, (std::to_string(dial) + " LO " + std::to_string(lo) + " " + std::to_string(share)).c_str());
        }
        // The guards keep working on the satellite's frequencies.
        for (const double dial : {10'489'750'000.0, 10'490'200'000.0}) {
            bool refused = false;
            try {
                // Outside the received window already the tuning is refused.
                call(*f.rig, "set_frequency", {Value::integer(std::int64_t(dial))});
                call(*f.rig, "set_ptt", {Value::boolean(true)});
            } catch (const std::exception&) {
                refused = true;
            }
            QVERIFY2(refused, std::to_string(dial).c_str());
            QVERIFY(!f.rig->transmitting());
        }
    }

    // An oscillator that does not fit must not reach the transmitter.
    void txConverterThatDoesNotFitNeverKeys() {
        Fixture f(45.0, 0.0, true, 0.0, {{"tx_converter_lo_hz", 1'104'000'000.0}});
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(10'489'700'000)});
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        try {
            call(*f.rig, "set_ptt", {Value::boolean(true)});
        } catch (const std::exception&) {
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        QVERIFY(!f.rig->transmitting());
        std::lock_guard lock(f.txMutex);
        QCOMPARE(f.txLoud, std::int64_t(0));
    }

    void txOffsetOutOfRangeIsRefused() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        bool refused = false;
        try {
            call(*f.rig, "set_tx_offset", {Value::number(150'000.0)});
        } catch (const std::exception&) {
            refused = true;
        }
        QVERIFY(refused);
    }

    void checkTxOffset(double configured, std::optional<double> live) {
        const double txOffset = live.value_or(configured);
        Fixture f(45.0, 0.0, true, 0.0, {{"tx_offset_hz", configured}});
        call(*f.rig, "open");
        if (live) {
            call(*f.rig, "set_tx_offset", {Value::number(*live)});
        }
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        call(*f.rig, "set_rig_mode", {Value::string("CW-D")});
        const double pitch = core::Config().number("cw_pitch_hz");
        const double rate = 1'344'000.0;
        const double lo = core::Config().effectiveTxLoHz();
        const double carrier = qo100::downlinkToUplink(kDial) - lo;
        std::atomic<bool> feeding{true};
        std::thread feeder([&] {
            std::int64_t n = 0;
            auto due = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
            while (feeding) {
                std::string pcm(2 * 320, '\0');
                for (int i = 0; i < 320; ++i, ++n) {
                    const auto v = static_cast<std::int16_t>(
                        8000.0 * std::sin(2.0 * std::numbers::pi * pitch * double(n) / 16000.0));
                    pcm[2 * i] = char(v & 0xFF);
                    pcm[2 * i + 1] = char((v >> 8) & 0xFF);
                }
                call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                due += std::chrono::milliseconds(20);
                std::this_thread::sleep_until(due);
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        call(*f.rig, "set_ptt", {Value::boolean(true)});
        std::this_thread::sleep_for(std::chrono::milliseconds(900));
        const std::vector<std::complex<float>> block = lastToneBlock(f);
        call(*f.rig, "set_ptt", {Value::boolean(false)});
        feeding = false;
        feeder.join();
        QVERIFY(!block.empty());
        const auto power = [&](double hz) {
            std::complex<double> acc(0.0, 0.0);
            for (std::size_t n = 0; n < block.size(); ++n) {
                acc += std::complex<double>(block[n]) *
                       std::polar(1.0, -2.0 * std::numbers::pi * hz * double(n) / rate);
            }
            return std::norm(acc) / double(block.size() * block.size());
        };
        double total = 0.0;
        for (const auto& v : block) {
            total += std::norm(std::complex<double>(v));
        }
        total /= double(block.size());
        const double shifted = power(carrier + txOffset) / total;
        const double dial = power(carrier) / total;
        qInfo("TX-Offset: Anteil versetzt %.3f, auf der Anzeige %.3f", shifted, dial);
        QVERIFY(shifted > 0.8);
        QVERIFY(dial < 0.1);
        if (live) {
            QVERIFY(power(carrier + configured) / total < 0.1);
        }
    }

    // CW-D/CW-R-D: a program delivers the CW tone at CW pitch,
    // the carrier lies on the displayed frequency - also on QO-100, where CW
    // itself does not transmit.
    void cwDataSendsTheCarrierOnTheDial() {
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        const double pitch = core::Config().number("cw_pitch_hz");
        QVERIFY(pitch > 0.0);
        const double rate = 1'344'000.0;
        const double lo = core::Config().effectiveTxLoHz();
        const double carrier = qo100::downlinkToUplink(kDial) - lo;
        for (const char* mode : {"CW-D", "CW-R-D"}) {
            call(*f.rig, "set_rig_mode", {Value::string(mode)});
            std::atomic<bool> feeding{true};
            std::thread feeder([&] {
                std::int64_t n = 0;
                auto due = std::chrono::steady_clock::now() - std::chrono::milliseconds(100);
                while (feeding) {
                    std::string pcm(2 * 320, '\0');
                    for (int i = 0; i < 320; ++i, ++n) {
                        const auto v = static_cast<std::int16_t>(
                            8000.0 * std::sin(2.0 * std::numbers::pi * pitch * double(n) / 16000.0));
                        pcm[2 * i] = char(v & 0xFF);
                        pcm[2 * i + 1] = char((v >> 8) & 0xFF);
                    }
                    call(*f.rig, "submit_tx_audio", {Value::bytes(pcm), Value::integer(16000)});
                    due += std::chrono::milliseconds(20);
                    std::this_thread::sleep_until(due);
                }
            });
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            call(*f.rig, "set_ptt", {Value::boolean(true)});
            std::this_thread::sleep_for(std::chrono::milliseconds(900));
            const std::vector<std::complex<float>> block = lastToneBlock(f);
            call(*f.rig, "set_ptt", {Value::boolean(false)});
            feeding = false;
            feeder.join();
            const auto power = [&](double hz) {
                std::complex<double> acc(0.0, 0.0);
                for (std::size_t n = 0; n < block.size(); ++n) {
                    acc += std::complex<double>(block[n]) *
                           std::polar(1.0, -2.0 * std::numbers::pi * hz * double(n) / rate);
                }
                return std::norm(acc) / double(block.size() * block.size());
            };
            double total = 0.0;
            for (const auto& v : block) {
                total += std::norm(std::complex<double>(v));
            }
            total /= double(block.size());
            QVERIFY2(total > 0.0, mode);
            const double share = power(carrier) / total;
            qInfo("%s: Anteil auf der angezeigten Frequenz %.3f", mode, share);
            QVERIFY2(share > 0.8, qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(mode)).arg(share)));
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }

    // Simplex on the direct bands, and on QO-100 with a radio set to it: while transmitting
    // reception is muted and the waterfall stands still; afterwards both continue.
    void simplexStummUndWasserfallSteht_data() {
        QTest::addColumn<bool>("qo100");
        QTest::newRow("2 m") << false;
        QTest::newRow("QO-100") << true;
    }
    void simplexStummUndWasserfallSteht() {
        QFETCH(const bool, qo100);
        Fixture f(45.0, 0.0, true, 0.0, {{"simplex", qo100 ? 1.0 : 0.0}});
        call(*f.rig, "open");
        QCOMPARE(f.rig->get("simplex").asBool(), qo100);
        if (qo100) {
            QTRY_VERIFY_WITH_TIMEOUT(call(*f.rig, "beacon_status").get("locked").asBool(), 15000);
        } else {
            call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        }
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        if (!qo100) { // there CW has no PTT
            call(*f.rig, "set_rig_mode", {Value::string("CW")});
        }
        auto audio = f.rig->openAudio(16'000);
        listen(*audio, 3.5); // AGC and noise estimate (3 s) settled
        const double before = rms(listen(*audio, 0.5));
        QVERIFY2(before > 1e-3, std::to_string(before).c_str());

        call(*f.rig, "set_ptt", {Value::boolean(true)});
        for (int i = 0; i < 80 && !f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(f.rig->transmitting());
        listen(*audio, 0.5); // what was already in the queue before keying
        const int held = f.sweeps;
        const double during = rms(listen(*audio, 0.5));
        QCOMPARE(int(f.sweeps), held);
        QVERIFY2(during < before / 100.0, (std::to_string(during) + " / " + std::to_string(before)).c_str());
        if (qo100) { // the beacon still holds the frequency
            QVERIFY(call(*f.rig, "beacon_status").get("locked").asBool());
        }

        call(*f.rig, "set_ptt", {Value::boolean(false)});
        for (int i = 0; i < 120 && f.rig->transmitting(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        QVERIFY(!f.rig->transmitting());
        // Tail: right after release it is still silent (TX buffer and
        // RX blocks from the transmit time; with Tune a tone used to linger).
        const double tail = rms(listen(*audio, 0.15));
        QVERIFY2(tail < before / 100.0, (std::to_string(tail) + " / " + std::to_string(before)).c_str());
        // Afterwards reception is not louder than before: the AGC did not turn up
        // on silence while transmitting.
        listen(*audio, 0.6);
        const double after = rms(listen(*audio, 0.4));
        QVERIFY2(after < before * 1.5 && after > before / 1.5,
                 (std::to_string(after) + " / " + std::to_string(before)).c_str());
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (f.sweeps < held + 3 && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        QVERIFY2(f.sweeps >= held + 3, std::to_string(f.sweeps).c_str());
        audio->close();
        if (qo100) { // measures the own signal
            Value options = Value::map();
            options.set("callsign", Value::string("DL1EGL"));
            try {
                call(*f.rig, "tx_calibrate_start", {options});
                QFAIL("TX-Abgleich trotz Simplex");
            } catch (const rig::RigException& error) {
                QVERIFY2(std::string(error.what()).find("Duplex") != std::string::npos, error.what());
            }
        }
    }

    // Without a beacon: on 2 m S9 = -93 dBm per
    // IARU Region 1. Waterfall and S-meter get the reference, the level correction
    // shifts it by exactly its value.
    void pegelbezugOhneBakeAufZweiMeter() {
        Fixture f;
        call(*f.rig, "open");
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(145'500'000))});
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        const auto s9Below = [&f](int after) -> double {
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            while (f.sweeps < after + 2 && std::chrono::steady_clock::now() < until) {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            std::lock_guard lock(f.mutex);
            const Value& v = f.lastSweep.get("s9_below_ref_db");
            return v.kind() == Value::Kind::Null ? std::nan("") : v.asDouble();
        };
        const double before = s9Below(f.sweeps);
        QVERIFY2(std::isfinite(before), "kein S9-Bezug auf 2 m");
        const Value meter = call(*f.rig, "s_meter");
        QVERIFY(!meter.isNull());
        QCOMPARE(QString::fromStdString(meter.get("reference").asString()), QStringLiteral("iaru_r1_vhf"));
        QVERIFY(std::abs(meter.get("dbm").asDouble() - (-93.0 + meter.get("db_vs_beacon").asDouble())) < 0.11);
        QCOMPARE(call(*f.rig, "rx_settings").get("level_offset_db").asDouble(), 0.0);
        // A memory receive window on the same frequency receives (before 16 Dec 2026 its chain
        // threw on a direct band and the slot closed) and reads the same S-meter (its own
        // filter, the same S9 line); the fake has none.
        {
            call(*f.rig, "aux_open",
                 {Value::integer(0), Value::integer(std::int64_t(145'500'000)), Value::string("USB")});
            Value aux;
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            while ((aux = auxSlot(*f.rig, 0).get("s_meter")).isNull() && std::chrono::steady_clock::now() < until) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            QVERIFY2(!aux.isNull(), auxSlot(*f.rig, 0).debugString().c_str());
            QCOMPARE(QString::fromStdString(aux.get("reference").asString()), QStringLiteral("iaru_r1_vhf"));
            const double main = call(*f.rig, "s_meter").get("db_vs_beacon").asDouble();
            QVERIFY2(std::abs(aux.get("db_vs_beacon").asDouble() - main) < 6.0,
                     (std::to_string(aux.get("db_vs_beacon").asDouble()) + " / " + std::to_string(main)).c_str());
            call(*f.rig, "aux_close", {Value::integer(0)});
            QVERIFY(auxSlot(*f.rig, 0).get("s_meter").isNull());
        }
        // The S-meter reads like the S-scale of the waterfall (previously free
        // noise showed S4 in the waterfall and S7 on the meter): the highest
        // column in the passband. Some slack, because measurement and picture do not come
        // from the same sweep.
        {
            // Full range, so that the picture does not cut off the noise at the bottom.
            call(*f.rig, "set_scope", {Value::string("scope_range"), Value::number(200.0)});
            s9Below(f.sweeps);
            s9Below(f.sweeps);
            Value sweep;
            {
                std::lock_guard lock(f.mutex);
                sweep = f.lastSweep;
            }
            const std::string& points = sweep.get("points").asString();
            const double low = sweep.get("low_hz").asDouble();
            const double high = sweep.get("high_hz").asDouble();
            const double range = sweep.get("range_db").asDouble();
            const double below = sweep.get("s9_below_ref_db").asDouble();
            const auto highestS = [&](double fromHz, double toHz) {
                double best = 0.0;
                for (std::size_t i = 0; i < points.size(); ++i) {
                    const double hz = low + (double(i) + 0.5) / double(points.size()) * (high - low);
                    if (hz < fromHz || hz > toHz) {
                        continue;
                    }
                    const double underRef = (160.0 - double(static_cast<unsigned char>(points[i]))) / 160.0 * range;
                    best = std::max(best, 9.0 + (below - underRef) / 6.0);
                }
                return best;
            };
            const double dial = 145'500'000.0;
            const double reading = call(*f.rig, "s_meter").get("db_vs_beacon").asDouble() / 6.0 + 9.0;
            const double inner = highestS(dial + 300.0, dial + 2'400.0);
            const double outer = highestS(dial, dial + 3'700.0);
            int lowest = 255;
            for (unsigned char c : points) {
                lowest = std::min(lowest, int(c));
            }
            qInfo() << "S-Meter" << reading << "Wasserfall im Durchlass" << inner << "bis" << outer << "Umfang" << range
                    << "kleinster Bildpunkt" << lowest;
            QVERIFY2(
                reading >= inner - 0.7 && reading <= outer + 0.7,
                qPrintable(QStringLiteral("S-Meter S%1, Wasserfall S%2 bis S%3").arg(reading).arg(inner).arg(outer)));
        }

        call(*f.rig, "set_rx", {Value::string("level_offset_db"), Value::number(6.0)});
        QCOMPARE(call(*f.rig, "rx_settings").get("level_offset_db").asDouble(), 6.0);
        const double after = s9Below(f.sweeps);
        QVERIFY2(std::abs(after - before - 6.0) < 0.02,
                 (std::to_string(before) + " -> " + std::to_string(after)).c_str());
        // On QO-100 without a locked beacon it stays without reference.
        call(*f.rig, "set_rx", {Value::string("level_offset_db"), Value::number(0.0)});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(10'489'750'000))});
        QVERIFY(call(*f.rig, "s_meter").isNull() || call(*f.rig, "s_meter").get("reference").isNull());
    }

    // Sequence of Auto-VFO and Auto-RIT - states, refusals,
    // abort on retuning and on switching to a direct band.
    void autoVfoUndAutoRit() {
        Fixture f;
        call(*f.rig, "open");
        QCOMPARE(call(*f.rig, "auto_vfo_status").get("state").asString(), std::string("idle"));
        QCOMPARE(call(*f.rig, "auto_rit_status").get("active").asBool(), false);
        call(*f.rig, "set_rig_mode", {Value::string("CW")});
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "auto_vfo_start"));
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "auto_rit_set", {Value::boolean(true)}));
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        std::this_thread::sleep_for(std::chrono::milliseconds(1200)); // collect lead-in
        call(*f.rig, "auto_vfo_start");
        Value st = call(*f.rig, "auto_vfo_status");
        QCOMPARE(st.get("state").asString(), std::string("listening"));
        QVERIFY2(st.get("pre_s").asDouble() > 0.5, std::to_string(st.get("pre_s").asDouble()).c_str());
        QCOMPARE(st.get("max_s").asDouble(), 15.0);
        // Retuned: the thread aborts at the next tick.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial + 2000))});
        for (int i = 0; i < 40 && call(*f.rig, "auto_vfo_status").get("state").asString() == "listening"; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        st = call(*f.rig, "auto_vfo_status");
        QCOMPARE(st.get("state").asString(), std::string("aborted"));
        QCOMPARE(st.get("reason").asString(), std::string("retuned"));
        call(*f.rig, "auto_vfo_start");
        call(*f.rig, "auto_vfo_cancel");
        QCOMPARE(call(*f.rig, "auto_vfo_status").get("state").asString(), std::string("cancelled"));

        // Auto-RIT: RIT on with offset 0, Auto-VFO locked meanwhile.
        call(*f.rig, "auto_vfo_start");
        call(*f.rig, "auto_rit_set", {Value::boolean(true)});
        QCOMPARE(call(*f.rig, "auto_vfo_status").get("state").asString(), std::string("cancelled"));
        Value rit = call(*f.rig, "auto_rit_status");
        QCOMPARE(rit.get("active").asBool(), true);
        QCOMPARE(call(*f.rig, "vfo_settings").get("rit").asBool(), true);
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "auto_vfo_start"));
        std::this_thread::sleep_for(std::chrono::milliseconds(2300)); // two ticks
        rit = call(*f.rig, "auto_rit_status");
        QVERIFY(rit.get("active").asBool());
        QVERIFY(rit.get("seconds").asDouble() > 0.0);
        call(*f.rig, "auto_rit_set", {Value::boolean(false)});
        rit = call(*f.rig, "auto_rit_status");
        QCOMPARE(rit.get("active").asBool(), false);
        QCOMPARE(rit.get("reason").asString(), std::string("off"));
        QCOMPARE(call(*f.rig, "vfo_settings").get("rit").asBool(), false);
        // RIT switched off by hand ends Auto-RIT.
        call(*f.rig, "auto_rit_set", {Value::boolean(true)});
        call(*f.rig, "set_vfo", {Value::string("rit"), Value::boolean(false)});
        for (int i = 0; i < 40 && call(*f.rig, "auto_rit_status").get("active").asBool(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        QCOMPARE(call(*f.rig, "auto_rit_status").get("reason").asString(), std::string("rit_off"));
        // A direct band ends both, and they do not exist there.
        call(*f.rig, "auto_rit_set", {Value::boolean(true)});
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(144'300'000))});
        QCOMPARE(call(*f.rig, "auto_rit_status").get("reason").asString(), std::string("band"));
        bool refusedDirect = false;
        try {
            call(*f.rig, "auto_vfo_start");
        } catch (const rig::RigException& error) {
            refusedDirect = std::string(error.what()).find("nur auf QO-100") != std::string::npos;
        }
        QVERIFY(refusedDirect);
        // A running Auto-RIT on close: the thread ends along with it.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        call(*f.rig, "auto_rit_set", {Value::boolean(true)});
        call(*f.rig, "auto_vfo_status");
    }

    // I/Q recording and read_audio on the synthetic device.
    void iqAufnahmeUndReadAudio() {
        QVERIFY(configDir_.isValid());
        Fixture f;
        QVERIFY_THROWS_EXCEPTION(rig::RigException, call(*f.rig, "start_iq_recording", {Value::string("x")}));
        call(*f.rig, "open");
        const QString base = configDir_.filePath(QStringLiteral("aufnahme/probe"));
        const Value path = call(*f.rig, "start_iq_recording",
                                {Value::string(base.toStdString()), Value::string("Probe")});
        QVERIFY(QString::fromStdString(path.asString()).endsWith(QStringLiteral("probe.iq")));
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        call(*f.rig, "stop_iq_recording");
        call(*f.rig, "stop_iq_recording"); // twice does no harm
        const iq::IqReader reader(path.asString());
        QVERIFY2(reader.samplesInFile() > 65'536, std::to_string(reader.samplesInFile()).c_str());
        QCOMPARE(reader.meta().samples, reader.samplesInFile());
        QCOMPARE(QString::fromStdString(reader.meta().note), QStringLiteral("Probe"));
        QVERIFY(reader.meta().sampleRateHz > 0.0);
        QCOMPARE(reader.meta().lnbLoHz, qo100::kLnbLoNominal);
        const dsp::CVec data = reader.readAll();
        QVERIFY(iq::measureLevels(data).rmsDbfs > -60.0);
        // read_audio: 16 bit, 48 kHz, via the method table.
        const Value pcm = call(*f.rig, "read_audio", {Value::number(0.5)});
        QVERIFY(pcm.asString().size() > 0);
        QCOMPARE(pcm.asString().size() % 2, std::size_t(0));
    }

    // Recording in layout 2: record I/Q as WAV/RF64, split, play back.
    void iqWavRecordsAndPlays() {
        QVERIFY(configDir_.isValid());
        QVERIFY(QDir(configDir_.path()).mkpath(QStringLiteral("iqwav")));
        const auto refusedWith = [](const std::function<void()>& what, const char* part) {
            try {
                what();
            } catch (const rig::RigException& error) {
                return std::string(error.what()).find(part) != std::string::npos;
            }
            return false;
        };
        Fixture f(45.0, 0.0, true);
        call(*f.rig, "open");

        // One file, 16 bit.
        const std::string base = configDir_.filePath(QStringLiteral("iqwav/probe_IQ")).toStdString();
        const std::string path = call(*f.rig, "iq_record_start", {Value::string(base), Value::integer(16)}).asString();
        QVERIFY(QString::fromStdString(path).endsWith(QStringLiteral("probe_IQ.wav")));
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        const Value during = call(*f.rig, "iq_status");
        QVERIFY(during.get("recording").get("bytes").asDouble() > 0.0);
        const double center = during.get("center_hz").asDouble();
        const double rate = during.get("rate_hz").asDouble();
        call(*f.rig, "iq_record_stop");
        QVERIFY(call(*f.rig, "iq_status").get("recording").isNull());
        QVERIFY(call(*f.rig, "iq_status").get("note").asString().starts_with("Gespeichert"));
        {
            iq::WavIqReader reader;
            QCOMPARE(QString::fromStdString(reader.open(path)), QString());
            QCOMPARE(reader.sampleRateHz(), std::round(rate));
            QCOMPARE(reader.bits(), 16);
            QVERIFY(reader.meta().has_value());
            QCOMPARE(reader.centerHz(), center);
            QVERIFY2(reader.lengthSamples() > 65'536, std::to_string(reader.lengthSamples()).c_str());
            dsp::CVec data(std::size_t(reader.lengthSamples()));
            QCOMPARE(reader.read(data), data.size());
            QVERIFY(iq::measureLevels(data).rmsDbfs > -60.0);
        }

        // Split, 32-bit float: the reader appends the parts.
        const std::string splitBase = configDir_.filePath(QStringLiteral("iqwav/split_IQ")).toStdString();
        const std::string first = call(*f.rig, "iq_record_start",
                                       {Value::string(splitBase), Value::integer(32), Value::integer(300'000)})
                                      .asString();
        QVERIFY(QString::fromStdString(first).endsWith(QStringLiteral("split_IQ_001.wav")));
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        call(*f.rig, "iq_record_stop");
        QVERIFY(QFile::exists(configDir_.filePath(QStringLiteral("iqwav/split_IQ_002.wav"))));
        {
            iq::WavIqReader whole;
            QCOMPARE(QString::fromStdString(whole.open(first)), QString());
            QVERIFY(whole.isFloat());
            iq::WavIqReader one;
            QCOMPARE(QString::fromStdString(one.open(splitBase + "_002.wav")), QString());
            QVERIFY(whole.lengthSamples() > one.lengthSamples());
        }

        // Playback: the file replaces the Pluto, tuning only within the recording.
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial))});
        const Value started = call(*f.rig, "iq_play_start", {Value::string(path)});
        QVERIFY(started.get("playing").get("length_s").asDouble() > 0.0);
        QVERIFY(refusedWith([&] { call(*f.rig, "set_frequency", {Value::integer(std::int64_t(center + 2e6))}); },
                            "außerhalb der I/Q-Aufnahme"));
        call(*f.rig, "set_frequency", {Value::integer(std::int64_t(kDial + 10'000))});
        QVERIFY(refusedWith([&] { call(*f.rig, "set_ptt", {Value::boolean(true)}); }, "I/Q-Wiedergabe"));
        QVERIFY(refusedWith([&] { call(*f.rig, "iq_record_start", {Value::string(base + "x")}); }, "Wiedergabe"));
        for (int i = 0; i < 100 && !call(*f.rig, "iq_status").get("playing").isNull(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        const Value after = call(*f.rig, "iq_status");
        QVERIFY(after.get("playing").isNull());
        QCOMPARE(after.get("note").asString(), std::string("Wiedergabe zu Ende"));
        QCOMPARE(call(*f.rig, "read_state").get("freq_hz").asInt(), std::int64_t(kDial));

        // Stopping by hand, and a recording with a different rate is rejected.
        call(*f.rig, "iq_play_start", {Value::string(path)});
        call(*f.rig, "iq_play_stop");
        QVERIFY(call(*f.rig, "iq_status").get("playing").isNull());
        const QString other = configDir_.filePath(QStringLiteral("iqwav/other.wav"));
        {
            iq::IqMeta meta;
            meta.sampleRateHz = 48'000.0;
            meta.loHz = 739'000'000.0;
            iq::WavIqFile file(std::filesystem::path(other.toStdU16String()), 16, meta);
            file.write(dsp::CVec(4800, {0.1f, 0.0f}));
        }
        QVERIFY(refusedWith([&] { call(*f.rig, "iq_play_start", {Value::string(other.toStdString())}); }, "kS/s"));
    }

    // RF64 (over 4 GB) built by hand, and the centre from foreign file names.
    void iqWavReadsRf64AndNames() {
        QCOMPARE(iq::WavIqReader::centerFromName("20261125_071230UTC_10489750kHz_IQ.wav"), 10'489'750'000.0);
        QCOMPARE(iq::WavIqReader::centerFromName("SDRSharp_20261125_071230Z_10489550000Hz_IQ.wav"), 10'489'550'000.0);
        QCOMPARE(iq::WavIqReader::centerFromName("25-Nov-2026 071230.123 10489.550MHz.wav"), 10'489'550'000.0);
        QCOMPARE(iq::WavIqReader::centerFromName("ohne.wav"), 0.0);

        std::string bytes;
        const auto u16 = [&](std::uint16_t v) { bytes.append(reinterpret_cast<const char*>(&v), 2); };
        const auto u32 = [&](std::uint32_t v) { bytes.append(reinterpret_cast<const char*>(&v), 4); };
        const auto u64 = [&](std::uint64_t v) { bytes.append(reinterpret_cast<const char*>(&v), 8); };
        bytes += "RF64";
        u32(0xFFFFFFFFu);
        bytes += "WAVE";
        bytes += "ds64";
        u32(28);
        u64(4 + 36 + 24 + 8 + 8);
        u64(8);
        u64(2);
        u32(0);
        bytes += "fmt ";
        u32(16);
        u16(1);
        u16(2);
        u32(1000);
        u32(4000);
        u16(4);
        u16(16);
        bytes += "data";
        u32(0xFFFFFFFFu);
        u16(16384);
        u16(std::uint16_t(-16384));
        u16(0);
        u16(32767);
        const QString file = configDir_.filePath(QStringLiteral("rf64_144300kHz.wav"));
        {
            QFile out(file);
            QVERIFY(out.open(QIODevice::WriteOnly));
            out.write(bytes.data(), qint64(bytes.size()));
        }
        iq::WavIqReader reader;
        QCOMPARE(QString::fromStdString(reader.open(file.toStdString())), QString());
        QCOMPARE(reader.lengthSamples(), std::int64_t(2));
        QCOMPARE(reader.centerHz(), 144'300'000.0);
        dsp::CVec data(3);
        QCOMPARE(reader.read(data), std::size_t(2));
        QCOMPARE(data[0], std::complex<float>(0.5f, -0.5f));
        QCOMPARE(data[2], std::complex<float>(0.0f, 0.0f));
    }

    void detailViewAnswersWhenAsked() {
        Fixture f;
        call(*f.rig, "open");
        call(*f.rig, "read_detail_view"); // ask first, then it computes
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        const Value view = call(*f.rig, "read_detail_view", {Value::integer(10)});
        QVERIFY(!view.isNull());
        QVERIFY(!view.get("if_points").asString().empty());
        QVERIFY(!view.get("audio_points").asString().empty());
        QVERIFY(view.get("s9_db").isNull());
        QCOMPARE(view.get("audio_span_hz").asDouble(), 6000.0); // at least 6 kHz for the span slider
        // Small span: the UI reports it, only the
        // section is delivered, with four times as many points per Hz.
        call(*f.rig, "read_detail_view", {Value::integer(10), Value::number(500.0), Value::number(500.0)});
        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        const Value fine = call(*f.rig, "read_detail_view",
                                {Value::integer(10), Value::number(500.0), Value::number(500.0)});
        QCOMPARE(fine.get("if_span_hz").asDouble(), 500.0);
        QCOMPARE(fine.get("audio_span_hz").asDouble(), 500.0);
        const double wideIfPerHz = double(view.get("if_points").asString().size()) /
                                   (2.0 * view.get("if_span_hz").asDouble());
        const double fineIfPerHz = double(fine.get("if_points").asString().size()) / 1000.0;
        QVERIFY2(fineIfPerHz > 3.5 * wideIfPerHz, std::to_string(fineIfPerHz / wideIfPerHz).c_str());
    }

    // WFM: the detail view stayed empty, IF and AF.
    void detailViewAnswersInWfm() {
        Fixture f;
        call(*f.rig, "open");
        call(*f.rig, "set_rig_mode", {Value::string("WFM")});
        call(*f.rig, "read_detail_view");
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        const Value view = call(*f.rig, "read_detail_view", {Value::integer(10)});
        QVERIFY(!view.isNull());
        QVERIFY(!view.get("if_points").asString().empty());
        QVERIFY(!view.get("audio_points").asString().empty());
        QCOMPARE(view.get("if_span_hz").asDouble(), 100'000.0); // the whole channel
        QCOMPARE(view.get("audio_span_hz").asDouble(), 20'000.0); // with pilot tone at 19 kHz
        // 336 kHz IF, 4096 points: +-100 kHz are about 2440 columns.
        const std::size_t wide = view.get("if_points").asString().size();
        QVERIFY2(wide > 2300 && wide < 2600, std::to_string(wide).c_str());
        // Back in USB: 48 kHz again and the narrow section.
        call(*f.rig, "set_rig_mode", {Value::string("USB")});
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        const Value narrow = call(*f.rig, "read_detail_view", {Value::integer(10)});
        QCOMPARE(narrow.get("if_span_hz").asDouble(), dsp::detailIfSpanHz("ssb"));
        QVERIFY(narrow.get("if_points").asString().size() < wide);
        QCOMPARE(narrow.get("audio_span_hz").asDouble(), 6000.0);
    }

    // USB relay with one relay on CONNECT and one on PTT: the first follows the
    // connection, also without a transmit branch, the second the transmission and
    // never closes under power.
    void relaisFolgtVerbindungUndPtt() {
        for (const bool allowTx : {false, true}) {
            std::mutex mutex; // before the rig: its relays still switch when it closes
            std::map<int, bool> on;
            std::vector<double> gainAtPull;
            Fixture f(45.0, 0.0, allowTx);
            const auto state = [&](int relay) {
                std::lock_guard lock(mutex);
                return on[relay];
            };
            f.relays = [&](const core::Config&) -> std::unique_ptr<device::PttSwitch> {
                device::UsbRelayOptions options;
                options.port = "COM1";
                options.sink = [&](const std::vector<std::uint8_t>& bytes) {
                    std::lock_guard lock(mutex);
                    on[bytes[1]] = bytes[2] == 0x01;
                    if (bytes[1] == 2 && bytes[2] == 0x01) {
                        gainAtPull.push_back(f.backend->txHardwaregainDb());
                    }
                };
                std::vector<device::RelayUnit> units;
                units.push_back({"ch340:COM1", std::make_unique<device::UsbRelayDriver>(options),
                                 {{core::RelayEvent::Connect, 100}, {core::RelayEvent::Ptt, 80}}});
                return std::make_unique<device::RelaySwitch>(std::move(units));
            };
            call(*f.rig, "open");
            QTRY_VERIFY(state(1));
            QVERIFY(!state(2));
            if (allowTx) {
                // The CW key waits for the longer lead instead of losing the first character.
                // 50 ms PTT lead, 50 ms reserve and what the relay takes beyond its 30 ms.
                QVERIFY(std::abs(f.rig->cwSessionDelayS() - f.rig->cwDelayS() - 0.15) < 1e-9);
                call(*f.rig, "set_ptt", {Value::boolean(true)});
                QTRY_VERIFY_WITH_TIMEOUT(f.rig->transmitting(), 5000);
                QVERIFY(state(1) && state(2));
                call(*f.rig, "set_ptt", {Value::boolean(false)});
                QVERIFY(!state(2));
                QVERIFY(state(1));
                std::lock_guard lock(mutex);
                QCOMPARE(gainAtPull.size(), std::size_t(1));
                QVERIFY(gainAtPull.front() <= -40.0);
            }
            // The test reaches the relay with and without a transmit branch.
            QVERIFY(call(*f.rig, "ptt_switch_test", {Value::number(0.05)}).asBool());
            QVERIFY(call(*f.rig, "ptt_switch_test", {Value::number(0.05), Value::string("ch340:COM1")}).asBool());
            QVERIFY_THROWS_EXCEPTION(std::exception,
                                     call(*f.rig, "ptt_switch_test", {Value::number(0.05), Value::string("ch340:COM2")}));
            QVERIFY(state(1) && !state(2));
            f.rig->close();
            QVERIFY(!state(1) && !state(2));
        }
    }
};

QTEST_GUILESS_MAIN(TestRig)
#include "tst_rig.moc"
