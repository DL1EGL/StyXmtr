// CW to text (dsp/cw_decoder.h): the same numbers and the same text as the example of the
// network's author, and the search for the tone in generated signals.
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "dsp/cw_decoder.h"
#include "dsp/filters.h"
#include "dsp/onnx_runtime.h"

using namespace styxmtr::dsp;

namespace {

constexpr double kRate = kAudioRateHz;

std::vector<char> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

const std::vector<char>& modelBytes() {
    static const std::vector<char> bytes = readFile(std::string(STYXMTR_MODEL_DIR) + "/deepcw_narrow.onnx");
    return bytes;
}

// tests/data/cw_reference.bin, see tools/gen_cw_reference.py.
struct Reference {
    FVec audio;
    FVec lines;
    FVec logits;
    std::string text;

    Reference() {
        const std::vector<char> raw = readFile(std::string(STYXMTR_TEST_DATA_DIR) + "/cw_reference.bin");
        const char* at = raw.data();
        const auto take = [&](void* to, std::size_t bytes) {
            if (at + bytes > raw.data() + raw.size()) {
                throw std::runtime_error("cw_reference.bin zu kurz");
            }
            std::memcpy(to, at, bytes);
            at += bytes;
        };
        std::int32_t count = 0;
        take(&count, 4);
        std::vector<std::int16_t> pcm(std::size_t(count), 0);
        take(pcm.data(), pcm.size() * 2);
        for (const std::int16_t v : pcm) {
            audio.push_back(float(v) / 32768.0f);
        }
        lines.resize(801 * cw::kLines);
        take(lines.data(), lines.size() * 4);
        logits.resize(401 * cw::kClasses);
        take(logits.data(), logits.size() * 4);
        take(&count, 4);
        text.resize(std::size_t(count));
        take(text.data(), text.size());
    }
};

const Reference& reference() {
    static const Reference r;
    return r;
}

double largestDifference(const FVec& a, const FVec& b) {
    if (a.size() != b.size()) {
        return 1e9;
    }
    double out = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        out = std::max(out, double(std::abs(a[i] - b[i])));
    }
    return out;
}

const char* morse(char c) {
    static const std::map<char, const char*> table{
        {'A', ".-"},    {'B', "-..."},  {'C', "-.-."},  {'D', "-.."},   {'E', "."},     {'F', "..-."},
        {'G', "--."},   {'H', "...."},  {'I', ".."},    {'J', ".---"},  {'K', "-.-"},   {'L', ".-.."},
        {'M', "--"},    {'N', "-."},    {'O', "---"},   {'P', ".--."},  {'Q', "--.-"},  {'R', ".-."},
        {'S', "..."},   {'T', "-"},     {'U', "..-"},   {'V', "...-"},  {'W', ".--"},   {'X', "-..-"},
        {'Y', "-.--"},  {'Z', "--.."},  {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"},
        {'4', "....-"}, {'5', "....."}, {'6', "-...."}, {'7', "--..."}, {'8', "---.."}, {'9', "----."}};
    return table.at(c);
}

// Keying at 48 kHz with 5 ms edges, amplitude 1.
DVec keyed(const std::string& text, double wpm, double beforeS = 1.0, double afterS = 8.0) {
    DVec k(std::size_t(beforeS * kRate), 0.0);
    const double unit = 1.2 / wpm;
    const auto add = [&](double units, double value) {
        k.insert(k.end(), std::size_t(std::lround(units * unit * kRate)), value);
    };
    for (const char c : text) {
        if (c == ' ') {
            add(4, 0.0);
            continue;
        }
        for (const char* e = morse(c); *e != 0; ++e) {
            add(*e == '.' ? 1 : 3, 1.0);
            add(1, 0.0);
        }
        add(2, 0.0);
    }
    k.insert(k.end(), std::size_t(afterS * kRate), 0.0);
    constexpr std::size_t edge = 240;
    DVec out(k.size());
    double sum = 0.0;
    for (std::size_t i = 0; i < k.size(); ++i) {
        sum += k[i] - (i >= edge ? k[i - edge] : 0.0);
        out[i] = 0.5 - 0.5 * std::cos(kPi * std::clamp(sum / double(edge), 0.0, 1.0));
    }
    return out;
}

// Adds a keyed tone; the frequency may glide.
void addTone(FVec& audio, const DVec& key, double hz, double gainDb = 0.0, double glideHzPerS = 0.0, double atS = 0.0) {
    const std::size_t start = std::size_t(atS * kRate);
    if (audio.size() < start + key.size()) {
        audio.resize(start + key.size(), 0.0f);
    }
    const double amplitude = std::sqrt(2.0) * std::pow(10.0, gainDb / 20.0);
    double phase = 0.0;
    for (std::size_t i = 0; i < key.size(); ++i) {
        phase += 2.0 * kPi * (hz + glideHzPerS * double(i) / kRate) / kRate;
        audio[start + i] += float(amplitude * key[i] * std::sin(phase));
    }
}

// White noise; the ratio holds in 2500 Hz against a tone of amplitude gain 0 dB. Not
// std::normal_distribution: its numbers differ between the platforms.
void addNoise(FVec& audio, double snrDb, unsigned seed) {
    std::mt19937 random(seed);
    const double sigma = std::sqrt(std::pow(10.0, -snrDb / 10.0) * (kRate / 2.0) / 2500.0);
    for (float& v : audio) {
        const double u = (double(random()) + 1.0) / 4294967297.0;
        const double w = double(random()) / 4294967296.0;
        v += float(sigma * std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * kPi * w));
    }
}

