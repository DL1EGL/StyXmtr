// The RX chain against the golden data of the Python version
// (contract/golden.json, data from AdalmPluto: tools/contract_golden.py).
// The measure is the relative error in dB, tolerance as in the contract (-90 dB).
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <cstring>
#include <random>

#include "core/config.h"
#include "core/qo100.h"
#include "dsp/autotune.h"
#include "dsp/gtcrn.h"
#include "dsp/mic_denoiser.h"
#include "dsp/mic_eq.h"
#include "dsp/beacon.h"
#include "dsp/beaconglide.h"
#include "dsp/beacontext.h"
#include "dsp/hsframe.h"
#include "dsp/mmbeacon.h"
#include "dsp/mmcontent.h"
#include "dsp/finebeacon.h"
#include "dsp/catch_range.h"
#include "dsp/channel.h"
#include "dsp/detail.h"
#include "dsp/modulator.h"
#include "dsp/notch.h"
#include "dsp/omlsa.h"
#include "dsp/resample.h"
#include "dsp/rx_chain.h"
#include "dsp/spectrum.h"
#include "dsp/txaudio.h"
#include "dsp/txchain.h"
#include "dsp/rade.h"
#include "dsp/roger.h"
#include "dsp/spoken_calls.h"
#include "dsp/transcription.h"
#include "dsp/vox.h"
#include <numbers>
#include "wire/json.h"

using namespace styxmtr;
using wire::Value;

namespace {

const Value& manifest() {
    static const Value data = [] {
        QFile file(QStringLiteral(STYXMTR_CONTRACT_DIR "/golden.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            qFatal("golden.json fehlt");
        }
        return wire::parseJson(file.readAll().toStdString());
    }();
    return data;
}

bool goldenThere() {
    return QFile::exists(QStringLiteral(STYXMTR_GOLDEN_DIR "/rx_768k_iq.bin"));
}

template <typename T>
std::vector<T> load(const std::string& name) {
    QFile file(QString::fromStdString(std::string(STYXMTR_GOLDEN_DIR) + "/" + name + ".bin"));
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("goldene Daten fehlen: %s", name.c_str());
    }
    const QByteArray raw = file.readAll();
    std::vector<T> out(static_cast<std::size_t>(raw.size()) / sizeof(T));
    std::memcpy(out.data(), raw.constData(), out.size() * sizeof(T));
    return out;
}

template <typename A, typename B>
double relErrorDb(const std::vector<A>& mine, const std::vector<B>& golden) {
    double diff = 0.0;
    double ref = 0.0;
    for (std::size_t i = 0; i < golden.size(); ++i) {
        diff += std::norm(std::complex<double>(mine[i]) - std::complex<double>(golden[i]));
        ref += std::norm(std::complex<double>(golden[i]));
    }
    return 10.0 * std::log10(std::max(diff, 1e-300) / ref);
}

// JSON content equal, regardless of the order of the keys and
// whether an integer is written as 3 or 3.0.
bool sameJson(const Value& a, const Value& b) {
    if (a.isNumber() && b.isNumber()) {
        return a.asDouble() == b.asDouble();
    }
    if (a.isKeyed() && b.isKeyed()) {
        if (a.keys().size() != b.keys().size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.keys().size(); ++i) {
            const Value* other = b.find(a.keys()[i]);
            if (other == nullptr || !sameJson(a.items()[i], *other)) {
                return false;
            }
        }
        return true;
    }
    if (a.kind() == Value::Kind::List && b.kind() == Value::Kind::List) {
        if (a.items().size() != b.items().size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.items().size(); ++i) {
            if (!sameJson(a.items()[i], b.items()[i])) {
                return false;
            }
        }
        return true;
    }
    return a == b;
}

// Transcription without a model: "speech" is every frame with a level above
// 0.1, and the engine only notes what it gets.
class LevelDetector : public dsp::transcription::VoiceDetector {
public:
    float speech(const float* frame) override {
        float peak = 0.0f;
        for (std::size_t i = 0; i < dsp::transcription::kFrame; ++i) {
            peak = std::max(peak, std::abs(frame[i]));
        }
        return peak > 0.1f ? 1.0f : 0.0f;
    }
    void reset() override { ++resets; }
    int resets = 0;
};

class NotingEngine : public dsp::transcription::SpeechEngine {
public:
    dsp::transcription::EngineResult transcribe(const dsp::FVec& audio, const std::string& language) override {
        lengthsS.push_back(double(audio.size()) / dsp::transcription::kRateHz);
        requested.push_back(language);
        return {"Text " + std::to_string(lengthsS.size()), "fr"};
    }
    std::vector<double> lengthsS;
    std::vector<std::string> requested;
};

void pushSeconds(dsp::transcription::Pipeline& pipeline, double seconds, float level) {
    // In pieces of 20 ms like the audio thread, so frames straddle the pieces.
    const auto total = std::size_t(seconds * dsp::transcription::kRateHz);
    dsp::FVec piece(320);
    for (std::size_t done = 0; done < total; done += piece.size()) {
        const std::size_t n = std::min(piece.size(), total - done);
        for (std::size_t i = 0; i < n; ++i) {
            piece[i] = (i % 2 == 0 ? level : -level);
        }
        pipeline.push(piece.data(), n);
    }
}

// Two rounds of the speech through the transmitter (V2 by default), as modem tone at 8 kHz.
dsp::FVec radeV2Modem(const std::vector<std::int16_t>& speech, bool endOver = false, int version = 2) {
    dsp::rade::RadeTx tx(version);
    dsp::FVec modem;
    for (int round = 0; round < 2; ++round) { // long enough to settle
        for (std::size_t start = 0; start < speech.size(); start += 320) {
            const std::vector<std::int16_t> piece(speech.begin() + std::ptrdiff_t(start),
                                                  speech.begin() +
                                                      std::ptrdiff_t(std::min(start + 320, speech.size())));
            const dsp::FVec m = tx.speech(piece);
            modem.insert(modem.end(), m.begin(), m.end());
        }
    }
    if (endOver) {
        const dsp::FVec tail = tx.finish();
        modem.insert(modem.end(), tail.begin(), tail.end());
    }
    return modem;
}

// The modem tone moved by offsetHz, like a station that is off frequency.
dsp::FVec radeShifted(const dsp::FVec& modem, double offsetHz) {
    // Shift the real modem tone: analytic signal by FFT, mix, real part.
    const double rate = dsp::rade::kModemRateHz;
    std::size_t n = 1;
    while (n < modem.size()) {
        n *= 2;
    }
    dsp::CVec x(n, dsp::cf(0.0f, 0.0f));
    for (std::size_t i = 0; i < modem.size(); ++i) {
        x[i] = dsp::cf(modem[i], 0.0f);
    }
    dsp::CVec spec = dsp::fftFloat(x);
    for (std::size_t k = 1; k < n / 2; ++k) {
        spec[k] *= 2.0f;
    }
    for (std::size_t k = n / 2 + 1; k < n; ++k) {
        spec[k] = dsp::cf(0.0f, 0.0f);
    }
    const dsp::CVec analytic = dsp::ifftFloat(spec);
    dsp::FVec shifted(modem.size());
    for (std::size_t i = 0; i < modem.size(); ++i) {
        const double phase = 2.0 * std::numbers::pi * offsetHz * double(i) / rate;
        const std::complex<double> v(analytic[i].real(), analytic[i].imag());
        shifted[i] = float((v * std::polar(1.0, phase)).real());
    }
    return shifted;
}

} // namespace

