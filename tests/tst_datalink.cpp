// The own data mode (dsp/datalink.h): codes, what goes on the air, and the receiver on
// simulated radio paths (tools/datalink_channel.h).
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../tools/datalink_channel.h"
#include "receive_path.h"
#include "dsp/catch_range.h"
#include "dsp/datalink.h"
#include "dsp/datalink_frame.h"
#include "dsp/datalink_ldpc.h"
#include "dsp/datalink_request.h"
#include "core/config.h"
#include "dsp/txchain.h"
#include "dsp/upconv.h"
#include "dsp/zipread.h"

using namespace styxmtr::dsp;
using namespace styxmtr::dsp::datalink;
using styxmtr::datalinkchannel::pass;
using styxmtr::datalinkchannel::Path;

namespace {

std::vector<std::uint8_t> content(int bytes, std::uint32_t seed = 1) {
    std::mt19937 random(seed);
    std::vector<std::uint8_t> out;
    for (int i = 0; i < bytes; ++i) {
        out.push_back(std::uint8_t(random() >> 24U));
    }
    return out;
}

TxFile picture(int bytes, std::uint32_t seed = 1) {
    return {"Bild 1.jp2", "DL1EGL", content(bytes, seed)};
}

struct Heard {
    std::vector<File> files;
    Status status;
};

void hear(Receiver& receiver, const FVec& audio) {
    // In odd pieces: where they end must not matter.
    for (std::size_t at = 0; at < audio.size();) {
        const std::size_t n = std::min<std::size_t>(777, audio.size() - at);
        receiver.feed(&audio[at], n);
        at += n;
    }
}

Heard hear(const FVec& audio, double rate = kTxRateHz) {
    Heard h;
    Receiver receiver(rate);
    receiver.onFile([&](const File& f) { h.files.push_back(f); });
    hear(receiver, audio);
    h.status = receiver.status();
    return h;
}

std::uint32_t crc(const std::vector<std::uint8_t>& data) {
    return styxmtr::dsp::zipread::crc32(data);
}

} // namespace

class TstDatalink : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }
    void codesHoldTheirChecks();
    void codesCorrectErrors();
    void formatIsFrozen();
    void valuesOfTheManual();
    void piecesSurviveAndDamageShows();
    void everyStageArrives_data();
    void everyStageArrives();
    void everyStageArrivesOffFrequency();
    void guideLinesKeepTheirPromise();
    void soundCardRates_data();
    void soundCardRates();
    void signalIsAsWideAsPromised();
    void transmitChainKeepsIt();
    void uncalibratedReceiverKeepsIt();
    void lengthIsKnownBeforehand();
    void missingPartsAtAnotherStage();
    void spareBytesSolveEverything();
    void spareBlocksFillGaps();
    void spareBlocksHelpTheMissingParts();
    void sameFileOnceMore();
    void startGrowsUpToTheGap();
    void partsBehindAGapAreThere();
    void requestsAreRead();
    void twoFilesInTurn();
    void gapsOfSeveralFiles();
    void lateEntryAndGap();
    void noiseAndSpeechGiveNothing();
    void resetKeepsTheParts();
    void namesFromTheAir();
    void wrongInput();
};

void TstDatalink::codesHoldTheirChecks() {
    for (const Rate rate : {Rate::R1_2, Rate::R2_3, Rate::R3_4}) {
        for (const bool shortBlock : {false, true}) {
            const Code& code = Code::get(rate, shortBlock);
            QCOMPARE(code.n(), shortBlock ? 3'240 : 16'200);
            Code::Bits data(std::size_t(code.k()));
            std::mt19937 random(5);
            for (auto& bit : data) {
                bit = std::uint8_t(random() & 1U);
            }
            const Code::Bits word = code.encode(data);
            QCOMPARE(word.size(), std::size_t(code.n()));
            // Without noise the first look already says that all is well.
            FVec llr;
            for (const auto bit : word) {
                llr.push_back(bit ? -5.0F : 5.0F);
            }
            QVERIFY(code.decode(llr, 1));
            for (std::size_t i = 0; i < word.size(); ++i) {
                QCOMPARE(llr[i] < 0.0F, word[i] == 1);
            }
        }
    }
}

void TstDatalink::codesCorrectErrors() {
    const Code& code = Code::get(Rate::R1_2, false);
    std::mt19937 random(6);
    Code::Bits data(std::size_t(code.k()));
    for (auto& bit : data) {
        bit = std::uint8_t(random() & 1U);
    }
    const Code::Bits word = code.encode(data);
    for (const auto& [share, works] : {std::pair(0.08, true), std::pair(0.14, false)}) {
        FVec llr;
        for (const auto bit : word) {
            const bool wrong = double(random()) / 4294967296.0 < share;
            const float sure = float(std::log((1.0 - share) / share));
            llr.push_back((bit == 1) != wrong ? -sure : sure);
        }
        // Rate 1/2 cannot work above 11 % wrong bits, whatever the code; it must say so.
        QCOMPARE(code.decode(llr, 100), works);
    }
}