FVec scaled(FVec audio, double gain = 0.02) {
    for (float& v : audio) {
        v = float(v * gain);
    }
    return audio;
}

struct Heard {
    std::vector<std::string> texts; // one per transmission
    std::vector<double> tones;
    int windows = 0;

    std::string all() const {
        std::string out;
        for (const std::string& t : texts) {
            out += (out.empty() ? "" : " | ") + t;
        }
        return out;
    }
};

Heard listen(const FVec& audio, double pitch = 600.0, std::size_t block = 960) {
    cw::Decoder decoder(modelBytes(), pitch);
    Heard out;
    const auto take = [&](const std::vector<cw::Event>& events) {
        for (const cw::Event& e : events) {
            if (e.kind == cw::Event::Kind::Begin) {
                out.texts.emplace_back();
                out.tones.push_back(e.toneHz);
            } else if (e.kind == cw::Event::Kind::Text) {
                out.texts.back() += e.text;
            }
        }
    };
    for (std::size_t at = 0; at < audio.size(); at += block) {
        const auto from = audio.begin() + std::ptrdiff_t(at);
        take(decoder.feed(FVec(from, from + std::ptrdiff_t(std::min(block, audio.size() - at)))));
    }
    take(decoder.flush());
    out.windows = decoder.windowsRun();
    return out;
}

// Wrong, missing and additional characters in percent.
double errors(const std::string& expected, const std::string& got) {
    std::vector<std::size_t> row(got.size() + 1);
    for (std::size_t j = 0; j < row.size(); ++j) {
        row[j] = j;
    }
    for (std::size_t i = 1; i <= expected.size(); ++i) {
        std::size_t diagonal = row[0];
        row[0] = i;
        for (std::size_t j = 1; j < row.size(); ++j) {
            const std::size_t next = std::min(
                {row[j] + 1, row[j - 1] + 1, diagonal + (expected[i - 1] == got[j - 1] ? 0u : 1u)});
            diagonal = row[j];
            row[j] = next;
        }
    }
    return 100.0 * double(row.back()) / double(expected.size());
}

const std::string kText = "CQ CQ DE DL0ABC DL0ABC K F5XYZ DE DL0ABC GM UR RST 579 NAME ANNA QTH KOELN K";
const std::string kOther = "OE3AAA DE SP9XYZ GE TNX CALL UR 559 QTH KRAKOW NAME JAN HW CPY K";

} // namespace