class TestDsp : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Spelled callsigns become callsigns, also across the commas the model puts
    // at every breath; ordinary speech stays as it was.
    void transkriptionRufzeichen() {
        using dsp::transcription::spokenCallsigns;
        using Calls = std::vector<std::string>;
        auto r = spokenCallsigns("CQ satellite, this is Delta Lima One Echo Golf Lima calling CQ.");
        QCOMPARE(r.text, std::string("CQ satellite, this is DL1EGL calling CQ."));
        QCOMPARE(r.callsigns, Calls{"DL1EGL"});
        r = spokenCallsigns("Und dann Mikrofon, zurück zu dir, Delta Lima 5, Delta Alpha Juliet, Delta Golf 2, "
                            "Delta Bravo Tango.");
        QCOMPARE(r.text, std::string("Und dann Mikrofon, zurück zu dir, DL5DAJ, DG2DBT."));
        QCOMPARE(r.callsigns, (Calls{"DL5DAJ", "DG2DBT"}));
        r = spokenCallsigns("this is Delta Lima One Echo, Golf Lima, Delta Lima One Echo, Golf Lima calling");
        QCOMPARE(r.text, std::string("this is DL1EGL, DL1EGL calling"));
        QCOMPARE(r.callsigns, Calls{"DL1EGL"});
        r = spokenCallsigns("Delta Lima One Echo Golf Lima Delta Lima One Echo Golf Lima");
        QCOMPARE(r.text, std::string("DL1EGL DL1EGL"));
        r = spokenCallsigns("Ok, j'entre. F5 Delta Mike Delta, il serait autour.");
        QCOMPARE(r.text, std::string("Ok, j'entre. F5DMD, il serait autour."));
        r = spokenCallsigns("Oscar Echo Seven X-ray Whiskey, gell?");
        QCOMPARE(r.text, std::string("OE7XW, gell?"));
        r = spokenCallsigns("Delta Lima Fünf Delta Alpha Juliet");
        QCOMPARE(r.text, std::string("DL5DAJ"));
        // What the model already wrote as a callsign counts for the display.
        r = spokenCallsigns("Hier ist DL1EGL.");
        QCOMPARE(r.text, std::string("Hier ist DL1EGL."));
        QCOMPARE(r.callsigns, Calls{"DL1EGL"});
        for (const char* stays : {"secret satellite, and this name", "Ich habe eins, zwei, drei Bier getrunken.",
                                  "Mike und Oscar waren da.", "F5 Delta", "Hotel Bravo Nine", "Ontario 28",
                                  "Delta Lima. One Echo", "Mach Delta, Fox 6, India"}) {
            r = spokenCallsigns(stays);
            QCOMPARE(r.text, std::string(stays));
        }
        using dsp::transcription::looksLikeCallsign;
        using dsp::transcription::looksLikeLocator;
        // Locators the same way, in the words no callsign took.
        r = spokenCallsigns("My locator is Juliet Oscar 31 India Echo.");
        QCOMPARE(r.text, std::string("My locator is JO31IE."));
        QCOMPARE(r.locators, Calls{"JO31IE"});
        QVERIFY(r.callsigns.empty());
        r = spokenCallsigns("Locator Juliet Oscar drei eins, India Echo, here is Delta Lima One Echo Golf Lima 73");
        QCOMPARE(r.text, std::string("Locator JO31IE, here is DL1EGL 73"));
        QCOMPARE(r.locators, Calls{"JO31IE"});
        QCOMPARE(r.callsigns, Calls{"DL1EGL"});
        r = spokenCallsigns("Delta Lima One Echo Golf Lima, Juliet Oscar 31, 73");
        QCOMPARE(r.text, std::string("DL1EGL, JO31, 73"));
        QCOMPARE(r.locators, Calls{"JO31"});
        r = spokenCallsigns("QTH JN58TD");
        QCOMPARE(r.locators, Calls{"JN58TD"});
        for (const char* yes : {"JO31", "JO31IE", "RR99XX", "AA00AA"}) {
            QVERIFY2(looksLikeLocator(yes), yes);
        }
        for (const char* no : {"SO31", "JO3", "JO31I", "JO31IY", "DL1EGL", "J031IE"}) {
            QVERIFY2(!looksLikeLocator(no), no);
        }
        for (const char* yes : {"DL1EGL", "F5ABC", "9A1XYZ", "OE7XW", "K1A", "DL2ABCD"}) {
            QVERIFY2(looksLikeCallsign(yes), yes);
        }
        for (const char* no : {"O28", "CQ", "ABC", "DL1", "12AB", "DLA1BC", "DL1ABCDE"}) {
            QVERIFY2(!looksLikeCallsign(no), no);
        }
    }

    // Transcription: a loop of the model is cut to three repetitions, ordinary
    // text stays as it is.
    void transkriptionKuerztSchleifen() {
        using dsp::transcription::collapseRepeats;
        bool cut = true;
        QCOMPARE(collapseRepeats("Bonjour, ici F5ABC, à toi.", &cut), std::string("Bonjour, ici F5ABC, à toi."));
        QVERIFY(!cut);
        const std::string loop = collapseRepeats("Alors, gut, gut, gut, gut, gut, gut, gut.", &cut);
        QVERIFY(cut);
        QCOMPARE(loop, std::string("Alors, gut, gut, gut …"));
        // A group of two clauses repeated counts as one loop.
        const std::string pair = collapseRepeats("c'est parti, pour moi, c'est parti, pour moi, c'est parti, pour moi, "
                                                 "c'est parti, pour moi, c'est parti, pour moi.",
                                                 &cut);
        QVERIFY(cut);
        QCOMPARE(pair, std::string("c'est parti, pour moi, c'est parti, pour moi, c'est parti, pour moi …"));
    }

    // The language is detected until three sections in a row agree, then fixed;
    // a language set by hand always wins.
    void transkriptionSpracheRastetEin() {
        dsp::transcription::LanguageLock lock;
        QCOMPARE(lock.request(), std::string("auto"));
        lock.observe("fr");
        lock.observe("en");
        lock.observe("fr");
        lock.observe("fr");
        QVERIFY(!lock.locked()); // en, fr, fr: not yet three alike
        lock.observe("fr");
        QVERIFY(lock.locked());
        QCOMPARE(lock.request(), std::string("fr"));
        lock.release();
        QCOMPARE(lock.request(), std::string("auto"));
        lock.setWanted("de");
        lock.observe("fr");
        lock.observe("fr");
        lock.observe("fr");
        QCOMPARE(lock.request(), std::string("de"));
    }

    // Sections end at a pause, short clicks are no speech, a long talk is cut at
    // the latest after kMaxSectionS, and a PTT ends the running section at once.
    void transkriptionSchneidetAnPausen() {
        using namespace dsp::transcription;
        LevelDetector detector;
        NotingEngine engine;
        std::vector<Section> sections;
        Pipeline pipeline(detector, engine, [&](const Section& s) { sections.push_back(s); });
        pipeline.setFrequency(10'489'750'000.0);

        pushSeconds(pipeline, 1.0, 0.0f);
        pushSeconds(pipeline, 4.0, 0.5f);
        pushSeconds(pipeline, 2.0, 0.0f); // longer than kPauseS
        QCOMPARE(sections.size(), std::size_t(1));
        // Starts a little before the speech (pre-roll) and ends after the pause.
        QVERIFY(std::abs(sections[0].startS - (1.0 - kPreRollS)) < 0.05);
        QVERIFY(sections[0].lengthS > 4.0 && sections[0].lengthS < 4.0 + kPreRollS + kPauseS + 0.1);
        QCOMPARE(sections[0].text, std::string("Text 1"));
        QCOMPARE(sections[0].language, std::string("fr"));
        QCOMPARE(sections[0].frequencyHz, 10'489'750'000.0);

        pushSeconds(pipeline, 0.1, 0.5f); // a click
        pushSeconds(pipeline, 2.0, 0.0f);
        QCOMPARE(sections.size(), std::size_t(1));

        pushSeconds(pipeline, 60.0, 0.5f); // talks without a pause
        QVERIFY(sections.size() >= 3);
        for (std::size_t i = 1; i < sections.size(); ++i) {
            QVERIFY(sections[i].lengthS <= kMaxSectionS + 0.05);
        }

        const std::size_t before = sections.size();
        QVERIFY(pipeline.inSection());
        pipeline.interrupt(); // PTT
        QCOMPARE(sections.size(), before + 1);
        QVERIFY(!pipeline.inSection());
        pushSeconds(pipeline, 3.0, 0.0f);
        QCOMPARE(sections.size(), before + 1);
    }

    // After three sections in the same language the next ones ask for it; a
    // jump of more than kUnlockShiftHz starts the detection again.
    void transkriptionFrequenzLoestSprache() {
        using namespace dsp::transcription;
        LevelDetector detector;
        NotingEngine engine;
        Pipeline pipeline(detector, engine, [](const Section&) {});
        pipeline.setFrequency(10'489'750'000.0);
        for (int i = 0; i < 4; ++i) {
            pushSeconds(pipeline, 2.0, 0.5f);
            pushSeconds(pipeline, 2.0, 0.0f);
        }
        QCOMPARE(engine.requested.size(), std::size_t(4));
        QCOMPARE(engine.requested[2], std::string("auto"));
        QCOMPARE(engine.requested[3], std::string("fr"));
        pipeline.setFrequency(10'489'750'000.0 + 500.0); // a little tuning
        pushSeconds(pipeline, 2.0, 0.5f);
        pushSeconds(pipeline, 2.0, 0.0f);
        QCOMPARE(engine.requested.back(), std::string("fr"));
        pipeline.setFrequency(10'489'760'000.0); // another station
        pushSeconds(pipeline, 2.0, 0.5f);
        pushSeconds(pipeline, 2.0, 0.0f);
        QCOMPARE(engine.requested.back(), std::string("auto"));
    }

    // The network computed here against ONNX Runtime (tools/gen_gtcrn_reference.py):
    // speech, silence and loud speech, also again after reset().
    void gtcrnMatchesReference() {
        QFile modelFile(QStringLiteral(STYXMTR_TEST_DIR "/../src/app/models/gtcrn_simple.onnx"));
        QVERIFY(modelFile.open(QIODevice::ReadOnly));
        const QByteArray bytes = modelFile.readAll();
        const std::vector<char> model(bytes.begin(), bytes.end());
        QFile referenceFile(QStringLiteral(STYXMTR_TEST_DIR "/data/gtcrn_reference.bin"));
        QVERIFY(referenceFile.open(QIODevice::ReadOnly));
        const QByteArray raw = referenceFile.readAll();
        constexpr std::size_t kValues = 2 * dsp::mic_nr::Gtcrn::kSpectrumBins;
        std::vector<float> values(std::size_t(raw.size()) / sizeof(float));
        std::memcpy(values.data(), raw.constData(), values.size() * sizeof(float));
        const std::size_t steps = values.size() / (2 * kValues);
        QCOMPARE(steps, std::size_t(60));

        dsp::mic_nr::Gtcrn net(model);
        std::vector<float> out(kValues);
        for (int round = 0; round < 2; ++round) {
            net.reset();
            double error = 0.0;
            double power = 0.0;
            for (std::size_t s = 0; s < steps; ++s) {
                const float* in = values.data() + 2 * s * kValues;
                net.step(in, out.data());
                for (std::size_t i = 0; i < kValues; ++i) {
                    const double want = in[kValues + i];
                    error += (out[i] - want) * (out[i] - want);
                    power += want * want;
                }
            }
            const double db = 10.0 * std::log10(error / power);
            qInfo("GTCRN gegen ONNX Runtime: %.1f dB", db);
            QVERIFY2(db < -100.0, qPrintable(QString::number(db)));
        }

        // A damaged file is refused, at every place it can be cut off.
        for (const std::size_t size : {std::size_t(0), std::size_t(1'000), model.size() / 2, model.size() - 1}) {
            const std::vector<char> cut(model.begin(), model.begin() + std::ptrdiff_t(size));
            QVERIFY_THROWS_EXCEPTION(std::runtime_error, dsp::mic_nr::Gtcrn{cut});
        }
    }

    // Mic NR: keyboard clatter without speech disappears almost completely,
    // speech without interference stays almost as loud. As much in as out,
    // also in 20 ms blocks that do not divide evenly into the 16 ms step.
    void micNrDaempftKlappernNichtSprache() {
        QFile modelFile(QStringLiteral(STYXMTR_TEST_DIR "/../src/app/models/gtcrn_simple.onnx"));
        QVERIFY(modelFile.open(QIODevice::ReadOnly));
        const QByteArray modelBytes = modelFile.readAll();
        dsp::mic_nr::MicDenoiser nr(std::vector<char>(modelBytes.begin(), modelBytes.end()));

        constexpr std::size_t kChunk = 320; // AudioIn::kChunk
        auto run = [&nr](const dsp::FVec& in) {
            nr.reset();
            dsp::FVec out;
            for (std::size_t i = 0; i + kChunk <= in.size(); i += kChunk) {
                dsp::FVec block(in.begin() + std::ptrdiff_t(i), in.begin() + std::ptrdiff_t(i + kChunk));
                nr.process(block);
                if (block.size() != kChunk) {
                    return dsp::FVec();
                }
                out.insert(out.end(), block.begin(), block.end());
            }
            return out;
        };
        // Peak per 20 ms block in dBFS, sorted.
        auto blockPeaks = [](const dsp::FVec& x, std::size_t skip) {
            std::vector<double> peaks;
            for (std::size_t i = skip; i + kChunk <= x.size(); i += kChunk) {
                float peak = 0.0f;
                for (std::size_t j = 0; j < kChunk; ++j) {
                    peak = std::max(peak, std::abs(x[i + j]));
                }
                peaks.push_back(20.0 * std::log10(double(peak) + 1e-9));
            }
            std::sort(peaks.begin(), peaks.end());
            return peaks;
        };
        auto rmsDb = [](const dsp::FVec& x, std::size_t from, std::size_t to) {
            double sum = 0.0;
            for (std::size_t i = from; i < to; ++i) {
                sum += double(x[i]) * double(x[i]);
            }
            return 10.0 * std::log10(sum / double(to - from) + 1e-12);
        };

        // Clatter: key press and release, 6 to 8 per second, treble-emphasised.
        std::mt19937 rng(7);
        std::uniform_real_distribution<double> uni(0.0, 1.0);
        std::normal_distribution<double> gauss(0.0, 1.0);
        dsp::FVec keys(16'000 * 4, 0.0f);
        for (std::size_t t = 4800; t + 3200 < keys.size(); t += std::size_t(16'000 * (0.11 + 0.06 * uni(rng)))) {
            for (const auto& [offset, gain] :
                 {std::pair<std::size_t, double>{0, 1.0}, {std::size_t(1300 + 400 * uni(rng)), 0.55}}) {
                const auto n = std::size_t(100 + 180 * uni(rng));
                double last = 0.0;
                for (std::size_t i = 0; i < n; ++i) {
                    const double v = gauss(rng) * std::exp(-double(i) / (double(n) / 4.0));
                    keys[t + offset + i] += float((v - last) * gain * 0.2);
                    last = v;
                }
            }
        }
        const dsp::FVec keysOut = run(keys);
        QCOMPARE(keysOut.size(), keys.size() / kChunk * kChunk);
        const auto before = blockPeaks(keys, 0);
        const auto after = blockPeaks(keysOut, 16'000); // during the first second the network is still learning
        const double p95Before = before[before.size() * 95 / 100];
        const double p95After = after[after.size() * 95 / 100];
        qInfo("Klappern, 95-%%-Wert der Blockspitzen: %.1f -> %.1f dBFS", p95Before, p95After);
        QVERIFY2(p95After < p95Before - 15.0, "Mic NR daempft das Klappern zu wenig");

        // Speech (48 kHz, averaged down to 16 kHz): at most 3 dB quieter.
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/pathcheck_speech.wav"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        const int data = bytes.indexOf("data");
        QVERIFY(data > 0);
        dsp::FVec speech;
        double acc = 0.0;
        int count = 0;
        for (int i = data + 8; i + 1 < bytes.size(); i += 2) {
            acc += double(std::int16_t(std::uint8_t(bytes[i]) | (std::uint8_t(bytes[i + 1]) << 8))) / 32768.0;
            if (++count == 3) {
                speech.push_back(float(acc / 3.0));
                acc = 0.0;
                count = 0;
            }
        }
        dsp::FVec padded(16'000, 0.0f); // one second of silence in front
        padded.insert(padded.end(), speech.begin(), speech.end());
        padded.resize(padded.size() + dsp::mic_nr::kDelaySamples + kChunk, 0.0f);
        const dsp::FVec speechOut = run(padded);
        const std::size_t from = 16'000;
        const std::size_t to = 16'000 + speech.size();
        const double inDb = rmsDb(padded, from, to);
        const double outDb = rmsDb(speechOut, from + dsp::mic_nr::kDelaySamples, to + dsp::mic_nr::kDelaySamples);
        qInfo("Sprache: %.1f -> %.1f dBFS", inDb, outDb);
        QVERIFY2(std::abs(outDb - inDb) < 3.0, "Mic NR veraendert den Sprachpegel zu stark");

        // reset() really starts over: the same input twice, the same result.
        QVERIFY(run(padded) == speechOut);

        // After skip() exactly the last kWarmUpSamples count, nothing from before.
        const auto slice = [&padded](std::size_t begin, std::size_t end) {
            return dsp::FVec(padded.begin() + std::ptrdiff_t(begin), padded.begin() + std::ptrdiff_t(end));
        };
        const std::size_t middle = (from + speech.size() / 2) / kChunk * kChunk;
        nr.reset();
        dsp::FVec history = slice(middle - dsp::mic_nr::kWarmUpSamples, middle);
        nr.process(history);
        dsp::FVec expected = slice(middle, middle + kChunk);
        nr.process(expected);
        dsp::FVec old(4 * kChunk, 0.5f);
        nr.process(old);
        for (std::size_t i = 0; i < middle; i += kChunk) {
            const dsp::FVec block = slice(i, i + kChunk);
            nr.skip(block);
        }
        dsp::FVec resumed = slice(middle, middle + kChunk);
        nr.process(resumed);
        QVERIFY(resumed == expected);

        // skipDelayed() is the input kDelaySamples late, also right after process().
        nr.reset();
        for (std::size_t i = 0; i < middle; i += kChunk) {
            dsp::FVec block = slice(i, i + kChunk);
            nr.process(block);
        }
        for (std::size_t i = middle; i < middle + 5 * kChunk; i += kChunk) {
            dsp::FVec block = slice(i, i + kChunk);
            nr.skipDelayed(block);
            QVERIFY(block == slice(i - dsp::mic_nr::kDelaySamples, i - dsp::mic_nr::kDelaySamples + kChunk));
        }

        // Resumed at many places in the speech, the first 100 ms are close to the filter
        // that ran all along; started cold they are not. The median, because at single
        // places the network decides differently even when only its step grid is shifted.
        const auto deviation = [&](bool warm) {
            std::vector<double> all;
            for (std::size_t at = from + 4 * kChunk; at + 5 * kChunk <= to; at += 2 * kChunk) {
                nr.reset();
                if (warm) {
                    nr.skip(slice(0, at));
                }
                double error = 0.0;
                double power = 0.0;
                for (std::size_t i = at; i < at + 5 * kChunk; i += kChunk) {
                    dsp::FVec block = slice(i, i + kChunk);
                    nr.process(block);
                    for (std::size_t j = 0; j < kChunk; ++j) {
                        error += std::pow(double(block[j]) - double(speechOut[i + j]), 2);
                        power += std::pow(double(speechOut[i + j]), 2);
                    }
                }
                all.push_back(10.0 * std::log10((error + 1e-12) / (power + 1e-12)));
            }
            std::sort(all.begin(), all.end());
            return all[all.size() / 2];
        };
        const double warm = deviation(true);
        const double cold = deviation(false);
        qInfo("Nach der Pause, erste 100 ms, Median der Abweichung: %.1f dB, kalt %.1f dB", warm, cold);
        QVERIFY2(warm < -20.0, "Mic NR findet nach der Pause nicht gleich wieder hinein");
        QVERIFY2(cold > -10.0, "der kalte Start ist unauffaellig, die Messung taugt nicht");
    }

    // Speech squelch: the speech measure of the noise reduction separates noise
    // and a continuous tone from speech in noise; the output opens only on speech.
    void sprachSquelch() {
        const double rate = 48000.0;
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/pathcheck_speech.wav"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        const int data = bytes.indexOf("data");
        QVERIFY(data > 0);
        std::vector<float> speech;
        for (int i = data + 8; i + 1 < bytes.size(); i += 2) {
            const auto v = std::int16_t(std::uint8_t(bytes[i]) | (std::uint8_t(bytes[i + 1]) << 8));
            speech.push_back(float(v) / 32768.0f);
        }
        double power = 0.0;
        for (float v : speech) {
            power += double(v) * v;
        }
        const double rms = std::sqrt(power / double(speech.size()));
        std::mt19937 gen(7);
        std::normal_distribution<double> gauss(0.0, 0.02);
        const auto run = [&](dsp::OmlsaNr& nr, double seconds, double speechRms, double toneAmp) {
            std::vector<double> marks;
            const std::size_t block = 960; // 20 ms
            const std::size_t total = std::size_t(seconds * rate);
            std::size_t n = 0;
            while (n < total) {
                dsp::FVec piece(block);
                for (std::size_t i = 0; i < block; ++i, ++n) {
                    double v = gauss(gen);
                    if (speechRms > 0) {
                        v += speech[n % speech.size()] * speechRms / rms;
                    }
                    if (toneAmp > 0) {
                        v += toneAmp * std::sin(2.0 * M_PI * 1000.0 * double(n) / rate);
                    }
                    piece[i] = float(v);
                }
                nr(piece);
                marks.push_back(nr.speechPresence());
            }
            return marks;
        };
        const auto top = [](const std::vector<double>& m, std::size_t from) {
            return *std::max_element(m.begin() + std::ptrdiff_t(from), m.end());
        };
        // Noise only: never open after the start-up phase.
        dsp::OmlsaNr noise(rate, 32.0, 0.75, -15.0, 0.96, std::nullopt);
        const auto n = run(noise, 6.0, 0.0, 0.0);
        // Speech 10 dB above the noise, after 3 s of noise.
        dsp::OmlsaNr talk(rate, 32.0, 0.75, -15.0, 0.96, std::nullopt);
        run(talk, 3.0, 0.0, 0.0);
        const auto s = run(talk, 5.0, 0.02 * std::sqrt(10.0), 0.0);
        // Continuous tone 1 kHz, 20 dB above the noise: after several seconds of noise.
        dsp::OmlsaNr tone(rate, 32.0, 0.75, -15.0, 0.96, std::nullopt);
        run(tone, 3.0, 0.0, 0.0);
        const auto c = run(tone, 8.0, 0.0, 0.2 * std::sqrt(2.0));
        // Through the output: which share of the blocks is open.
        const auto openShare = [&](const std::vector<double>& m, std::size_t from) {
            dsp::Output gate(rate);
            gate.setVoice(true);
            const dsp::FVec ones(960, 1.0f);
            std::size_t open = 0;
            for (std::size_t i = 0; i < m.size(); ++i) {
                const bool on = gate(ones, std::nullopt, m[i]).back() > 0.5f;
                open += i >= from && on ? 1 : 0;
            }
            return double(open) / double(m.size() - from);
        };
        qInfo() << "Rauschen max" << top(n, 0) << "Sprache max" << top(s, 0) << "offen" << openShare(s, 25) << "Ton max"
                << top(c, 0);
        QCOMPARE(openShare(n, 0), 0.0); // noise, also during start-up
        QCOMPARE(openShare(c, 0), 0.0); // continuous tone
        QVERIFY(openShare(s, 25) > 0.9); // speech from the first half second on
        QVERIFY(top(n, 0) < dsp::Output::kSpeechHold);
        QVERIFY(top(c, 0) < dsp::Output::kSpeechOpen);

        // The output: open on speech, closed after the hold time without it.
        dsp::Output out(rate);
        out.setVoice(true);
        dsp::FVec ones(960, 1.0f);
        for (int i = 0; i < 100; ++i) {
            out(ones, std::nullopt, 0.0);
        }
        QCOMPARE(double(out(ones, std::nullopt, 0.0).back()), 0.0);
        QVERIFY(out(ones, std::nullopt, 0.8).back() > 0.9f);
        for (int i = 0; i < 40; ++i) { // 0.8 s pause: stays open
            QVERIFY(out(ones, std::nullopt, 0.1).back() > 0.9f);
        }
        for (int i = 0; i < 20; ++i) {
            out(ones, std::nullopt, 0.1);
        }
        QCOMPARE(double(out(ones, std::nullopt, 0.1).back()), 0.0);
    }

    // Microphone equalizer against LogRunner's audio/eq.py: curve at 16 kHz,
    // reference from eq.response_db.
    void micEqWieLogRunner() {
        dsp::MicEqCurve curve;
        curve.lowCut = 120;
        curve.gains = {3, -2, 0, 4.5, -6, 0, 2, -1.5, 6, -3, 1};
        const dsp::MicEqualizer eq(curve, 16000.0);
        QVERIFY(eq.active());
        const std::pair<double, double> expected[] = {{60, -12.082177}, {100, -2.245937}, {250, 2.162518},
                                                      {800, 1.736401},  {1600, 5.222457}, {3000, 0.559708}};
        for (const auto& [freq, db] : expected) {
            QVERIFY2(std::abs(eq.responseDb(freq) - db) < 1e-4, qPrintable(QString::number(freq)));
        }
        // Flat and low cut off: nothing to compute, the block stays as it is.
        dsp::MicEqualizer flat(dsp::MicEqCurve{}, 16000.0);
        QVERIFY(!flat.active());
        // Limits: +-12 dB, half dB steps, low cut 50..300.
        dsp::MicEqCurve wild;
        wild.lowCut = 999;
        wild.gains[0] = 20.3;
        wild.gains[1] = 1.26;
        const dsp::MicEqCurve n = wild.normalised();
        QCOMPARE(n.lowCut, 300);
        QCOMPARE(n.gains[0], 12.0);
        QCOMPARE(n.gains[1], 1.5);
        // A tone at 1600 Hz with +6 dB comes out about twice as loud.
        dsp::MicEqCurve one;
        one.gains[8] = 6.0;
        dsp::MicEqualizer six(one, 16000.0);
        dsp::FVec tone(16000);
        for (std::size_t i = 0; i < tone.size(); ++i) {
            tone[i] = float(0.1 * std::sin(2.0 * 3.141592653589793 * 1600.0 * double(i) / 16000.0));
        }
        six.process(tone);
        // RMS instead of peak: with 10 values per cycle none hits the crest.
        double sum = 0.0;
        for (std::size_t i = 8000; i < tone.size(); ++i) {
            sum += double(tone[i]) * double(tone[i]);
        }
        const double rms = std::sqrt(sum / 8000.0);
        const double gainDb = 20.0 * std::log10(rms / (0.1 / std::sqrt(2.0)));
        QVERIFY2(std::abs(gainDb - 6.0) < 0.05, qPrintable(QString::number(gainDb)));
    }

    // Auto-VFO and Auto-RIT: the estimator against plutotrx/dsp/autotune.py (the Python
    // predecessor in the AdalmPluto project), piece by piece on synthetic SSB speech
    // (tools/make_autotune_vectors.py).
    // Tune with noise and speech-shaped noise: both stay below 3000 Hz
    // and at most at full scale. The sweep no longer exists.
    // A ready source (the TX calibration frame) plays once, then silence;
    // the 50 and 25 % sines are gone.
    void tuneOnceThenSilence() {
        const auto& known = dsp::tuneSignals();
        QVERIFY(std::find(known.begin(), known.end(), "sine50") == known.end());
        QVERIFY(std::find(known.begin(), known.end(), "sine25") == known.end());
        dsp::TuneTone once(48'000.0, "pskcal", dsp::FVec{0.5f, -0.5f, 0.25f});
        QCOMPARE(once.signal(), std::string("pskcal"));
        const auto y = once(2);
        const auto z = once(3);
        QCOMPARE(y[0], 0.5f);
        QCOMPARE(y[1], -0.5f);
        QCOMPARE(z[0], 0.25f);
        QCOMPARE(z[1], 0.0f);
        QCOMPARE(z[2], 0.0f);
    }

    void tuneNoiseAndSpeech() {
        const double rate = 48'000.0;
        const auto& known = dsp::tuneSignals();
        QVERIFY(std::find(known.begin(), known.end(), "noise") != known.end());
        QVERIFY(std::find(known.begin(), known.end(), "sweep") == known.end()); // removed again
        QVERIFY(std::find(known.begin(), known.end(), "speech") != known.end());
        // Share of power above 3500 Hz, from the last 32768 values.
        const auto above = [rate](const std::vector<float>& x) {
            const std::size_t n = 32768;
            dsp::CDVec in(n);
            for (std::size_t i = 0; i < n; ++i) {
                in[i] = {double(x[x.size() - n + i]), 0.0};
            }
            const dsp::CDVec spec = dsp::fft(in, n);
            double all = 0.0;
            double high = 0.0;
            for (std::size_t k = 1; k < n / 2; ++k) {
                const double p = std::norm(spec[k]);
                all += p;
                if (double(k) * rate / double(n) > 3'500.0) {
                    high += p;
                }
            }
            return high / all;
        };
        {
            dsp::TuneTone noise(rate, "noise");
            std::vector<float> x;
            for (int i = 0; i < 100; ++i) {
                const auto y = noise(960);
                x.insert(x.end(), y.begin(), y.end());
            }
            double sum = 0.0;
            double peak = 0.0;
            for (std::size_t i = 4800; i < x.size(); ++i) {
                sum += double(x[i]) * double(x[i]);
                peak = std::max(peak, std::abs(double(x[i])));
            }
            const double rms = std::sqrt(sum / double(x.size() - 4800));
            QVERIFY2(rms > 0.2 && rms < 0.3, qPrintable(QString::number(rms)));
            QVERIFY(peak <= 1.0);
            QVERIFY2(above(x) < 1e-3, qPrintable(QString::number(above(x))));
        }
        {
            // Speech-shaped noise: same RMS, but a spectrum like a voice -
            // considerably more around 400 Hz than around 2500 Hz (white would be equal).
            dsp::TuneTone speech(rate, "speech");
            std::vector<float> x;
            for (int i = 0; i < 100; ++i) {
                const auto y = speech(960);
                x.insert(x.end(), y.begin(), y.end());
            }
            double sum = 0.0;
            double peak = 0.0;
            for (std::size_t i = 4800; i < x.size(); ++i) {
                sum += double(x[i]) * double(x[i]);
                peak = std::max(peak, std::abs(double(x[i])));
            }
            const double rms = std::sqrt(sum / double(x.size() - 4800));
            QVERIFY2(rms > 0.2 && rms < 0.3, qPrintable(QString::number(rms)));
            QVERIFY(peak <= 1.0);
            QVERIFY2(above(x) < 1e-3, qPrintable(QString::number(above(x))));
            constexpr std::size_t n = 32768;
            dsp::CDVec in(n);
            for (std::size_t i = 0; i < n; ++i) {
                in[i] = {double(x[x.size() - n + i]), 0.0};
            }
            const dsp::CDVec spec = dsp::fft(in, n);
            const auto band = [&spec, rate](double lo, double hi) {
                double p = 0.0;
                for (std::size_t k = std::size_t(lo * double(n) / rate); k < std::size_t(hi * double(n) / rate); ++k) {
                    p += std::norm(spec[k]);
                }
                return p / (hi - lo);
            };
            // Expected: one pole at 500 Hz -> at 2500 Hz about 12 dB below 400 Hz.
            const double tilt = 10.0 * std::log10(band(300.0, 500.0) / band(2400.0, 2600.0));
            QVERIFY2(tilt > 10.0 && tilt < 18.0, qPrintable(QString::number(tilt)));
        }
    }

    void autotuneWiePython() {
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/autotune_vectors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const wire::Value data = wire::parseJson(file.readAll().toStdString());
        const double rate = data.get("rate_hz").asDouble();
        QCOMPARE(data.get("cases").items().size(), std::size_t(4));
        for (const wire::Value& c : data.get("cases").items()) {
            const std::string name = c.get("name").asString();
            QFile bin(QString::fromStdString(STYXMTR_TEST_DIR "/data/autotune_" + name + ".bin"));
            QVERIFY(bin.open(QIODevice::ReadOnly));
            const QByteArray raw = bin.readAll();
            dsp::CVec z(std::size_t(raw.size()) / sizeof(dsp::cf));
            std::memcpy(z.data(), raw.constData(), z.size() * sizeof(dsp::cf));
            const std::string side = c.get("sideband").asString();
            const wire::Value& win = c.get("window_s");
            std::optional<double> windowS;
            if (!win.isNull()) {
                windowS = win.asDouble();
            }
            dsp::autotune::Estimator est(side, rate, windowS);
            const auto chunk = static_cast<std::size_t>(c.get("chunk").asInt());
            std::size_t step = 0;
            for (std::size_t start = 0; start < z.size(); start += chunk, ++step) {
                est.push(dsp::CVec(z.begin() + std::ptrdiff_t(start),
                                   z.begin() + std::ptrdiff_t(std::min(start + chunk, z.size()))));
                const dsp::autotune::Result r = est.update();
                const wire::Value& want = c.get("steps").items()[step];
                const QByteArray where = QByteArray(name.c_str()) + " Schritt " + QByteArray::number(qulonglong(step));
                QVERIFY2(r.voiced == want.get("voiced").asInt(), where);
                QVERIFY2(r.accepted == want.get("accepted").asBool(), where);
                QVERIFY2(std::abs(r.margin - want.get("margin").asDouble()) < 1e-6, where);
                QVERIFY2(std::abs(r.seconds - want.get("seconds").asDouble()) < 1e-9, where);
                QVERIFY2(r.offsetHz.has_value() == !want.get("offset_hz").isNull(), where);
                if (r.offsetHz) {
                    QVERIFY2(std::abs(*r.offsetHz - want.get("offset_hz").asDouble()) < 1e-3,
                             where + " " + QByteArray::number(*r.offsetHz, 'f', 6) + " / " +
                                 QByteArray::number(want.get("offset_hz").asDouble(), 'f', 6));
                }
                QVERIFY2(r.coarseHz.has_value() == !want.get("coarse_hz").isNull(), where);
                if (r.coarseHz) {
                    QVERIFY2(std::abs(*r.coarseHz - want.get("coarse_hz").asDouble()) < 1e-3, where);
                }
            }
            const wire::Value& last = c.get("steps").items().back();
            QVERIFY(last.get("accepted").asBool());
            // The synthetic voice has no bias of its own: it lands kSpeechBiasHz below.
            const double usb = c.get("offset_set_hz").asDouble() - dsp::autotune::kSpeechBiasHz;
            const double want = side == "LSB" ? -usb : usb;
            QVERIFY2(std::abs(last.get("offset_hz").asDouble() - want) < 3.0,
                     QByteArray(name.c_str()) + " " + QByteArray::number(last.get("offset_hz").asDouble(), 'f', 2));
        }
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, dsp::autotune::Estimator("CW"));
    }

    // One FIR value for every length (with and without a remainder after the groups
    // of four) and at odd addresses, against the sum in double precision.
    void fir_wert_gegen_double() {
        std::vector<float> taps(260);
        std::vector<float> re(260);
        std::vector<float> im(260);
        for (std::size_t i = 0; i < taps.size(); ++i) {
            taps[i] = float(std::sin(0.37 * double(i) + 0.2));
            re[i] = float(std::cos(1.13 * double(i)));
            im[i] = float(std::sin(2.71 * double(i) + 0.5));
        }
        for (std::size_t offset = 0; offset < 4; ++offset) {
            for (std::size_t size = 0; size <= 250; ++size) {
                double wantRe = 0.0;
                double wantIm = 0.0;
                for (std::size_t j = 0; j < size; ++j) {
                    wantRe += double(taps[j]) * double(re[offset + j]);
                    wantIm += double(taps[j]) * double(im[offset + j]);
                }
                float gotRe = -1.0f;
                float gotIm = -1.0f;
                dsp::firPoint(taps.data(), re.data() + offset, im.data() + offset, size, gotRe, gotIm);
                QVERIFY2(std::abs(double(gotRe) - wantRe) < 2e-5 && std::abs(double(gotIm) - wantIm) < 2e-5,
                         qPrintable(QStringLiteral("Laenge %1, Versatz %2").arg(size).arg(offset)));
            }
        }
    }

    // The lean intermediate stages (Decimator::build, 17 Dec 2026): the first stage
    // of 768 kS/s to 48 kS/s has 49 instead of 241 taps, the output band is the same
    // as with the contract design, and nothing folds into it.
    void schlanke_dezimierstufen() {
        const double rate = 768'000.0;
        dsp::Decimator lean(rate);
        QCOMPARE(lean.stages(), (std::vector<int>{4, 4}));
        QCOMPARE(lean.delayIn(), 24.0 + 144.0 * 4.0); // 49 taps, then 289 at 192 kS/s
        double contractDelay = 0.0;
        {
            const dsp::ContractStages contract;
            contractDelay = dsp::Decimator(rate).delayIn();
        }
        QCOMPARE(contractDelay, 120.0 + 144.0 * 4.0); // 241 taps before
        // Two tones in the band and noise: the same output, 96 input samples earlier.
        std::mt19937 random(7);
        std::normal_distribution<float> noise(0.0f, 0.05f);
        const std::size_t n = 768'000 / 2;
        dsp::CVec iq(n);
        for (std::size_t i = 0; i < n; ++i) {
            const double t = double(i) / rate;
            iq[i] = dsp::cf(float(0.3 * std::cos(2 * M_PI * 1'000.0 * t) + 0.2 * std::cos(2 * M_PI * 15'000.0 * t)),
                            float(0.3 * std::sin(2 * M_PI * 1'000.0 * t) - 0.2 * std::sin(2 * M_PI * 15'000.0 * t))) +
                    dsp::cf(noise(random), noise(random));
        }
        dsp::CVec mine = dsp::Decimator(rate)(iq);
        dsp::CVec before;
        {
            const dsp::ContractStages contract;
            before = dsp::Decimator(rate)(iq);
        }
        const std::size_t shift = 6; // (120 - 24) / 16 output samples
        const std::size_t skip = 200;
        std::vector<std::complex<float>> a(mine.begin() + std::ptrdiff_t(skip), mine.end() - std::ptrdiff_t(shift));
        std::vector<std::complex<float>> b(before.begin() + std::ptrdiff_t(skip + shift), before.end());
        const double inBand = relErrorDb(a, b);
        qInfo("schlank gegen Vertrag im Nutzband: %.1f dB", inBand);
        QVERIFY2(inBand < -60.0, qPrintable(QString::number(inBand)));
        // Tones that the first stage folds onto 10 kHz and onto the band edge (24 kHz),
        // and one between the old and the new stop band: all gone at the output.
        for (const double hz : {192'000.0 - 10'000.0, 192'000.0 - 24'000.0, 100'000.0, -150'000.0}) {
            dsp::CVec tone(n);
            for (std::size_t i = 0; i < n; ++i) {
                const double phase = 2 * M_PI * hz * double(i) / rate;
                tone[i] = dsp::cf(float(std::cos(phase)), float(std::sin(phase)));
            }
            const dsp::CVec out = dsp::Decimator(rate)(tone);
            double power = 0.0;
            for (std::size_t i = skip; i < out.size(); ++i) {
                power += double(std::norm(out[i]));
            }
            const double db = 10.0 * std::log10(power / double(out.size() - skip) + 1e-30);
            qInfo("Ton %.0f Hz am Ausgang: %.1f dB", hz, db);
            QVERIFY2(db < -90.0, qPrintable(QStringLiteral("%1 Hz: %2 dB").arg(hz).arg(db)));
        }
    }

    void initTestCase() {
        Q_INIT_RESOURCE(core_resources);
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen - in AdalmPluto: python tools/contract_golden.py");
        }
    }

    void empfangskette_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.keys().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "rx_chain") {
                QTest::newRow(cases.keys()[i].c_str()) << QString::fromStdString(cases.keys()[i]);
            }
        }
    }

    void empfangskette_wie_in_python() {
        QFETCH(QString, name);
        const dsp::ContractStages contract; // golden data: stage design of resample.py
        const Value& c = manifest().get("cases").get(name.toStdString());
        const auto iq = load<std::complex<float>>(c.get("input").asString());
        const auto golden = load<float>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        dsp::FVec audio;
        try {
            dsp::RxChain chain(c.get("rate_hz").asDouble(), c.get("lo_hz").asDouble(), core::Config(),
                               c.get("mode").asString());
            // Python takes a long signal for noise, here the AGC holds its estimate in AM and the
            // data modes (dauersignalBehaeltDenPegel). Everything else must match.
            chain.agc().setHoldNoise(false);
            chain.tune(c.get("downlink_hz").asDouble());
            for (std::size_t start = 0; start < iq.size(); start += block) {
                const dsp::CVec piece(iq.begin() + static_cast<std::ptrdiff_t>(start),
                                      iq.begin() + static_cast<std::ptrdiff_t>(std::min(start + block, iq.size())));
                const dsp::FVec out = chain(piece);
                audio.insert(audio.end(), out.begin(), out.end());
            }
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
        // For inspection after a mismatch: with STYXMTR_DUMP_DIR set, the
        // C++ output is written next to it as <case>.f32 (float32, little endian).
        const QByteArray dumpDir = qgetenv("STYXMTR_DUMP_DIR");
        if (!dumpDir.isEmpty()) {
            QFile dump(QString::fromLocal8Bit(dumpDir) + QLatin1Char('/') + name + QStringLiteral(".f32"));
            if (dump.open(QIODevice::WriteOnly)) {
                dump.write(reinterpret_cast<const char*>(audio.data()), qint64(audio.size() * sizeof(float)));
            }
        }
        QCOMPARE(audio.size(), golden.size());
        // FM: do not compare the settling (skip_s, reason in
        // AdalmPluto tools/contract_golden.py at TOL_FM).
        const Value& tolerance = c.get("tolerance");
        const auto skip = tolerance.find("skip_s") != nullptr
                              ? static_cast<std::ptrdiff_t>(tolerance.get("skip_s").asDouble() *
                                                            c.get("audio_rate_hz").asDouble())
                              : std::ptrdiff_t(0);
        audio.erase(audio.begin(), audio.begin() + skip);
        const std::vector<float> compared(golden.begin() + skip, golden.end());
        const double error = relErrorDb(audio, compared);
        const double limit = c.get("tolerance").get("max").asDouble();
        QVERIFY2(error <= limit, qPrintable(QStringLiteral("%1 dB").arg(error, 0, 'f', 1)));
        qInfo("%s: %.1f dB", qPrintable(name), error);
    }

    void wasserfall_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("768k") << QStringLiteral("rx_768k_spectrum");
        QTest::newRow("1344k") << QStringLiteral("rx_1344k_spectrum");
    }

    void wasserfall_wie_in_python() {
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        const auto iq = load<std::complex<float>>(c.get("input").asString());
        const auto golden = load<unsigned char>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        dsp::Spectrum spectrum(c.get("rate_hz").asDouble(), c.get("lo_hz").asDouble(), c.get("lnb_lo_hz").asDouble());
        std::vector<dsp::Sweep> sweeps;
        for (std::size_t start = 0; start < iq.size(); start += block) {
            const dsp::CVec piece(iq.begin() + static_cast<std::ptrdiff_t>(start),
                                  iq.begin() + static_cast<std::ptrdiff_t>(std::min(start + block, iq.size())));
            if (auto sweep = spectrum.feed(piece)) {
                sweeps.push_back(*sweep);
            }
        }
        const auto& expected = c.get("sweeps").items();
        QCOMPARE(sweeps.size(), expected.size());
        const std::size_t points = golden.size() / sweeps.size();
        int worst = 0;
        std::size_t off = 0;
        for (std::size_t s = 0; s < sweeps.size(); ++s) {
            QCOMPARE(sweeps[s].points.size(), points);
            for (std::size_t i = 0; i < points; ++i) {
                const int d = std::abs(int(static_cast<unsigned char>(sweeps[s].points[i])) -
                                       int(golden[s * points + i]));
                worst = std::max(worst, d);
                off += d != 0 ? 1 : 0;
            }
            // The remaining fields like the record that goes over the wire protocol.
            const Value mine = sweeps[s].toRecord();
            const Value& want = expected[s];
            for (const char* key : {"center_hz", "span_hz", "range_db", "low_hz", "high_hz"}) {
                QCOMPARE(mine.get(key).asDouble(), want.get(key).asDouble());
            }
            QCOMPARE(mine.get("scope_mode").asString(), want.get("scope_mode").asString());
            QCOMPARE(mine.get("beacons").items().size(), want.get("beacons").items().size());
            for (std::size_t b = 0; b < want.get("beacons").items().size(); ++b) {
                QCOMPARE(mine.get("beacons").items()[b].items()[0].asString(),
                         want.get("beacons").items()[b].items()[0].asString());
                QCOMPARE(mine.get("beacons").items()[b].items()[1].asInt(),
                         want.get("beacons").items()[b].items()[1].asInt());
            }
        }
        QVERIFY2(worst <= c.get("tolerance").get("max").asInt(),
                 qPrintable(QStringLiteral("Abweichung %1").arg(worst)));
        qInfo("%s: %zu von %zu Punkten um eine Stufe anders", qPrintable(name), off, golden.size());
    }

    // In CW below about 1300 Hz filter width, the noise in the AF spectrum and
    // waterfall became so bright that the signal disappeared in it. The noise
    // floor of the display must not depend on how narrow the filter is, given
    // the same noise in the passband.
    // Zoom FFT: in zoom the resolution gets finer, a tone measures equally loud
    // and stays at the same position.
    // Compensation: the reference level drops by 10*log10(divisor), so the noise
    // floor in the picture stays at its height and a tone stands higher by the
    // same amount.
    void zoomFftLoestFeinerAuf() {
        constexpr double rate = 768'000.0;
        constexpr double lo = 144'000'000.0;
        constexpr double bin = rate / 8192.0;           // 93.75 Hz without zoom
        const double center = lo + 1067.0 * bin;        // centre on a bin
        const double width = rate * 0.8 / 16.0;         // 38.4 kHz: fits for 16x
        const double toneA = center + 10.0 * bin;
        const double toneB = toneA + 12.0 * bin / 16.0;  // 70 Hz apart
        // Two tones at -20 dBFS and some noise, in blocks as from the Pluto.
        const auto signal = [&](bool both) {
            std::mt19937 random(7);
            std::normal_distribution<float> noise(0.0f, 1e-4f);
            dsp::CVec iq(static_cast<std::size_t>(rate * 0.6));
            for (std::size_t i = 0; i < iq.size(); ++i) {
                const double t = double(i) / rate;
                std::complex<double> v = 0.1 * std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * (toneA - lo) * t));
                if (both) {
                    v += 0.1 * std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * (toneB - lo) * t));
                }
                iq[i] = dsp::cf(float(v.real()) + noise(random), float(v.imag()) + noise(random));
            }
            return iq;
        };
        const auto lastSweep = [&](dsp::Spectrum& spectrum, const dsp::CVec& iq) {
            std::optional<dsp::Sweep> last;
            for (std::size_t start = 0; start < iq.size(); start += 16384) {
                const dsp::CVec piece(iq.begin() + std::ptrdiff_t(start),
                                      iq.begin() + std::ptrdiff_t(std::min(start + 16384, iq.size())));
                for (dsp::Sweep& one : spectrum.feedAll(piece)) {
                    last = std::move(one);
                }
            }
            return last;
        };
        const auto peakColumn = [](const std::string& points) {
            return int(std::max_element(points.begin(), points.end(),
                                        [](char a, char b) { return (unsigned char)a < (unsigned char)b; }) -
                       points.begin());
        };

        // Reference 0 dBFS: the tone (-20 dBFS) does not hit the top even when lifted.
        dsp::Spectrum plain(rate, lo, 0.0, dsp::kDefaultPoints, 0.0, {}, 8192, 8, 0.0, dsp::kDefaultRangeDb, 0.0,
                            "hann", true);
        dsp::Spectrum zoomed(rate, lo, 0.0, dsp::kDefaultPoints, 0.0, {}, 8192, 8, 0.0, dsp::kDefaultRangeDb, 0.0,
                             "hann", true);
        plain.setEdges(center - width / 2.0, center + width / 2.0);
        zoomed.setEdges(center - width / 2.0, center + width / 2.0, 16);
        QCOMPARE(plain.decimation(), 1);
        QCOMPARE(zoomed.decimation(), 16);
        QCOMPARE(zoomed.displayBinHz(), bin / 16.0);
        const double lift = 10.0 * std::log10(16.0);
        QCOMPARE(zoomed.zoomLiftDb(), lift);
        QCOMPARE(zoomed.refDbfs(), -lift);
        QCOMPARE(plain.refDbfs(), 0.0);

        // One tone: higher by lift (on a scale of 160 steps) and in the same column.
        const dsp::CVec one = signal(false);
        const auto a = lastSweep(plain, one);
        const auto b = lastSweep(zoomed, one);
        QVERIFY(a && b);
        QCOMPARE(b->points.size(), a->points.size());
        QCOMPARE(b->lowHz(), a->lowHz());
        const int column = int(std::lround((toneA - (center - width / 2.0)) / (width / dsp::kDefaultPoints)));
        QVERIFY2(std::abs(peakColumn(b->points) - column) <= 1, std::to_string(peakColumn(b->points)).c_str());
        QVERIFY2(std::abs(peakColumn(a->points) - column) <= 3, std::to_string(peakColumn(a->points)).c_str());
        const int levelA = (unsigned char)a->points[std::size_t(peakColumn(a->points))];
        const int levelB = (unsigned char)b->points[std::size_t(peakColumn(b->points))];
        const int lifted = int(std::lround(lift / dsp::kDefaultRangeDb * dsp::kMaxLevel));
        QVERIFY2(std::abs(levelB - levelA - lifted) <= 1,
                 (std::to_string(levelA) + " / " + std::to_string(levelB)).c_str());
        // The measurement over the whole window keeps running (beacon, S-meter).
        QCOMPARE(zoomed.lastPower().size(), std::size_t(8192));
        const auto measured = zoomed.peakDbfs(toneA, 200.0);
        QVERIFY(measured && std::abs(*measured - -20.0) < 1.5);

        // Two tones 70 Hz apart: without zoom one blob, with zoom two peaks
        // with a dip in between.
        dsp::Spectrum plain2(rate, lo, 0.0);
        dsp::Spectrum zoomed2(rate, lo, 0.0);
        plain2.setEdges(center - width / 2.0, center + width / 2.0);
        zoomed2.setEdges(center - width / 2.0, center + width / 2.0, 16);
        const dsp::CVec two = signal(true);
        const auto c = lastSweep(plain2, two);
        const auto d = lastSweep(zoomed2, two);
        QVERIFY(c && d);
        const double hzPerColumn = width / dsp::kDefaultPoints;
        const auto at = [&](const dsp::Sweep& s, double hz) {
            return int((unsigned char)s.points[std::size_t(std::lround((hz - s.lowHz()) / hzPerColumn))]);
        };
        const double between = (toneA + toneB) / 2.0;
        QVERIFY2(at(*d, toneA) - at(*d, between) >= 15,
                 (std::to_string(at(*d, toneA)) + " / " + std::to_string(at(*d, between))).c_str());
        QVERIFY2(at(*c, toneA) - at(*c, between) <= 3,
                 (std::to_string(at(*c, toneA)) + " / " + std::to_string(at(*c, between))).c_str());

        // Noise only: the floor is at the same height with and without zoom.
        // Without zoom 8 FFTs are averaged, in zoom not; the median of a
        // single FFT is about 1.3 dB lower. Hence 6 steps (2.25 dB) of slack.
        {
            std::mt19937 random(11);
            std::normal_distribution<float> noise(0.0f, 1e-2f);
            dsp::CVec iq(static_cast<std::size_t>(rate * 0.6));
            for (dsp::cf& v : iq) {
                v = dsp::cf(noise(random), noise(random));
            }
            dsp::Spectrum plain3(rate, lo, 0.0, dsp::kDefaultPoints, 0.0, {}, 8192, 8, -40.0);
            dsp::Spectrum zoomed3(rate, lo, 0.0, dsp::kDefaultPoints, 0.0, {}, 8192, 8, -40.0);
            plain3.setEdges(center - width / 2.0, center + width / 2.0);
            zoomed3.setEdges(center - width / 2.0, center + width / 2.0, 16);
            const auto median = [](const std::string& points) {
                std::vector<int> v(points.begin(), points.end());
                for (int& x : v) {
                    x = x & 0xff;
                }
                std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
                return v[v.size() / 2];
            };
            const auto e = lastSweep(plain3, iq);
            const auto f = lastSweep(zoomed3, iq);
            QVERIFY(e && f);
            const int floorPlain = median(e->points);
            const int floorZoomed = median(f->points);
            qInfo("Rauschboden ohne Zoom %d, mit 16x %d (von %d)", floorPlain, floorZoomed, dsp::kMaxLevel);
            QVERIFY(floorPlain > 20 && floorPlain < 140);
            QVERIFY2(std::abs(floorPlain - floorZoomed) <= 6,
                     (std::to_string(floorPlain) + " / " + std::to_string(floorZoomed)).c_str());
        }

        // Computing time for 1 s of signal, for information only (to be measured on the Pi).
        for (const int zoom : {1, 2, 4, 8, 16}) {
            dsp::Spectrum timed(rate, lo, 0.0);
            timed.setEdges(center - rate * 0.4 / zoom, center + rate * 0.4 / zoom, zoom);
            QElapsedTimer clock;
            clock.start();
            lastSweep(timed, one);
            qInfo("Zoom %2dx (Teiler %2d): %.1f ms Rechenzeit je s Signal", zoom, timed.decimation(),
                  double(clock.nsecsElapsed()) / 1e6 / 0.6);
        }

        // Back to 1x: the picture comes from the large FFT again.
        zoomed.setZoom(1);
        QCOMPARE(zoomed.decimation(), 1);
        QCOMPARE(zoomed.refDbfs(), 0.0);
        QVERIFY(lastSweep(zoomed, one));
    }

    // S9 reference on the BPSK middle beacon: with the same power, a run of equal
    // bits looks like a carrier, alternating bits split it into two lines 200 Hz
    // to either side. The strongest bin drops by about 3 dB, the channel power
    // per bin stays.
    void s9BezugFolgtNichtDerModulation() {
        constexpr double rate = 768'000.0;
        constexpr double lo = 10'489'700'000.0;
        const double beacon = lo + 537.0 * rate / 8192.0; // on a bin
        const auto measure = [&](bool alternating) {
            dsp::Spectrum spectrum(rate, lo, 0.0, dsp::kDefaultPoints, 0.0, {}, 8192, 8, 0.0, dsp::kDefaultRangeDb, 0.0,
                                   "hann", true);
            std::mt19937 random(5);
            std::normal_distribution<float> noise(0.0f, 1e-4f);
            dsp::CVec iq(static_cast<std::size_t>(rate * 0.3));
            for (std::size_t i = 0; i < iq.size(); ++i) {
                const double t = double(i) / rate;
                const double envelope = alternating ? std::sqrt(2.0) * std::cos(2.0 * dsp::kPi * 200.0 * t) : 1.0;
                const std::complex<double> v = 0.1 * envelope *
                                               std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * (beacon - lo) * t));
                iq[i] = dsp::cf(float(v.real()) + noise(random), float(v.imag()) + noise(random));
            }
            for (std::size_t start = 0; start < iq.size(); start += 16384) {
                spectrum.feedAll(dsp::CVec(iq.begin() + std::ptrdiff_t(start),
                                           iq.begin() + std::ptrdiff_t(std::min(start + 16384, iq.size()))));
            }
            return std::pair(*spectrum.peakDbfs(beacon, 800.0), *spectrum.channelPerBinDbfs(beacon, 800.0));
        };
        const auto [carrierPeak, carrierChannel] = measure(false);
        const auto [splitPeak, splitChannel] = measure(true);
        qInfo("Spitzen-Bin %.2f / %.2f dB, Kanal je Bin %.2f / %.2f dB", carrierPeak, splitPeak, carrierChannel,
              splitChannel);
        QVERIFY2(carrierPeak - splitPeak > 2.5, qPrintable(QString::number(carrierPeak - splitPeak)));
        QVERIFY2(std::abs(carrierChannel - splitChannel) < 0.2,
                 qPrintable(QString::number(carrierChannel - splitChannel)));
    }

    void schmales_cw_filter_hebt_das_rauschen_in_der_nf_anzeige_nicht() {
        const double rate = 48'000.0; // like the app (kAudioRateHz)
        auto floorFor = [&](double width) {
            dsp::ChannelFilter filter(rate, "cw_500", 600.0, "USB", width);
            dsp::DetailView view(rate);
            view.markAsked();
            std::mt19937 rng(7);
            std::normal_distribution<float> n(0.0f, 0.01f);
            for (int block = 0; block < 60; ++block) {
                dsp::CVec iq(4800);
                for (dsp::cf& v : iq) {
                    v = dsp::cf(n(rng), n(rng));
                }
                const dsp::CVec out = filter(iq);
                dsp::FVec audio(out.size());
                for (std::size_t i = 0; i < out.size(); ++i) {
                    audio[i] = out[i].real();
                }
                view.feedAudio(audio, dsp::kDetailSpanMaxHz, filter.passband());
            }
            return view.read(300).get("audio_floor_db").asDouble();
        };
        const double wide = floorFor(2000.0);
        for (double width : {1300.0, 1000.0, 500.0, 250.0, 100.0}) {
            const double narrow = floorFor(width);
            qInfo("Breite %.0f Hz: Boden %.1f dB (2000 Hz: %.1f dB)", width, narrow, wide);
            QVERIFY2(std::abs(narrow - wide) < 1.5,
                     qPrintable(QStringLiteral("%1 Hz: %2 statt %3 dB").arg(width).arg(narrow).arg(wide)));
        }
    }

    // Finer sampling at a small span.
    void detailansicht_teiler_folgt_dem_span() {
        const double rate = 48'000.0;
        QCOMPARE(dsp::detailDecimation(0.0, 0.0, rate), 1);         // no value given
        QCOMPARE(dsp::detailDecimation(6000.0, 12000.0, rate), 1);  // IF +-6 kHz: 1024 points
        QCOMPARE(dsp::detailDecimation(2500.0, 5000.0, rate), 1);   // IF +-2.5 kHz: 426 points are enough
        QCOMPARE(dsp::detailDecimation(2000.0, 4000.0, rate), 2);   // IF +-2 kHz
        QCOMPARE(dsp::detailDecimation(500.0, 1000.0, rate), 4);    // IF +-0.5 kHz: at most 4
        QCOMPARE(dsp::detailDecimation(6000.0, 6000.0, rate), 1);   // AF up to 6 kHz
        QCOMPARE(dsp::detailDecimation(3250.0, 3250.0, rate), 2);   // AF up to 3.25 kHz
        QCOMPARE(dsp::detailDecimation(500.0, 500.0, rate), 4);     // AF up to 0.5 kHz
    }

    void detailansicht_trennt_bei_kleinem_span_nahe_toene() {
        const double rate = 48'000.0;
        const double vfo = 1000.0;
        // Two tones 8 Hz apart: at 11.7 Hz per point they merge, with
        // divisor 4 (2.9 Hz per point) there is a dip between them.
        auto run = [&](double ifView, double audioView, const std::vector<double>& tones) {
            dsp::DetailView view(rate);
            view.setViews(ifView, audioView);
            view.markAsked();
            std::size_t n = 0;
            for (int block = 0; block < 40; ++block) {
                dsp::CVec iq(4800);
                dsp::FVec audio(4800);
                for (std::size_t i = 0; i < iq.size(); ++i, ++n) {
                    const double t = double(n) / rate;
                    std::complex<double> sum = 0.0;
                    double real = 0.0;
                    for (double f : tones) {
                        sum += 0.05 * std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * (vfo + f) * t));
                        real += 0.05 * std::cos(2.0 * dsp::kPi * (300.0 + f) * t);
                    }
                    iq[i] = dsp::cf(float(sum.real()), float(sum.imag()));
                    audio[i] = float(real);
                }
                view.feedIf(iq, vfo, 8250.0);
                view.feedAudio(audio, dsp::kDetailSpanMaxHz);
            }
            return std::tuple(view.read(300), view.ifDecimation(), view.audioDecimation());
        };
        // How many steps (0.5 dB) deep the dip between the two highest peaks is.
        auto dip = [](const std::string& points) {
            std::vector<int> v;
            for (char c : points) {
                v.push_back(int(static_cast<unsigned char>(c)));
            }
            std::vector<std::size_t> peaks;
            for (std::size_t i = 1; i + 1 < v.size(); ++i) {
                if (v[i] > v[i - 1] && v[i] >= v[i + 1]) {
                    peaks.push_back(i);
                }
            }
            if (peaks.size() < 2) {
                return 0;
            }
            std::sort(peaks.begin(), peaks.end(), [&](std::size_t a, std::size_t b) { return v[a] > v[b]; });
            const std::size_t a = std::min(peaks[0], peaks[1]);
            const std::size_t b = std::max(peaks[0], peaks[1]);
            const int low = *std::min_element(v.begin() + std::ptrdiff_t(a), v.begin() + std::ptrdiff_t(b) + 1);
            return std::min(v[a], v[b]) - low;
        };
        auto top = [](const std::string& points) {
            int best = 0;
            for (char c : points) {
                best = std::max(best, int(static_cast<unsigned char>(c)));
            }
            return best;
        };
        const auto [wide, wideIf, wideAudio] = run(0.0, 0.0, {100.0, 108.0});
        QCOMPARE(wideIf, 1);
        QCOMPARE(wideAudio, 1);
        const auto [fine, fineIf, fineAudio] = run(500.0, 500.0, {100.0, 108.0});
        QCOMPARE(fineIf, 4);
        QCOMPARE(fineAudio, 4);
        // Only the shown section is delivered now, but denser.
        QCOMPARE(fine.get("if_span_hz").asDouble(), 500.0);
        QCOMPARE(fine.get("audio_span_hz").asDouble(), 500.0);
        QVERIFY(fine.get("if_points").asString().size() > 300);
        const int wideIfDip = dip(wide.get("if_points").asString());
        const int fineIfDip = dip(fine.get("if_points").asString());
        const int wideAudioDip = dip(wide.get("audio_points").asString());
        const int fineAudioDip = dip(fine.get("audio_points").asString());
        qInfo("Senke ZF %d -> %d, NF %d -> %d (Stufen zu 0,5 dB)", wideIfDip, fineIfDip, wideAudioDip, fineAudioDip);
        QVERIFY(fineIfDip >= 6); // at least 3 dB: two peaks instead of one
        QVERIFY(fineAudioDip >= 6);
        QVERIFY(wideIfDip < 6);
        QVERIFY(wideAudioDip < 6);
        // A single tone stands equally high with and without divisor (+-1.5 dB).
        const auto [one, oneIf, oneAudio] = run(0.0, 0.0, {100.0});
        const auto [oneFine, oneFineIf, oneFineAudio] = run(500.0, 500.0, {100.0});
        Q_UNUSED(oneIf);
        Q_UNUSED(oneAudio);
        Q_UNUSED(oneFineIf);
        Q_UNUSED(oneFineAudio);
        qInfo("Ton ZF %d / %d, NF %d / %d", top(one.get("if_points").asString()),
              top(oneFine.get("if_points").asString()), top(one.get("audio_points").asString()),
              top(oneFine.get("audio_points").asString()));
        QVERIFY(std::abs(top(one.get("if_points").asString()) - top(oneFine.get("if_points").asString())) <= 3);
        QVERIFY(std::abs(top(one.get("audio_points").asString()) - top(oneFine.get("audio_points").asString())) <= 3);
    }

    // When the divisor changed (AF 2.5 <-> 2.25 kHz, IF 1.25 <-> 1 kHz) the
    // display jumped. The floor must not be missing then, the new picture comes
    // with the next block, and width and points match each other.
    void detailansicht_wechsel_des_teilers_ohne_luecke() {
        const double rate = 48'000.0;
        const double vfo = 1000.0;
        dsp::DetailView view(rate);
        std::mt19937 random(7);
        std::normal_distribution<double> noise(0.0, 0.01);
        std::size_t n = 0;
        auto feed = [&](int blocks) {
            for (int block = 0; block < blocks; ++block) {
                dsp::CVec iq(1024);
                dsp::FVec audio(1024);
                for (std::size_t i = 0; i < iq.size(); ++i, ++n) {
                    iq[i] = dsp::cf(float(noise(random)), float(noise(random)));
                    audio[i] = float(noise(random) + 0.05 * std::cos(2.0 * dsp::kPi * 700.0 * double(n) / rate));
                }
                view.feedIf(iq, vfo, 8250.0);
                view.feedAudio(audio, dsp::kDetailSpanMaxHz);
            }
        };
        view.setViews(1250.0, 2500.0);
        view.markAsked();
        feed(200);
        QCOMPARE(view.ifDecimation(), 2);
        QCOMPARE(view.audioDecimation(), 2);
        const wire::Value before = view.read(300);
        for (const auto& [ifView, audioView, d] : {std::tuple(1000.0, 2250.0, 4), std::tuple(1250.0, 2500.0, 2)}) {
            const wire::Value last = view.read(300);
            view.setViews(ifView, audioView);
            feed(1);
            QCOMPARE(view.ifDecimation(), d);
            QCOMPARE(view.audioDecimation(), d);
            const wire::Value now = view.read(300);
            for (const char* half : {"if", "audio"}) {
                const std::string key(half);
                QVERIFY2(!now.get(key + "_floor_db").isNull(), half);
                QVERIFY2(now.get(key + "_seq").asInt() > last.get(key + "_seq").asInt(), half);
                // The floor per point follows the point width (3 dB per doubling).
                const double expected = before.get(key + "_floor_db").asDouble() + (d == 4 ? -3.0 : 0.0);
                QVERIFY2(std::abs(now.get(key + "_floor_db").asDouble() - expected) < 1.0, half);
            }
            QCOMPARE(now.get("if_span_hz").asDouble(), ifView);
            QCOMPARE(now.get("audio_span_hz").asDouble(), audioView);
        }
    }

    void detailansicht_wie_in_python() {
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/detail_vectors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Value data = wire::parseJson(file.readAll().toStdString());
        auto fromHex = [](const std::string& hex) {
            return QByteArray::fromHex(QByteArray::fromStdString(hex)).toStdString();
        };
        const std::string iqRaw = fromHex(data.get("iq").asString());
        const std::string audioRaw = fromHex(data.get("audio").asString());
        dsp::CVec iq(iqRaw.size() / sizeof(dsp::cf));
        std::memcpy(iq.data(), iqRaw.data(), iqRaw.size());
        dsp::FVec audio(audioRaw.size() / sizeof(float));
        std::memcpy(audio.data(), audioRaw.data(), audioRaw.size());

        dsp::DetailView view(data.get("rate_hz").asDouble());
        QVERIFY(view.read(300).isNull()); // nothing there yet - and now "asked"
        const auto block = static_cast<std::size_t>(data.get("block").asInt());
        for (std::size_t start = 0; start < iq.size(); start += block) {
            const std::size_t end = std::min(start + block, iq.size());
            view.feedIf(dsp::CVec(iq.begin() + static_cast<std::ptrdiff_t>(start),
                                  iq.begin() + static_cast<std::ptrdiff_t>(end)),
                        data.get("if_vfo_hz").asDouble(), data.get("if_span_hz").asDouble());
            view.feedAudio(dsp::FVec(audio.begin() + static_cast<std::ptrdiff_t>(start),
                                     audio.begin() + static_cast<std::ptrdiff_t>(end)),
                           data.get("audio_span_hz").asDouble());
        }
        const Value& reads = data.get("reads");
        for (std::size_t r = 0; r < reads.keys().size(); ++r) {
            const int div = std::stoi(reads.keys()[r]);
            const Value mine = view.read(div);
            const Value& want = reads.items()[r];
            for (std::size_t k = 0; k < want.keys().size(); ++k) {
                const std::string& key = want.keys()[k];
                const Value& expected = want.items()[k];
                const Value& got = mine.get(key);
                const QString where = QStringLiteral("%1 ms, %2").arg(div).arg(QString::fromStdString(key));
                if (expected.kind() == Value::Kind::Map) { // bytes as hex
                    const std::string bytes = fromHex(expected.get("bytes").asString());
                    QVERIFY2(got.kind() == Value::Kind::Bytes, qPrintable(where));
                    QVERIFY2(got.asString().size() == bytes.size(), qPrintable(where));
                    const bool wave = key == "audio_wave";
                    int worst = 0;
                    for (std::size_t i = 0; i < bytes.size(); i += wave ? 2 : 1) {
                        int a = 0;
                        int b = 0;
                        if (wave) {
                            a = static_cast<std::int16_t>((static_cast<unsigned char>(bytes[i + 1]) << 8) |
                                                          static_cast<unsigned char>(bytes[i]));
                            b = static_cast<std::int16_t>((static_cast<unsigned char>(got.asString()[i + 1]) << 8) |
                                                          static_cast<unsigned char>(got.asString()[i]));
                        } else {
                            a = static_cast<unsigned char>(bytes[i]);
                            b = static_cast<unsigned char>(got.asString()[i]);
                        }
                        worst = std::max(worst, std::abs(a - b));
                    }
                    QVERIFY2(worst <= 1, qPrintable(where + QStringLiteral(": %1").arg(worst)));
                } else if (expected.isNumber()) {
                    QVERIFY2(got.isNumber(), qPrintable(where));
                    QVERIFY2(std::abs(got.asDouble() - expected.asDouble()) <=
                                 1e-6 * std::max(1.0, std::abs(expected.asDouble())),
                             qPrintable(where +
                                        QStringLiteral(": %1 statt %2").arg(got.asDouble()).arg(expected.asDouble())));
                } else {
                    QVERIFY2(got == expected, qPrintable(where));
                }
            }
        }
    }

    // Beacon tracking block by block like BeaconTracker - search,
    // lock, follow on drift, tone next to it, loss, fixing.
    void bake_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        if (!goldenThere()) {
            return;
        }
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.items().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "beacon") {
                const QString name = QString::fromStdString(cases.keys()[i]);
                QTest::newRow(qPrintable(name)) << name;
            }
        }
    }

    void bake_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const dsp::ContractStages contract; // golden data: stage design of resample.py
        const Value& c = manifest().get("cases").get(name.toStdString());
        const auto iq = load<std::complex<float>>(c.get("input").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        dsp::BeaconOptions options;
        options.lnbLoHz = c.get("lnb_lo_hz").asDouble();
        options.holdS = c.find("hold_s") != nullptr ? c.get("hold_s").asDouble() : 5.0;
        if (c.find("measure_seconds") != nullptr) {
            options.measureSeconds = c.get("measure_seconds").asDouble();
        }
        dsp::BeaconTracker tracker(c.get("rate_hz").asDouble(), c.get("lo_hz").asDouble(), options);
        QVERIFY2(!tracker.state().snrDb, "S/N vor dem ersten Messblock");
        const double tolerance = c.get("tolerance").get("max").asDouble();
        const auto& states = c.get("states").items();
        QCOMPARE(states.size(), iq.size() / block);
        double worst = 0.0;
        for (std::size_t b = 0; b < states.size(); ++b) {
            if (c.find("calls") != nullptr) {
                for (const Value& call : c.get("calls").items()) {
                    if (std::size_t(call.items()[0].asInt()) == b && call.items()[1].asString() == "pin") {
                        tracker.pin(call.items()[2].asDouble(), call.items()[3].asBool());
                    }
                }
            }
            const dsp::CVec piece(iq.begin() + std::ptrdiff_t(b * block), iq.begin() + std::ptrdiff_t((b + 1) * block));
            const bool withIndex = c.find("with_index") != nullptr && c.get("with_index").asBool();
            bool reported = false;
            if (withIndex) {
                tracker.collect(piece, std::int64_t(b * block));
                reported = tracker.work().has_value();
            } else {
                reported = tracker.feed(piece).has_value();
            }
            const dsp::BeaconState s = tracker.state();
            const Value& want = states[b];
            const QString where = QStringLiteral("Block %1").arg(b);
            QVERIFY2(reported == want.get("reported").asBool(), qPrintable(where + QStringLiteral(" reported")));
            QVERIFY2(s.lock == want.get("lock").asString(),
                     qPrintable(where + QStringLiteral(": ") + QString::fromStdString(s.lock) +
                                QStringLiteral(" statt ") + QString::fromStdString(want.get("lock").asString())));
            QVERIFY2(s.measurements == want.get("measurements").asInt(),
                     qPrintable(where + QStringLiteral(" measurements")));
            QVERIFY2(s.rejected == want.get("rejected").asInt(), qPrintable(where + QStringLiteral(" rejected")));
            QVERIFY2(s.verified == want.get("verified").asBool(), qPrintable(where + QStringLiteral(" verified")));
            QVERIFY2(s.beaconKey == want.get("beacon_key").asString(),
                     qPrintable(where + QStringLiteral(" beacon_key")));
            QVERIFY2(s.rawOffsetHz.has_value() == !want.get("raw_offset_hz").isNull(),
                     qPrintable(where + QStringLiteral(" raw_offset_hz da/nicht da")));
            const std::pair<const char*, double> numbers[] = {
                {"offset_hz", s.offsetHz}, {"drift_hz_s", s.driftHzS},   {"snr_db", s.snrDb.value_or(0.0)},
                {"last_seen", s.lastSeen}, {"confidence", s.confidence}, {"raw_offset_hz", s.rawOffsetHz.value_or(0.0)},
            };
            for (const auto& [key, mine] : numbers) {
                const Value& w = want.get(key);
                if (w.isNull()) {
                    continue;
                }
                const double diff = std::abs(mine - w.asDouble());
                worst = std::max(worst, diff);
                QVERIFY2(diff <= tolerance, qPrintable(where + QStringLiteral(" %1: %2 statt %3")
                                                                   .arg(QLatin1String(key))
                                                                   .arg(mine, 0, 'f', 4)
                                                                   .arg(w.asDouble(), 0, 'f', 4)));
            }
            if (withIndex) {
                // The loop behind the measurement, state per block.
                const Value& p = want.get("pll");
                const dsp::PllStatus pll = tracker.pllStatus();
                const auto fine = tracker.fineTrack();
                QVERIFY2(pll.running == p.get("running").asBool(), qPrintable(where + QStringLiteral(" pll running")));
                QVERIFY2(pll.locked == p.get("locked").asBool(), qPrintable(where + QStringLiteral(" pll locked")));
                QVERIFY2(pll.restarts == p.get("restarts").asInt(),
                         qPrintable(where + QStringLiteral(" pll restarts")));
                QVERIFY2(pll.track.size() == std::size_t(p.get("track_len").asInt()),
                         qPrintable(where + QStringLiteral(" pll track %1 statt %2")
                                                .arg(pll.track.size())
                                                .arg(p.get("track_len").asInt())));
                QVERIFY2(fine.size() == std::size_t(p.get("fine_len").asInt()),
                         qPrintable(where + QStringLiteral(" fine_len")));
                QVERIFY2(std::abs(pll.quality - p.get("quality").asDouble()) <= tolerance,
                         qPrintable(where + QStringLiteral(" pll quality")));
                QVERIFY2(pll.offsetHz.has_value() == !p.get("offset_hz").isNull(),
                         qPrintable(where + QStringLiteral(" pll offset da/nicht da")));
                if (pll.offsetHz) {
                    const double diff = std::abs(*pll.offsetHz - p.get("offset_hz").asDouble());
                    worst = std::max(worst, diff);
                    QVERIFY2(diff <= tolerance, qPrintable(where + QStringLiteral(" pll offset %1 statt %2")
                                                                       .arg(*pll.offsetHz, 0, 'f', 4)
                                                                       .arg(p.get("offset_hz").asDouble(), 0, 'f', 4)));
                }
                const auto samePoint = [&](const std::pair<double, double>& mine, const Value& w, const char* what) {
                    QVERIFY2(std::abs(mine.first - w.items()[0].asDouble()) <= 1e-6,
                             qPrintable(where + QStringLiteral(" %1 Lage").arg(QLatin1String(what))));
                    QVERIFY2(std::abs(mine.second - w.items()[1].asDouble()) <= tolerance,
                             qPrintable(where + QStringLiteral(" %1 Wert").arg(QLatin1String(what))));
                };
                if (!pll.track.empty()) {
                    samePoint(pll.track.back(), p.get("track_last"), "pll track");
                }
                if (!fine.empty()) {
                    samePoint(fine.back(), p.get("fine_last"), "fine_track");
                }
            }
        }
        const dsp::BeaconState last = tracker.state();
        qInfo("%s: %s nach %zu Blöcken, Versatz %.3f Hz, größte Abweichung %.2e", qPrintable(name), last.lock.c_str(),
              states.size(), last.offsetHz, worst);
    }

    // Without a beacon (no antenna, wrong LNB value) the search rests after
    // kBeaconFastSearches failures and then tries only every kBeaconSearchRestS
    // (18 Dec 2026: a new attempt every 2 s cost about 24 % of a core).
    void bake_ohne_signal_ruht() {
        const double rate = 768'000.0;
        const double lo = qo100::planRxLo(rate).loHz;
        dsp::BeaconOptions options;
        options.measureSeconds = 1.0; // like the rig (kBeaconMeasureMaxS)
        dsp::BeaconTracker tracker(rate, lo, options);
        std::mt19937 random(7);
        std::normal_distribution<float> noise(0.0f, 0.01f);
        const std::size_t block = 65'536;
        dsp::CVec piece(block);
        std::int64_t index = 0;
        std::optional<double> restFrom;
        std::optional<double> restUntil;
        std::optional<double> restAgain;
        while (double(index) / rate < 90.0 && !restAgain) {
            for (dsp::cf& v : piece) {
                v = dsp::cf(noise(random), noise(random));
            }
            tracker.collect(piece, index);
            tracker.work();
            index += std::int64_t(block);
            const double t = double(index) / rate;
            const bool resting = tracker.searchResting();
            if (!restFrom && resting) {
                restFrom = t;
            } else if (restFrom && !restUntil && !resting) {
                restUntil = t;
            } else if (restUntil && resting) {
                restAgain = t;
            }
        }
        QVERIFY2(!tracker.state().locked(), "im Rauschen eingerastet");
        QVERIFY2(restFrom.has_value(), "die Suche ruht nie");
        // Five attempts of about 2 s each.
        QVERIFY2(*restFrom > 6.0 && *restFrom < 20.0, qPrintable(QStringLiteral("Ruhe ab %1 s").arg(*restFrom)));
        QVERIFY2(restUntil.has_value(), "die Suche wacht nicht mehr auf");
        QVERIFY2(std::abs(*restUntil - *restFrom - dsp::kBeaconSearchRestS) < 1.0,
                 qPrintable(QStringLiteral("Ruhe %1 s").arg(*restUntil - *restFrom)));
        // After the rest one attempt, then rest again at once (no five fast ones).
        QVERIFY2(restAgain.has_value(), "nach der Ruhe kein neuer Rückzug");
        QVERIFY2(*restAgain - *restUntil < 5.0,
                 qPrintable(QStringLiteral("Versuch %1 s").arg(*restAgain - *restUntil)));
    }

    // The simultaneous correction (finebeacon) on fixed inputs.
    void feinkorrektur_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        const Value& c = manifest().get("cases").get("fine_beacon");
        const auto in = load<std::complex<float>>(c.get("input").asString());
        const auto golden = load<std::complex<float>>(c.get("output").asString());
        dsp::FineBeaconCorrector fine(c.get("audio_rate_hz").asDouble(), c.get("input_rate_hz").asDouble(),
                                      c.get("delay_s").asDouble(), c.get("if_per_offset").asDouble(),
                                      c.get("lag_in").asDouble());
        const auto& steps = c.get("steps").items();
        const std::size_t n = in.size() / steps.size();
        dsp::CVec out;
        for (std::size_t k = 0; k < steps.size(); ++k) {
            const Value& st = steps[k];
            std::vector<std::pair<double, double>> track;
            for (const Value& point : st.get("track").items()) {
                track.emplace_back(point.items()[0].asDouble(), point.items()[1].asDouble());
            }
            const dsp::CVec z(in.begin() + std::ptrdiff_t(k * n), in.begin() + std::ptrdiff_t((k + 1) * n));
            const dsp::CVec y = fine(z, st.get("index").asInt(), st.get("size_in").asInt(),
                                     st.get("applied").asDouble(), track);
            out.insert(out.end(), y.begin(), y.end());
        }
        QCOMPARE(out.size(), golden.size());
        const double error = relErrorDb(out, golden);
        QVERIFY2(error <= c.get("tolerance").get("max").asDouble(), qPrintable(QStringLiteral("%1 dB").arg(error)));
        qInfo("fine_beacon: %.1f dB", error);
    }

    // The gliding of the correction (beaconglide).
    void gleiten_wie_in_python() {
        const Value& c = manifest().get("cases").get("beacon_glide");
        const double tolerance = c.get("tolerance").get("max").asDouble();
        dsp::BeaconGlide glide;
        int values = 0;
        for (const Value& e : c.get("events").items()) {
            const auto& f = e.items();
            if (f[0].asString() == "measured") {
                glide.measured(f[1].asDouble(), f[2].asDouble(), f[3].asDouble());
                continue;
            }
            const std::optional<double> got = glide.step(f[1].asDouble());
            QVERIFY2(got.has_value() == !f[2].isNull(), qPrintable(QStringLiteral("step %1").arg(f[1].asDouble())));
            if (got) {
                ++values;
                QVERIFY2(
                    std::abs(*got - f[2].asDouble()) <= tolerance,
                    qPrintable(
                        QStringLiteral("step %1: %2 statt %3").arg(f[1].asDouble()).arg(*got).arg(f[2].asDouble())));
            }
        }
        qInfo("beacon_glide: %d Werte gleich", values);
    }

    // The beacon text piece by piece - frames read exactly,
    // clock, counter and tracked offset per piece.
    void bakentext_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        if (!goldenThere()) {
            return;
        }
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.items().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "beacon_text") {
                const QString name = QString::fromStdString(cases.keys()[i]);
                QTest::newRow(qPrintable(name)) << name;
            }
        }
    }

    void bakentext_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        const auto x = load<std::complex<double>>(c.get("input").asString());
        const auto chunk = static_cast<std::size_t>(c.get("chunk").asInt());
        const double tolerance = c.get("tolerance").get("max").asDouble();
        dsp::BeaconTextDecoder dec(c.get("rate_hz").asDouble());
        const auto& steps = c.get("steps").items();
        const auto& want = c.get("messages").items();
        std::size_t got = 0;
        double worst = 0.0;
        for (std::size_t k = 0; k < steps.size(); ++k) {
            const dsp::CDVec piece(x.begin() + std::ptrdiff_t(k * chunk),
                                   x.begin() + std::ptrdiff_t(std::min((k + 1) * chunk, x.size())));
            for (const dsp::BeaconMessage& m : dec.feed(piece)) {
                QVERIFY2(got < want.size(), qPrintable(QStringLiteral("Stueck %1: Rahmen zu viel").arg(k)));
                const Value& w = want[got++];
                QCOMPARE(std::size_t(w.get("chunk").asInt()), k);
                QCOMPARE(m.kind, w.get("kind").asString());
                QCOMPARE(m.block, w.get("block").asString());
                QCOMPARE(m.corrected, int(w.get("corrected").asInt()));
                QCOMPARE(m.lines.size(), w.get("lines").items().size());
                for (std::size_t l = 0; l < m.lines.size(); ++l) {
                    QCOMPARE(m.lines[l], w.get("lines").items()[l].asString());
                }
            }
            const Value& st = steps[k];
            const QString where = QStringLiteral("Stueck %1").arg(k);
            QVERIFY2(dec.timingLocked() == st.get("timing").asBool(), qPrintable(where + QStringLiteral(" Takt")));
            QVERIFY2(dec.framesUncoded() == st.get("frames_uncoded").asInt(),
                     qPrintable(where + QStringLiteral(" unkodiert")));
            QVERIFY2(dec.framesFec() == st.get("frames_fec").asInt(), qPrintable(where + QStringLiteral(" FEC")));
            QVERIFY2(dec.failed() == st.get("failed").asInt(), qPrintable(where + QStringLiteral(" gefallen")));
            const double diff = std::abs(dec.offsetHz() - st.get("offset_hz").asDouble());
            worst = std::max(worst, diff);
            QVERIFY2(diff <= tolerance, qPrintable(where + QStringLiteral(" Ablage %1 statt %2")
                                                               .arg(dec.offsetHz(), 0, 'f', 4)
                                                               .arg(st.get("offset_hz").asDouble(), 0, 'f', 4)));
        }
        QCOMPARE(got, want.size());
        qInfo("%s: %zu Rahmen, Ablage zuletzt %.2f Hz, größte Abweichung %.2e", qPrintable(name), got, dec.offsetHz(),
              worst);
    }

    // Reed-Solomon, Viterbi and CRC on their own.
    void bakencodes_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        const Value& c = manifest().get("cases").get("beacon_codes");
        const auto hex = [](const std::string& text) {
            std::vector<std::uint8_t> out;
            for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
                out.push_back(std::uint8_t(std::stoi(text.substr(i, 2), nullptr, 16)));
            }
            return out;
        };
        for (const Value& w : c.get("rs").items()) {
            const auto [data, corrected] = dsp::beacontext::rsDecode(hex(w.get("word").asString()));
            QCOMPARE(corrected, int(w.get("corrected").asInt()));
            QCOMPARE(data.has_value(), !w.get("data").isNull());
            if (data) {
                QVERIFY(*data == hex(w.get("data").asString()));
            }
        }
        const auto soft = load<double>(c.get("viterbi_soft").asString());
        const std::string want = c.get("viterbi_bits").asString();
        const auto bits = dsp::beacontext::viterbiDecode(soft, int(want.size()));
        std::string mine;
        for (auto b : bits) {
            mine.push_back(char('0' + b));
        }
        QCOMPARE(mine, want);
        const std::string digits = "123456789";
        QCOMPARE(int(dsp::beacontext::crc16CcittFalse(std::vector<std::uint8_t>(digits.begin(), digits.end()))),
                 int(c.get("crc_123456789").asInt()));
    }

    // The demodulator of the multimedia beacon - frames exact, MER and
    // frequency within tolerance.
    void mmbake_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        if (!goldenThere()) {
            return;
        }
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.items().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "mm_demod") {
                const QString name = QString::fromStdString(cases.keys()[i]);
                QTest::newRow(qPrintable(name)) << name;
            }
        }
    }

    void mmbake_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        const auto x = load<std::complex<float>>(c.get("input").asString());
        const double tolerance = c.get("tolerance").get("max").asDouble();
        const auto r = dsp::mmbeacon::demodulate(x, c.get("rate_hz").asDouble());
        const auto& want = c.get("frames").items();
        QCOMPARE(r.frames.size(), want.size());
        for (std::size_t i = 0; i < want.size(); ++i) {
            const auto& [where, f] = r.frames[i];
            const Value& w = want[i];
            QCOMPARE(f.symbol, int(w.get("symbol").asInt()));
            QCOMPARE(f.frameType, int(w.get("type").asInt()));
            QCOMPARE(f.position, int(w.get("position").asInt()));
            QCOMPARE(f.counter, int(w.get("counter").asInt()));
            QCOMPARE(f.corrected, int(w.get("corrected").asInt()));
            QCOMPARE(f.erasures, int(w.get("erasures").asInt()));
            QVERIFY(std::abs(where - w.get("where").asDouble()) < 1e-3);
            std::string hex;
            for (auto b : f.payload) {
                static const char* digits = "0123456789abcdef";
                hex.push_back(digits[b >> 4]);
                hex.push_back(digits[b & 15]);
            }
            QCOMPARE(hex, w.get("payload").asString());
        }
        QCOMPARE(r.candidates, int(c.get("candidates").asInt()));
        QCOMPARE(r.merDb.has_value(), !c.get("mer_db").isNull());
        if (r.merDb) {
            QVERIFY2(std::abs(*r.merDb - c.get("mer_db").asDouble()) <= tolerance,
                     qPrintable(QStringLiteral("MER %1 statt %2").arg(*r.merDb).arg(c.get("mer_db").asDouble())));
        }
        QCOMPARE(r.freqHz.has_value(), !c.get("freq_hz").isNull());
        if (r.freqHz) {
            QVERIFY2(
                std::abs(*r.freqHz - c.get("freq_hz").asDouble()) <= tolerance,
                qPrintable(QStringLiteral("Frequenz %1 statt %2").arg(*r.freqHz).arg(c.get("freq_hz").asDouble())));
        }
        qInfo("%s: %zu Rahmen, %d Kandidaten, MER %.2f dB", qPrintable(name), r.frames.size(), r.candidates,
              r.merDb.value_or(0.0));
    }

    // The receiver at the device rate - overlapping blocks,
    // every frame exactly once.
    void mmempfaenger_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        const Value& c = manifest().get("cases").get("mm_receiver");
        const auto x = load<std::complex<float>>(c.get("input").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        std::vector<int> got;
        dsp::mmbeacon::Receiver receiver(
            c.get("rate_hz").asDouble(),
            [&](const dsp::hsframe::Frame& f) { got.push_back(f.counter * 16 + f.frameType); }, true);
        const auto& feeds = c.get("feeds").items();
        for (std::size_t k = 0; k < feeds.size(); ++k) {
            const std::size_t before = got.size();
            const dsp::CVec piece(x.begin() + std::ptrdiff_t(k * block),
                                  x.begin() + std::ptrdiff_t(std::min((k + 1) * block, x.size())));
            receiver.feed(piece, c.get("shift_hz").asDouble());
            const auto& want = feeds[k].items();
            QCOMPARE(got.size() - before, want.size());
            for (std::size_t i = 0; i < want.size(); ++i) {
                QCOMPARE(got[before + i], int(want[i].asInt()));
            }
        }
        QCOMPARE(receiver.status().blocks, c.get("blocks").asInt());
        qInfo("mm_receiver: %zu Rahmen aus %lld Bloecken", got.size(), (long long)receiver.status().blocks);
    }

    // The content - spots, spectra, files, storage of partial
    // files - yields the same state and the same folder as in Python.
    void mminhalt_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.keys().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "mm_content") {
                QTest::newRow(cases.keys()[i].c_str()) << QString::fromStdString(cases.keys()[i]);
            }
        }
    }

    void mminhalt_wie_in_python() {
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const std::filesystem::path folder = std::filesystem::path(tmp.path().toStdWString());
        const Value& start = c.get("start_partials");
        for (std::size_t i = 0; i < start.keys().size(); ++i) {
            std::filesystem::create_directories(folder / ".partial");
            QFile file(QString::fromStdWString((folder / ".partial" / start.keys()[i]).wstring()));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QByteArray::fromStdString(wire::writeJson(start.items()[i])));
        }
        dsp::mmcontent::BeaconContent content(folder, c.get("load_now").asDouble());
        for (const Value& e : c.get("events").items()) {
            if (e.find("flush") != nullptr) {
                content.flush(e.get("t").asDouble());
                continue;
            }
            dsp::hsframe::Frame f{};
            f.frameType = int(e.get("type").asInt());
            f.position = int(e.get("position").asInt());
            f.counter = int(e.get("counter").asInt());
            const QByteArray raw = QByteArray::fromHex(QByteArray::fromStdString(e.get("payload").asString()));
            f.payload.assign(raw.begin(), raw.end());
            content.add(f, e.get("t").asDouble());
        }
        // State: saved paths shortened to the file name, as in the generator.
        Value status = content.status();
        Value* files = status.find("files");
        QVERIFY(files != nullptr);
        for (Value& f : files->items()) {
            Value* saved = f.find("saved");
            for (Value& s : saved->items()) {
                s = Value::string(QFileInfo(QString::fromStdString(s.asString())).fileName().toStdString());
            }
        }
        QVERIFY2(status == c.get("status"), qPrintable(QString::fromStdString(status.debugString() + "\nstatt\n" +
                                                                              c.get("status").debugString())));
        // The folder: finished files as SHA-256, partial ones as JSON.
        std::map<std::string, std::string> got;
        std::map<std::string, Value> partials;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            QFile file(QString::fromStdWString(entry.path().wstring()));
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QByteArray raw = file.readAll();
            const std::string rel = QString::fromStdWString(
                                        std::filesystem::relative(entry.path(), folder).generic_wstring())
                                        .toStdString();
            if (rel.rfind(".partial/", 0) == 0) {
                partials[QString::fromStdWString(entry.path().filename().wstring()).toStdString()] = wire::parseJson(
                    raw.toStdString());
            } else {
                got[rel] = QCryptographicHash::hash(raw, QCryptographicHash::Sha256).toHex().toStdString();
            }
        }
        const Value& want = c.get("files");
        QCOMPARE(got.size(), want.keys().size());
        for (std::size_t i = 0; i < want.keys().size(); ++i) {
            QVERIFY2(got.count(want.keys()[i]) != 0, want.keys()[i].c_str());
            QCOMPARE(got[want.keys()[i]], want.items()[i].asString());
        }
        const Value& wantPartials = c.get("partials");
        QCOMPARE(partials.size(), wantPartials.keys().size());
        for (std::size_t i = 0; i < wantPartials.keys().size(); ++i) {
            const auto it = partials.find(wantPartials.keys()[i]);
            QVERIFY2(it != partials.end(), wantPartials.keys()[i].c_str());
            QVERIFY2(sameJson(it->second, wantPartials.items()[i]),
                     qPrintable(QString::fromStdString(it->second.debugString())));
        }
        qInfo("%s: %zu Dateien, %zu angefangen", qPrintable(name), got.size(), partials.size());
    }

    // The speech chain (high-pass, presence, compressor, clipper,
    // band-pass, safety) in odd-sized blocks.
    void sprachkette_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.keys().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "tx_audio") {
                QTest::newRow(cases.keys()[i].c_str()) << QString::fromStdString(cases.keys()[i]);
            }
        }
    }

    void sprachkette_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        const Value& p = c.get("params");
        dsp::TxAudioSettings settings;
        if (const Value* v = p.find("comp_level")) {
            settings.compLevel = int(v->asInt());
        }
        if (const Value* v = p.find("presence_db")) {
            settings.presenceDb = v->asDouble();
        }
        if (const Value* v = p.find("clip_db")) {
            settings.clipDb = v->asDouble();
        }
        if (const Value* v = p.find("highpass_hz")) {
            settings.highpassHz = v->asDouble();
        }
        if (const Value* v = p.find("bandwidth")) {
            settings.bandwidth = v->asString();
        }
        if (const Value* v = p.find("limit_dbfs")) {
            settings.limitDbfs = v->asDouble();
        }
        if (const Value* v = p.find("passbands")) {
            for (std::size_t i = 0; i < v->keys().size(); ++i) {
                const auto& edges = v->items()[i].items();
                settings.passbands[v->keys()[i]] = {edges[0].asDouble(), edges[1].asDouble()};
            }
        }
        dsp::TxAudioChain chain(c.get("rate_hz").asDouble(), settings);
        const auto x = load<float>(c.get("input").asString());
        const auto want = load<float>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        const auto& lengths = c.get("lengths").items();
        const auto& reduction = c.get("gain_reduction_db").items();
        const double grTol = c.get("tolerance").get("gain_reduction_abs").asDouble();
        std::vector<float> got;
        std::size_t k = 0;
        for (std::size_t start = 0; start < x.size(); start += block, ++k) {
            const dsp::FVec piece(x.begin() + std::ptrdiff_t(start),
                                  x.begin() + std::ptrdiff_t(std::min(start + block, x.size())));
            const dsp::FVec y = chain(piece);
            QCOMPARE(std::int64_t(y.size()), lengths[k].asInt());
            QVERIFY2(std::abs(chain.compressor().gainReductionDb() - reduction[k].asDouble()) <= grTol,
                     qPrintable(QStringLiteral("Block %1: Absenkung %2 statt %3")
                                    .arg(k)
                                    .arg(chain.compressor().gainReductionDb())
                                    .arg(reduction[k].asDouble())));
            got.insert(got.end(), y.begin(), y.end());
        }
        QCOMPARE(got.size(), want.size());
        const double err = relErrorDb(got, want);
        QVERIFY2(err <= c.get("tolerance").get("max").asDouble(), qPrintable(QStringLiteral("%1 dB").arg(err)));
        QCOMPARE(chain.clipper().limited(), c.get("clipper_limited").asInt());
        QCOMPARE(chain.limiter().limited(), c.get("limiter_limited").asInt());
        qInfo("%s: %.1f dB, Absenkung bis %.1f dB", qPrintable(name), err, [&] {
            double m = 0.0;
            for (const Value& r : reduction) {
                m = std::max(m, r.asDouble());
            }
            return m;
        }());
    }

    // The whole TX chain up to the I/Q block - two-tone bypassing the
    // speech chain, speech, CW with key and FM.
    void sendekette_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        const Value& cases = manifest().get("cases");
        for (std::size_t i = 0; i < cases.keys().size(); ++i) {
            if (cases.items()[i].get("kind").asString() == "tx_chain") {
                QTest::newRow(cases.keys()[i].c_str()) << QString::fromStdString(cases.keys()[i]);
            }
        }
    }

    void sendekette_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        if (const Value* over = c.find("config_overrides")) {
            for (std::size_t i = 0; i < over->keys().size(); ++i) {
                dict.set(over->keys()[i], over->items()[i]);
            }
        }
        const core::Config config = core::Config::fromDict(dict);
        dsp::TxChain chain(c.get("device_rate_hz").asDouble(), c.get("lo_hz").asDouble(), c.get("mode").asString(),
                           config, c.get("audio_rate_hz").asDouble());
        for (const Value& call : c.get("calls").items()) {
            QCOMPARE(call.items()[0].asString(), std::string("tune"));
            chain.tune(call.items()[1].asDouble());
        }
        const auto x = load<float>(c.get("input").asString());
        const auto want = load<std::complex<float>>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("audio_block").asInt());
        const Value& until = c.get("key_until_sample");
        const bool bypass = c.get("bypass_speech").asBool();
        std::vector<std::complex<float>> got;
        for (std::size_t start = 0; start < x.size(); start += block) {
            if (!until.isNull()) {
                chain.key(std::int64_t(start) < until.asInt());
            }
            const dsp::FVec piece(x.begin() + std::ptrdiff_t(start),
                                  x.begin() + std::ptrdiff_t(std::min(start + block, x.size())));
            const dsp::CVec y = chain(piece, bypass);
            got.insert(got.end(), y.begin(), y.end());
        }
        QCOMPARE(got.size(), want.size());
        const double err = relErrorDb(got, want);
        QVERIFY2(err <= c.get("tolerance").get("max").asDouble(), qPrintable(QStringLiteral("%1 dB").arg(err)));
        if (const Value* peak = c.find("meter_peak")) {
            const auto [gotPeak, gotAlc] = chain.readMeter();
            QVERIFY2(std::abs(gotPeak - peak->asDouble()) < 1e-6, qPrintable(QString::number(gotPeak)));
            QVERIFY2(std::abs(gotAlc - c.get("meter_alc_db").asDouble()) < 1e-6, qPrintable(QString::number(gotAlc)));
            QCOMPARE(chain.alc() ? chain.alc()->acted() : 0, c.get("alc_acted").asInt());
        }
        qInfo("%s: %zu Werte, %.1f dB, Laufzeit %.2f ms", qPrintable(name), got.size(), err, chain.latencyS() * 1e3);
    }

    // Fir::real spares half the FFT work and must give the same values as the
    // complex path, over blocks of changing length and with a shared history.
    void realFirMatchesComplex() {
        const dsp::DVec taps = dsp::bandpass(300.0, 2'700.0, 48'000.0, 801, "kaiser", 8.0);
        dsp::Fir a(taps);
        dsp::Fir b(taps);
        std::mt19937 rng(5);
        std::uniform_real_distribution<float> noise(-0.5f, 0.5f);
        for (const std::size_t size : {1'056U, 1U, 480U, 9'000U, 1'056U}) {
            dsp::FVec x(size);
            dsp::CVec z(size);
            for (std::size_t i = 0; i < size; ++i) {
                x[i] = noise(rng);
                z[i] = dsp::cf(x[i], 0.0f);
            }
            const dsp::FVec got = a.real(x);
            const dsp::CVec want = b(z);
            QCOMPARE(got.size(), want.size());
            for (std::size_t i = 0; i < size; ++i) {
                QVERIFY(std::abs(got[i] - want[i].real()) < 1e-6f);
            }
        }
        dsp::Fir complexTaps(dsp::bandpassComplex(300.0, 2'700.0, 48'000.0, 101, "kaiser", 8.0));
        QVERIFY_THROWS_EXCEPTION(std::logic_error, complexTaps.real(dsp::FVec(10, 0.1f)));
    }

    // VOX with and without anti-VOX - delayed audio, keying,
    // level and hold time per block.
    void vox_wie_in_python_data() {
        QTest::addColumn<QString>("name");
        QTest::newRow("vox_plain") << QStringLiteral("vox_plain");
        QTest::newRow("vox_anti") << QStringLiteral("vox_anti");
    }

    void vox_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        QFETCH(QString, name);
        const Value& c = manifest().get("cases").get(name.toStdString());
        const Value& p = c.get("params");
        const double threshold = p.find("threshold_dbfs") ? p.get("threshold_dbfs").asDouble() : -35.0;
        const double hang = p.find("hang_s") ? p.get("hang_s").asDouble() : 0.6;
        dsp::Vox vox(c.get("rate_hz").asDouble(), threshold, hang);
        const auto mic = load<float>(c.get("input").asString());
        const bool withMonitor = !c.get("monitor").isNull();
        const auto monitor = withMonitor ? load<float>(c.get("monitor").asString()) : std::vector<float>{};
        const auto want = load<float>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        const double tol = c.get("tolerance").get("max").asDouble();
        std::vector<float> got;
        std::size_t k = 0;
        for (std::size_t start = 0; start < mic.size(); start += block, ++k) {
            const std::size_t end = std::min(start + block, mic.size());
            const dsp::FVec piece(mic.begin() + std::ptrdiff_t(start), mic.begin() + std::ptrdiff_t(end));
            dsp::FVec mon;
            if (withMonitor) {
                mon.assign(monitor.begin() + std::ptrdiff_t(start), monitor.begin() + std::ptrdiff_t(end));
            }
            const auto [y, keyed] = vox.process(piece, withMonitor ? &mon : nullptr);
            got.insert(got.end(), y.begin(), y.end());
            const dsp::VoxState st = vox.state();
            QCOMPARE(keyed, c.get("keyed").items()[k].asBool());
            QVERIFY2(std::abs(st.levelDbfs - c.get("level_dbfs").items()[k].asDouble()) <= tol,
                     qPrintable(QStringLiteral("Block %1: Pegel %2").arg(k).arg(st.levelDbfs)));
            QVERIFY(std::abs(st.monitorDbfs - c.get("monitor_dbfs").items()[k].asDouble()) <= tol);
            QVERIFY(std::abs(st.hangLeftS - c.get("hang_left_s").items()[k].asDouble()) <= tol);
        }
        QCOMPARE(got, want);
        QCOMPARE(vox.keyings(), c.get("keyings").asInt());
        qInfo("%s: %lld mal getastet, %zu Bloecke", qPrintable(name), vox.keyings(), k);
    }

    // In headset operation the VOX keyed on the other station.
    // The other station's syllables (-15 dBFS at the speaker) arrive 120 ms later
    // and 25 dB quieter in the microphone. Without hold the comparison curve decays
    // in 3 ms, the echo meets an open lock; with hold (0.5 s, 20 dB/s) it does not.
    // Own speech above the reception still keys.
    void vox_anti_ueberbrueckt_die_laufzeit() {
        const double rate = 16'000.0;
        const std::size_t n = std::size_t(rate * 3.0);
        const std::size_t delay = std::size_t(rate * 0.12);
        dsp::FVec speaker(n, 0.0f);
        for (std::size_t i = 0; i < n; ++i) {
            const double t = double(i) / rate;
            const bool syllable = std::fmod(t, 0.35) < 0.2;
            speaker[i] = syllable ? float(0.25 * std::sin(2.0 * std::numbers::pi * 400.0 * t)) : 0.0f;
        }
        dsp::FVec echo(n, 0.0f);
        const float leak = float(std::pow(10.0, -25.0 / 20.0));
        for (std::size_t i = delay; i < n; ++i) {
            echo[i] = speaker[i - delay] * leak;
        }
        const auto keyings = [&](bool hold, const dsp::FVec& mic) {
            dsp::Vox vox(rate, -45.0, 0.6, 0.3, 20.0);
            if (hold) {
                vox.setMonitorHold(0.5, 20.0);
            }
            for (std::size_t i = 0; i < n; i += 320) {
                const dsp::FVec m(mic.begin() + std::ptrdiff_t(i), mic.begin() + std::ptrdiff_t(i + 320));
                const dsp::FVec s(speaker.begin() + std::ptrdiff_t(i), speaker.begin() + std::ptrdiff_t(i + 320));
                (void)vox.process(m, &s);
            }
            return vox.keyings();
        };
        const long long without = keyings(false, echo);
        const long long with = keyings(true, echo);
        qInfo("Echo der Gegenstation: ohne Halten %lld mal getastet, mit Halten %lld mal", without, with);
        QVERIFY2(without > 0, "der Fall sollte ohne Halten tasten - sonst prueft der Test nichts");
        QCOMPARE(with, 0LL);
        // Own speech (-12 dBFS) above the echo: keys despite ongoing reception.
        dsp::FVec voice = echo;
        for (std::size_t i = std::size_t(rate * 1.0); i < std::size_t(rate * 1.6); ++i) {
            voice[i] += float(0.25 * std::sin(2.0 * std::numbers::pi * 300.0 * double(i) / rate));
        }
        QVERIFY(keyings(true, voice) >= 1);
    }

    // Roger peep and the three tuning aids.
    // Switchable FM deviation: a full 1 kHz tone reaches exactly the
    // set deviation, and the receiver with the same deviation outputs the same
    // level both times. The transmitter rejects deviations other than 2.5 and 5 kHz.
    void fmHubUmschaltbar() {
        constexpr double rate = 48'000.0;
        dsp::FVec tone(48'000);
        for (std::size_t i = 0; i < tone.size(); ++i) {
            tone[i] = static_cast<float>(std::sin(2.0 * std::numbers::pi * 1000.0 * double(i) / rate));
        }
        double levels[2] = {0.0, 0.0};
        int n = 0;
        for (const double hub : {dsp::kFmDeviationHz, dsp::kFmDeviationNarrowHz}) {
            dsp::FmModulator mod(rate);
            mod.setDeviation(hub);
            QCOMPARE(mod.deviation(), hub);
            const dsp::CVec air = mod(tone);
            double peak = 0.0;
            for (std::size_t i = 24'000; i < air.size(); ++i) { // after settling
                const std::complex<double> a(air[i].real(), air[i].imag());
                const std::complex<double> b(air[i - 1].real(), air[i - 1].imag());
                peak = std::max(peak, std::abs(std::arg(a * std::conj(b))) * rate / (2.0 * std::numbers::pi));
            }
            qInfo("Hub %.0f Hz: Spitze %.0f Hz", hub, peak);
            QVERIFY2(std::abs(peak - hub) <= 0.05 * hub, qPrintable(QString::number(peak)));
            dsp::FmDemodulator demod(rate);
            demod.setDeviation(hub);
            const dsp::FVec audio = demod(air);
            double sum = 0.0;
            for (std::size_t i = 24'000; i < audio.size(); ++i) {
                sum += double(audio[i]) * double(audio[i]);
            }
            levels[n++] = std::sqrt(sum / double(audio.size() - 24'000));
        }
        QVERIFY2(std::abs(20.0 * std::log10(levels[1] / levels[0])) <= 0.5,
                 qPrintable(QStringLiteral("%1 / %2").arg(levels[0]).arg(levels[1])));
        dsp::FmModulator mod(rate);
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, mod.setDeviation(3000.0));
    }

    // CW ID (19 Dec 2026): the own callsign in Morse at 650 Hz; dot 1.2/wpm s, dash
    // three dots, one dot between elements, three between characters, seven
    // between words; characters without a Morse sign left out.
    void cwId() {
        QCOMPARE(dsp::morseOf("A#B"), (std::vector<std::string>{".-", "-..."}));
        QCOMPARE(dsp::morseOf(" OE/DL1EGL "),
                 (std::vector<std::string>{"---", ".", "-..-.", "-..", ".-..", ".----", ".", "--.", ".-.."}));
        QCOMPARE(dsp::morseOf("A  B"), (std::vector<std::string>{".-", " ", "-..."}));
        QVERIFY(dsp::morseOf("#").empty());
        constexpr double rate = 48'000.0;
        // DL1EGL: 7 + 9 + 17 + 1 + 9 + 9 dots and 5 x 3 between = 67 dots.
        dsp::RogerTone tone(rate, "cw_id", 0.0, "DL1EGL", 20);
        const double dot = 1.2 / 20.0 * rate;
        QCOMPARE(double(std::llround(tone.durationS() * rate)), std::round(67.0 * dot));
        std::vector<float> wave;
        while (!tone.done()) {
            const auto y = tone(1000);
            wave.insert(wave.end(), y.begin(), y.end());
        }
        // D = dash: keyed 0 .. 3 dots, then a dot gap.
        const auto peak = [&](double from, double to) {
            float most = 0.0f;
            for (auto i = std::size_t(from); i < std::size_t(to) && i < wave.size(); ++i) {
                most = std::max(most, std::abs(wave[i]));
            }
            return most;
        };
        QVERIFY(peak(0.2 * dot, 2.8 * dot) > 0.99f);
        QCOMPARE(peak(3.0 * dot + 1, 4.0 * dot - 1), 0.0f);
        // Pitch 650 Hz: zero crossings in the first dash.
        int crossings = 0;
        for (auto i = std::size_t(0.2 * dot) + 1; i < std::size_t(2.8 * dot); ++i) {
            crossings += (wave[i - 1] < 0.0f) != (wave[i] < 0.0f) ? 1 : 0;
        }
        const double hz = crossings / 2.0 / (2.6 * dot / rate);
        QVERIFY2(std::abs(hz - dsp::kCwIdHz) < 10.0, qPrintable(QString::number(hz)));
        // Faster: shorter; level as for Quindar; nothing without a sign.
        QVERIFY(dsp::RogerTone(rate, "cw_id", 0.0, "DL1EGL", 40).durationS() < tone.durationS() / 1.9);
        dsp::RogerTone quiet(rate, "cw_id", -20.0, "T", 20);
        const auto q = quiet(std::size_t(2.0 * dot));
        QVERIFY(std::abs(*std::max_element(q.begin(), q.end()) - 0.1f) < 0.005f);
        QVERIFY(dsp::RogerTone(rate, "cw_id", 0.0, "#", 20).done());
        QVERIFY(dsp::RogerTone(rate, "cw_id", 0.0, "", 20).done());
    }

    void tonquellen_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        const Value& r = manifest().get("cases").get("roger_quindar");
        dsp::RogerTone tone(r.get("rate_hz").asDouble(), "quindar", r.get("level_db").asDouble());
        std::vector<float> got;
        while (!tone.done()) {
            const auto y = tone(std::size_t(r.get("chunk").asInt()));
            got.insert(got.end(), y.begin(), y.end());
        }
        const auto tail = tone(100);
        got.insert(got.end(), tail.begin(), tail.end());
        const auto want = load<float>(r.get("output").asString());
        QCOMPARE(got.size(), want.size());
        QVERIFY2(relErrorDb(got, want) <= -90.0, qPrintable(QString::number(relErrorDb(got, want))));
        for (const std::string signal : {"sine1000", "twotone", "pulse"}) {
            const Value& c = manifest().get("cases").get("tune_" + signal);
            dsp::TuneTone tt(c.get("rate_hz").asDouble(), signal);
            std::vector<float> wave;
            for (std::int64_t i = 0; i < c.get("chunks").asInt(); ++i) {
                const auto y = tt(std::size_t(c.get("chunk").asInt()));
                wave.insert(wave.end(), y.begin(), y.end());
            }
            const auto ref = load<float>(c.get("output").asString());
            QCOMPARE(wave.size(), ref.size());
            const double err = relErrorDb(wave, ref);
            QVERIFY2(err <= -90.0,
                     qPrintable(QStringLiteral("%1: %2 dB").arg(QString::fromStdString(signal)).arg(err)));
            qInfo("tune_%s: %.1f dB", signal.c_str(), err);
        }
    }

    // RADE V1 and V2 with the same library as Python - the
    // transmitter bit-identical, the receiver with decimation, codec and reserve.
    void rade_wie_in_python_data() {
        QTest::addColumn<int>("version");
        QTest::newRow("V1") << 1;
        QTest::newRow("V2") << 2;
    }

    void rade_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(int, version);
        const std::string v = std::to_string(version);
        const Value& t = manifest().get("cases").get("rade_tx_v" + v);
        if (t.isNull()) {
            QSKIP("keine RADE-Faelle in golden.json");
        }
        const auto speech = load<std::int16_t>(t.get("input").asString());
        const auto wantModem = load<float>(t.get("output").asString());
        dsp::rade::RadeTx tx(version);
        std::vector<float> modem;
        const auto& lengths = t.get("lengths").items();
        std::size_t k = 0;
        for (std::size_t start = 0; start < speech.size(); start += 320, ++k) {
            const std::vector<std::int16_t> piece(speech.begin() + std::ptrdiff_t(start),
                                                  speech.begin() +
                                                      std::ptrdiff_t(std::min(start + 320, speech.size())));
            const dsp::FVec m = tx.speech(piece);
            QCOMPARE(std::int64_t(m.size()), lengths[k].asInt());
            modem.insert(modem.end(), m.begin(), m.end());
        }
        const dsp::FVec tail = tx.finish();
        QCOMPARE(std::int64_t(tail.size()), t.get("tail_samples").asInt());
        modem.insert(modem.end(), tail.begin(), tail.end());
        QCOMPARE(modem.size(), wantModem.size());
        const double txErr = relErrorDb(modem, wantModem);
        // The golden data come from the x86 library. On ARM the network in
        // rade_speech computes differently: the same library, called directly via
        // ctypes, lands on the Pi at -42 and -43 dB (measured) -
        // exactly where the C++ core lands. So the difference lies in the library.
        // On the Mac (Apple M2) the same library via ctypes lands at -29.0 and
        // -32.9 dB (measured) - again exactly where the C++ core lands. With
        // rade_c v2.0.0 the Pi lands at -29.7 and -33.8 dB (measured), like the Mac.
#if defined(__aarch64__) || defined(__arm__) || defined(_M_ARM64)
        const double txTol = -28.0;
#else
        // rade_c v2.0.0 sums and vectorises differently than the version the
        // golden data were made with: -80 and -81 dB (measured), rounding, not a
        // different waveform (that would be near 0 dB).
        const double txTol = -75.0;
#endif
        QVERIFY2(txErr <= txTol, qPrintable(QStringLiteral("Sender %1 dB").arg(txErr)));

        const Value& r = manifest().get("cases").get("rade_rx_v" + v);
        const auto in = load<float>(r.get("input").asString());
        const auto want = load<float>(r.get("output").asString());
        dsp::rade::RadeReceiver receiver(48'000, version);
        std::vector<float> got;
        int syncGot = 0;
        int syncWant = 0;
        const auto block = static_cast<std::size_t>(r.get("block").asInt());
        k = 0;
        for (std::size_t start = 0; start < in.size(); start += block, ++k) {
            const dsp::FVec piece(in.begin() + std::ptrdiff_t(start),
                                  in.begin() + std::ptrdiff_t(std::min(start + block, in.size())));
            const dsp::FVec y = receiver(piece);
            QCOMPARE(y.size(), piece.size());
            got.insert(got.end(), y.begin(), y.end());
            syncGot += receiver.status().sync ? 1 : 0;
            syncWant += r.get("sync").items()[k].asBool() ? 1 : 0;
        }
        QCOMPARE(got.size(), want.size());
        // For inspection (STYXMTR_DUMP_DIR): transmitter and receiver as float32.
        const QByteArray dumpDir = qgetenv("STYXMTR_DUMP_DIR");
        if (!dumpDir.isEmpty()) {
            for (const auto& [file, data] : {std::pair{QStringLiteral("rade_tx_v%1.f32").arg(version), &modem},
                                             std::pair{QStringLiteral("rade_rx_v%1.f32").arg(version), &got}}) {
                QFile dump(QString::fromLocal8Bit(dumpDir) + QLatin1Char('/') + file);
                if (dump.open(QIODevice::WriteOnly)) {
                    dump.write(reinterpret_cast<const char*>(data->data()), qint64(data->size() * sizeof(float)));
                }
            }
        }
        const double rxErr = relErrorDb(got, want);
        QVERIFY2(std::abs(syncGot - syncWant) <= 2,
                 qPrintable(QStringLiteral("eingerastet %1 statt %2").arg(syncGot).arg(syncWant)));
        // The vocoder is a neural network: the smallest difference in the features
        // shifts the phase of the speech. So against the golden data what counts
        // is locking (above) and the loudness of the speech. On ARM the vocoder
        // lands at -6 and -10 dB against the x86 data, and since rade_c v2.0.0
        // x86 too at -7 and -14 dB (measured; the receive fixes and faster sums
        // of that release), while the old library matched to the bit.
        const auto rms = [](const std::vector<float>& v) {
            double sum = 0.0;
            for (float x : v) {
                sum += double(x) * double(x);
            }
            return std::sqrt(sum / double(std::max<std::size_t>(1, v.size())));
        };
        const double loudnessDb = 20.0 * std::log10(rms(got) / rms(want));
        QVERIFY2(std::abs(loudnessDb) < 3.0, qPrintable(QStringLiteral("Lautheit %1 dB").arg(loudnessDb)));
        qInfo("RADE V%d: Sender %.1f dB, Empfaenger %.1f dB, Lautheit %.2f dB, eingerastet %d/%d Bloecke (Python %d), "
              "Bibliothek %s",
              version, txErr, rxErr, loudnessDb, syncGot, int(k), syncWant, dsp::rade::libraryPath().c_str());
    }

    // RADE V2 against a mistuned signal: within about +/-31 Hz it locks and
    // corrects, beyond that up to about +/-94 Hz it must not lock (the old
    // library locked at +/-35 Hz onto garbage) and must say which way to tune:
    // +1 if the signal sits too high in audio frequency.
    void radeV2Fangbereich_data() {
        QTest::addColumn<double>("offsetHz");
        QTest::addColumn<bool>("locks");
        QTest::newRow("0 Hz") << 0.0 << true;
        QTest::newRow("+20 Hz") << 20.0 << true;
        QTest::newRow("-20 Hz") << -20.0 << true;
        QTest::newRow("+50 Hz") << 50.0 << false;
        QTest::newRow("-50 Hz") << -50.0 << false;
        QTest::newRow("+80 Hz") << 80.0 << false;
        QTest::newRow("-80 Hz") << -80.0 << false;
    }

    void radeV2Fangbereich() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(double, offsetHz);
        QFETCH(bool, locks);
        const Value& t = manifest().get("cases").get("rade_tx_v2");
        if (t.isNull()) {
            QSKIP("keine RADE-Faelle in golden.json");
        }
        const auto speech = load<std::int16_t>(t.get("input").asString());
        const dsp::FVec shifted = radeShifted(radeV2Modem(speech), offsetHz);

        dsp::rade::RadeRx rx(2);
        int syncBlocks = 0;
        int up = 0;
        int down = 0;
        double lockedOffset = 0.0;
        const std::size_t block = 320; // 40 ms at 8 kHz
        for (std::size_t start = 0; start < shifted.size(); start += block) {
            const dsp::FVec piece(shifted.begin() + std::ptrdiff_t(start),
                                  shifted.begin() + std::ptrdiff_t(std::min(start + block, shifted.size())));
            rx.process(piece);
            const dsp::rade::Status s = rx.status();
            if (s.sync) {
                ++syncBlocks;
                lockedOffset = s.freqOffsetHz;
            }
            up += s.mistune > 0 ? 1 : 0;
            down += s.mistune < 0 ? 1 : 0;
        }
        const int blocks = int((shifted.size() + block - 1) / block);
        qInfo("RADE V2 %+.0f Hz: eingerastet %d/%d Bloecke (Ablage %.1f Hz), hoeher %d, tiefer %d", offsetHz,
              syncBlocks, blocks, lockedOffset, up, down);
        if (locks) {
            QVERIFY2(syncBlocks > blocks / 2, "rastet nicht ein");
            QVERIFY2(std::abs(lockedOffset - offsetHz) < 3.0, "falsche Ablage");
            QCOMPARE(up + down, 0);
        } else {
            QCOMPARE(syncBlocks, 0); // no false lock
            QVERIFY2(offsetHz > 0.0 ? up > 0 && down == 0 : down > 0 && up == 0, "falsche Richtung");
        }
    }

    // The guide lines of the fine tuning view (catch_range.h) promise no more than the
    // decoder holds: at the edge of the reach it locks, clearly outside it does not.
    void radeHilfslinien_data() {
        QTest::addColumn<int>("version");
        QTest::addColumn<bool>("aid");
        QTest::addColumn<double>("reachHz");
        QTest::newRow("V1") << 1 << false << dsp::kCatchRade1.reachHz;
        QTest::newRow("V2") << 2 << false << dsp::kCatchRade2.reachHz;
        QTest::newRow("V2 mit Fanghilfe") << 2 << true << dsp::kCatchRade2AidHz;
    }

    void radeHilfslinien() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(int, version);
        QFETCH(bool, aid);
        QFETCH(double, reachHz);
        const Value& t = manifest().get("cases").get("rade_tx_v2");
        if (t.isNull()) {
            QSKIP("keine RADE-Faelle in golden.json");
        }
        const dsp::FVec modem = radeV2Modem(load<std::int16_t>(t.get("input").asString()), false, version);
        for (const double offsetHz : {-reachHz - 20.0, -reachHz, reachHz, reachHz + 20.0}) {
            const dsp::FVec shifted = radeShifted(modem, offsetHz);
            dsp::rade::RadeRx rx(version);
            rx.setCatch(aid);
            int right = 0;
            constexpr std::size_t kBlock = 320;
            for (std::size_t start = 0; start + kBlock <= shifted.size(); start += kBlock) {
                rx.process(dsp::FVec(shifted.begin() + std::ptrdiff_t(start),
                                     shifted.begin() + std::ptrdiff_t(start + kBlock)));
                const dsp::rade::Status s = rx.status();
                right += s.sync && std::abs(s.freqOffsetHz - offsetHz) < 5.0 ? 1 : 0;
            }
            const int blocks = int(shifted.size() / kBlock);
            const QByteArray where = QByteArray::number(offsetHz) + " Hz: " + QByteArray::number(right) + "/" +
                                     QByteArray::number(blocks);
            if (std::abs(offsetHz) > reachHz) {
                QVERIFY2(right == 0, where);
            } else {
                QVERIFY2(right > blocks / 3, where);
            }
        }
    }

    // The catching aid alone: when it jumps, when it goes back and when it waits.
    void radeFanghilfeAblauf() {
        dsp::rade::CatchAid aid;
        const auto run = [&aid](double seconds, bool sync, int mistune) {
            double shift = aid.shiftHz();
            for (int i = 0; i < int(std::lround(seconds / 0.02)); ++i) {
                shift = aid.step(0.02, sync, mistune);
            }
            return shift;
        };
        QCOMPARE(run(5.0, false, 0), 0.0);  // noise: nothing
        QCOMPARE(run(0.2, false, 1), 0.0);  // a short hint is not enough
        QCOMPARE(run(0.2, false, -1), 0.0); // neither is one that changes sides
        QCOMPARE(run(0.4, false, 1), -60.0);
        QCOMPARE(run(2.5, false, 1), -60.0); // time to lock
        QCOMPARE(run(1.0, false, 1), 0.0);   // nothing locked: back
        QCOMPARE(run(20.0, false, 1), 0.0);  // and no second jump on the same signal
        aid.retuned(10.0);
        QCOMPARE(run(0.5, false, 1), -60.0); // after tuning there is one again
        QCOMPARE(run(30.0, true, 0), -60.0); // locked: it stays
        QCOMPARE(run(1.5, false, 0), -60.0); // through a short fade as well
        QCOMPARE(run(1.0, true, 0), -60.0);
        QCOMPARE(aid.step(0.02, true, 0, true), 0.0); // the over has ended
        QCOMPARE(run(0.5, false, 1), -60.0);
        QCOMPARE(run(1.0, true, 0), -60.0);
        QCOMPARE(run(2.5, false, 0), 0.0); // gone without an end-of-over frame
        QCOMPARE(run(0.5, false, -1), 60.0);
        QCOMPARE(run(1.0, true, 0), 60.0);
        QCOMPARE(run(0.5, false, 1), 0.0); // the next station is on frequency
        QCOMPARE(run(2.0, false, 1), 0.0); // the old hint does not count
        QCOMPARE(run(1.0, true, 0), 0.0);
        run(0.5, false, 0);
        QCOMPARE(run(0.5, false, 1), -60.0);
        QCOMPARE(run(1.0, true, 0), -60.0);
        aid.retuned(10.0); // fine tuning on the same station
        QCOMPARE(run(1.0, true, 0), -60.0);
        aid.retuned(-2'000.0); // to another one
        QCOMPARE(run(0.02, true, 0), 0.0);
        run(0.5, false, 1);
        aid.reset();
        QCOMPARE(aid.shiftHz(), 0.0);
    }

    // The catching aid with the real decoder: one jump of 60 Hz brings a
    // signal up to 90 Hz off into range, the offset shown is the real one.
    void radeV2Fanghilfe_data() {
        QTest::addColumn<double>("offsetHz");
        QTest::addColumn<double>("nextHz"); // a second station right after it
        QTest::addColumn<double>("catchHz");
        QTest::addColumn<bool>("locks");
        QTest::newRow("0 Hz") << 0.0 << 0.0 << 0.0 << true;
        QTest::newRow("+28 Hz") << 28.0 << 28.0 << 0.0 << true;
        QTest::newRow("+33 Hz") << 33.0 << 33.0 << 60.0 << true;
        QTest::newRow("-33 Hz") << -33.0 << -33.0 << -60.0 << true;
        QTest::newRow("+50 Hz") << 50.0 << 50.0 << 60.0 << true;
        QTest::newRow("-50 Hz") << -50.0 << -50.0 << -60.0 << true;
        QTest::newRow("+88 Hz") << 88.0 << 88.0 << 60.0 << true;
        QTest::newRow("-88 Hz") << -88.0 << -88.0 << -60.0 << true;
        QTest::newRow("+92,5 Hz, zurueck") << 92.5 << 92.5 << 0.0 << false;
        QTest::newRow("+50, dann 0 Hz") << 50.0 << 0.0 << 0.0 << true;
        QTest::newRow("+50, dann -50 Hz") << 50.0 << -50.0 << -60.0 << true;
        QTest::newRow("-85, dann +85 Hz") << -85.0 << 85.0 << 60.0 << true;
        QTest::newRow("0, dann -70 Hz") << 0.0 << -70.0 << -60.0 << true;
    }

    void radeV2Fanghilfe() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(double, offsetHz);
        QFETCH(double, nextHz);
        QFETCH(double, catchHz);
        QFETCH(bool, locks);
        const Value& t = manifest().get("cases").get("rade_tx_v2");
        if (t.isNull()) {
            QSKIP("keine RADE-Faelle in golden.json");
        }
        const auto speech = load<std::int16_t>(t.get("input").asString());
        const dsp::FVec modem = radeV2Modem(speech);
        // A change of station comes with an end-of-over frame, one signal has none.
        const dsp::FVec over = radeV2Modem(speech, nextHz != offsetHz);
        dsp::rade::RadeRx rx(2);
        rx.setCatch(true);
        dsp::rade::Status s;
        int jumps = 0;
        for (const bool first : {true, false}) {
            const dsp::FVec tone = first ? radeShifted(over, offsetHz) : radeShifted(modem, nextHz);
            for (std::size_t start = 0; start < tone.size(); start += 160) {
                const double before = s.catchHz;
                rx.process(dsp::FVec(tone.begin() + std::ptrdiff_t(start),
                                     tone.begin() + std::ptrdiff_t(std::min(start + 160, tone.size()))));
                s = rx.status();
                jumps += s.catchHz != before && s.catchHz != 0.0 ? 1 : 0;
            }
        }
        qInfo("Fanghilfe %+.1f, dann %+.1f Hz: Sync %d, Ablage %.1f Hz, Sprung %+.0f Hz, %d Spruenge", offsetHz, nextHz,
              int(s.sync), s.freqOffsetHz, s.catchHz, jumps);
        QCOMPARE(s.sync, locks);
        QCOMPARE(s.catchHz, catchHz);
        if (locks) {
            QVERIFY2(std::abs(s.freqOffsetHz - nextHz) < 3.0, "falsche Ablage");
        } else {
            QCOMPARE(jumps, 1); // one attempt per signal
        }
        // Switched off, the reception is back on its place at once.
        rx.setCatch(false);
        QCOMPARE(rx.status().catchHz, 0.0);
    }

    // RADE V2 sends the callsign along as FreeDV 3.0 does (rade_text, one bit
    // per frame): through the library and back, short and compound (two blocks).
    void radeV2Rufzeichen_data() {
        QTest::addColumn<QString>("callsign");
        QTest::addColumn<int>("rounds");
        QTest::newRow("DL1EGL") << QStringLiteral("DL1EGL") << 2;
        QTest::newRow("VE3/KG6AOV/MM") << QStringLiteral("VE3/KG6AOV/MM") << 8;
    }

    void radeV2Rufzeichen() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        if (!dsp::rade::available()) {
            QSKIP(qPrintable(QString::fromStdString(dsp::rade::unavailableReason())));
        }
        QFETCH(QString, callsign);
        QFETCH(int, rounds);
        const auto speech = load<std::int16_t>(manifest().get("cases").get("rade_tx_v2").get("input").asString());
        dsp::rade::RadeTx tx(2);
        tx.setCallsign(callsign.toStdString());
        dsp::rade::RadeRx rx(2);
        std::string heard;
        double heardAtS = 0.0;
        std::size_t sent = 0;
        for (int round = 0; round < rounds; ++round) {
            for (std::size_t start = 0; start < speech.size(); start += 320) {
                const std::vector<std::int16_t> piece(speech.begin() + std::ptrdiff_t(start),
                                                      speech.begin() +
                                                          std::ptrdiff_t(std::min(start + 320, speech.size())));
                const dsp::FVec modem = tx.speech(piece);
                rx.process(modem);
                sent += modem.size();
                const std::string now = rx.status().callsign;
                if (heard.empty() && !now.empty()) {
                    heardAtS = double(sent) / dsp::rade::kModemRateHz;
                }
                heard = now;
            }
        }
        qInfo("RADE V2 Rufzeichen %s: empfangen \"%s\" nach %.1f s von %.1f s", qPrintable(callsign), heard.c_str(),
              heardAtS, double(sent) / dsp::rade::kModemRateHz);
        QCOMPARE(QString::fromStdString(heard), callsign);
        rx.reset();
        QVERIFY(rx.status().callsign.empty());
        // V1 has no data symbol: setting a callsign changes nothing.
        dsp::rade::RadeTx v1(1);
        v1.setCallsign(callsign.toStdString());
    }

    // RS(255,223) with errors and erasures, CRC.
    void mmcodes_wie_in_python() {
        if (!goldenThere()) {
            QSKIP("goldene Daten fehlen");
        }
        const Value& c = manifest().get("cases").get("mm_rs");
        const auto hex = [](const std::string& text) {
            dsp::hsframe::Bytes out;
            for (std::size_t i = 0; i + 1 < text.size(); i += 2) {
                out.push_back(std::uint8_t(std::stoi(text.substr(i, 2), nullptr, 16)));
            }
            return out;
        };
        for (const Value& w : c.get("words").items()) {
            std::vector<int> erased;
            for (const Value& e : w.get("erasures").items()) {
                erased.push_back(int(e.asInt()));
            }
            const auto [fixed, count] = dsp::hsframe::rsDecode(hex(w.get("word").asString()), erased);
            QCOMPARE(count, int(w.get("corrected").asInt()));
            QCOMPARE(fixed.has_value(), !w.get("fixed").isNull());
            if (fixed) {
                QVERIFY(*fixed == hex(w.get("fixed").asString()));
            }
        }
        const std::string digits = "123456789";
        QCOMPARE(int(dsp::hsframe::crc16(dsp::hsframe::Bytes(digits.begin(), digits.end()))),
                 int(c.get("crc_123456789").asInt()));
    }

    void notch_wie_in_python() {
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/detail_vectors.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Value all = wire::parseJson(file.readAll().toStdString());
        const Value& data = all.get("notch");
        const double rate = all.get("rate_hz").asDouble();
        const auto block = static_cast<std::size_t>(all.get("block").asInt());
        // The same signal as tools/make_dsp_vectors.py (notch_signal).
        const auto n = static_cast<std::size_t>(data.get("seconds").asDouble() * rate);
        std::vector<double> noise(2 * n);
        unsigned long long x = 12345;
        for (double& v : noise) {
            x = (1103515245ULL * x + 12345ULL) % (1ULL << 31);
            v = double(x) / double(1ULL << 31) - 0.5;
        }
        dsp::CVec z(n);
        for (std::size_t k = 0; k < n; ++k) {
            std::complex<double> v = 0.3 *
                                     std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * 1000.0 * double(k) / rate));
            if (k >= n / 4) {
                v += 0.2 * std::exp(std::complex<double>(0.0, 2.0 * dsp::kPi * 1700.0 * double(k) / rate));
            }
            v += 0.05 * std::complex<double>(noise[2 * k], noise[2 * k + 1]);
            z[k] = dsp::cf(static_cast<float>(v.real()), static_cast<float>(v.imag()));
        }
        dsp::AutoNotch notch(rate);
        notch.setBand(data.get("band").items()[0].asDouble(), data.get("band").items()[1].asDouble());
        notch.setEnabled(true);
        dsp::CVec out;
        for (std::size_t start = 0; start < n; start += block) {
            const dsp::CVec y = notch(dsp::CVec(z.begin() + static_cast<std::ptrdiff_t>(start),
                                                z.begin() + static_cast<std::ptrdiff_t>(std::min(start + block, n))));
            out.insert(out.end(), y.begin(), y.end());
        }
        std::vector<double> expected;
        for (const Value& v : data.get("notches_hz").items()) {
            expected.push_back(v.asDouble());
        }
        QCOMPARE(notch.notchesHz(), expected);
        const std::string raw =
            QByteArray::fromHex(QByteArray::fromStdString(data.get("output").asString())).toStdString();
        std::vector<std::complex<float>> golden(raw.size() / sizeof(dsp::cf));
        std::memcpy(golden.data(), raw.data(), raw.size());
        const auto step = static_cast<std::size_t>(data.get("step").asInt());
        std::vector<std::complex<float>> picked;
        for (std::size_t i = 0; i < out.size(); i += step) {
            picked.push_back(out[i]);
        }
        QCOMPARE(picked.size(), golden.size());
        const double error = relErrorDb(picked, golden);
        QVERIFY2(error <= -90.0, qPrintable(QStringLiteral("%1 dB").arg(error, 0, 'f', 1)));
        qInfo("notch: %.1f dB, Kerben bei %s Hz", error,
              qPrintable(QString::fromStdString(wire::writeJson(data.get("notches_hz")))));
    }

    void omlsa_wie_in_python() {
        const Value& c = manifest().get("cases").get("omlsa_48k");
        const auto input = load<float>(c.get("input").asString());
        const auto golden = load<float>(c.get("output").asString());
        const auto block = static_cast<std::size_t>(c.get("block").asInt());
        dsp::OmlsaNr nr(48'000.0, 32.0, 0.75, -15.0, 0.96, std::nullopt);
        nr.setLevel(c.get("calls").items()[0].items()[1].asDouble());
        dsp::FVec out;
        for (std::size_t start = 0; start < input.size(); start += block) {
            const dsp::FVec piece(input.begin() + static_cast<std::ptrdiff_t>(start),
                                  input.begin() + static_cast<std::ptrdiff_t>(std::min(start + block, input.size())));
            const dsp::FVec y = nr(piece);
            out.insert(out.end(), y.begin(), y.end());
        }
        QCOMPARE(out.size(), golden.size());
        const double error = relErrorDb(out, golden);
        QVERIFY2(error <= -90.0, qPrintable(QStringLiteral("%1 dB").arg(error, 0, 'f', 1)));
        qInfo("omlsa_48k: %.1f dB", error);
    }

    // The keyer places edges exactly on the sample and counts what came
    // too late. Immediate keying stays as it was.
    void cwKeyerAufDieAbtastung() {
        dsp::CwKeyer keyer(48'000.0);
        keyer.keyAt(true, 100);
        keyer.keyAt(false, 1'100);
        const dsp::FVec env = keyer(2'000);
        const auto crossing = [&](std::size_t from, bool rising) {
            for (std::size_t i = from; i < env.size(); ++i) {
                if (rising ? env[i] > 0.5f : env[i] < 0.5f) {
                    return std::ptrdiff_t(i);
                }
            }
            return std::ptrdiff_t(-1);
        };
        const std::ptrdiff_t up = crossing(0, true);
        const std::ptrdiff_t down = crossing(std::size_t(up), false);
        QCOMPARE(down - up, std::ptrdiff_t(1'000)); // exactly the 1 000 samples in between
        QCOMPARE(keyer.position(), std::int64_t(2'000));
        QCOMPARE(keyer.late(), std::int64_t(0));
        keyer.keyAt(true, 1'500); // lies in the past: immediately, and counted
        QCOMPARE(keyer.late(), std::int64_t(1));
        QVERIFY(keyer(10).back() > 0.0f);
        keyer.reset();
        QVERIFY(keyer.silent());
        QCOMPARE(keyer.position(), std::int64_t(2'010)); // the count keeps running
    }

    // The clock mapping takes the smallest offset in the window; anchors
    // reported too late do not count, old ones drop out of the window.
    void keyClockGleitendesMinimum() {
        using Clock = dsp::KeyClock::Clock;
        dsp::KeyClock clock(48'000.0, 1.0);
        QVERIFY(!clock.anchored());
        const Clock::time_point t0{};
        const auto at = [&](double s) {
            return t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
        };
        clock.anchor(at(10.003), 480'000); // 3 ms late
        clock.anchor(at(10.100), 484'800); // on time
        clock.anchor(at(10.205), 489'600); // 5 ms late
        QCOMPARE(clock.sampleFor(at(10.100)), std::int64_t(484'800));
        QCOMPARE(clock.sampleFor(at(11.000)), std::int64_t(528'000));
        // After the window only the younger, slightly later anchor counts.
        clock.anchor(at(11.300), 542'400 - 48); // 1 ms late
        QCOMPARE(clock.sampleFor(at(11.300)), std::int64_t(542'400 - 48));
        clock.reset();
        QVERIFY(!clock.anchored());
    }

    // The whole chain in CW with a simulated clock. The TX thread usually wakes
    // up on time (up to 50 us), every fourth time up to 3 ms late; the blocks
    // are 4 096 to 65 536 device samples large. Every element comes out accurate
    // to 0.1 ms, and the delay is fixed. Previously every edge snapped to
    // the block boundary (up to 12 ms at 16 384 samples).
    void cwKetteFlankenMitZeitstempel() {
        using Clock = dsp::KeyClock::Clock;
        const double deviceRate = 1'344'000.0;
        const double audioRate = 48'000.0;
        const int factor = int(deviceRate / audioRate);
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        const core::Config config = core::Config::fromDict(dict);
        // 20 WPM: dit 60 ms. "C" (-.-.) and a word gap, then 40 WPM: "R" (.-.).
        struct Element {
            double start;
            double length;
        };
        std::vector<Element> elements;
        double t = 0.25;
        for (const auto& [dot, pattern] :
             std::vector<std::pair<double, std::string>>{{0.060, "-.-."}, {0.030, ".-."}}) {
            for (const char c : pattern) {
                const double length = c == '-' ? 3.0 * dot : dot;
                elements.push_back({t, length});
                t += length + dot;
            }
            t += 6.0 * dot;
        }
        const double total = t + 0.3;
        std::mt19937 rng(7);
        std::uniform_real_distribution<double> spike(0.0, 0.003);
        std::uniform_real_distribution<double> calm(0.0, 0.00005);
        std::uniform_int_distribution<int> which(0, 3);
        const auto late = [&](std::mt19937& g) { return which(g) == 0 ? spike(g) : calm(g); };
        for (const int block : {4'096, 16'384, 65'536}) {
            dsp::TxChain chain(deviceRate, 145'400'000.0, "CW", config, audioRate);
            chain.tune(145'500'000.0);
            const std::size_t audioBlock = std::size_t(block / factor);
            const double beat = double(audioBlock) / audioRate;
            const double delay = beat + 0.02;
            const Clock::time_point t0{};
            const auto at = [&](double s) {
                return t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
            };
            // Edges in the order in which they arrive.
            std::vector<std::pair<double, bool>> edges;
            for (const Element& e : elements) {
                edges.emplace_back(e.start, true);
                edges.emplace_back(e.start + e.length, false);
            }
            std::size_t next = 0;
            std::vector<float> envelope;
            for (int k = 0; double(k) * beat < total; ++k) {
                const double now = double(k) * beat + late(rng);
                while (next < edges.size() && edges[next].first <= now) {
                    chain.keyAt(edges[next].second, at(edges[next].first), delay);
                    ++next;
                }
                chain.cwAnchor(at(now));
                for (const auto& v : chain(dsp::FVec(audioBlock))) {
                    envelope.push_back(std::abs(v));
                }
            }
            QCOMPARE(chain.cwLate(), std::int64_t(0));
            const float peak = *std::max_element(envelope.begin(), envelope.end());
            // Middle of each edge (half height), in seconds from the start.
            std::vector<double> crossings;
            bool high = false;
            for (std::size_t i = 0; i < envelope.size(); ++i) {
                if (envelope[i] >= 0.5f * peak) {
                    if (!high) {
                        crossings.push_back(double(i) / deviceRate);
                    }
                    high = true;
                } else if (high) {
                    crossings.push_back(double(i) / deviceRate);
                    high = false;
                }
            }
            const std::string where = "Block " + std::to_string(block);
            QVERIFY2(crossings.size() == 2 * elements.size(),
                     (where + ": " + std::to_string(crossings.size())).c_str());
            const double shift = crossings[0] - elements[0].start; // fixed delay including the chain
            for (std::size_t i = 0; i < elements.size(); ++i) {
                const double onErr = crossings[2 * i] - elements[i].start - shift;
                const double lengthErr = crossings[2 * i + 1] - crossings[2 * i] - elements[i].length;
                const std::string msg = where + ", Element " + std::to_string(i) + ": Beginn " +
                                        std::to_string(onErr * 1e6) + " us, Laenge " + std::to_string(lengthErr * 1e6) +
                                        " us";
                QVERIFY2(std::abs(onErr) <= 1e-4, msg.c_str());
                QVERIFY2(std::abs(lengthErr) <= 1e-4, msg.c_str());
            }
            // Delay plus half ramp (2.5 ms) plus run time of the upconversion.
            const double expected = delay + dsp::kDefaultRiseS / 2.0 + chain.latencyS();
            QVERIFY2(std::abs(shift - expected) < 5e-4, (where + ": Verzoegerung " + std::to_string(shift * 1e3) +
                                                         " statt " + std::to_string(expected * 1e3) + " ms")
                                                            .c_str());
        }
    }

    // S/N with calibration and noise only: about 0 dB, (S+N)/N. If the gain rises by
    // 10 dB after calibrating, the noise in the channel rises with it; the reference
    // must follow (Hans, 13.12.2026: 10 to 12 dB shown without a signal).
    // Near the edge of the transponder its noise is weaker. With the profile from
    // the calibration a free channel there reads about 0 dB, without it about
    // the difference below 0 dB. Retuning to the middle switches the value.
    void snrFreierKanalAmTransponderrand() {
        const double rate = 768'000.0;
        const double densityDb = -100.0;
        const double edge = 10'489'982'000.0;
        const double middle = 10'489'750'000.0;
        // Profile: -1.5 dB from 10489.960 on, 0 dB before.
        core::NoiseProfile profile;
        profile.startHz = qo100::kNbDownlinkLow;
        profile.stepHz = 5'000.0;
        for (double f = profile.startHz; f < qo100::kNbDownlinkHigh; f += profile.stepHz) {
            profile.db.push_back(f >= 10'489'960'000.0 ? -1.5 : 0.0);
        }
        const auto configWith = [&](const std::string& text) {
            Value dict = Value::map();
            dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
            dict.set("rx_gain_db", Value::number(40.0));
            dict.set("noise_floor_dbfs_per_hz", Value::number(densityDb));
            dict.set("noise_floor_gain_db", Value::number(40.0));
            dict.set("noise_floor_profile", Value::string(text));
            return core::Config::fromDict(dict);
        };
        const double lo = qo100::downlinkToIf(10'489'860'000.0, qo100::kLnbLoNominal, 0.0);
        std::mt19937 random(9);
        const auto measure = [&](dsp::RxChain& chain, double liftDb) -> double {
            const double sigma = std::sqrt(std::pow(10.0, (densityDb + liftDb) / 10.0) * rate / 2.0);
            std::normal_distribution<float> normal(0.0f, float(sigma));
            double sum = 0.0;
            int count = 0;
            for (int k = 0; k < 120; ++k) {
                dsp::CVec block(8192);
                for (auto& v : block) {
                    v = {normal(random), normal(random)};
                }
                chain(block);
                if (k >= 40) {
                    const auto snr = chain.snrDb();
                    if (!snr) {
                        return -300.0;
                    }
                    sum += std::pow(10.0, *snr / 10.0);
                    ++count;
                }
            }
            return 10.0 * std::log10(sum / count);
        };
        try {
            dsp::RxChain chain(rate, lo, configWith(profile.text()), "USB");
            chain.tune(edge);
            const double atEdge = measure(chain, -1.5);
            QVERIFY2(std::abs(atEdge) < 0.5, qPrintable(QStringLiteral("Rand mit Profil %1 dB").arg(atEdge)));
            chain.tune(middle);
            const double inMiddle = measure(chain, 0.0);
            QVERIFY2(std::abs(inMiddle) < 0.5, qPrintable(QStringLiteral("Mitte mit Profil %1 dB").arg(inMiddle)));
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
        try {
            dsp::RxChain chain(rate, lo, configWith(""), "USB");
            chain.tune(edge);
            const double atEdge = measure(chain, -1.5);
            QVERIFY2(std::abs(atEdge + 1.5) < 0.5, qPrintable(QStringLiteral("Rand ohne Profil %1 dB").arg(atEdge)));
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
    }

    // The S/N display on a free channel at the reference: the single blocks
    // scatter around 0 dB and dip below it, the display is calmer and never
    // below 0 dB.
    void snrAnzeigeGeglaettetNieUnterNull() {
        const double rate = 768'000.0;
        const double densityDb = -100.0;
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        dict.set("rx_gain_db", Value::number(40.0));
        dict.set("noise_floor_dbfs_per_hz", Value::number(densityDb));
        dict.set("noise_floor_gain_db", Value::number(40.0));
        const double downlink = 10'489'650'000.0;
        const double lo = qo100::downlinkToIf(downlink, qo100::kLnbLoNominal, 0.0) - 50'000.0;
        dsp::RxChain chain(rate, lo, core::Config::fromDict(dict), "USB");
        chain.tune(downlink);
        std::mt19937 random(13);
        const double sigma = std::sqrt(std::pow(10.0, densityDb / 10.0) * rate / 2.0);
        std::normal_distribution<float> normal(0.0f, float(sigma));
        std::vector<double> raw;
        std::vector<double> shown;
        for (int k = 0; k < 200; ++k) {
            dsp::CVec block(8192);
            for (auto& v : block) {
                v = {normal(random), normal(random)};
            }
            chain(block);
            if (k >= 40) {
                QVERIFY(chain.snrDb() && chain.snrShownDb());
                raw.push_back(*chain.snrDb());
                shown.push_back(*chain.snrShownDb());
            }
        }
        const auto spread = [](const std::vector<double>& v) {
            double mean = 0.0;
            for (double x : v) {
                mean += x / double(v.size());
            }
            double sum = 0.0;
            for (double x : v) {
                sum += (x - mean) * (x - mean);
            }
            return std::sqrt(sum / double(v.size()));
        };
        const double lowestRaw = *std::min_element(raw.begin(), raw.end());
        const double lowestShown = *std::min_element(shown.begin(), shown.end());
        qInfo("roh: tiefster %.2f dB, Streuung %.2f dB; Anzeige: tiefster %.2f dB, Streuung %.2f dB", lowestRaw,
              spread(raw), lowestShown, spread(shown));
        QVERIFY2(lowestRaw < 0.0, "die Bloecke sollten um 0 dB streuen");
        QVERIFY(lowestShown >= 0.0);
        QVERIFY(spread(shown) < 0.6 * spread(raw));
        QVERIFY(*std::max_element(shown.begin(), shown.end()) < 1.0);
    }

    void snrOhneSignalFolgtDerVerstaerkung() {
        const double rate = 768'000.0;
        const double densityDb = -100.0; // dBFS/Hz, complex, as measureNoiseFloor reports it
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        dict.set("rx_gain_db", Value::number(40.0));
        dict.set("noise_floor_dbfs_per_hz", Value::number(densityDb));
        dict.set("noise_floor_gain_db", Value::number(40.0));
        const core::Config config = core::Config::fromDict(dict);
        const double downlink = 10'489'650'000.0; // a quiet spot in the transponder
        const double lo = qo100::downlinkToIf(downlink, qo100::kLnbLoNominal, 0.0) - 50'000.0;
        std::mt19937 random(7);
        const auto measure = [&](dsp::RxChain& chain, double liftDb) -> double {
            const double sigma = std::sqrt(std::pow(10.0, (densityDb + liftDb) / 10.0) * rate / 2.0);
            std::normal_distribution<float> normal(0.0f, float(sigma));
            double sum = 0.0;
            int count = 0;
            for (int k = 0; k < 120; ++k) {
                dsp::CVec block(8192);
                for (auto& v : block) {
                    v = {normal(random), normal(random)};
                }
                chain(block);
                if (k >= 40) {
                    const auto snr = chain.snrDb();
                    if (!snr) {
                        return -300.0; // no reference: fails below
                    }
                    sum += std::pow(10.0, *snr / 10.0);
                    ++count;
                }
            }
            return 10.0 * std::log10(sum / count);
        };
        try {
            dsp::RxChain chain(rate, lo, config, "USB");
            chain.tune(downlink);
            const double snr = measure(chain, 0.0);
            QVERIFY2(std::abs(snr) < 1.0, qPrintable(QStringLiteral("S/N bei Kalibrierverstaerkung %1 dB").arg(snr)));
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
        try {
            dsp::RxChain chain(rate, lo, config, "USB");
            chain.tune(downlink);
            double gain = 50.0;
            chain.setGainSource([&] { return gain; });
            const double snr = measure(chain, 10.0);
            QVERIFY2(std::abs(snr) < 1.0, qPrintable(QStringLiteral("S/N bei +10 dB Verstaerkung %1 dB").arg(snr)));
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
        // Without the gain source (the state before): the 10 dB show up as S/N.
        try {
            dsp::RxChain chain(rate, lo, config, "USB");
            chain.tune(downlink);
            const double snr = measure(chain, 10.0);
            QVERIFY2(std::abs(snr - 10.0) < 1.0, qPrintable(QStringLiteral("S/N ohne Nachfuehrung %1 dB").arg(snr)));
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
    }

    // If the delay is shorter than one block, edges arrive too late - they
    // then take effect immediately and are counted, instead of silently stretching the character shape.
    void cwKetteZaehltVerspaeteteFlanken() {
        using Clock = dsp::KeyClock::Clock;
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        const core::Config config = core::Config::fromDict(dict);
        dsp::TxChain chain(1'344'000.0, 145'400'000.0, "CW", config, 48'000.0);
        chain.tune(145'500'000.0);
        const Clock::time_point t0{};
        const auto at = [&](double s) {
            return t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
        };
        const std::size_t audioBlock = 585; // 12.2 ms
        for (int k = 0; k < 20; ++k) {
            const double now = double(k) * double(audioBlock) / 48'000.0;
            if (k == 10) {
                chain.keyAt(true, at(now - 0.005), 0.001); // should have started 4 ms ago
            }
            chain.cwAnchor(at(now));
            chain(dsp::FVec(audioBlock));
        }
        QCOMPARE(chain.cwLate(), std::int64_t(1));
        QVERIFY(chain.keyed());
    }

    // At the start of a session the sliding minimum of the clock still drops
    // (here by 0.7 ms after three anchors). The characters still keep their length,
    // because each edge comes at its distance from the previous one and the clock
    // catches up only 0.1 ms per edge. If the clock jumps by more than 5 ms (here 8 ms),
    // the edge follows it.
    void cwKetteAbstandStattZitternderUhr() {
        using Clock = dsp::KeyClock::Clock;
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        const core::Config config = core::Config::fromDict(dict);
        const double rate = 1'344'000.0;
        dsp::TxChain chain(rate, 145'400'000.0, "CW", config, 48'000.0);
        chain.tune(145'500'000.0);
        const Clock::time_point t0{};
        const auto at = [&](double s) {
            return t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
        };
        const std::vector<std::pair<double, bool>> edges = {{0.030, true},  {0.090, false}, {0.150, true},
                                                            {0.210, false}, {0.600, true},  {0.660, false}};
        const std::size_t audioBlock = 585; // 12.2 ms
        std::size_t next = 0;
        std::vector<float> envelope;
        for (int k = 0; k < 80; ++k) {
            const double now = double(k) * double(audioBlock) / 48'000.0;
            while (next < edges.size() && edges[next].first <= now) {
                chain.keyAt(edges[next].second, at(edges[next].first), 0.040);
                ++next;
            }
            const double shift = k < 3 ? 0.0007 : (now > 0.45 ? -0.008 : 0.0);
            chain.cwAnchor(at(now + shift));
            for (const auto& v : chain(dsp::FVec(audioBlock))) {
                envelope.push_back(std::abs(v));
            }
        }
        QCOMPARE(chain.cwLate(), std::int64_t(0));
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
        QCOMPARE(crossings.size(), edges.size());
        // The first edge still sits on the clock with 0.7 ms, the three following ones
        // each catch up 5 samples (0.1 ms), the jump with the 8 ms takes care of the rest.
        const double slew = 5.0 / 48'000.0;
        const std::vector<double> want = {0.060 + slew, 0.060 + slew, 0.060 + slew, 0.390 + 0.008 + 0.0007 - 3 * slew,
                                          0.060};
        for (std::size_t i = 0; i < want.size(); ++i) {
            const double got = crossings[i + 1] - crossings[i];
            QVERIFY2(std::abs(got - want[i]) < 3e-5,
                     ("Abschnitt " + std::to_string(i) + ": " + std::to_string(got * 1e3) + " ms").c_str());
        }
    }

    // USB-D and LSB-D hold the audio back until the beacon correction for the very moment
    // is there; USB does not wait and keeps part of the wobble. If the loop drops out, the
    // hold-back stays and the audio goes on without a gap.
    void datenartenWartenAufDieBakenkorrektur() {
        const double rate = 768'000.0;
        const std::size_t block = 65'536; // as the device delivers it, 85 ms
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        const double dial = 10'489'630'000.0;
        const double lo = qo100::downlinkToIf(dial, qo100::kLnbLoNominal, 0.0) - 50'000.0;
        const auto wobble = [](double t) { return 2.0 * std::sin(2.0 * std::numbers::pi * 3.0 * t); };
        struct Heard {
            double spreadHz = 0.0; // of the frequency in steps of 50 ms
            double dip = 0.0;      // lowest level against the mean, after the loop dropped out
        };
        const auto hear = [&](const char* mode, double toneHz) {
            dsp::RxChain chain(rate, lo, core::Config::fromDict(dict), mode);
            chain.tune(dial);
            using Track = std::vector<std::pair<double, double>>;
            std::shared_ptr<const Track> track = std::make_shared<Track>(Track{{0.0, 0.0}});
            chain.setPllSource([&track] { return track; });
            Track points{{0.0, 0.0}};
            double phase = 0.0;
            std::vector<float> audio;
            const int blocks = 60;
            const int dropped = 48;
            std::size_t droppedAt = 0;
            for (int b = 0; b < blocks; ++b) {
                dsp::CVec iq(block);
                const double first = double(b) * double(block);
                for (std::size_t i = 0; i < block; ++i) {
                    const double e = b < dropped ? wobble((first + double(i)) / rate) : 0.0;
                    const double f = qo100::downlinkToIf(dial + toneHz, qo100::kLnbLoNominal, e) - lo;
                    phase = std::fmod(phase + 2.0 * std::numbers::pi * f / rate, 2.0 * std::numbers::pi);
                    iq[i] = dsp::cf(std::polar(0.01, phase));
                }
                if (b == dropped) {
                    track.reset();
                    droppedAt = audio.size();
                }
                const auto out = chain(iq, std::int64_t(first));
                audio.insert(audio.end(), out.begin(), out.end());
                // What the loop has measured is known only after the block.
                for (std::size_t i = 256; i <= block; i += 256) {
                    points.emplace_back(first + double(i), wobble((first + double(i)) / rate));
                }
                if (b < dropped) {
                    track = std::make_shared<Track>(points);
                }
            }
            // Frequency against 1000 Hz from the phase, 50 ms apart.
            const std::size_t step = 2'400;
            const auto at = [&](std::size_t start) {
                std::complex<double> sum = 0.0;
                for (std::size_t i = 0; i < step; ++i) {
                    sum += double(audio[start + i]) *
                           std::polar(1.0, -2.0 * std::numbers::pi * 1'000.0 * double(start + i) / 48'000.0);
                }
                return sum / double(step);
            };
            Heard heard;
            double square = 0.0;
            int n = 0;
            for (std::size_t start = 96'000; start + 2 * step < droppedAt; start += step) {
                const double hz = std::arg(at(start + step) * std::conj(at(start))) / (2.0 * std::numbers::pi * 0.05);
                square += hz * hz;
                ++n;
            }
            heard.spreadHz = std::sqrt(square / double(n));
            const double mean = std::abs(at(droppedAt - 2 * step));
            heard.dip = 1.0;
            for (std::size_t start = droppedAt - step; start + step <= audio.size(); start += 480) {
                heard.dip = std::min(heard.dip, std::abs(at(start)) / mean);
            }
            return heard;
        };
        const Heard usb = hear("USB", 1'000.0);
        const Heard usbD = hear("USB-D", 1'000.0);
        const Heard lsbD = hear("LSB-D", -1'000.0);
        qInfo("Rest des Wackelns: USB %.3f Hz, USB-D %.3f Hz, LSB-D %.3f Hz; tiefster Pegel %.2f / %.2f", usb.spreadHz,
              usbD.spreadHz, lsbD.spreadHz, usbD.dip, lsbD.dip);
        QVERIFY(usb.spreadHz > 0.1);
        QVERIFY(usbD.spreadHz < 0.05);
        QVERIFY(lsbD.spreadHz < 0.05);
        QVERIFY(usbD.dip > 0.8 && lsbD.dip > 0.8);
    }

    void dauersignalBehaeltDenPegel_data() {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<double>("offsetHz");
        QTest::newRow("USB-D") << QStringLiteral("USB-D") << 1'500.0;
        QTest::newRow("LSB-D") << QStringLiteral("LSB-D") << -1'500.0;
        QTest::newRow("CW-D") << QStringLiteral("CW-D") << 0.0;
        QTest::newRow("CW-R-D") << QStringLiteral("CW-R-D") << 0.0;
        QTest::newRow("AM") << QStringLiteral("AM") << 0.0;
    }

    // A gain by hand: what comes in 20 dB louder goes out 20 dB louder, a new value arrives
    // without a click, and back in the control both are equally loud again.
    void handverstaerkungRegeltNicht() {
        dsp::Agc agc(48'000.0);
        agc.setNoiseFloor(-120.0); // calibrated, otherwise the tone counts as noise in the end
        std::int64_t n = 0;
        float last = 0.0F;
        double step = 0.0; // largest change between two samples
        const auto play = [&](double seconds, double amplitude) {
            double sum = 0.0;
            std::size_t count = 0;
            step = 0.0;
            for (int b = 0; b < int(seconds * 100.0); ++b) {
                dsp::CVec block(480);
                for (auto& v : block) {
                    v = dsp::cf(std::polar(amplitude, 2.0 * std::numbers::pi * std::fmod(0.01 * double(n++), 1.0)));
                }
                for (const auto& v : agc(block)) {
                    step = std::max(step, double(std::abs(v.real() - last)));
                    last = v.real();
                    if (b >= int(seconds * 50.0)) {
                        sum += double(std::norm(v));
                        ++count;
                    }
                }
            }
            return 10.0 * std::log10(sum / double(count));
        };
        agc.setManualGain(30.0);
        QVERIFY(std::abs(play(1.0, 1e-3) - -30.0) < 0.01);
        QCOMPARE(agc.gainDb(), 30.0);
        QVERIFY(std::abs(play(5.0, 1e-2) - -10.0) < 0.01); // longer than the noise window
        agc.setManualGain(36.0);
        QVERIFY(std::abs(play(1.0, 1e-2) - -4.0) < 0.01);
        QVERIFY2(step < 0.06, qPrintable(QString::number(step))); // the sine alone: 0.04
        agc.setManualGain({});
        const double quiet = play(2.0, 2e-2);
        const double loud = play(2.0, 2e-1);
        QVERIFY2(std::abs(quiet - loud) < 0.5, qPrintable(QStringLiteral("%1 %2").arg(quiet).arg(loud)));
    }

    // Without a calibrated noise floor the AGC estimates the noise itself. A signal without
    // pauses must not become that noise: it stays as loud as it began, also when the receive
    // gain or the filter changes meanwhile. Behind it the noise stays quieter than the
    // signal, and on another band the estimate starts over.
    void dauersignalBehaeltDenPegel() {
        QFETCH(QString, mode);
        QFETCH(double, offsetHz);
        const bool am = mode == QLatin1String("AM");
        const double rate = 576'000.0;
        const double dial = 10'489'700'000.0;
        Value dict = Value::map();
        dict.set("lnb_lo_hz", Value::number(qo100::kLnbLoNominal));
        const double lo = qo100::downlinkToIf(dial, qo100::kLnbLoNominal, 0.0) - 50'000.0;
        try {
            dsp::RxChain chain(rate, lo, core::Config::fromDict(dict), mode.toStdString());
            chain.tune(dial);
            double gainDb = 40.0;
            chain.setGainSource([&gainDb] { return gainDb; });
            std::mt19937 random(11);
            std::normal_distribution<float> noise(0.0F, 3e-3F);
            const double amplitude = 3e-3 * std::sqrt(2.0 * 3'000.0 / rate) * std::pow(10.0, 25.0 / 20.0);
            std::int64_t n = 0;
            // Plays this many seconds, returns the level of the last one in dBFS.
            const auto play = [&](double seconds, bool signal) {
                const float factor = float(std::pow(10.0, (gainDb - 40.0) / 20.0));
                const int blocks = int(seconds * 100.0);
                double sum = 0.0;
                std::size_t count = 0;
                for (int b = 0; b < blocks; ++b) {
                    dsp::CVec block(5'760);
                    for (auto& v : block) {
                        v = {noise(random), noise(random)};
                        if (signal) {
                            const double t = double(n) / rate;
                            const double size = am ? 1.0 + 0.5 * std::sin(2.0 * std::numbers::pi *
                                                                          std::fmod(1'000.0 * t, 1.0))
                                                   : 1.0;
                            v += dsp::cf(std::polar(amplitude * size, 2.0 * std::numbers::pi *
                                                                          std::fmod((50'000.0 + offsetHz) * t, 1.0)));
                        }
                        v *= factor;
                        ++n;
                    }
                    const dsp::FVec out = chain(block);
                    if (b >= blocks - 100) {
                        for (const float v : out) {
                            sum += double(v) * double(v);
                        }
                        count += out.size();
                    }
                }
                return 10.0 * std::log10(sum / double(count));
            };
            play(5.0, false);
            const double first = play(2.0, true);
            const double later = play(7.0, true);
            const double snr = chain.snrDb().value_or(0.0);
            gainDb = 50.0;
            const double louder = play(6.0, true);
            gainDb = 34.0;
            const double quieter = play(6.0, true);
            chain.setBandwidth(am ? 6'000.0 : 2'000.0);
            const double narrower = play(6.0, true);
            const double pause = play(5.0, false);
            const double again = play(6.0, true);
            qInfo("%s: %.1f, %.1f, gain up %.1f, down %.1f, filter %.1f, pause %.1f, again %.1f dBFS, S/N %.1f dB",
                  qPrintable(mode), first, later, louder, quieter, narrower, pause, again, snr);
            for (const double level : {later, louder, quieter, narrower, again}) {
                QVERIFY(std::abs(level - first) < 1.5);
            }
            QVERIFY(pause < first - 5.0);
            QVERIFY(snr > 15.0);
            // 20 dB more noise on another band: known again after the first windows.
            chain.retarget(lo + 2'000'000.0, qo100::kLnbLoNominal);
            chain.tune(dial + 2'000'000.0);
            QVERIFY(!chain.snrDb());
            noise = std::normal_distribution<float>(0.0F, 3e-2F);
            play(4.0, false);
            QVERIFY(std::abs(chain.snrDb().value_or(99.0)) < 3.0);
        } catch (const std::exception& error) {
            QFAIL(error.what());
        }
    }

    // The loop's cross-check: a measurement smeared by an LNB that moves within the
    // block must not restart a loop that follows the beacon; a loop that sits on
    // another line hundreds of hertz away must still restart.
    void pllPruefungDuldetWackelnNichtFalscheLinie() {
        const double rate = 4'000.0;
        const auto toneTrack = [&](double wobbleHz) {
            auto pll = std::make_unique<dsp::BeaconPll>(rate, 1);
            pll->start();
            double phase = 0.0;
            const std::size_t chunk = 400;
            for (std::size_t first = 0; first < std::size_t(4.5 * rate); first += chunk) {
                dsp::CVec x(chunk);
                for (std::size_t i = 0; i < chunk; ++i) {
                    const double t = double(first + i) / rate;
                    const double f = 100.0 + wobbleHz * std::sin(std::numbers::pi * t);
                    phase += 2.0 * std::numbers::pi * f / rate;
                    x[i] = dsp::cf(std::polar(1.0, phase));
                }
                pll->feed(x, double(first), 0.0);
            }
            return pll;
        };
        // One measuring block of 1 s around 3 s: there the wobble swings from +70 to -70 Hz.
        const double center = 3.0 * rate;
        const double halfWidth = 0.5 * rate;
        const auto blockMean = [&](const dsp::BeaconPll& pll) {
            double sum = 0.0;
            int n = 0;
            for (const auto& [pos, value] : pll.track()) {
                if (std::abs(pos - center) <= halfWidth) {
                    sum += value;
                    ++n;
                }
            }
            return n > 0 ? sum / n : 0.0;
        };

        auto steady = toneTrack(0.0);
        QVERIFY(steady->locked());
        QVERIFY(std::abs(blockMean(*steady) + 100.0) < 1.0);
        QVERIFY(steady->check(center, halfWidth, -100.0 + 10.0));
        QVERIFY(steady->check(center, halfWidth, -100.0 + 10.0));
        QCOMPARE(steady->restarts(), 0);
        // Steady beacon: 30 Hz off is already too much, as before.
        QVERIFY(steady->check(center, halfWidth, -100.0 + 30.0));
        QVERIFY(!steady->check(center, halfWidth, -100.0 + 30.0));
        QCOMPARE(steady->restarts(), 1);

        auto wobbly = toneTrack(70.0);
        QVERIFY(wobbly->locked());
        const double mean = blockMean(*wobbly);
        QVERIFY(wobbly->check(center, halfWidth, mean + 60.0));
        QVERIFY(wobbly->check(center, halfWidth, mean - 60.0));
        QCOMPARE(wobbly->restarts(), 0);
        // A line 400 Hz away is caught even while the LNB wobbles.
        QVERIFY(wobbly->check(center, halfWidth, mean + 400.0));
        QVERIFY(!wobbly->check(center, halfWidth, mean + 400.0));
        QCOMPARE(wobbly->restarts(), 1);
    }
};

QTEST_GUILESS_MAIN(TestDsp)
#include "tst_dsp.moc"
