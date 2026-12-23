// The HAMDRM receiver (dsp/hamdrm.h) against recordings made with QSSTV's own
// transmitter (tests/data/hamdrm, mostly from OnAir): modes A, B and E, 2.3 and 2.5 kHz,
// 4/16/64-QAM, both protections, both interleavers and a Reed-Solomon file.
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "dsp/hamdrm.h"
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