// Both stations need the same: a change here means that older versions hear nothing.
void TstDatalink::formatIsFrozen() {
    std::vector<std::uint8_t> bytes;
    for (int mode = 0; mode < kModeNumbers; ++mode) {
        const BlockFormat format = blockFormat(mode);
        QCOMPARE(format.modeNumber(), mode);
        const Piece piece{0x12345678U, 9'000, 100, "DL1EGL/P", content(format.pieceBytes(), 3)};
        const CVec symbols = blockSymbols(format, writePiece(format, piece));
        QCOMPARE(symbols.size(), std::size_t(format.symbols()));
        for (const cf& v : symbols) {
            bytes.push_back(std::uint8_t(std::lround(100.0 * double(v.real())) & 255));
            bytes.push_back(std::uint8_t(std::lround(100.0 * double(v.imag())) & 255));
        }
    }
    QCOMPARE(crc(bytes), 2'395'376'546U);
}

// The test values in chapter 17 of the manual, also used by tools/alt_modem_reference.py.
void TstDatalink::valuesOfTheManual() {
    const auto hex = [](const std::vector<std::uint8_t>& bytes) {
        std::string out;
        for (const std::uint8_t b : bytes) {
            out += "0123456789ABCDEF"[b >> 4U];
            out += "0123456789ABCDEF"[b & 15U];
        }
        return out;
    };
    // The QPSK symbols as the numbers 0 to 3.
    const auto numbers = [](const auto& symbols, std::size_t count) {
        std::string out;
        for (std::size_t i = 0; i < count; ++i) {
            for (std::size_t v = 0; v < 4; ++v) {
                if (std::abs(symbols[i] - constellation(2)[v]) < 0.01F) {
                    out += char('0' + v);
                }
            }
        }
        return out;
    };
    QCOMPARE(numbers(preamble(), 24), std::string("020113112230022133000120"));
    QCOMPARE(numbers(pilots(), 20), std::string("00211031033222013203"));
    std::string mode;
    for (const cf& v : modeSymbols(1)) {
        mode += v.real() > 0.0F ? '+' : '-';
    }
    QCOMPARE(mode, std::string("+-+-----+-++++++--+--+-++-++++-++++---++++-++---++++++-+++--+---"));
    const auto places = [](int bits) {
        const auto& place = shuffle(bits);
        return std::vector<int>(place.begin(), place.begin() + 6);
    };
    QCOMPARE(places(3'240), (std::vector<int>{0, 1'631, 764, 2'167, 1'393, 2'664}));
    QCOMPARE(places(16'200), (std::vector<int>{10'953, 41, 4'838, 1'821, 857, 9'892}));

    // Every code, with only the first and the last data bit set.
    const std::map<int, std::uint32_t> codewords{{0, 0x70BB044EU}, {1, 0x0B7E1F5CU}, {4, 0x0CBD54E1U},
                                                 {5, 0x017AB1F8U}, {6, 0x6963CAEFU}, {7, 0x9F57FE78U}};
    for (const auto& [number, expected] : codewords) {
        const BlockFormat format = blockFormat(number);
        Code::Bits data(std::size_t(format.code().k()), 0);
        data.front() = 1;
        data.back() = 1;
        const Code::Bits word = format.code().encode(data);
        std::vector<std::uint8_t> packed(word.size() / 8, 0);
        for (std::size_t i = 0; i < word.size(); ++i) {
            packed[i / 8] = std::uint8_t(packed[i / 8] | (word[i] << (7U - i % 8U)));
        }
        QCOMPARE(crc(packed), expected);
    }

    // A small file in one block, down to the audio.
    const std::string text = "Hallo";
    const TxFile file{"hallo.txt", "DL1EGL", {text.begin(), text.end()}};
    const Transmission t = transmission(Stage::Qpsk1_2, file);
    std::vector<std::uint8_t> transfer{9};
    for (const char c : file.name + text) {
        transfer.push_back(std::uint8_t(c));
    }
    QCOMPARE(hex(transfer), std::string("0968616C6C6F2E74787448616C6C6F"));
    QCOMPARE(t.id, 0x09B602CFU);
    const BlockFormat format{Stage::Bpsk1_2, true};
    const std::vector<std::uint8_t> payload = writePiece(format, {t.id, t.bytes, 0, file.callsign, transfer});
    QCOMPARE(hex(payload),
             "1009B602CF00000F000000000F10C7051CC000000000" + hex(transfer) + std::string(322, '0') + "ACAE8E90");
    std::string sent;
    const CVec symbols = blockSymbols(format, payload);
    QCOMPARE(int(symbols.size()), 3'760);
    for (int i = kHead; i < kHead + 48; ++i) {
        sent += symbols[std::size_t(i)].real() > 0.0F ? '0' : '1';
    }
    QCOMPARE(sent, std::string("000001111100110101110101000010001011011011000100"));
    QCOMPARE(t.blocks, 1);
    const auto lead = std::size_t(kTxLeadS * kTxRateHz);
    const std::size_t count = t.audio.size() - lead - std::size_t(kTxTailS * kTxRateHz);
    QCOMPARE(int(count), 28'830);
    double energy = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        const double v = double(t.audio[lead + i]) / kTxPeak;
        energy += v * v;
    }
    QVERIFY2(std::abs(energy - 3'939.143) < 0.01, qPrintable(QString::number(energy, 'f', 4)));
    const std::array<double, 6> expected{-0.527524, -0.435602, -0.187894, 0.141498, 0.439789, 0.586853};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const double v = double(t.audio[lead + 4'000 + i]) / kTxPeak;
        QVERIFY2(std::abs(v - expected[i]) < 5e-6, qPrintable(QString::number(v, 'f', 6)));
    }

    QCOMPARE(hex(writeRequest({0x9A0B1C2DU, 21'000, {{1'404, 2'808}, {20'500, 500}}})),
             std::string("019A0B1C2D00520800057C000AF80050140001F4"));

    // Spare blocks, with symbols of 6 bytes: two whole ones and one with half of it.
    QCOMPARE(hex(spareBytes(transfer, 6, 0)), std::string("24D0B8D42EE6"));
    QCOMPARE(hex(spareBytes(transfer, 6, 1)), std::string("23561660B5A7"));
    const std::vector<std::uint8_t> spare = writePiece(
        format, {t.id, t.bytes, 1, file.callsign, spareBytes(transfer, 6, 1), true});
    QCOMPARE(hex(spare),
             "1109B602CF00000F000001000610C7051CC00000000023561660B5A7" + std::string(340, '0') + "EE6FC954");
}

void TstDatalink::piecesSurviveAndDamageShows() {
    const BlockFormat format{Stage::Qpsk1_2, true};
    const Piece sent{0xDEADBEEFU, 70'000, 69'000, "EA8/DL1EGL/P", content(100)};
    const std::vector<std::uint8_t> payload = writePiece(format, sent);
    QCOMPARE(payload.size(), std::size_t(format.payloadBytes()));
    Piece got;
    QVERIFY(readPiece(payload, got));
    QCOMPARE(got.id, sent.id);
    QCOMPARE(got.total, sent.total);
    QCOMPARE(got.from, sent.from);
    QCOMPARE(got.callsign, sent.callsign);
    QVERIFY(got.bytes == sent.bytes);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        std::vector<std::uint8_t> damaged = payload;
        damaged[i] ^= 0x10U;
        QVERIFY(!readPiece(damaged, got));
    }
    // Numbers that make no sense, with a check sum that is right.
    for (const Piece& wrong : {Piece{1, 50, 0, "", content(100)}, Piece{1, 200, 150, "", content(100)},
                               Piece{1, 0xFFFFFF, 0, "", content(100)}, Piece{1, 100, 0, "", {}}}) {
        QVERIFY(!readPiece(writePiece(format, wrong), got));
    }
    // A spare block: 156 symbols of 100 bytes leave room for the numbers 0 to 99.
    QVERIFY(readPiece(writePiece(format, {1, 15'600, 99, "DL1EGL", content(100), true}), got));
    QVERIFY(got.spare && got.from == 99 && got.bytes == content(100));
    for (const Piece& wrong :
         {Piece{1, 15'600, 100, "", content(100), true}, Piece{1, 25'600, 0, "", content(100), true},
          Piece{1, 0, 0, "", content(100), true}, Piece{1, 100, 0, "", {}, true}}) {
        QVERIFY(!readPiece(writePiece(format, wrong), got));
    }
    QVERIFY(!readPiece({}, got));
}

void TstDatalink::everyStageArrives_data() {
    QTest::addColumn<int>("stage");
    QTest::addColumn<double>("snr");
    // About 1 dB above what it needs.
    QTest::newRow("BPSK 1/2") << 0 << -2.5;
    QTest::newRow("QPSK 1/2") << 1 << 0.5;
    QTest::newRow("QPSK 3/4") << 2 << 3.8;
    QTest::newRow("8PSK 2/3") << 3 << 6.5;
    QTest::newRow("16APSK 2/3") << 4 << 8.7;
    QTest::newRow("16APSK 3/4") << 5 << 10.5;
}

void TstDatalink::everyStageArrives() {
    QFETCH(int, stage);
    QFETCH(double, snr);
    const TxFile file = picture(3'000);
    const Transmission t = transmission(Stage(stage), file);
    QVERIFY(t.crestDb < 7.0);
    Path path;
    path.snrDb = snr;
    path.offsetHz = 37.0;
    path.driftHzS = -0.4;
    path.clockPpm = 30.0;
    path.linewidthHz = 0.1;
    const Heard h = hear(pass(t.audio, kTxRateHz, path));
    QCOMPARE(h.files.size(), std::size_t(1));
    QCOMPARE(h.files[0].name, file.name);
    QCOMPARE(h.files[0].callsign, file.callsign);
    QVERIFY(h.files[0].data == file.data);
    QCOMPARE(h.files[0].id, t.id);
    QCOMPARE(int(h.status.blocksOk), t.blocks);
    QCOMPARE(int(h.status.blocksBad), 0);
    QVERIFY2(std::abs(h.status.snrDb - snr) < 0.6, qPrintable(QString::number(h.status.snrDb)));
    QVERIFY2(std::abs(h.status.offsetHz - (37.0 - 0.4 * t.seconds)) < 2.5,
             qPrintable(QString::number(h.status.offsetHz)));
    QVERIFY(h.status.fileDone);
    QVERIFY(!h.status.receiving);
}

// Far beside the frequency, also between two of the bands the receiver looks in.
void TstDatalink::everyStageArrivesOffFrequency() {
    for (const double offset : {-310.0, -192.0, -64.0, 130.0, 192.0, 315.0}) {
        for (int stage = 0; stage < kStages; ++stage) {
            const TxFile file = picture(900);
            Path path;
            path.snrDb = std::array{-2.0, 1.0, 4.3, 7.0, 9.2, 11.0}[std::size_t(stage)];
            path.offsetHz = offset;
            const Heard h = hear(pass(transmission(Stage(stage), file).audio, kTxRateHz, path));
            const QByteArray where = QStringLiteral("stage %1, %2 Hz").arg(stage).arg(offset).toUtf8();
            QVERIFY2(h.files.size() == 1 && h.files[0].data == file.data, where.constData());
            QVERIFY2(std::abs(h.status.offsetHz - offset) < 1.0, where.constData());
            QCOMPARE(int(h.status.blocksBad), 0);
        }
    }
}

// The guide lines of the fine tuning view (catch_range.h) promise no more than the receiver
// holds: at the edge of the reach the file arrives, clearly outside nothing does.
void TstDatalink::guideLinesKeepTheirPromise() {
    const TxFile file = picture(1'500);
    const Transmission t = transmission(Stage::Qpsk1_2, file);
    const double reach = kCatchDatalink.reachHz;
    for (const double offset : {-reach - 20.0, -reach, reach, reach + 20.0}) {
        Path path;
        path.snrDb = 3.0;
        path.offsetHz = offset;
        const Heard h = hear(pass(t.audio, kTxRateHz, path));
        QVERIFY2(h.files.size() == (std::abs(offset) > reach ? 0U : 1U), qPrintable(QString::number(offset)));
    }
}

void TstDatalink::soundCardRates_data() {
    QTest::addColumn<double>("rate");
    for (const int rate : {8'000, 11'025, 12'000, 44'100, 48'000}) {
        QTest::newRow(qPrintable(QString::number(rate))) << double(rate);
    }
}

void TstDatalink::soundCardRates() {
    QFETCH(double, rate);
    const TxFile file = picture(400);
    const Transmission t = transmission(Stage::Apsk16_2_3, file);
    // Band-limited interpolation, as a sound card would deliver it.
    FVec x(std::size_t(double(t.audio.size()) * rate / kTxRateHz));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double at = double(i) * kTxRateHz / rate;
        const auto whole = std::ptrdiff_t(at);
        double sum = 0.0;
        for (std::ptrdiff_t k = whole - 15; k <= whole + 16; ++k) {
            if (k >= 0 && k < std::ptrdiff_t(t.audio.size())) {
                const double d = at - double(k);
                const double sinc = std::abs(d) < 1e-9 ? 1.0 : std::sin(kPi * d) / (kPi * d);
                sum += double(t.audio[std::size_t(k)]) * sinc * (0.5 + 0.5 * std::cos(kPi * d / 17.0));
            }
        }
        x[i] = float(sum);
    }
    const Heard h = hear(x, rate);
    QCOMPARE(h.files.size(), std::size_t(1));
    QVERIFY(h.files[0].data == file.data);
    QVERIFY2(h.status.snrDb > 25.0, qPrintable(QString::number(h.status.snrDb)));
}

void TstDatalink::signalIsAsWideAsPromised() {
    const Transmission t = transmission(Stage::Qpsk1_2, picture(2'000));
    double peak = 0.0;
    CDVec x;
    for (const float v : t.audio) {
        peak = std::max(peak, double(std::abs(v)));
        x.emplace_back(double(v));
    }
    QVERIFY(peak <= kTxPeak + 1e-6);
    QVERIFY(peak > 0.8 * kTxPeak);
    const CDVec spectrum = fft(x, x.size());
    double inside = 0.0;
    double outside = 0.0;
    for (std::size_t i = 0; i < x.size() / 2; ++i) {
        const double hz = double(i) * kTxRateHz / double(x.size());
        (hz > 270.0 && hz < 2'830.0 ? inside : outside) += std::norm(spectrum[i]);
    }
    QVERIFY2(outside < 1e-4 * inside, qPrintable(QString::number(10.0 * std::log10(outside / inside))));
}

// Through the transmit chain as in USB-D: neither ALC nor limiter may act, and the data
// passband (up to 2.8 kHz) must leave the edges alone.
void TstDatalink::transmitChainKeepsIt() {
    try {
        const TxFile file = picture(1'400);
        const Transmission t = transmission(Stage::Apsk16_3_4, file);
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
        Interpolator up(double(kTxRateHz), 3, 3'400.0);
        const CVec wide = up(CVec(t.audio.begin(), t.audio.end()));
    // Back to audio at 48 kHz: down by the NCO, twelve samples averaged into one.
        FVec heard;
        const double step = -2.0 * kPi * chain.ncoShiftHz() / kRate;
        cd sum;
        std::size_t n = 0;
        double alc = 0.0;
        for (std::size_t at = 0; at < wide.size(); at += 576) {
            FVec part;
            for (std::size_t i = at; i < std::min(wide.size(), at + 576); ++i) {
                part.push_back(wide[i].real());
            }
            for (const cf& v : chain(part)) {
                sum += cd(v) * std::polar(1.0, std::fmod(step * double(n), 2.0 * kPi));
                if (++n % 12 == 0) {
                    heard.push_back(float(sum.real() / 12.0));
                    sum = 0.0;
                }
            }
            alc = std::max(alc, chain.readMeter().second);
        }
        const Heard h = hear(heard, 48'000.0);
        const QByteArray where = QStringLiteral("ALC %1 dB, S/N %2 dB").arg(alc).arg(h.status.snrDb).toUtf8();
        qInfo("%s", where.constData());
        QVERIFY2(alc < 0.1, where.constData());
        QVERIFY2(h.files.size() == 1 && h.files[0].data == file.data, where.constData());
        QVERIFY2(h.status.snrDb > 22.0, where.constData());
    } catch (const std::exception& e) {
        QFAIL(e.what());
    }
}

// Without a calibrated noise floor the AGC must not take the long signal for noise and
// turn it down in the middle: every block arrives.
void TstDatalink::uncalibratedReceiverKeepsIt() {
    try {
        const TxFile file = picture(8'000);
        const Transmission t = transmission(Stage::Apsk16_3_4, file);
        QVERIFY2(t.seconds > 6.0, qPrintable(QString::number(t.seconds)));
        const FVec audio = styxmtr::testing::throughReceiver(t.audio, "USB-D", 20.0);
        const Heard h = hear(audio, 48'000.0);
        const QByteArray where = QStringLiteral("%1 s, blocks %2 good, %3 bad, S/N %4 dB")
                                     .arg(t.seconds)
                                     .arg(h.status.blocksOk)
                                     .arg(h.status.blocksBad)
                                     .arg(h.status.snrDb)
                                     .toUtf8();
        qInfo("%s", where.constData());
        QVERIFY2(h.files.size() == 1 && h.files[0].data == file.data, where.constData());
        QVERIFY2(int(h.status.blocksOk) == t.blocks && h.status.blocksBad == 0, where.constData());
    } catch (const std::exception& e) {
        QFAIL(e.what());
    }
}

void TstDatalink::lengthIsKnownBeforehand() {
    for (int stage = 0; stage < kStages; ++stage) {
        for (const int bytes : {1, 200, 1'100, 5'000}) {
            const TxFile file = picture(bytes);
            const Transmission t = transmission(Stage(stage), file);
            QVERIFY(std::abs(t.seconds - txSeconds(Stage(stage), file.name, std::size_t(bytes))) < 0.001);
        }
        // Faster from stage to stage, and as fast as it says.
        const double seconds = txSeconds(Stage(stage), "a", 200'000);
        QVERIFY(std::abs(200'000 * 8.0 / seconds / netRate(Stage(stage)) - 1.0) < 0.02);
        QVERIFY(stage == 0 || netRate(Stage(stage)) > netRate(Stage(stage - 1)));
    }
}

void TstDatalink::missingPartsAtAnotherStage() {
    const TxFile file = picture(6'000);
    const Transmission t = transmission(Stage::Apsk16_2_3, file);
    // Two holes: the 16APSK block of 1350 bytes is 2.2 s long.
    FVec audio = t.audio;
    std::fill(audio.begin() + 20'000, audio.begin() + 24'000, 0.0F);
    std::fill(audio.begin() + 115'000, audio.begin() + 119'000, 0.0F);
    Receiver receiver(kTxRateHz);
    std::vector<File> files;
    receiver.onFile([&](const File& f) { files.push_back(f); });
    hear(receiver, audio);
    QVERIFY(files.empty());
    const Status before = receiver.status();
    QCOMPARE(int(before.missing.size()), 2);
    QCOMPARE(before.bytes, t.bytes);
    QVERIFY(before.name.empty()); // it was in the first hole
    QCOMPARE(before.callsign, file.callsign);
    int left = 0;
    for (const Range& r : before.missing) {
        left += r.bytes;
    }
    QCOMPARE(before.bytesReceived, before.bytes - left);

    const Transmission again = transmission(Stage::Qpsk1_2, file, before.missing);
    QCOMPARE(again.id, t.id);
    QVERIFY(std::abs(again.seconds - txSeconds(Stage::Qpsk1_2, file.name, file.data.size(), before.missing)) < 0.001);
    hear(receiver, again.audio);
    QCOMPARE(files.size(), std::size_t(1));
    QVERIFY(files[0].data == file.data);
    QCOMPARE(files[0].name, file.name);
    QVERIFY(receiver.status().missing.empty());
}

// What a picture can be shown from while it arrives.
void TstDatalink::startGrowsUpToTheGap() {
    const TxFile file = picture(4'000);
    const Transmission all = transmission(Stage::Qpsk1_2, file);
    Receiver receiver(kTxRateHz);
    QVERIFY(receiver.partial().data.empty());
    const std::size_t half = all.audio.size() / 2;
    receiver.feed(all.audio.data(), half);
    const std::vector<std::uint8_t> start = receiver.partial().data;
    QVERIFY(receiver.partial().missing.empty());
    QVERIFY(start.size() > 500 && start.size() < file.data.size());
    QVERIFY(std::equal(start.begin(), start.end(), file.data.begin()));
    receiver.feed(all.audio.data() + half, all.audio.size() - half);
    receiver.feed(FVec(kTxRateHz, 0.0F).data(), kTxRateHz);
    QVERIFY(receiver.status().fileDone && receiver.partial().data.empty());
}

// Behind a gap as well, with the gaps counted in bytes of the file.
void TstDatalink::partsBehindAGapAreThere() {
    const TxFile file = picture(4'000);
    FVec audio = transmission(Stage::Qpsk1_2, file).audio;
    std::fill(audio.begin() + std::ptrdiff_t(audio.size() / 3), audio.begin() + std::ptrdiff_t(audio.size() / 2), 0.0F);
    Receiver receiver(kTxRateHz);
    hear(receiver, audio);
    const Partial partial = receiver.partial();
    const Status status = receiver.status();
    const int name = status.bytes - int(file.data.size()); // stands in front of the file
    QCOMPARE(partial.data.size(), file.data.size());
    QCOMPARE(partial.missing.size(), std::size_t(1));
    const Range gap = partial.missing[0];
    QCOMPARE(gap.from + name, status.missing[0].from);
    QCOMPARE(gap.bytes, status.missing[0].bytes);
    for (int i = 0; i < int(file.data.size()); ++i) {
        QVERIFY((i >= gap.from && i < gap.from + gap.bytes) ||
                partial.data[std::size_t(i)] == file.data[std::size_t(i)]);
    }
}

void TstDatalink::requestsAreRead() {
    const Request wish{0xFEDCBA98U, 70'000, {{0, 5}, {900, 1'000}, {69'999, 1}}};
    const std::vector<std::uint8_t> bytes = writeRequest(wish);
    QCOMPARE(bytes.size(), std::size_t(26));
    const std::optional<Request> read = readRequest(bytes);
    QVERIFY(read && read->id == wish.id && read->bytes == wish.bytes && read->missing == wish.missing);
    // Too many holes: the last part takes the rest.
    Request many{1, 100'000, {}};
    for (int i = 0; i < 300; ++i) {
        many.missing.push_back({i * 10, 5});
    }
    const std::optional<Request> fewer = readRequest(writeRequest(many));
    QVERIFY(fewer && fewer->missing.size() == kRequestParts);
    QCOMPARE(fewer->missing.back().from + fewer->missing.back().bytes, 2'995);
    // From the air: anything may come.
    QVERIFY(!readRequest({}));
    QVERIFY(!readRequest(std::vector<std::uint8_t>(14, 0)));
    for (const std::vector<Range>& bad : std::vector<std::vector<Range>>{
             {}, {{0, 0}}, {{69'999, 2}}, {{10, 5}, {15, 5}}, {{10, 5}, {0, 5}}, {{0, 0xFFFFFF}}}) {
        QVERIFY(!readRequest(writeRequest({7, 70'000, bad})));
    }
    std::vector<std::uint8_t> cut = bytes;
    cut.pop_back();
    QVERIFY(!readRequest(cut));
    cut = bytes;
    cut[0] = 2;
    QVERIFY(!readRequest(cut));
}

void TstDatalink::spareBytesSolveEverything() {
    std::mt19937 random(9);
    // The last one fills all there is room for.
    for (const auto& [symbols, spares] : {std::pair(1, 1), std::pair(3, 2), std::pair(13, 13), std::pair(208, 48)}) {
        const int bytes = 31;
        const std::vector<std::uint8_t> whole = content(symbols * bytes - 7, std::uint32_t(symbols));
        std::vector<Spare> all;
        for (int i = 0; i < spares; ++i) {
            all.push_back({i, spareBytes(whole, bytes, i)});
        }
        for (int run = 0; run < 20; ++run) {
            std::shuffle(all.begin(), all.end(), random);
            std::set<int> gone;
            while (int(gone.size()) < std::min(symbols, 1 + run % spares)) {
                gone.insert(run == 0 ? symbols - 1 : int(random() % unsigned(symbols)));
            }
            std::vector<std::uint8_t> transfer = whole;
            for (const int symbol : gone) {
                for (int i = symbol * bytes; i < std::min(int(whole.size()), (symbol + 1) * bytes); ++i) {
                    transfer[std::size_t(i)] = 0x55;
                }
            }
            std::vector<const Spare*> used;
            for (const Spare& s : all) {
                used.push_back(&s);
            }
            fillFromSpares(transfer, {gone.begin(), gone.end()}, used);
            QVERIFY(transfer == whole);
        }
    }
}

// Blocks of 2.2 s: the two spare ones stand in for any two, whichever got lost.
void TstDatalink::spareBlocksFillGaps() {
    const TxFile file = picture(12'000); // nine blocks, and the rest in one short one
    const Stage stage = Stage::Apsk16_2_3;
    const Transmission plain = transmission(stage, file);
    const Transmission t = transmission(stage, file, {}, 20);
    QCOMPARE(spareBlocks(stage, std::size_t(t.bytes), 20), 2);
    QCOMPARE(t.blocks, plain.blocks + 2);
    QCOMPARE(t.id, plain.id);
    QVERIFY(std::abs(t.seconds - txSeconds(stage, file.name, file.data.size(), {}, 20)) < 0.001);
    const int block = BlockFormat{stage, false}.symbols() * kTxRateHz / kSymbolRate;
    const int tail = BlockFormat{Stage::Psk8_2_3, true}.symbols() * kTxRateHz / kSymbolRate;
    const auto without = [&](std::initializer_list<int> lost) {
        FVec audio = t.audio;
        for (const int i : lost) { // the one before the spare blocks is short
            const int at = i < t.blocks - 2 ? i * block : (i - 1) * block + tail;
            const auto from = audio.begin() + std::ptrdiff_t(kTxLeadS * kTxRateHz) + at;
            std::fill(from + block / 10, from + block, 0.0F);
        }
        return audio;
    };
    for (const std::initializer_list<int> lost :
         {std::initializer_list<int>{}, {0}, {4}, {8}, {0, 1}, {3, 7}, {5, 10}}) {
        Receiver receiver(kTxRateHz);
        std::vector<File> files;
        receiver.onFile([&](const File& f) { files.push_back(f); });
        hear(receiver, without(lost));
        QCOMPARE(files.size(), std::size_t(1));
        QVERIFY(files[0].data == file.data);
        QCOMPARE(files[0].name, file.name);
        QCOMPARE(files[0].callsign, file.callsign);
        QVERIFY(receiver.status().fileDone && receiver.status().missing.empty());
    }
    // One more than they make up for: exactly these three are missing.
    const Heard h = hear(without({1, 2, 6}));
    QVERIFY(h.files.empty());
    const int bytes = BlockFormat{stage, false}.pieceBytes();
    QCOMPARE(h.status.missing, (std::vector<Range>{{bytes, 2 * bytes}, {6 * bytes, bytes}}));

    // Small ones and very large ones go out without, and so do parts.
    QCOMPARE(spareBlocks(stage, 500, 20), 0);
    QCOMPARE(spareBlocks(stage, std::size_t(4 * bytes), 10), 0);
    QCOMPARE(spareBlocks(stage, std::size_t(5 * bytes), 10), 1);
    QCOMPARE(spareBlocks(stage, std::size_t(250 * bytes), 10), 6);
    QCOMPARE(spareBlocks(stage, std::size_t(256 * bytes), 20), 0);
    QCOMPARE(transmission(stage, file, {{0, 9'000}}, 20).blocks, transmission(stage, file, {{0, 9'000}}).blocks);
}

// What was sent again counts as well: then the spare blocks of the first time are enough.
void TstDatalink::spareBlocksHelpTheMissingParts() {
    const TxFile file = picture(12'000);
    const Stage stage = Stage::Apsk16_2_3;
    const int bytes = BlockFormat{stage, false}.pieceBytes();
    const Transmission t = transmission(stage, file, {}, 20);
    Receiver receiver(kTxRateHz);
    std::vector<File> files;
    receiver.onFile([&](const File& f) { files.push_back(f); });
    const auto lead = std::size_t(kTxLeadS * kTxRateHz);
    const std::size_t block = std::size_t(BlockFormat{stage, false}.symbols()) * kTxRateHz / kSymbolRate;
    // Only what comes after the fourth block, then silence.
    hear(receiver, FVec(t.audio.begin() + std::ptrdiff_t(lead + 4 * block), t.audio.end()));
    QVERIFY(files.empty());
    QCOMPARE(receiver.status().bytes, t.bytes);
    QCOMPARE(receiver.status().missing, (std::vector<Range>{{0, 4 * bytes}}));
    hear(receiver, transmission(Stage::Qpsk1_2, file, {{bytes, 2 * bytes}}).audio);
    QCOMPARE(files.size(), std::size_t(1));
    QVERIFY(files[0].data == file.data);
}

void TstDatalink::sameFileOnceMore() {
    const Transmission t = transmission(Stage::Apsk16_3_4, picture(2'500));
    Receiver receiver(kTxRateHz);
    int files = 0;
    receiver.onFile([&](const File&) { ++files; });
    hear(receiver, t.audio);
    hear(receiver, t.audio);
    QCOMPARE(files, 2);
    // Only a part of it brings no second file.
    hear(receiver, transmission(Stage::Apsk16_3_4, picture(2'500), {{2'000, 100}}).audio);
    QCOMPARE(files, 2);
    QVERIFY(receiver.status().fileDone);
}

void TstDatalink::twoFilesInTurn() {
    const Transmission a = transmission(Stage::Psk8_2_3, picture(3'000, 1));
    const Transmission b = transmission(Stage::Qpsk3_4, picture(2'000, 2));
    QVERIFY(a.id != b.id);
    // The second arrives in the middle of the first; both become whole.
    const auto middle = a.audio.begin() + std::ptrdiff_t(a.audio.size() / 2);
    FVec audio(a.audio.begin(), middle);
    audio.insert(audio.end(), b.audio.begin(), b.audio.end());
    audio.insert(audio.end(), a.audio.begin(), a.audio.end());
    const Heard h = hear(audio);
    QCOMPARE(h.files.size(), std::size_t(2));
    QCOMPARE(h.files[0].id, b.id);
    QCOMPARE(h.files[1].id, a.id);
}

// Files with gaps stay until they are complete, also behind many complete ones.
void TstDatalink::gapsOfSeveralFiles() {
    Receiver receiver(kTxRateHz);
    std::vector<std::uint32_t> done;
    receiver.onFile([&](const File& f) { done.push_back(f.id); });
    std::vector<Transmission> sent;
    for (std::uint32_t i = 0; i < 2; ++i) {
        sent.push_back(transmission(Stage::Psk8_2_3, picture(3'000, i + 1)));
        FVec audio = sent.back().audio;
        const auto middle = audio.begin() + std::ptrdiff_t(audio.size() / 2);
        std::fill(middle, middle + 24'000, 0.0F);
        hear(receiver, audio);
    }
    for (std::uint32_t i = 2; i < 10; ++i) {
        hear(receiver, transmission(Stage::Psk8_2_3, picture(200, i + 1)).audio);
    }
    QCOMPARE(done.size(), std::size_t(8));
    QVERIFY(receiver.status().fileDone);
    std::vector<Unfinished> open = receiver.unfinished();
    QCOMPARE(open.size(), std::size_t(2));
    QCOMPARE(open[0].id, sent[1].id); // the latest first
    QCOMPARE(open[1].id, sent[0].id);
    QVERIFY(!open[1].missing.empty() && open[1].bytes == sent[0].bytes && !open[1].name.empty());
    hear(receiver, transmission(Stage::Qpsk3_4, picture(3'000, 1), open[1].missing).audio);
    QCOMPARE(done.back(), sent[0].id);
    open = receiver.unfinished();
    QCOMPARE(open.size(), std::size_t(1));
    QCOMPARE(open[0].id, sent[1].id);
}

void TstDatalink::lateEntryAndGap() {
    const TxFile file = picture(5'000);
    const Transmission t = transmission(Stage::Qpsk1_2, file);
    // The receiver is switched on in the first block.
    const FVec late(t.audio.begin() + 40'000, t.audio.end());
    const Heard h = hear(late);
    QVERIFY(h.files.empty());
    QCOMPARE(int(h.status.missing.size()), 1);
    QCOMPARE(h.status.missing[0].from, 0);
    QCOMPARE(int(h.status.blocksOk), t.blocks - 1);
}

void TstDatalink::noiseAndSpeechGiveNothing() {
    // A minute of noise, and tones that change like speech.
    styxmtr::datalinkchannel::Noise noise(8);
    FVec audio;
    for (int i = 0; i < 60 * kTxRateHz; ++i) {
        const double t = double(i) / kTxRateHz;
        const double voice = t < 30.0 ? 0.0
                                      : std::sin(2.0 * kPi * 600.0 * t + 40.0 * std::sin(8.0 * t)) *
                                            (1.0 + std::sin(20.0 * t));
        audio.push_back(float(0.1 * noise() + 0.3 * voice));
    }
    const Heard h = hear(audio);
    QVERIFY(h.files.empty());
    QCOMPARE(int(h.status.blocksOk), 0);
    QCOMPARE(int(h.status.blocksBad), 0);
    QCOMPARE(h.status.bytes, 0);
    // Digital silence.
    QCOMPARE(int(hear(FVec(20'000, 0.0F)).status.blocksBad), 0);
}

void TstDatalink::resetKeepsTheParts() {
    const TxFile file = picture(4'000);
    const Transmission t = transmission(Stage::Qpsk3_4, file);
    Receiver receiver(kTxRateHz);
    int files = 0;
    receiver.onFile([&](const File&) { ++files; });
    hear(receiver, FVec(t.audio.begin(), t.audio.begin() + 80'000)); // one block of 3 s and a half
    QVERIFY(receiver.status().receiving);
    receiver.reset();
    QVERIFY(!receiver.status().receiving);
    const Status s = receiver.status();
    QCOMPARE(int(s.blocksOk), 1);
    QCOMPARE(s.name, file.name);
    hear(receiver, transmission(Stage::Qpsk3_4, file, s.missing).audio);
    QCOMPARE(files, 1);
}

void TstDatalink::namesFromTheAir() {
    TxFile file = picture(50);
    file.name = "..\\..\\Gr\xC3\xBC\xC3\x9F"
                "e:1.exe";
    file.callsign = "dl1egl/p-too long";
    Heard h = hear(transmission(Stage::Qpsk1_2, file).audio);
    QCOMPARE(h.files.size(), std::size_t(1));
    QCOMPARE(h.files[0].name, std::string("_.._Gr__e_1.exe"));
    QCOMPARE(h.files[0].callsign, std::string("DL1EGL/P")); // up to the first character that does not exist
    file.name.clear();
    h = hear(transmission(Stage::Qpsk1_2, file).audio);
    QCOMPARE(h.files.size(), std::size_t(1));
    QCOMPARE(h.files[0].name, std::string("file.bin"));
    file.name = std::string(300, 'x') + ".jp2";
    h = hear(transmission(Stage::Qpsk1_2, file).audio);
    QCOMPARE(h.files.size(), std::size_t(1));
    QCOMPARE(h.files[0].name, std::string(76, 'x') + ".jp2");
}

void TstDatalink::wrongInput() {
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, transmission(Stage::Qpsk1_2, {"a", "DL1EGL", {}}));
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument,
                             transmission(Stage::Qpsk1_2, {"a", "", content(int(kMaxFileBytes) + 1)}));
    const TxFile file = picture(100);
    for (const Range& r : {Range{-1, 5}, Range{0, 0}, Range{111, 1}, Range{100, 12}, Range{5, 0x7FFFFFFF}}) {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, transmission(Stage::Qpsk1_2, file, {r}));
    }
    for (const double rate : {0.0, 7'999.0, 48'000.5, 47'999.0, 1e9, std::nan("")}) {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, Receiver{rate});
    }
}

QTEST_GUILESS_MAIN(TstDatalink)
#include "tst_datalink.moc"