class TestCw : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() {
        if (!ort::runtime().error.empty()) {
            QSKIP("ONNX Runtime fehlt");
        }
    }

    // The three lines and the network, against the example program.
    void wieDasOriginal() {
        const Reference& r = reference();
        const FVec lines = cw::spectrogram(r.audio.data(), 12 * cw::kRateHz, 0, {{0, 800.0}});
        QVERIFY2(largestDifference(lines, r.lines) < 1e-4,
                 qPrintable(QString::number(largestDifference(lines, r.lines))));
        const FVec logits = cw::Model(modelBytes()).run(lines);
        // As probabilities: the logarithm blows up the rounding of characters that are ruled
        // out anyway (Apple M2: 0.065 at a probability of 3e-9, but 0.003 at most here).
        FVec got = logits;
        FVec wanted = r.logits;
        for (FVec* values : {&got, &wanted}) {
            for (float& v : *values) {
                v = std::exp(v);
            }
        }
        QVERIFY2(largestDifference(got, wanted) < 0.01, qPrintable(QString::number(largestDifference(got, wanted))));
        // And the same character wins in every frame.
        QCOMPARE(logits.size() % cw::kClasses, std::size_t(0));
        for (std::size_t f = 0; f < logits.size(); f += cw::kClasses) {
            const auto best = [f](const FVec& v) {
                const auto row = v.begin() + std::ptrdiff_t(f);
                return std::max_element(row, row + std::ptrdiff_t(cw::kClasses)) - row;
            };
            QCOMPARE(best(logits), best(r.logits));
        }
    }

    // The whole recording in overlapping windows: the same text including its mistakes.
    void fensterZusammengesetzt() {
        const Reference& r = reference();
        const cw::Model model(modelBytes());
        cw::Stitcher stitcher;
        std::string text;
        const auto window = [&](std::int64_t frame, std::int64_t end, bool final) {
            const std::int64_t from = frame * cw::Stitcher::kHop;
            stitcher.add(frame,
                         model.run(cw::spectrogram(r.audio.data() + from, std::size_t(end - from), from, {{0, 800.0}})),
                         final);
            text += stitcher.take(final);
        };
        const std::int64_t size = std::int64_t(r.audio.size());
        for (std::int64_t end = 2 * cw::kRateHz; end < size; end += cw::kRateHz) {
            window(stitcher.windowStart(end), end, false);
        }
        window(stitcher.contextStart(), size, true);
        QCOMPARE(QString::fromStdString(text), QString::fromStdString(r.text));
        QVERIFY(stitcher.pending().empty());
    }

    // The lines follow the tone: the same keying at another pitch gives the same picture.
    void linienFolgenDemTon() {
        const DVec key = keyed("PARIS PARIS", 20.0, 1.0, 1.0);
        std::vector<FVec> pictures;
        for (const double hz : {800.0, 537.3}) {
            FVec audio;
            double phase = 0.0;
            for (std::size_t i = 0; i < key.size(); i += 15) {
                audio.push_back(float(0.05 * key[i] * std::cos(phase)));
                phase += 2.0 * kPi * hz / cw::kRateHz;
            }
            pictures.push_back(cw::spectrogram(audio.data(), audio.size(), 0, {{0, hz}}));
        }
        QVERIFY2(largestDifference(pictures[0], pictures[1]) < 0.25,
                 qPrintable(QString::number(largestDifference(pictures[0], pictures[1]))));
    }

    void tonGesucht_data() {
        QTest::addColumn<double>("hz");
        QTest::addColumn<double>("wpm");
        QTest::addColumn<double>("snr");
        QTest::addColumn<double>("allowed");
        QTest::newRow("auf der Tonhöhe") << 600.0 << 20.0 << 0.0 << 0.0;
        QTest::newRow("40 Hz tiefer") << 560.0 << 20.0 << -6.0 << 2.0;
        QTest::newRow("131 Hz höher") << 731.0 << 25.0 << -6.0 << 2.0;
        QTest::newRow("200 Hz tiefer") << 400.0 << 30.0 << -3.0 << 2.0;
        QTest::newRow("langsam") << 640.0 << 12.0 << -3.0 << 8.0;
        QTest::newRow("schwach") << 613.0 << 20.0 << -9.0 << 8.0;
        QTest::newRow("sauber ohne Rauschen") << 600.0 << 20.0 << 90.0 << 0.0;
    }
    void tonGesucht() {
        QFETCH(double, hz);
        QFETCH(double, wpm);
        QFETCH(double, snr);
        QFETCH(double, allowed);
        FVec audio;
        addTone(audio, keyed(kText, wpm), hz);
        addNoise(audio, snr, 11);
        const Heard heard = listen(scaled(audio));
        const double wrong = errors(kText, heard.all());
        QVERIFY2(wrong <= allowed,
                 qPrintable(QStringLiteral("%1 % | ").arg(wrong) + QString::fromStdString(heard.all())));
        QCOMPARE(heard.texts.size(), std::size_t(1));
        QVERIFY2(std::abs(heard.tones[0] - hz) < 4.0, qPrintable(QString::number(heard.tones[0])));
    }

    // Away from the pitch by 45 Hz in the end, more than the network could stand.
    void tonWandert() {
        FVec audio;
        addTone(audio, keyed(kText, 20.0), 580.0, 0.0, 1.0);
        addNoise(audio, -3.0, 5);
        const Heard heard = listen(scaled(audio));
        QVERIFY2(errors(kText, heard.all()) <= 2.0, qPrintable(QString::fromStdString(heard.all())));
        QCOMPARE(heard.texts.size(), std::size_t(1));
    }

    // Somebody retunes in the middle of a word: still one transmission, and nothing lost.
    void tonSpringt() {
        for (const double jumpHz : {-28.0, -22.0, -15.0, -9.0, 9.0, 15.0, 22.0, 28.0}) {
            FVec audio;
            const DVec first = keyed("CQ CQ DE F5RRS F5R", 25.0, 1.0, 0.0);
            addTone(audio, first, 594.0);
            addTone(audio, keyed("RS F5RRS PSE K", 25.0, 0.0), 594.0 + jumpHz, 0.0, 0.0, double(first.size()) / kRate);
            addNoise(audio, 0.0, 14);
            const Heard heard = listen(scaled(audio));
            QCOMPARE(QString::fromStdString(heard.all()), QStringLiteral("CQ CQ DE F5RRS F5RRS F5RRS PSE K"));
        }
    }

    // Two stations at once: the one near the pitch, even if the other is a little stronger.
    void nachbarStoertNicht() {
        FVec audio;
        addTone(audio, keyed(kText, 20.0), 605.0);
        addTone(audio, keyed(kOther + " " + kOther, 24.0), 755.0, 3.0);
        addNoise(audio, 3.0, 6);
        const Heard heard = listen(scaled(audio));
        QVERIFY(!heard.texts.empty());
        QVERIFY2(errors(kText, heard.texts[0]) <= 2.0, qPrintable(QString::fromStdString(heard.all())));
    }

    // A contact: the partner answers 60 Hz higher. Two transmissions, nothing lost at the
    // beginning of the second although the tone was found later.
    void gegenstationAufAndererTonhoehe() {
        FVec audio;
        const DVec first = keyed(kText, 20.0, 1.0, 0.0);
        addTone(audio, first, 590.0);
        addTone(audio, keyed(kOther, 24.0, 0.0), 650.0, -3.0, 0.0, double(first.size()) / kRate + 1.5);
        addNoise(audio, 0.0, 8);
        const Heard heard = listen(scaled(audio));
        QCOMPARE(heard.texts.size(), std::size_t(2));
        QVERIFY2(errors(kText, heard.texts[0]) <= 2.0, qPrintable(QString::fromStdString(heard.all())));
        QVERIFY2(errors(kOther, heard.texts[1]) <= 2.0, qPrintable(QString::fromStdString(heard.all())));
    }

    // The same station after a long pause: a new transmission, and nothing read twice.
    void langePause() {
        FVec audio;
        const DVec first = keyed("CQ CQ DE DL0ABC DL0ABC K", 20.0, 1.0, 10.0);
        addTone(audio, first, 600.0);
        addTone(audio, first, 600.0, 0.0, 0.0, double(first.size()) / kRate);
        addNoise(audio, 0.0, 9);
        QCOMPARE(QString::fromStdString(listen(scaled(audio)).all()),
                 QStringLiteral("CQ CQ DE DL0ABC DL0ABC K | CQ CQ DE DL0ABC DL0ABC K"));
    }

    // Without a keyed tone there is no text, and the network does not even run.
    void rauschenUndTraeger_data() {
        QTest::addColumn<double>("filterHz");
        QTest::addColumn<double>("carrierDb"); // -99: none
        QTest::newRow("Rauschen, breit") << 0.0 << -99.0;
        QTest::newRow("Rauschen, Filter 500 Hz") << 500.0 << -99.0;
        QTest::newRow("Rauschen, Filter 100 Hz") << 100.0 << -99.0;
        QTest::newRow("Dauerträger") << 500.0 << 0.0;
        QTest::newRow("schwacher Dauerträger") << 500.0 << -19.0;
    }
    void rauschenUndTraeger() {
        QFETCH(double, filterHz);
        QFETCH(double, carrierDb);
        FVec audio(std::size_t(120.0 * kRate), 0.0f);
        addNoise(audio, 0.0, 21);
        if (carrierDb > -99.0) {
            addTone(audio, DVec(audio.size(), 1.0), 620.0, carrierDb);
        }
        if (filterHz > 0.0) {
            Fir filter(bandpass(600.0 - filterHz / 2.0, 600.0 + filterHz / 2.0, kRate, windowTaps(100.0, kRate),
                                "blackmanharris", 0.0));
            audio = filter.real(audio);
        }
        const Heard heard = listen(scaled(audio));
        QVERIFY2(heard.texts.empty(), qPrintable(QString::fromStdString(heard.all())));
        QCOMPARE(heard.windows, 0);
    }

    // The text does not depend on how the audio is cut into blocks or how loud it is.
    void blockgroesseUndPegel() {
        FVec audio;
        addTone(audio, keyed("CQ DE DL0ABC K", 20.0), 570.0);
        addNoise(audio, -6.0, 3);
        const std::string expected = listen(scaled(audio)).all();
        QVERIFY(!expected.empty());
        QCOMPARE(listen(scaled(audio), 600.0, 480).all(), expected);
        QCOMPARE(listen(scaled(audio), 600.0, 48000).all(), expected);
        QCOMPARE(listen(scaled(audio, 0.2)).all(), expected);
    }

    // After flush() the decoder starts anew; text on the way to being final comes out.
    void beenden() {
        FVec audio;
        addTone(audio, keyed("CQ CQ DE DL0ABC", 20.0, 1.0, 0.2), 600.0);
        cw::Decoder decoder(modelBytes(), 600.0);
        for (int round = 0; round < 2; ++round) {
            std::string text;
            for (const auto& events : {decoder.feed(scaled(audio)), decoder.flush()}) {
                for (const cw::Event& e : events) {
                    text += e.text;
                }
            }
            QCOMPARE(QString::fromStdString(text), QStringLiteral("CQ CQ DE DL0ABC"));
            QVERIFY(!decoder.toneHz());
            QVERIFY(decoder.pending().empty());
        }
    }

    void beschaedigtesModell() {
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, cw::Model{std::vector<char>(1000, 'x')});
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, cw::Model{std::vector<char>{}});
    }
};

QTEST_APPLESS_MAIN(TestCw)
#include "tst_cw.moc"
