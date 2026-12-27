// The own data mode (dsp/datalink.h): codes, what goes on the air, and the receiver on
// simulated radio paths (tools/datalink_channel.h).
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../tools/datalink_channel.h"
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
    void piecesSurviveAndDamageShows();
    void everyStageArrives_data();
    void everyStageArrives();
    void soundCardRates_data();
    void soundCardRates();
    void signalIsAsWideAsPromised();
    void transmitChainKeepsIt();
    void lengthIsKnownBeforehand();
    void missingPartsAtAnotherStage();
    void sameFileOnceMore();
    void startGrowsUpToTheGap();
    void requestsAreRead();
    void twoFilesInTurn();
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
    QVERIFY(receiver.start().empty());
    const std::size_t half = all.audio.size() / 2;
    receiver.feed(all.audio.data(), half);
    const std::vector<std::uint8_t> start = receiver.start();
    QVERIFY(start.size() > 500 && start.size() < file.data.size());
    QVERIFY(std::equal(start.begin(), start.end(), file.data.begin()));
    receiver.feed(all.audio.data() + half, all.audio.size() - half);
    receiver.feed(FVec(kTxRateHz, 0.0F).data(), kTxRateHz);
    QVERIFY(receiver.status().fileDone && receiver.start().empty());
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
