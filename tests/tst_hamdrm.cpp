// The HamDRM receiver (dsp/hamdrm.h) against recordings made with QSSTV's own
// transmitter (tests/data/hamdrm, mostly from OnAir): modes A, B and E, 2.3 and 2.5 kHz,
// 4/16/64-QAM, both protections, both interleavers and a Reed-Solomon file.
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "../tools/datalink_channel.h"
#include "receive_path.h"
#include "core/config.h"
#include "dect2/hfdig/hfdig_hamdrm_tx.h"
#include "dsp/catch_range.h"
#include "dsp/hamdrm.h"
#include "dsp/hamdrm_bsr.h"
#include "dsp/hamdrm_tx.h"
#include "dsp/txchain.h"
#include "dsp/upconv.h"
#include "hfdig/hfdig_hamdrm_int.h"

using namespace styxmtr::dsp;
using hamdrm::File;
using hamdrm::Receiver;
using hamdrm::Status;

namespace {

// 8 bit, mono, 8 kHz, 44 bytes of header.
FVec recording(const QString& name) {
    QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/hamdrm/") + name + QStringLiteral(".wav"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray raw = file.readAll().mid(44);
    FVec x;
    x.reserve(std::size_t(raw.size()));
    for (const char c : raw) {
        x.push_back((float(static_cast<unsigned char>(c)) - 128.0F) / 256.0F);
    }
    return x;
}

// What the recordings carry (OnAir's tools/hamdrm-ref).
std::vector<std::uint8_t> payload(int bytes) {
    std::vector<std::uint8_t> out;
    std::uint32_t s = 1;
    for (int i = 0; i < bytes; ++i) {
        s = s * 1'103'515'245U + 12'345U;
        out.push_back(std::uint8_t((s >> 16U) & 255U));
    }
    return out;
}

// Band-limited interpolation from 8 kHz to `rate`, as a sound card would deliver it.
FVec atRate(const FVec& x, double rate) {
    FVec out(std::size_t(double(x.size()) * rate / 8'000.0));
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double t = double(i) * 8'000.0 / rate;
        const long at = long(std::floor(t));
        double sum = 0.0;
        for (long k = at - 23; k <= at + 24; ++k) {
            if (k < 0 || k >= long(x.size())) {
                continue;
            }
            const double d = t - double(k);
            const double sinc = d == 0.0 ? 1.0 : std::sin(kPi * d) / (kPi * d);
            sum += double(x[std::size_t(k)]) * sinc * (0.5 + 0.5 * std::cos(kPi * d / 25.0));
        }
        out[i] = float(sum);
    }
    return out;
}

void addNoise(FVec& x, double snrDb) {
    double power = 0.0;
    for (const float v : x) {
        power += double(v) * double(v);
    }
    // S/N in 3 kHz; the noise fills 4 kHz.
    const double sigma = std::sqrt(power / double(x.size()) / std::pow(10.0, snrDb / 10.0) * 4.0 / 3.0);
    std::mt19937 rng(777);
    for (float& v : x) {
        // Box-Muller, so that every standard library gives the same noise.
        const double a = (double(rng()) + 0.5) / 4294967296.0;
        const double b = (double(rng()) + 0.5) / 4294967296.0;
        v += float(sigma * std::sqrt(-2.0 * std::log(a)) * std::cos(2.0 * kPi * b));
    }
}

struct Result {
    std::vector<File> files;
    Status status;
};

Result receive(FVec x, double rate = 8'000.0, std::size_t block = 480) {
    x.resize(x.size() + std::size_t(2.0 * rate), 0.0F);
    Result r;
    Receiver receiver(rate);
    receiver.onFile([&](const File& f) { r.files.push_back(f); });
    for (std::size_t at = 0; at < x.size(); at += block) {
        receiver.feed(&x[at], std::min(block, x.size() - at));
    }
    r.status = receiver.status();
    return r;
}

} // namespace

class TestHamdrm : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }

    // The S/N shown is the real one, also where the signal is too weak to be read: the
    // recommendation for sending is built on it.
    void snrStimmt() {
        for (const char mode : {'A', 'B', 'E'}) {
            for (const int qam : {4, 16, 64}) {
                const hamdrm::TxFormat format{mode, 2.5, qam, false, 0};
                const std::vector<std::uint8_t> content(std::size_t(qam == 4    ? 1'500
                                                                    : qam == 16 ? 3'000
                                                                                : 4'500),
                                                        0x5A);
                const hamdrm::Transmission t = hamdrm::transmission(format, {"a.bin", "DL1EGL", content});
                FVec clean; // 8 kHz, without the silence at both ends
                for (std::size_t i = 6'400; i + 3'200 < t.audio.size(); i += 2) {
                    clean.push_back(t.audio[i]);
                }
                for (const double wanted : {6.0, 9.0, 13.0, 17.0, 21.0}) {
                    FVec noisy = clean;
                    addNoise(noisy, wanted);
                    const double shown = receive(noisy).status.snrDb;
                    const std::string where = std::string(1, mode) + ' ' + std::to_string(qam) + "-QAM " +
                                              std::to_string(wanted) + " dB: " + std::to_string(shown);
                    QVERIFY2(shown > wanted - 2.0 && shown < wanted + 1.0, where.c_str());
                }
            }
        }
    }

    void dateien_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<char>("mode");
        QTest::addColumn<double>("khz");
        QTest::addColumn<int>("qam");
        QTest::addColumn<bool>("high");
        QTest::addColumn<int>("bytes");
        QTest::addColumn<double>("snrDb");
        const auto row = [](const char* name, char mode, double khz, int qam, bool high, int bytes, double snrDb) {
            QTest::newRow(name) << QString::fromLatin1(name) << mode << khz << qam << high << bytes << snrDb;
        };
        row("a23q4n_s", 'A', 2.3, 4, false, 400, 14.0);
        row("a25q64h_s", 'A', 2.5, 64, true, 700, 26.0);
        row("b23q16h_l", 'B', 2.3, 16, true, 400, 18.0);
        row("b25q64n_s", 'B', 2.5, 64, false, 700, 28.0);
        row("e23q4h_l", 'E', 2.3, 4, true, 150, 12.0);
        row("e25q16n_s", 'E', 2.5, 16, false, 250, 20.0);
        row("b25q16n_rs", 'B', 2.5, 16, false, 600, 20.0);
    }

    // Every recording gives the file byte for byte: as made, with noise, and at
    // the rates a recording or a sound card has.
    void dateien() {
        QFETCH(QString, name);
        QFETCH(char, mode);
        QFETCH(double, khz);
        QFETCH(int, qam);
        QFETCH(bool, high);
        QFETCH(int, bytes);
        QFETCH(double, snrDb);
        const FVec clean = recording(name);
        QVERIFY(!clean.empty());
        FVec noisy = clean;
        addNoise(noisy, snrDb);
        const std::vector<std::pair<const char*, Result>> cases = {
            {"clean", receive(clean)},
            {"noisy", receive(noisy)},
            {"48000", receive(atRate(clean, 48'000.0), 48'000.0)},
            {"44100", receive(atRate(clean, 44'100.0), 44'100.0, 441)},
            {"11025", receive(atRate(clean, 11'025.0), 11'025.0, 100'000)},
        };
        for (const auto& [what, r] : cases) {
            QVERIFY2(r.files.size() == 1, what);
            const File& f = r.files.front();
            QVERIFY2(f.data == payload(bytes), what);
            QCOMPARE(QString::fromStdString(f.name), name + QStringLiteral(".bin"));
            QCOMPARE(f.callsign, std::string("N0CALL"));
            QCOMPARE(r.status.mode, mode);
            QCOMPARE(r.status.bandwidthKhz, khz);
            QCOMPARE(r.status.qam, qam);
            QCOMPARE(r.status.highProtection, high);
            QVERIFY2(std::abs(r.status.offsetHz) < 3.0, what);
            QVERIFY2(r.status.fileDone && r.status.missing.empty(), what);
        }
    }

    // Files wrapped by QSSTV's Reed-Solomon coder, 600 bytes each. As many bytes of
    // every block may be missing as it has parity, wherever they are, or half as many
    // may be wrong; with one more the file must not pass for good.
    void reedSolomon_data() {
        QTest::addColumn<int>("level");
        QTest::addColumn<int>("dataBytes");
        QTest::newRow("RS1") << 1 << 224;
        QTest::newRow("RS2") << 2 << 192;
        QTest::newRow("RS3") << 3 << 160;
        QTest::newRow("RS4") << 4 << 128;
    }

    void reedSolomon() {
        QFETCH(int, level);
        QFETCH(int, dataBytes);
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/hamdrm/rs%1.bin").arg(level));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray raw = file.readAll();
        const std::vector<std::uint8_t> sent(raw.begin(), raw.end());
        const std::size_t blocks = sent.size() / 255;
        QCOMPARE(dect2::hamdrm::rsDataBytes("bild.rs" + std::to_string(level)), dataBytes);

        std::mt19937 rng(99);
        // Changes `count` places of every block; returns whether the file comes back.
        const auto survives = [&](int count, bool known) {
            std::vector<std::uint8_t> got = sent;
            std::vector<std::uint8_t> missing(sent.size(), 0);
            for (std::size_t b = 0; b < blocks; ++b) {
                std::vector<std::size_t> places(255);
                for (std::size_t j = 0; j < 255; ++j) {
                    places[j] = j;
                }
                for (std::size_t j = 0; j < std::size_t(count); ++j) {
                    std::swap(places[j], places[j + rng() % (255 - j)]);
                    const std::size_t at = places[j] * blocks + b;
                    got[at] = std::uint8_t(got[at] ^ (1 + rng() % 255));
                    missing[at] = known ? 1 : 0;
                }
            }
            std::vector<std::uint8_t> out;
            std::string extension;
            return dect2::hamdrm::rsFileDecode(got, missing, dataBytes, out, extension) && out == payload(600) &&
                   extension == "jp2";
        };
        const int parity = 255 - dataBytes;
        for (int round = 0; round < 50; ++round) {
            QVERIFY(survives(parity, true));
            QVERIFY(survives(parity / 2, false));
            QVERIFY(!survives(parity + 1, true));
        }
        QVERIFY(survives(0, true));
    }

    // The transmission breaks off, one frame later every time. With Reed-Solomon the
    // file is there before all segments are, without it only with the last one.
    void abgebrochen_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QByteArray>("content");
        QTest::addColumn<bool>("early");
        // An excerpt of what QSSTV-Experimental sends, 19 segments with RS2.
        QFile picture(QStringLiteral(STYXMTR_TEST_DATA_DIR "/sstv/received.jp2"));
        QVERIFY(picture.open(QIODevice::ReadOnly));
        QTest::newRow("with RS") << QStringLiteral("a25q64n_rs2") << picture.readAll() << true;
        const std::vector<std::uint8_t> plain = payload(700);
        QTest::newRow("without RS") << QStringLiteral("b25q64n_s")
                                    << QByteArray(reinterpret_cast<const char*>(plain.data()), qsizetype(plain.size()))
                                    << false;
    }

    void abgebrochen() {
        QFETCH(QString, name);
        QFETCH(QByteArray, content);
        QFETCH(bool, early);
        constexpr std::size_t kFrame = 3'200; // 400 ms
        const FVec x = recording(name);
        QVERIFY(!x.empty());
        int most = 0;
        for (std::size_t end = kFrame; end <= x.size(); end += kFrame) {
            const Result r = receive(FVec(x.begin(), x.begin() + std::ptrdiff_t(end)));
            const Status& s = r.status;
            if (!r.files.empty()) {
                QVERIFY(r.files.front().data == std::vector<std::uint8_t>(content.begin(), content.end()));
                QVERIFY(s.fileDone);
                QVERIFY(most > 0); // it did not complete with the first segment
                QCOMPARE(s.segmentsReceived < s.segmentsTotal, early);
                return;
            }
            QVERIFY(!s.fileDone);
            most = s.segmentsReceived;
        }
        QFAIL("never complete");
    }

    // What is there while a file arrives: the segments one by one, and the bytes from
    // the beginning up to the first gap; none of these with Reed-Solomon.
    void zwischenstand_data() {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("readable");
        QTest::newRow("without RS") << QStringLiteral("b25q64n_s") << true;
        QTest::newRow("with RS") << QStringLiteral("a25q64n_rs2") << false;
    }

    void zwischenstand() {
        QFETCH(QString, name);
        QFETCH(bool, readable);
        const FVec x = recording(name);
        const std::vector<std::uint8_t> content = payload(700);
        Receiver receiver(8'000.0);
        QVERIFY(receiver.progress().segments.empty());
        std::size_t most = 0;
        bool partly = false;
        for (std::size_t at = 0; at < x.size(); at += 480) {
            receiver.feed(&x[at], std::min(std::size_t(480), x.size() - at));
            const hamdrm::Progress p = receiver.progress();
            const Status s = receiver.status();
            QCOMPARE(int(std::count(p.segments.begin(), p.segments.end(), std::uint8_t(1))), s.segmentsReceived);
            if (s.segmentsTotal > 0) {
                QCOMPARE(int(p.segments.size()), s.segmentsTotal);
            }
            most = std::max(most, p.start.size());
            if (readable && !p.start.empty()) {
                QVERIFY(p.start.size() <= content.size());
                QVERIFY(std::equal(p.start.begin(), p.start.end(), content.begin()));
            }
            partly = partly || (s.segmentsReceived > 0 && !s.fileDone);
            if (s.fileDone) {
                QVERIFY(p.start.empty());
            }
        }
        QVERIFY(partly);
        QCOMPARE(most > 0, readable);
    }

    // Our Reed-Solomon coder against the files made by QSSTV's, byte for byte.
    void reedSolomonSenden_data() { reedSolomon_data(); }

    void reedSolomonSenden() {
        QFETCH(int, level);
        QFETCH(int, dataBytes);
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/hamdrm/rs%1.bin").arg(level));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray wanted = file.readAll();
        QVERIFY(dect2::hamdrmRsEncode(payload(600), "jp2", dataBytes) ==
                std::vector<std::uint8_t>(wanted.begin(), wanted.end()));
    }

    // Every format we can send comes back from our own receiver, also with noise.
    void senden_data() {
        QTest::addColumn<char>("mode");
        QTest::addColumn<int>("qam");
        for (const char mode : {'A', 'B', 'E'}) {
            for (const int qam : {4, 16, 64}) {
                QTest::addRow("%c %d", mode, qam) << mode << qam;
            }
        }
    }

    void senden() {
        QFETCH(char, mode);
        QFETCH(int, qam);
        int rs = 0;
        for (const double khz : {2.3, 2.5}) {
            for (const bool high : {true, false}) {
                const hamdrm::TxFormat format{mode, khz, qam, high, rs++};
                const std::string where = std::to_string(khz) + (high ? " high RS" : " normal RS") +
                                          std::to_string(rs - 1);
                const std::vector<std::uint8_t> content = payload(1'500);
                const hamdrm::Transmission t = hamdrm::transmission(format, {"Bild 1 äß/x.jpg", "DL1EGL/P12", content});
                QVERIFY2(std::abs(t.seconds - hamdrm::txSeconds(format, "Bild 1 äß/x.jpg", 1'500)) < 0.01,
                         where.c_str());
                QCOMPARE(hamdrm::txSegments(format, 1'500), t.segments);
                const auto peak = std::max_element(t.audio.begin(), t.audio.end(),
                                                   [](float a, float b) { return std::abs(a) < std::abs(b); });
                // The envelope is what is limited; the audio stays just below it.
                QVERIFY(std::abs(double(*peak)) < hamdrm::kTxPeak + 1e-4);
                QVERIFY(std::abs(double(*peak)) > hamdrm::kTxPeak * 0.8);
                QVERIFY2(t.crestDb < 10.0, std::to_string(t.crestDb).c_str());
                FVec noisy = t.audio;
                addNoise(noisy, qam == 4 ? 14.0 : qam == 16 ? 20.0 : 28.0);
                for (const auto& r : {receive(t.audio, 16'000.0, 960), receive(noisy, 16'000.0, 960)}) {
                    QVERIFY2(r.files.size() == 1, where.c_str());
                    QVERIFY2(r.files.front().data == content, where.c_str());
                    QCOMPARE(r.files.front().name, std::string("Bild_1______x.jpg"));
                    QCOMPARE(r.files.front().callsign, std::string("DL1EGL_P1"));
                    QCOMPARE(r.status.mode, mode);
                    QCOMPARE(r.status.bandwidthKhz, khz);
                    QCOMPARE(r.status.qam, qam);
                    QCOMPARE(r.status.highProtection, high);
                    QCOMPARE(r.status.transportId, t.transportId);
                }
            }
        }
    }

    // Through the transmit chain as in USB-D: neither ALC nor limiter may act, and the
    // data passband (up to 2.8 kHz) must leave the outer carriers alone.
    void sendekette_data() { senden_data(); }

    void sendekette() {
        try {
            QFETCH(char, mode);
            QFETCH(int, qam);
            const std::vector<std::uint8_t> content = payload(400);
            const hamdrm::Transmission t = hamdrm::transmission({mode, 2.5, qam, false, 0},
                                                                {"a.jp2", "N0CALL", content});
            const double alone = receive(t.audio, 16'000.0, 960).status.snrDb;

            constexpr double kRate = 576'000.0;
            styxmtr::wire::Value dict = styxmtr::wire::Value::map();
            dict.set("lnb_lo_hz", styxmtr::wire::Value::number(9'750e6));
            const styxmtr::core::Config config = styxmtr::core::Config::fromDict(dict);
            TxChain chain(kRate, 145'400'000.0, "USB", config);
            chain.setPassband(100.0, 2'800.0, "wide");
            chain.audio().setCompLevel(0);
            chain.audio().setClip(0.0);
            chain.audio().setPresence(0.0);
            chain.audio().setHighpass(0.0);
            chain.tune(145'500'000.0);
            Interpolator up(16'000.0, 3, 3'400.0);
            CVec audio;
            for (const float v : t.audio) {
                audio.emplace_back(v, 0.0F);
            }
            const CVec wide = up(audio);
            // Back to audio at 48 kHz: down by the NCO, twelve samples averaged into one.
            FVec heard;
            constexpr double kOffHz = 40.0; // the receiver is tuned that much too low
            const double step = -2.0 * kPi * (chain.ncoShiftHz() - kOffHz) / kRate;
            std::complex<double> sum;
            std::size_t n = 0;
            double alc = 0.0;
            double peak = 0.0;
            for (std::size_t at = 0; at < wide.size(); at += 576) {
                FVec part;
                for (std::size_t i = at; i < std::min(wide.size(), at + 576); ++i) {
                    part.push_back(wide[i].real());
                }
                for (const cf& v : chain(part)) {
                    sum += std::complex<double>(v) * std::polar(1.0, std::fmod(step * double(n), 2.0 * kPi));
                    if (++n % 12 == 0) {
                        heard.push_back(float(sum.real() / 12.0));
                        sum = 0.0;
                    }
                }
                const auto [blockPeak, blockAlc] = chain.readMeter();
                peak = std::max(peak, blockPeak);
                alc = std::max(alc, blockAlc);
            }
            const auto r = receive(heard, 48'000.0, 960);
            const std::string where = "ALC " + std::to_string(alc) + " dB, peak " + std::to_string(peak) + ", S/N " +
                                      std::to_string(alone) + " -> " + std::to_string(r.status.snrDb) + " dB";
            qInfo("%c %d: %s", mode, qam, where.c_str());
            QVERIFY2(alc < 0.1, where.c_str());
            QVERIFY2(r.files.size() == 1 && r.files.front().data == content, where.c_str());
            QVERIFY2(r.status.snrDb > 22.0, where.c_str());
            QVERIFY2(std::abs(r.status.offsetHz - kOffHz) < 2.0, std::to_string(r.status.offsetHz).c_str());
            // And with noise and a sound card 50 ppm off on top.
            FVec worse = atRate(heard, 8'000.0 * (1.0 + 50e-6));
            addNoise(worse, qam == 4 ? 0.0 : qam == 16 ? 8.0 : 14.0); // over 24 kHz: 9 dB more in 3 kHz
            const auto w = receive(worse, 48'000.0, 960);
            QVERIFY2(w.files.size() == 1 && w.files.front().data == content, std::to_string(w.status.snrDb).c_str());
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
    }

    // Without a calibrated noise floor the AGC must not take the long signal for noise:
    // the file arrives, and the last second is as loud as the first.
    void empfangsketteUnkalibriert() {
        try {
            const std::vector<std::uint8_t> content = payload(3'000);
            const hamdrm::Transmission t = hamdrm::transmission({'A', 2.5, 16, false, 0}, {"a.jp2", "N0CALL", content});
            const double seconds = double(t.audio.size()) / 16'000.0;
            QVERIFY2(seconds > 8.0, std::to_string(seconds).c_str());
            const FVec heard = styxmtr::testing::throughReceiver(t.audio, "USB-D", 20.0);
            const auto level = [&](double from) {
                double sum = 0.0;
                for (std::size_t i = 0; i < 48'000; ++i) {
                    const double v = double(heard.at(std::size_t(from * 48'000.0) + i));
                    sum += v * v;
                }
                return 10.0 * std::log10(sum / 48'000.0);
            };
            const double drop = level(5.0) - level(4.0 + seconds - 1.5);
            const auto r = receive(heard, 48'000.0, 960);
            const std::string where = std::to_string(seconds) + " s, level falls by " + std::to_string(drop) +
                                      " dB, S/N " + std::to_string(r.status.snrDb) + " dB, files " +
                                      std::to_string(r.files.size());
            qInfo("%s", where.c_str());
            QVERIFY2(r.files.size() == 1 && r.files.front().data == content, where.c_str());
            QVERIFY2(std::abs(drop) < 1.5, where.c_str());
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
    }

    // Only chosen segments: they complete a reception that has the rest.
    void nachsenden() {
        const hamdrm::TxFormat format{'B', 2.5, 16, false, 0};
        const std::vector<std::uint8_t> content = payload(20'000);
        const hamdrm::TxFile file{"test.jp2", "N0CALL", content};
        const hamdrm::Transmission whole = hamdrm::transmission(format, file);
        FVec holed = whole.audio;
        const std::size_t middle = holed.size() / 2;
        std::fill(holed.begin() + std::ptrdiff_t(middle), holed.begin() + std::ptrdiff_t(middle + 48'000), 0.0F);
        Receiver receiver(16'000.0);
        std::vector<File> files;
        receiver.onFile([&](const File& f) { files.push_back(f); });
        const auto play = [&](const FVec& x) {
            for (std::size_t at = 0; at < x.size(); at += 960) {
                receiver.feed(&x[at], std::min(std::size_t(960), x.size() - at));
            }
            const FVec pause(32'000, 0.0F);
            receiver.feed(pause.data(), pause.size());
        };
        play(holed);
        QVERIFY(files.empty());
        const std::vector<int> missing = receiver.status().missing;
        QVERIFY(!missing.empty() && missing.size() < 20);
        const hamdrm::Transmission rest = hamdrm::transmission(format, file, missing);
        QVERIFY(rest.seconds < whole.seconds);
        QCOMPARE(rest.transportId, whole.transportId);
        play(rest.audio);
        QCOMPARE(files.size(), std::size_t(1));
        QVERIFY(files.front().data == content);
    }

    // The request as QSSTV writes it (compared with its code, 23 Dec 2026).
    void anforderungFormat() {
        const auto bytes = [](const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); };
        const std::vector<int> gaps{3, 7, 8, 9, 20};
        const std::string longForm = "4711\nH_OK\n77\n3\n7\n8\n9\n20\n-99\na-12ab.rs1\n11110";
        QVERIFY(hamdrm::writeRequest({4711, 77, gaps, "a-12ab.rs1"}, {'B', 2.5, 16, false, 1}) == bytes(longForm));
        const auto r = hamdrm::readRequest(bytes(longForm));
        QVERIFY(r && r->transportId == 4711 && r->segmentBytes == 77 && r->missing == gaps && r->name == "a-12ab.rs1");
        // The short form, once with Windows line ends; -1 means "up to".
        const auto s = hamdrm::readRequest(bytes("4711\r\nH_OK\r\n77\r\n3\r\n7\r\n-1\r\n9\r\n20\r\n-99\r\n"));
        QVERIFY(s && s->missing == gaps && s->name.empty());
        for (const char* wrong : {"", "4711", "4711\nH_OK\n77\n-99\n", "4711\nNO\n77\n3\n-99\n",
                                  "x\nH_OK\n77\n3\n-99\n", "70000\nH_OK\n77\n3\n-99\n", "4711\nH_OK\n0\n3\n-99\n",
                                  "4711\nH_OK\n77\n5\n3\n-99\n", "4711\nH_OK\n77\n3\n-1\n9999999\n-99\n",
                                  "4711\nH_OK\n77\n99999999999999\n-99\n", "4711\nH_OK\n77\n3 4\n-99\n"}) {
            QVERIFY2(!hamdrm::readRequest(bytes(wrong)), wrong);
        }
        QVERIFY(!hamdrm::readRequest(std::vector<std::uint8_t>(100'000, '1')));
    }

    // Requests of two stations under the same number, one after the other, and the
    // picture they are about stays the current file.
    void anforderungGleicheNummer() {
        const hamdrm::TxFormat format{'A', 2.5, 4, false, 0};
        Receiver receiver(16'000.0);
        std::vector<File> files;
        receiver.onFile([&](const File& f) { files.push_back(f); });
        const auto play = [&](FVec x) {
            x.resize(x.size() + 32'000, 0.0F);
            for (std::size_t at = 0; at < x.size(); at += 960) {
                receiver.feed(&x[at], std::min(std::size_t(960), x.size() - at));
            }
        };
        FVec picture = hamdrm::transmission(format, {"test.jp2", "N0CALL", payload(5'000)}).audio;
        std::fill(picture.begin() + std::ptrdiff_t(picture.size() / 2),
                  picture.begin() + std::ptrdiff_t(picture.size() / 2 + 48'000), 0.0F);
        play(picture);
        const hamdrm::Gap gap = receiver.gap();
        QVERIFY(files.empty() && !gap.missing.empty());
        QCOMPARE(gap.name, std::string("test.jp2"));
        QCOMPARE(gap.mode, 'A');
        QCOMPARE(gap.qam, 4);
        QVERIFY(!gap.highProtection && gap.bandwidthKhz == 2.5);
        for (const int first : {1, 30}) {
            const auto data = hamdrm::writeRequest({gap.transportId, gap.segmentBytes, {first, 60}, gap.name}, format);
            const std::string callsign = "DL" + std::to_string(first);
            play(hamdrm::transmission(format, {hamdrm::kRequestName, callsign, data, 2}).audio);
            QVERIFY(!files.empty());
            QCOMPARE(files.back().callsign, callsign);
            QVERIFY(files.back().data == data);
        }
        QCOMPARE(files.size(), std::size_t(2));
        QVERIFY(receiver.gap().missing == gap.missing);
        QCOMPARE(receiver.status().transportId, gap.transportId);
    }

    void sendenLehntAb() {
        const auto refused = [](const hamdrm::TxFormat& format, const std::vector<std::uint8_t>& data) {
            try {
                hamdrm::transmission(format, {"a.jpg", "N0CALL", data});
            } catch (const std::invalid_argument&) {
                return true;
            }
            return false;
        };
        QVERIFY(refused({}, {}));
        QVERIFY(refused({}, std::vector<std::uint8_t>(2'000'001)));
        QVERIFY(refused({'C'}, payload(10)));
        QVERIFY(refused({'A', 2.4}, payload(10)));
        QVERIFY(refused({'A', 2.5, 8}, payload(10)));
        QVERIFY(refused({'A', 2.5, 4, false, 5}, payload(10)));
    }

    // The guide lines of the fine tuning view (catch_range.h) promise no more than the
    // receiver holds: at the edge of the reach the file arrives, clearly outside not.
    void hilfslinien_data() {
        QTest::addColumn<char>("mode");
        QTest::newRow("A") << 'A';
        QTest::newRow("B") << 'B';
    }

    void hilfslinien() {
        QFETCH(char, mode);
        hamdrm::TxFormat format;
        format.mode = mode;
        hamdrm::TxFile file;
        file.name = "a.jpg";
        file.callsign = "N0CALL";
        file.data = payload(1'500);
        const hamdrm::Transmission t = hamdrm::transmission(format, file);
        const double reach = kCatchHamdrm.reachHz;
        for (const double offset : {-reach - 40.0, -reach, reach, reach + 40.0}) {
            styxmtr::datalinkchannel::Path path;
            path.snrDb = 15.0;
            path.offsetHz = offset;
            const FVec heard = styxmtr::datalinkchannel::pass(t.audio, hamdrm::kTxRateHz, path);
            const auto r = receive(heard, hamdrm::kTxRateHz, 320);
            const bool there = !r.files.empty() && r.files.front().data == file.data;
            QVERIFY2(there == (std::abs(offset) <= reach), std::to_string(offset).c_str());
        }
    }

    // Mode E must not stay on a lock that is whole carriers off, wherever the
    // transmission starts in the search window.
    void modusErastetNeuEin() {
        for (const char* name : {"e23q4h_l", "e25q16n_s"}) {
            const FVec x = recording(QString::fromLatin1(name));
            QVERIFY(!x.empty());
            for (int lead = 0; lead < 4'000; lead += 97) {
                FVec shifted(std::size_t(lead), 0.0F);
                shifted.insert(shifted.end(), x.begin(), x.end());
                const Result r = receive(shifted);
                const std::string where = std::string(name) + " lead " + std::to_string(lead) + " bad " +
                                          std::to_string(r.status.framesBad);
                QVERIFY2(r.files.size() == 1, where.c_str());
                QVERIFY2(std::abs(r.status.offsetHz) < 3.0, where.c_str());
            }
        }
    }

    // Noise alone: no file, and nothing that looks like one.
    void rauschen() {
        FVec x(80'000, 0.1F);
        addNoise(x, -20.0);
        const Result r = receive(x);
        QVERIFY(r.files.empty());
        QCOMPARE(r.status.framesOk, std::uint64_t(0));
    }

    // Speech passes the synchronisation now and then; that is no signal yet.
    void sprache() {
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/pathcheck_speech.wav")); // 16 bit, 48 kHz
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray raw = file.readAll().mid(44);
        FVec x(std::size_t(raw.size()) / 2);
        for (std::size_t i = 0; i < x.size(); ++i) {
            std::int16_t v = 0;
            std::memcpy(&v, raw.constData() + 2 * i, 2);
            x[i] = float(v) / 32'768.0F;
        }
        const Result r = receive(x, 48'000.0);
        QVERIFY(r.files.empty());
        QCOMPARE(r.status.mode, '\0');
        QVERIFY(r.status.state == Status::State::Searching);
    }

    void abtastraten() {
        for (const double rate : {0.0, 7'999.0, 44'101.0, 48'000.5, 1e9, std::nan("")}) {
            QVERIFY_THROWS_EXCEPTION(std::invalid_argument, Receiver{rate});
        }
    }

    // The name comes from the air.
    void dateinamen() {
        using hamdrm::safeFileName;
        QCOMPARE(safeFileName("bild 1.jpg"), std::string("bild 1.jpg"));
        QCOMPARE(safeFileName("..\\..\\a.exe"), std::string("_.._a.exe"));
        QCOMPARE(safeFileName("/etc/passwd"), std::string("_etc_passwd"));
        QCOMPARE(safeFileName("a.jpg:x"), std::string("a.jpg_x"));
        QCOMPARE(safeFileName("nul.jpg"), std::string("_nul.jpg"));
        QCOMPARE(safeFileName("Com1"), std::string("_Com1"));
        QCOMPARE(safeFileName("community.jpg"), std::string("community.jpg"));
        QCOMPARE(safeFileName("a.jpg. ."), std::string("a.jpg"));
        QCOMPARE(safeFileName(".."), std::string("hamdrm"));
        QCOMPARE(safeFileName(""), std::string("hamdrm"));
        QCOMPARE(safeFileName("a\n\xC3\xA4.jpg"), std::string("a___.jpg"));
        const std::string longName = safeFileName(std::string(200, 'x') + ".jpg");
        QCOMPARE(longName.size(), std::size_t(80));
        QCOMPARE(longName.substr(76), std::string(".jpg"));
    }
};

QTEST_GUILESS_MAIN(TestHamdrm)
#include "tst_hamdrm.moc"
