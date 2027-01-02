// Digital SSTV in the program (app/hamdrm.h) and its panel.
#include "app/hamdrm.h"

#include <QElapsedTimer>
#include <QLinearGradient>
#include <QPainter>
#include <QQmlProperty>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <cstring>
#include <mutex>
#include <random>
#include <utility>
#include <vector>

#include "app/data_file.h"
#include "dsp/hamdrm.h"
#include "tst_app.h"

namespace {

// A recording from tests/data/hamdrm (8 bit, 8 kHz) as receive audio: 16 bit, 48 kHz,
// with two seconds of silence behind it.
std::string receiveAudio(const char* name) {
    QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/hamdrm/") + QLatin1String(name));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray raw = file.readAll().mid(44);
    std::string pcm;
    const auto put = [&pcm](double value) {
        const auto sample = std::int16_t(value);
        char bytes[2];
        std::memcpy(bytes, &sample, 2);
        pcm.append(bytes, 2);
    };
    for (qsizetype i = 0; i + 1 < raw.size(); ++i) {
        const double a = (double(static_cast<unsigned char>(raw[i])) - 128.0) * 128.0;
        const double b = (double(static_cast<unsigned char>(raw[i + 1])) - 128.0) * 128.0;
        for (int k = 0; k < 6; ++k) {
            put(a + (b - a) * k / 6.0);
        }
    }
    pcm.append(std::size_t(2) * 2 * 48'000, '\0');
    return pcm;
}

// In blocks of 20 ms, faster than real time but never more than the queue holds.
void play(app::HamDrm& hamdrm, const std::string& pcm) {
    constexpr std::size_t kBlock = 1'920;
    for (std::size_t at = 0; at < pcm.size(); at += kBlock) {
        hamdrm.feed(pcm.substr(at, kBlock));
        if (at / kBlock % 50 == 49) { // every second of audio
            QTest::qWait(60);
        }
    }
}

// A transmission at 48 kHz as it comes back from the satellite, with noise; S/N in 3 kHz.
std::string fromSatellite(double snrDb) {
    const std::vector<std::uint8_t> content(1'500, 0x5A);
    const auto sent = dsp::hamdrm::transmission({'A', 2.5, 4, false, 0}, {"a.jpg", "DL1EGL", content}, {});
    double power = 0.0;
    for (const float v : sent.audio) {
        power += double(v) * double(v);
    }
    // The noise fills 24 kHz.
    const double sigma = std::sqrt(power / double(sent.audio.size()) / std::pow(10.0, snrDb / 10.0) * 24.0 / 3.0);
    std::mt19937 rng(777);
    std::string pcm;
    for (std::size_t i = 0; i + 1 < sent.audio.size(); ++i) {
        for (int k = 0; k < 3; ++k) {
            const double a = (double(rng()) + 0.5) / 4294967296.0;
            const double b = (double(rng()) + 0.5) / 4294967296.0;
            const double noise = sigma * std::sqrt(-2.0 * std::log(a)) * std::cos(2.0 * 3.14159265358979 * b);
            const double clean = double(sent.audio[i]) + double(sent.audio[i + 1] - sent.audio[i]) * k / 3.0;
            const auto v = std::int16_t(std::clamp(std::lround(8'000.0 * (clean + noise)), -32'767L, 32'767L));
            char out[2];
            std::memcpy(out, &v, 2);
            pcm.append(out, 2);
        }
    }
    return pcm;
}

QStringList picturesIn(const QTemporaryDir& dir) {
    return QDir(dir.filePath(QStringLiteral("HamDRM"))).entryList(QDir::Files);
}

// A rig that keys when asked, records the PTT and the transmit audio.
class ToneRig : public app::RigClient {
public:
    bool keys = true; // false: accepts the PTT, but does not go on the air
    void open() override {}
    wire::Value call(const std::string& name, std::vector<wire::Value> args) override {
        wire::Value out = wire::Value::map();
        const std::lock_guard lock(mutex);
        if (name == "set_ptt") {
            keyed = keys && args.at(0).asBool();
            if (!args.at(0).asBool()) {
                roger = args.at(1).asBool();
            }
        } else if (name == "read_state") {
            out.set("tx", wire::Value::boolean(keyed));
        }
        return out;
    }
    wire::Value get(const std::string&) override { return {}; }
    bool has(const std::string& name) const override { return name == "set_tx"; }
    std::string readAudio(double) override { return {}; }
    void writeTx(const std::string& pcm, int rate) override {
        const std::lock_guard lock(mutex);
        sent += pcm;
        rateHz = rate;
    }
    void close() override {}
    std::mutex mutex;
    std::string sent;
    int rateHz = 0;
    bool keyed = false;
    bool roger = false;
};

QString pictureFile(const QTemporaryDir& dir, const char* name, const QSize& size) {
    QImage picture(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); ++y) {
        for (int x = 0; x < size.width(); ++x) {
            picture.setPixel(x, y, qRgb(x % 256, y % 256, 90));
        }
    }
    const QString path = dir.filePath(QString::fromUtf8(name));
    picture.save(path);
    return path;
}

} // namespace

// A finished signal: keyed by itself, sample for sample, without a microphone and
// without the audio of the input, released without a roger beep.
void TstApp::toneReplacesTheInput() {
    app::Transmit tx(true, true, true);
    ToneRig rig;
    tx.attach(&rig, nullptr);
    std::vector<std::int16_t> tone(16'000);
    for (std::size_t i = 0; i < tone.size(); ++i) {
        tone[i] = std::int16_t(i + 1);
    }
    QSignalSpy ended(&tx, &app::Transmit::toneEnded);
    QVERIFY(!tx.playTone(tone)); // not in a voice mode
    tx.setDataMode(true);
    QElapsedTimer clock;
    clock.start();
    QVERIFY(tx.playTone(tone));
    QVERIFY(tx.ptt());
    QVERIFY(!tx.playTone(tone)); // one at a time
    while (ended.isEmpty() && clock.elapsed() < 10'000) {
        tx.feedMic(std::vector<std::int16_t>(app::AudioIn::kChunk, -7));
        QTest::qWait(20);
    }
    QCOMPARE(ended.size(), 1);
    QVERIFY(ended.first().first().toBool());
    QVERIFY(clock.elapsed() >= 1'000);
    QVERIFY(!tx.ptt() && !rig.keyed && !rig.roger);
    QCOMPARE(rig.rateHz, 16'000);
    QCOMPARE(rig.sent.size(), 2 * tone.size());
    QVERIFY(std::memcmp(rig.sent.data(), tone.data(), rig.sent.size()) == 0);

    // Broken off by the PTT button, by leaving the data mode, by the rig (PTT timer).
    const auto starts = [&] {
        rig.sent.clear();
        ended.clear();
        return tx.playTone(std::vector<std::int16_t>(160'000, 5)) && QTest::qWaitFor([&] {
                   const std::lock_guard lock(rig.mutex);
                   return !rig.sent.empty();
               });
    };
    const auto brokenOff = [&] { return ended.size() == 1 && !ended.first().first().toBool() && !tx.ptt(); };
    QVERIFY(starts());
    tx.setPtt(false);
    QVERIFY(brokenOff() && !rig.keyed);
    QVERIFY(starts());
    tx.setDataMode(false);
    QVERIFY(brokenOff() && !rig.keyed);
    tx.setDataMode(true);
    QVERIFY(starts());
    {
        const std::lock_guard lock(rig.mutex);
        rig.keyed = false;
    }
    tx.poll(1);
    QVERIFY(brokenOff());
    // The rig never goes on the air: nothing is sent.
    rig.keys = false;
    rig.sent.clear();
    ended.clear();
    QVERIFY(tx.playTone(tone));
    QTRY_COMPARE_WITH_TIMEOUT(ended.size(), 1, 8'000);
    QVERIFY(brokenOff());
    QVERIFY(rig.sent.empty());
    tx.detach();
}

// From the picture on the disk to the audio, read back by the own receiver; then
// a message in between, Stop and everything that must keep it from sending.
void TstApp::hamdrmSendsPictures() {
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    app::HamDrm::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                                 900};
    hamdrm.setFrequencySource([&] { return station.frequencyHz; });
    std::vector<std::vector<std::int16_t>> played;
    int stops = 0;
    hamdrm.setSender({[&] { return station; },
                      [&](std::vector<std::int16_t> pcm) {
                          played.push_back(std::move(pcm));
                          return true;
                      },
                      [&] { ++stops; }, [] { return 1.0; }, [&](const QString& mode) { station.mode = mode; }});
    const auto info = [&](const char* key) { return hamdrm.sendInfo().value(QLatin1String(key)); };
    const auto now = [&](const char* key) { return hamdrm.sending().value(QLatin1String(key)); };
    QCOMPARE(info("problem").toString(), QStringLiteral("none"));
    hamdrm.send();
    QCOMPARE(now("phase").toString(), QString());

    const QString first = pictureFile(dir, "Straße 1.png", {900, 600});
    const QString second = pictureFile(dir, "zwei.jpg", {100, 80});
    QFile text(dir.filePath(QStringLiteral("text.jpg")));
    QVERIFY(text.open(QIODevice::WriteOnly) && text.write("no picture") > 0);
    text.close();
    hamdrm.setTxFormat(QStringLiteral("qam"), 64);
    hamdrm.setTxFormat(QStringLiteral("qam"), 5); // does not exist
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("qam")).toInt(), 64);
    hamdrm.addSendFiles(
        {QUrl::fromLocalFile(first), QUrl::fromLocalFile(text.fileName()), QUrl::fromLocalFile(second)});
    QTRY_VERIFY(!info("preparing").toBool());
    QCOMPARE(info("count").toInt(), 2);
    QCOMPARE(info("failed").toString(), QStringLiteral("text.jpg"));
    QCOMPARE(info("problem").toString(), QString());
    const double promised = info("seconds").toDouble();

    hamdrm.send();
    QTRY_COMPARE(played.size(), std::size_t(1));
    QCOMPARE(now("phase").toString(), QStringLiteral("sending"));
    QCOMPARE(now("name").toString(), QStringLiteral("Straße 1.png"));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QStringLiteral("waiting"));
    // The unreadable one is passed over, each after the short pause.
    QTRY_COMPARE_WITH_TIMEOUT(played.size(), std::size_t(2), 10'000);
    QCOMPARE(now("name").toString(), QStringLiteral("zwei.jpg"));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QString());
    QCOMPARE(now("error").toString(), QString());
    QVERIFY(std::abs(double(played[0].size() + played[1].size()) / 16'000.0 - promised) < 0.01);
    std::vector<QSize> sizes;
    for (const std::vector<std::int16_t>& pcm : played) {
        dsp::hamdrm::Receiver receiver(16'000);
        receiver.onFile([&](const dsp::hamdrm::File& file) {
            QCOMPARE(file.callsign, std::string("DL1EGL"));
            sizes.push_back(app::sstvimage::decode(file.data).image.size());
        });
        std::vector<float> audio(pcm.size() + 32'000, 0.0F);
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            audio[i] = float(pcm[i]) / 32'768.0F;
        }
        receiver.feed(audio.data(), audio.size());
    }
    QCOMPARE(sizes, (std::vector<QSize>{{320, 213}, {100, 80}}));
    // What went out has lost its tick, the unreadable one has not.
    const auto ticks = [&] {
        QString all;
        for (const QVariant& entry : hamdrm.sendFiles()) {
            all += entry.toMap().value(QStringLiteral("checked")).toBool() ? QLatin1Char('x') : QLatin1Char('-');
        }
        return all;
    };
    QCOMPARE(ticks(), QStringLiteral("-x-"));
    QCOMPARE(info("problem").toString(), QStringLiteral("none"));
    hamdrm.setSendChecked(0, true);
    hamdrm.setSendChecked(2, true);
    QTRY_VERIFY(!info("preparing").toBool());

    // A small picture goes out without Reed-Solomon whatever is set, a larger one with it.
    const auto lengthWith = [&](int rs) {
        hamdrm.setTxFormat(QStringLiteral("rs"), rs);
        return info("seconds").toDouble();
    };
    hamdrm.setSendChecked(0, false);
    hamdrm.setSendChecked(1, false);
    QCOMPARE(info("count").toInt(), 1);
    QCOMPARE(lengthWith(4), lengthWith(0));
    hamdrm.setSendChecked(2, false);
    hamdrm.setSendChecked(0, true);
    hamdrm.setTxFormat(QStringLiteral("size"), 800);
    hamdrm.setTxFormat(QStringLiteral("quality"), QStringLiteral("high"));
    QTRY_VERIFY(!info("preparing").toBool());
    QCOMPARE(info("count").toInt(), 1);
    QVERIFY(lengthWith(4) > lengthWith(0) + 5.0);
    hamdrm.setTxFormat(QStringLiteral("rs"), 1);
    hamdrm.setSendChecked(0, false);
    hamdrm.setSendChecked(2, true);
    QTRY_VERIFY(!info("preparing").toBool());

    // A message between two pictures; the second one goes out afterwards. Stop stops the
    // transmitter too.
    hamdrm.setTxFormat(QStringLiteral("size"), 320);
    hamdrm.setSendChecked(0, true);
    QTRY_VERIFY(!info("preparing").toBool());
    hamdrm.send();
    QTRY_COMPARE(played.size(), std::size_t(3));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QStringLiteral("waiting"));
    hamdrm.sendMessage(QStringLiteral("73"));
    QTRY_COMPARE(played.size(), std::size_t(4));
    QCOMPARE(now("kind").toString(), QStringLiteral("message"));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QStringLiteral("waiting"));
    QTRY_COMPARE_WITH_TIMEOUT(played.size(), std::size_t(5), 10'000);
    QCOMPARE(now("name").toString(), QStringLiteral("zwei.jpg"));
    hamdrm.stopSending();
    QCOMPARE(stops, 1);
    hamdrm.played(false);
    QCOMPARE(now("phase").toString(), QString());
    QCOMPARE(now("error").toString(), QString());
    QCOMPARE(ticks(), QStringLiteral("--x")); // broken off: still to be sent

    // Repeat keeps the ticks and begins again, a message in between does not shorten the
    // wait. Switched off meanwhile it ends, and what went out loses its tick.
    hamdrm.setRepeat(true);
    hamdrm.setRepeatMinutes(5);
    hamdrm.send();
    QTRY_COMPARE(played.size(), std::size_t(6));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QStringLiteral("waiting"));
    QVERIFY(now("nextS").toDouble() > 200.0);
    QCOMPARE(ticks(), QStringLiteral("--x"));
    hamdrm.sendMessage(QStringLiteral("73"));
    QTRY_COMPARE(played.size(), std::size_t(7));
    hamdrm.played(true);
    QCOMPARE(now("phase").toString(), QStringLiteral("waiting"));
    QVERIFY(now("nextS").toDouble() > 200.0);
    hamdrm.setRepeat(false);
    QCOMPARE(ticks(), QStringLiteral("---"));
    QTRY_COMPARE(now("phase").toString(), QString());
    hamdrm.setSendChecked(2, true);
    QTRY_VERIFY(!info("preparing").toBool());
    hamdrm.setRepeat(true);
    app::HamDrm::AutoTiming fast;
    fast.minuteS = 0.1;
    hamdrm.setAutoTiming(fast);
    hamdrm.send();
    QTRY_COMPARE(played.size(), std::size_t(8));
    hamdrm.played(true);
    QTRY_COMPARE(played.size(), std::size_t(9));
    QCOMPARE(now("name").toString(), QStringLiteral("zwei.jpg"));
    hamdrm.stopSending();
    hamdrm.played(false);
    QCOMPARE(ticks(), QStringLiteral("--x")); // Repeat is still on
    hamdrm.setRepeat(false);
    QCOMPARE(ticks(), QStringLiteral("--x"));
    stops = 1;

    // What keeps it from sending.
    const auto because = [&](const auto& change) {
        const app::HamDrm::Station before = station;
        change();
        hamdrm.stationChanged();
        hamdrm.send();
        const QString why = info("problem").toString();
        station = before;
        hamdrm.stationChanged();
        return why;
    };
    QCOMPARE(because([&] { station.connected = false; }), QStringLiteral("disconnected"));
    QCOMPARE(because([&] { station.txAllowed = false; }), QStringLiteral("locked"));
    QCOMPARE(because([&] { station.callsign.clear(); }), QStringLiteral("callsign"));
    QCOMPARE(because([&] { station.onAir = true; }), QStringLiteral("busy"));
    QCOMPARE(because([&] { station.pttLimitS = 5; }), QStringLiteral("tooLong"));
    QCOMPARE(info("problem").toString(), QString());
    QCOMPARE(played.size(), std::size_t(9));
    // Another mode is no obstacle: Send changes it. But not while the operator talks.
    station.mode = QStringLiteral("LSB");
    station.onAir = true;
    hamdrm.stationChanged();
    hamdrm.send();
    QCOMPARE(station.mode, QStringLiteral("LSB"));
    station.onAir = false;
    hamdrm.stationChanged();
    QCOMPARE(info("problem").toString(), QString());
    hamdrm.send();
    QCOMPARE(station.mode, QStringLiteral("USB-D"));
    QTRY_COMPARE(played.size(), std::size_t(10));
    // Changing the mode during a picture breaks it off.
    station.mode = QStringLiteral("CW");
    hamdrm.stationChanged();
    QCOMPARE(stops, 2);
    QCOMPARE(now("error").toString(), QStringLiteral("mode"));
    hamdrm.played(false);

    // The frequency is up to the operator: outside the digital range of QO-100 it transmits
    // like inside, without a warning.
    station.mode = QStringLiteral("USB-D");
    station.frequencyHz = 10'489'700'000.0;
    hamdrm.stationChanged();
    QCOMPARE(info("station").toString(), QString());
    QCOMPARE(info("problem").toString(), QString());
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("mode")).toString(), QStringLiteral("A"));
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("qam")).toInt(), 64);
}

// From the receive audio to the file on the disk, segments shown on the way.
void TstApp::hamdrmReceivesAPicture() {
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    hamdrm.setFrequencySource([] { return 10'489'980'000.0; });
    hamdrm.setFolderSource([&] { return dir.path(); });
    const std::string pcm = receiveAudio("a25q64n_rs2.wav");
    QVERIFY(!pcm.empty());
    // Off: nothing is taken in.
    hamdrm.feed(pcm.substr(0, 1'920));
    QCOMPARE(hamdrm.state().value(QStringLiteral("running")).toBool(), false);

    QStringList strips;
    connect(&hamdrm, &app::HamDrm::stateChanged, &hamdrm, [&] {
        const QString strip = hamdrm.state().value(QStringLiteral("segments")).toString();
        if (!strip.isEmpty() && (strips.isEmpty() || strips.last() != strip)) {
            strips << strip;
        }
    });
    hamdrm.start();
    play(hamdrm, pcm);
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm.received().size(), 1, 20'000);
    QCOMPARE(hamdrm.picture().size(), QSize(320, 240));
    QCOMPARE(hamdrm.pictureInfo().value(QStringLiteral("error")).toString(), QString());
    QVERIFY(!hamdrm.pictureInfo().value(QStringLiteral("partial")).toBool());
    QCOMPARE(hamdrm.state().value(QStringLiteral("droppedS")).toDouble(), 0.0);
    QCOMPARE(hamdrm.state().value(QStringLiteral("mode")).toString(), QStringLiteral("A"));
    // The strip grew: fewer received at the beginning than at the end.
    QVERIFY(strips.size() >= 3);
    QVERIFY(strips.first().count(QLatin1Char('1')) < strips.last().count(QLatin1Char('1')));

    // Named by us, content as sent, in the list under the same path.
    const QStringList files = picturesIn(dir);
    QCOMPARE(files.size(), 1);
    static const QRegularExpression name(QStringLiteral("^\\d{8}_\\d{6}UTC_10489980kHz(_[A-Z0-9-]+)?\\.jp2$"));
    QVERIFY2(name.match(files.first()).hasMatch(), qPrintable(files.first()));
    QFile saved(dir.filePath(QStringLiteral("HamDRM/")) + files.first());
    QFile sent(QStringLiteral(STYXMTR_TEST_DIR "/data/sstv/received.jp2"));
    QVERIFY(saved.open(QIODevice::ReadOnly) && sent.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), sent.readAll());
    const QVariantMap entry = hamdrm.received().first().toMap();
    QCOMPARE(entry.value(QStringLiteral("path")), hamdrm.pictureInfo().value(QStringLiteral("path")));
    QVERIFY(std::abs(entry.value(QStringLiteral("utc")).toDateTime().secsTo(QDateTime::currentDateTimeUtc())) < 60);

    // From the list, and a damaged file there does no harm.
    QFile broken(dir.filePath(QStringLiteral("HamDRM/20200101_000000UTC_14233kHz_DL1EGL.jp2")));
    QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("no picture") > 0);
    broken.close();
    hamdrm.refresh();
    QCOMPARE(hamdrm.received().size(), 2);
    const QVariantMap old = hamdrm.received().last().toMap();
    QCOMPARE(old.value(QStringLiteral("callsign")).toString(), QStringLiteral("DL1EGL"));
    hamdrm.show(old.value(QStringLiteral("path")).toString());
    QTRY_COMPARE(hamdrm.pictureInfo().value(QStringLiteral("error")).toString(), QStringLiteral("damaged"));
    QVERIFY(hamdrm.pictureInfo().value(QStringLiteral("empty")).toBool());
    hamdrm.show(entry.value(QStringLiteral("path")).toString());
    QTRY_COMPARE(hamdrm.picture().size(), QSize(320, 240));
    hamdrm.stop();
    QVERIFY(!hamdrm.running());
}

// Two stations miss different parts of a picture, ask for them, and one repetition
// serves both. All of it over the audio, and nothing goes out without a click.
void TstApp::hamdrmFillsGapsOnRequest() {
    QSettings().remove(QStringLiteral("hamdrm"));
    struct Node {
        explicit Node(const char* callsign)
            : station{true, true, false, QStringLiteral("USB-D"), QLatin1String(callsign), 10'489'600'000.0, 900} {
            hamdrm.setFrequencySource([this] { return station.frequencyHz; });
            hamdrm.setFolderSource([this] { return dir.path(); });
            hamdrm.setSender({[this] { return station; },
                              [this](std::vector<std::int16_t> pcm) {
                                  sent.push_back(std::move(pcm));
                                  return true;
                              },
                              [] {}, [] { return 1.0; }, [](const QString&) {}});
            hamdrm.start();
        }
        QString now(const char* key) const { return hamdrm.sending().value(QLatin1String(key)).toString(); }
        int missing() const { return hamdrm.state().value(QStringLiteral("missing")).toInt(); }
        QTemporaryDir dir;
        app::HamDrm::Station station;
        std::vector<std::vector<std::int16_t>> sent;
        app::HamDrm hamdrm;
    };
    // 16 to 48 kHz; from `hole` on three seconds are lost.
    const auto onAir = [](const std::vector<std::int16_t>& pcm, double hole) {
        std::string out;
        for (std::size_t i = 0; i < pcm.size() + 32'000; ++i) {
            const double t = double(i) / 16'000.0;
            const bool there = i + 1 < pcm.size() && (hole < 0.0 || t < hole || t > hole + 3.0);
            for (int k = 0; k < 3; ++k) {
                const auto v = there ? std::int16_t(pcm[i] + (pcm[i + 1] - pcm[i]) * k / 3) : std::int16_t(0);
                char bytes[2];
                std::memcpy(bytes, &v, 2);
                out.append(bytes, 2);
            }
        }
        return out;
    };
    Node a("DL1AAA");
    Node b("DL2BBB");
    Node c("DL3CCC");
    a.hamdrm.setTxFormat(QStringLiteral("rs"), 0);
    a.hamdrm.addSendFiles({QUrl::fromLocalFile(pictureFile(a.dir, "bild.png", {900, 600}))});
    QTRY_COMPARE(a.hamdrm.sendInfo().value(QStringLiteral("problem")).toString(), QString());
    QTRY_VERIFY(!a.hamdrm.sendInfo().value(QStringLiteral("preparing")).toBool());
    a.hamdrm.send();
    QTRY_COMPARE(a.sent.size(), std::size_t(1));
    a.hamdrm.played(true);
    QCOMPARE(a.now("phase"), QString());
    const double length = double(a.sent[0].size()) / 16'000.0;
    QVERIFY(length > 35.0);

    b.hamdrm.requestMissing(); // nothing heard, nothing to ask for
    play(b.hamdrm, onAir(a.sent[0], length - 12.0));
    play(c.hamdrm, onAir(a.sent[0], length - 9.0));
    // The holes are near the end: the run-in repeats what comes first.
    QTRY_VERIFY2(b.missing() > 0 && c.missing() > 0,
                 qPrintable(QStringLiteral("%1 %2, %3 s").arg(b.missing()).arg(c.missing()).arg(length)));
    QVERIFY(b.sent.empty() && b.hamdrm.received().isEmpty());

    // Without a click only with the tick, on the frequency of the picture, twice at most.
    const std::string quiet(48'000, '\0');
    const auto pending = [&] { return b.hamdrm.state().value(QStringLiteral("autoS")).toInt(); };
    const auto listens = [&](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            play(b.hamdrm, quiet);
            QTest::qWait(50);
        }
    };
    QVERIFY(!b.hamdrm.autoRequest()); // off after every start
    b.hamdrm.setAutoTiming({0.3, 0.1, 1.0});
    listens(600);
    QVERIFY(b.sent.empty() && pending() == 0);
    b.station.frequencyHz += 1'000.0; // tuned away meanwhile
    b.hamdrm.setAutoRequest(true);
    listens(600);
    QVERIFY(b.sent.empty() && pending() == 0);
    b.station.frequencyHz -= 1'000.0;
    listens(150);
    QVERIFY(pending() > 0);
    b.hamdrm.cancelAutoRequest(); // Stop
    listens(600);
    QVERIFY(b.sent.empty() && pending() == 0);
    b.hamdrm.setAutoRequest(false);
    b.hamdrm.setAutoRequest(true);
    listens(800);
    QCOMPARE(b.sent.size(), std::size_t(1));
    QCOMPARE(b.now("kind"), QStringLiteral("request"));
    b.hamdrm.played(true);
    listens(600); // the answer may still come
    QCOMPARE(b.sent.size(), std::size_t(1));
    play(b.hamdrm, onAir(a.sent[0], -1.0).substr(0, 960'000)); // ten seconds it has already
    listens(800); // and later still after another signal
    QCOMPARE(b.sent.size(), std::size_t(1));
    listens(1'500);
    QCOMPARE(b.sent.size(), std::size_t(2));
    b.hamdrm.played(true);
    listens(2'000);
    QCOMPARE(b.sent.size(), std::size_t(2));
    b.hamdrm.setAutoRequest(false);
    b.sent.clear();

    // Asking takes the mode for data, too.
    b.station.mode = QStringLiteral("USB");
    b.hamdrm.requestMissing();
    QCOMPARE(b.now("phase"), QString());
    b.station.mode = QStringLiteral("USB-D");
    b.hamdrm.requestMissing();
    QTRY_COMPARE(b.sent.size(), std::size_t(1));
    QCOMPARE(b.now("kind"), QStringLiteral("request"));
    b.hamdrm.played(true);
    QCOMPARE(b.now("phase"), QString());
    c.hamdrm.requestMissing();
    QTRY_COMPARE(c.sent.size(), std::size_t(1));
    c.hamdrm.played(true);

    play(a.hamdrm, onAir(b.sent[0], -1.0));
    QTRY_COMPARE(a.hamdrm.requests().size(), 1);
    // The other one hears it too: not its picture, and its own gap stays.
    const int before = c.missing();
    play(c.hamdrm, onAir(b.sent[0], -1.0));
    QTest::qWait(300);
    QCOMPARE(c.hamdrm.requests().size(), 0);
    QCOMPARE(c.missing(), before);
    QCOMPARE(c.hamdrm.state().value(QStringLiteral("rejected")).toString(), QString());
    play(a.hamdrm, onAir(c.sent[0], -1.0));
    const auto asked = [&](const char* key) { return a.hamdrm.requests().value(0).toMap().value(QLatin1String(key)); };
    QTRY_COMPARE(asked("callsigns").toString(), QStringLiteral("DL2BBB, DL3CCC"));
    QCOMPARE(asked("name").toString(), QStringLiteral("bild.png"));
    QVERIFY(asked("missing").toInt() > before && asked("missing").toInt() <= before + b.missing());
    QCOMPARE(a.sent.size(), std::size_t(1)); // no answer by itself

    const double promised = asked("seconds").toDouble();
    a.hamdrm.resend();
    QTRY_COMPARE(a.sent.size(), std::size_t(2));
    QCOMPARE(a.now("kind"), QStringLiteral("resend"));
    QVERIFY(std::abs(double(a.sent[1].size()) / 16'000.0 - promised) < 0.01);
    QVERIFY(a.sent[1].size() < a.sent[0].size());
    a.hamdrm.played(true);
    QCOMPARE(a.now("phase"), QString());
    QVERIFY(a.hamdrm.requests().isEmpty());
    a.hamdrm.resend(); // nobody asks any more
    QCOMPARE(a.now("phase"), QString());

    for (Node* node : {&b, &c}) {
        play(node->hamdrm, onAir(a.sent[1], -1.0));
        QTRY_COMPARE_WITH_TIMEOUT(node->hamdrm.received().size(), 1, 20'000);
        QCOMPARE(node->hamdrm.picture().size(), QSize(320, 213));
        QTRY_COMPARE(node->missing(), 0);
    }

    // Sent again without a click only with the tick, on the frequency of the picture, and
    // three times at most. The two requests take turns, as they differ in their number.
    const auto resendIn = [&] { return a.hamdrm.state().value(QStringLiteral("autoResendS")).toInt(); };
    const auto waits = [&](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            play(a.hamdrm, quiet);
            QTest::qWait(50);
        }
    };
    std::size_t out = a.sent.size();
    QVERIFY(!a.hamdrm.autoResend()); // off after every start
    a.hamdrm.setAutoTiming({0.3, 0.1, 1.0, 0.5});
    play(a.hamdrm, onAir(b.sent[0], -1.0));
    QTRY_COMPARE(a.hamdrm.requests().size(), 1);
    waits(900);
    QVERIFY(a.sent.size() == out && resendIn() == 0);
    a.station.frequencyHz += 1'000.0; // tuned away meanwhile
    a.hamdrm.setAutoResend(true);
    waits(900);
    QVERIFY(a.sent.size() == out && resendIn() == 0);
    a.station.frequencyHz -= 1'000.0;
    waits(150);
    QVERIFY(resendIn() > 0);
    a.hamdrm.cancelAutoResend(); // Stop
    waits(900);
    QVERIFY(a.sent.size() == out && resendIn() == 0);
    QCOMPARE(a.hamdrm.requests().size(), 1); // still there for a click
    a.hamdrm.setAutoResend(false);
    a.hamdrm.setAutoResend(true);
    for (int i = 0; i < app::HamDrm::kMaxAutoResends; ++i) {
        if (i > 0) {
            play(a.hamdrm, onAir(i % 2 == 1 ? c.sent[0] : b.sent[0], -1.0));
            QTRY_COMPARE(a.hamdrm.requests().size(), 1);
        }
        waits(1'000);
        QCOMPARE(a.sent.size(), ++out);
        QCOMPARE(a.now("kind"), QStringLiteral("resend"));
        a.hamdrm.played(true);
        QVERIFY(a.hamdrm.requests().isEmpty());
    }
    play(a.hamdrm, onAir(c.sent[0], -1.0));
    QTRY_COMPARE(a.hamdrm.requests().size(), 1);
    waits(1'000);
    QCOMPARE(a.sent.size(), out);

    // Stopped while sending: not once more.
    a.hamdrm.setAutoResend(false);
    a.hamdrm.setAutoResend(true);
    waits(1'000);
    QCOMPARE(a.sent.size(), ++out);
    a.hamdrm.stopSending();
    a.hamdrm.played(false);
    waits(1'000);
    QCOMPARE(a.sent.size(), out);
}

// What is no picture is not kept; the own transmission does not go in at all.
void TstApp::hamdrmKeepsOnlyPicturesOfOthers() {
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    hamdrm.setFolderSource([&] { return dir.path(); });
    hamdrm.start();
    hamdrm.setTransmitting(true);
    play(hamdrm, receiveAudio("a25q64n_rs2.wav"));
    QTest::qWait(500);
    QCOMPARE(hamdrm.received().size(), 0);
    QCOMPARE(hamdrm.state().value(QStringLiteral("segments")).toString(), QString());
    hamdrm.setTransmitting(false);
    QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);

    play(hamdrm, receiveAudio("b25q64n_s.wav"));
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm.state().value(QStringLiteral("rejected")).toString(),
                              QStringLiteral("b25q64n_s.bin"), 20'000);
    QVERIFY(picturesIn(dir).isEmpty());
}

// The own transmission back from the satellite: shown, but neither stored nor listed; a
// picture of another station with gaps is there again afterwards and can be asked for.
void TstApp::hamdrmMonitorsItself() {
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    app::HamDrm::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                                 0};
    std::vector<std::vector<std::int16_t>> sent;
    hamdrm.setFolderSource([&] { return dir.path(); });
    hamdrm.setSender({[&] { return station; },
                      [&](std::vector<std::int16_t> pcm) {
                          sent.push_back(std::move(pcm));
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    const auto state = [&](const char* key) { return hamdrm.state().value(QLatin1String(key)); };
    const auto info = [&](const char* key) { return hamdrm.pictureInfo().value(QLatin1String(key)); };
    const auto onAir = [](const std::vector<std::int16_t>& pcm) {
        std::string out;
        for (std::size_t i = 0; i + 1 < pcm.size(); ++i) {
            for (int k = 0; k < 3; ++k) {
                const auto v = std::int16_t(pcm[i] + (pcm[i + 1] - pcm[i]) * k / 3);
                char bytes[2];
                std::memcpy(bytes, &v, 2);
                out.append(bytes, 2);
            }
        }
        return out;
    };
    const std::string silence(std::size_t(2) * 48'000, '\0');
    // One transmission heard while it goes out, with the delay of the satellite.
    const auto transmitted = [&] {
        const std::size_t before = sent.size();
        hamdrm.setSendChecked(0, true); // lost with the transmission before
        if (!QTest::qWaitFor([&] { return !hamdrm.sendInfo().value(QStringLiteral("preparing")).toBool(); }, 20'000)) {
            return false;
        }
        hamdrm.send();
        if (!QTest::qWaitFor([&] { return sent.size() == before + 1; }, 20'000)) {
            return false;
        }
        hamdrm.setTransmitting(true);
        play(hamdrm, silence.substr(0, 24'000) + onAir(sent.back()));
        hamdrm.setTransmitting(false);
        play(hamdrm, silence.substr(0, 48'000));
        hamdrm.played(true);
        QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);
        play(hamdrm, silence);
        return true;
    };
    hamdrm.addSendFiles({QUrl::fromLocalFile(pictureFile(dir, "bild.png", {900, 600}))});
    QTRY_VERIFY(!hamdrm.sendInfo().value(QStringLiteral("preparing")).toBool());
    hamdrm.start();
    QVERIFY(!hamdrm.monitor()); // off as delivered
    QVERIFY(transmitted());
    QVERIFY(hamdrm.picture().isNull() && !state("own").toBool());

    hamdrm.setMonitor(true);
    QVERIFY(app::HamDrm().monitor()); // remembered
    station.frequencyHz = 145'500'000.0; // no satellite, no duplex
    QVERIFY(transmitted());
    QVERIFY(hamdrm.picture().isNull());

    station.frequencyHz = 10'489'600'000.0;
    QVERIFY(transmitted());
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm.picture().size(), QSize(320, 213), 20'000);
    QTRY_VERIFY(!state("own").toBool()); // over, but still to be read
    QVERIFY(info("own").toBool() && !info("partial").toBool());
    QVERIFY(state("done").toBool()); // with RS1 before the last segment is in
    QVERIFY(state("total").toInt() > 0 && state("snrDb").toDouble() > 20.0);
    QCOMPARE(state("missing").toInt(), 0);
    QVERIFY(hamdrm.received().isEmpty() && picturesIn(dir).isEmpty());

    // Its S/N gives the recommendation; another power or band makes it void.
    const auto advice = [&](const char* key) { return hamdrm.advice().value(QLatin1String(key)); };
    QCOMPARE(advice("state").toString(), QStringLiteral("known"));
    QVERIFY(advice("snrDb").toDouble() > 20.0);
    QCOMPARE(advice("qam").toInt(), 64);
    QVERIFY(!advice("fits").toBool());
    const QVariantMap format = hamdrm.txFormat();
    hamdrm.applyAdvice();
    QVERIFY(advice("fits").toBool());
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("qam")).toInt(), 64);
    for (const char* key : {"mode", "qam", "rs"}) {
        hamdrm.setTxFormat(QLatin1String(key), format.value(QLatin1String(key)));
    }
    station.frequencyHz += 5'000.0; // still the satellite
    hamdrm.stationChanged();
    QCOMPARE(advice("state").toString(), QStringLiteral("known"));
    station.frequencyHz -= 5'000.0;
    station.power = QStringLiteral("0|50");
    hamdrm.stationChanged();
    QCOMPARE(advice("state").toString(), QStringLiteral("unknown"));
    station.frequencyHz = 145'500'000.0;
    hamdrm.stationChanged();
    QVERIFY(advice("state").toString().isEmpty());
    station.frequencyHz = 10'489'600'000.0;
    hamdrm.stationChanged();

    // The own message is in the list once, as the own one.
    hamdrm.sendMessage(QStringLiteral("73"));
    QTRY_COMPARE(sent.size(), std::size_t(4));
    hamdrm.setTransmitting(true);
    play(hamdrm, onAir(sent.back()));
    hamdrm.played(true);
    hamdrm.setTransmitting(false);
    play(hamdrm, silence);
    QTRY_VERIFY(state("file").toBool() && state("done").toBool());
    QCOMPARE(hamdrm.messages().size(), qsizetype(1));
    QVERIFY(hamdrm.messages().first().toMap().value(QStringLiteral("own")).toBool());
    QVERIFY(hamdrm.received().isEmpty());

    // Half a picture of another station, then an own transmission: the half one is back.
    QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);
    const std::string other = receiveAudio("a25q64n_rs2.wav");
    QVERIFY(!other.empty());
    play(hamdrm, other.substr(0, other.size() / 2) + silence);
    QTRY_VERIFY(state("missing").toInt() > 0);
    QVERIFY(!info("own").toBool());
    const int missing = state("missing").toInt();
    const QString segments = state("segments").toString();
    QVERIFY(transmitted());
    QTRY_VERIFY(!info("own").toBool());
    QCOMPARE(state("missing").toInt(), missing);
    QTRY_COMPARE(state("segments").toString(), segments);
    // A request is not monitored, so the picture it is about stays.
    hamdrm.requestMissing();
    QTRY_COMPARE(hamdrm.sending().value(QStringLiteral("kind")).toString(), QStringLiteral("request"));
    QTRY_COMPARE(sent.size(), std::size_t(6));
    hamdrm.setTransmitting(true);
    play(hamdrm, onAir(sent.back()));
    QVERIFY(!info("own").toBool() && !state("own").toBool());
    QVERIFY(hamdrm.requests().isEmpty());
    hamdrm.setTransmitting(false);
    hamdrm.played(true);
    hamdrm.stop();
    QSettings().remove(QStringLiteral("hamdrm"));
}

// What the recommendation says at which S/N, and nothing from the air in a path.
void TstApp::hamdrmNamesFilesItself() {
    const auto said = [](double snrDb) {
        const app::HamDrm::Advice a = app::HamDrm::adviseFor(snrDb);
        return QStringLiteral("%1 RS%2 %3 %4").arg(a.qam).arg(a.rs).arg(a.weak).arg(a.nextQam);
    };
    QCOMPARE(said(-2.0), QStringLiteral("4 RS2 1 16"));
    QCOMPARE(said(7.9), QStringLiteral("4 RS2 1 16"));
    QCOMPARE(said(8.0), QStringLiteral("4 RS1 0 16"));
    QCOMPARE(said(13.9), QStringLiteral("4 RS1 0 16"));
    QCOMPARE(said(14.0), QStringLiteral("16 RS1 0 64"));
    QCOMPARE(said(19.0), QStringLiteral("64 RS1 0 0"));
    QVERIFY(std::abs(app::HamDrm::adviseFor(9.8).missingDb - 4.2) < 0.01);

    const QDateTime utc(QDate(2026, 12, 23), QTime(14, 5, 9), QTimeZone::UTC);
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QStringLiteral("dl1egl/p"), QStringLiteral("jpg")),
             QStringLiteral("20261223_140509UTC_14233kHz_DL1EGL-P.jpg"));
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QStringLiteral("..\\..\\x:y"), QStringLiteral("png")),
             QStringLiteral("20261223_140509UTC_14233kHz_X-Y.png"));
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QString(), QStringLiteral("jp2")),
             QStringLiteral("20261223_140509UTC_14233kHz.jp2"));
    // Files: the fixed list, and content that fits.
    using namespace app::datafile;
    const auto bytes = [](const char* text) { return std::vector<std::uint8_t>(text, text + std::strlen(text)); };
    QCOMPARE(extensionOf(QStringLiteral("..\\Log.2026.ADI")), QStringLiteral("adi"));
    for (const char* name : {"a.exe", "a.txt.exe", "a.html", "a.lz", "txt", ".", ""}) {
        QCOMPARE(extensionOf(QLatin1String(name)), QString());
    }
    QVERIFY(fits(QStringLiteral("pdf"), bytes("%PDF-1.4 ...")));
    QVERIFY(!fits(QStringLiteral("pdf"), bytes("MZ no PDF")));
    QVERIFY(fits(QStringLiteral("txt"), bytes("73")));
    QVERIFY(!fits(QStringLiteral("txt"), {'M', 'Z', 0, 1}));
    QVERIFY(!fits(QStringLiteral("txt"), {}));
    QVERIFY(!fits(QStringLiteral("exe"), bytes("73")));
    QVERIFY(!fits(QStringLiteral("txt"), std::vector<std::uint8_t>(kMaxBytes + 1, 'a')));
}

// A short text from one station to the other, and one from EasyPal.
void TstApp::hamdrmExchangesMessages() {
    using namespace app::datafile;
    // Windows-1252 as long as it goes, as EasyPal needs it, otherwise UTF-8; both are read.
    const QString german = QStringLiteral("Grüße ÄÖß 73 €");
    QCOMPARE(encodeText(german).size(), std::size_t(german.size()));
    QCOMPARE(decodeText(encodeText(german), 100), german);
    const QString polish = QStringLiteral("Dziękuję, żegnaj");
    QVERIFY(encodeText(polish).size() > std::size_t(polish.size()));
    QCOMPARE(decodeText(encodeText(polish), 100), polish);
    // From the air: no control characters, nothing that turns the text around, no more than allowed.
    QCOMPARE(decodeText({'a', 7, '\r', '\n', 'b', 0xE2, 0x80, 0xAE, 'c'}, 100), QStringLiteral("a b c"));
    QCOMPARE(decodeText(std::vector<std::uint8_t>(900, 'x'), 50).size(), qsizetype(50));

    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir to;
    app::HamDrm::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                                 300};
    std::vector<std::vector<std::int16_t>> played;
    app::HamDrm sender;
    sender.setSender({[&] { return station; },
                      [&](std::vector<std::int16_t> pcm) {
                          played.push_back(std::move(pcm));
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    const QSignalSpy sent(&sender, &app::HamDrm::messageSent);
    const auto phase = [&] { return sender.sending().value(QStringLiteral("phase")).toString(); };
    const auto first = [](const app::HamDrm& h) { return h.messages().constFirst().toMap(); };

    // Not without text, nor in the wrong mode.
    QCOMPARE(sender.messageSeconds(QStringLiteral("  ")), 0.0);
    sender.sendMessage(QStringLiteral(" \n "));
    station.mode = QStringLiteral("USB");
    sender.sendMessage(german);
    QCOMPARE(phase(), QString());
    station.mode = QStringLiteral("USB-D");

    // Broken off: it is not among the messages.
    sender.sendMessage(german);
    QTRY_COMPARE(phase(), QStringLiteral("sending"));
    QCOMPARE(sender.sending().value(QStringLiteral("kind")).toString(), QStringLiteral("message"));
    sender.stopSending();
    sender.played(false);
    QVERIFY(sender.messages().isEmpty() && sent.isEmpty());

    // Sent, with the duration that was announced.
    sender.sendMessage(german);
    QTRY_COMPARE(phase(), QStringLiteral("sending"));
    const double seconds = sender.sending().value(QStringLiteral("lengthS")).toDouble();
    QVERIFY(std::abs(seconds - sender.messageSeconds(german)) < 0.5);
    sender.played(true);
    QCOMPARE(sent.size(), qsizetype(1));
    QCOMPARE(phase(), QString());
    QCOMPARE(first(sender).value(QStringLiteral("text")).toString(), german);
    QVERIFY(first(sender).value(QStringLiteral("own")).toBool());

    // At the other station: shown, and stored as a text file.
    app::HamDrm receiver;
    receiver.setFolderSource([&] { return to.path(); });
    receiver.start();
    std::string pcm;
    for (const std::int16_t v : played.back()) {
        for (int k = 0; k < 3; ++k) { // 16 to 48 kHz
            pcm.append(reinterpret_cast<const char*>(&v), 2);
        }
    }
    play(receiver, pcm + std::string(192'000, '\0'));
    QTRY_COMPARE_WITH_TIMEOUT(receiver.messages().size(), qsizetype(1), 20'000);
    QCOMPARE(first(receiver).value(QStringLiteral("text")).toString(), german);
    QCOMPARE(first(receiver).value(QStringLiteral("callsign")).toString(), QStringLiteral("DL1EGL"));
    QVERIFY(!first(receiver).value(QStringLiteral("own")).toBool());
    QTRY_COMPARE(receiver.received().size(), qsizetype(1));
    QCOMPARE(receiver.received().constFirst().toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("TXT"));
}

// The list of messages: three lines high, a scroll bar as soon as there are more, and
// back to the newest message with every new one, wherever it was scrolled to.
void TstApp::hamdrmMessageListFollows() {
    QQmlApplicationEngine engine;
    engine.loadData(R"(
import QtQuick
import QtQuick.Window
import StyxMTR
Window {
    width: 800; height: 300; visible: true
    property QtObject source: QtObject {
        property var messages: []
        property var txFormat: ({})
        property int maxMessage: 200
        signal messageSent()
        function messageSeconds(text) { return 0 }
    }
    function add(text) {
        source.messages = [{ utc: new Date(), own: false, callsign: "DL1EGL", text: text }].concat(source.messages)
    }
    function addTwo() {
        source.messages = [{ utc: new Date(), own: true, callsign: "DL1EGL", text: "own" },
                           { utc: new Date(), own: false, callsign: "EA8/DL1EGL/P", text: "other" }]
    }
    FileModemMessages { width: 800; modem: source; prefix: "hamdrm"; sendHint: ""; idle: true; clock: (s) => "" }
})");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    QQuickItem* list = findItem(window->contentItem(), QStringLiteral("hamdrmMessageList"));
    QVERIFY(list != nullptr);
    const auto number = [&](const char* name) { return list->property(name).toDouble(); };
    const auto add = [&](const QString& text) {
        QMetaObject::invokeMethod(window, "add", Q_ARG(QVariant, QVariant(text)));
    };
    for (int n = 1; n <= 3; ++n) {
        add(QStringLiteral("Nachricht %1").arg(n));
    }
    QTRY_VERIFY(number("contentHeight") > 0.0);
    QTRY_COMPARE(number("count"), 3.0);
    // Three single lines fit, a fourth does not.
    const double lineHeight = number("contentHeight") / 3.0;
    QVERIFY(number("contentHeight") <= list->height());
    QVERIFY(list->height() < 4.0 * lineHeight);
    auto* bar = QQmlProperty(list, QStringLiteral("ScrollBar.vertical"), qmlContext(list)).read().value<QQuickItem*>();
    QVERIFY(bar != nullptr);
    QCOMPARE(bar->property("policy").toInt(), 0); // as needed
    for (int n = 4; n <= 20; ++n) {
        add(QStringLiteral("Nachricht %1").arg(n));
    }
    QTRY_COMPARE(bar->property("policy").toInt(), 2); // always on
    QTRY_VERIFY(bar->isVisible());
    const auto top = [&] { return number("contentY") - number("originY"); };
    QTRY_COMPARE(top(), 0.0);
    QMetaObject::invokeMethod(list, "positionViewAtEnd");
    QTRY_VERIFY(top() > 5.0 * lineHeight);
    add(QStringLiteral("die neueste"));
    QTRY_COMPARE(top(), 0.0);

    // An own message carries the own callsign, and the texts stand below each other
    // whatever the length of the callsigns.
    QMetaObject::invokeMethod(window, "addTwo");
    QTRY_COMPARE(number("count"), 2.0);
    const auto row = [&](int index, const QString& name) {
        QQuickItem* entry = nullptr;
        QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, entry), Q_ARG(int, index));
        return entry != nullptr ? findItem(entry, name) : nullptr;
    };
    const QString head = QStringLiteral("hamdrmMessageHead");
    const QString body = QStringLiteral("hamdrmMessageBody");
    QTRY_VERIFY(row(0, body) != nullptr && row(1, body) != nullptr);
    QVERIFY(row(0, head)->property("text").toString().endsWith(QStringLiteral(" UTC  DL1EGL")));
    QVERIFY(row(1, head)->property("text").toString().endsWith(QStringLiteral(" UTC  EA8/DL1EGL/P")));
    // The longest callsign fits; only then the layout is done.
    QTRY_VERIFY(row(1, head)->width() >= row(1, head)->implicitWidth() &&
                row(0, head)->width() >= row(1, head)->implicitWidth());
    QTRY_VERIFY(!row(1, head)->property("truncated").toBool());
    QTRY_COMPARE(row(0, body)->x(), row(1, body)->x());
}

// The largest size, 1280 pixels: a photo full of detail comes back complete in 16-QAM,
// and in 4-QAM the PTT timer as delivered (5 minutes) keeps it from being sent.
void TstApp::hamdrmSendsLargePictures() {
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    QImage photo(1'920, 1'280, QImage::Format_RGB32);
    std::uint32_t noise = 1;
    for (int y = 0; y < photo.height(); ++y) {
        for (int x = 0; x < photo.width(); ++x) {
            noise = noise * 1'664'525U + 1'013'904'223U;
            const int v = int(noise >> 25U);
            photo.setPixel(x, y, qRgb((x / 16 + v) & 255, (y / 8 + v) & 255, ((x + y) / 16 + v) & 255));
        }
    }
    const QString path = dir.filePath(QStringLiteral("photo.png"));
    QVERIFY(photo.save(path));
    app::HamDrm hamdrm;
    std::vector<std::int16_t> pcm;
    hamdrm.setSender({[] {
                          return app::HamDrm::Station{
                              true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                              300};
                      },
                      [&](std::vector<std::int16_t> samples) {
                          pcm = std::move(samples);
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    const auto info = [&](const char* key) { return hamdrm.sendInfo().value(QLatin1String(key)); };
    for (const int size : {854, 960, 1'024, 1'280}) {
        hamdrm.setTxFormat(QStringLiteral("size"), size);
        QCOMPARE(hamdrm.txFormat().value(QStringLiteral("size")).toInt(), size);
    }
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("size")).toInt(), 1'280);
    hamdrm.setTxFormat(QStringLiteral("size"), 1'281); // does not exist
    QCOMPARE(hamdrm.txFormat().value(QStringLiteral("size")).toInt(), 1'280);
    hamdrm.addSendFiles({QUrl::fromLocalFile(path)});
    QTRY_VERIFY(!info("preparing").toBool() && info("count").toInt() == 1);
    qInfo("1280 px: 4-QAM %.0f s", info("seconds").toDouble());
    QVERIFY(info("seconds").toDouble() > 300.0);
    QCOMPARE(info("problem").toString(), QStringLiteral("tooLong"));
    hamdrm.setTxFormat(QStringLiteral("qam"), 16);
    qInfo("1280 px: 16-QAM %.0f s", info("seconds").toDouble());
    QCOMPARE(info("problem").toString(), QString());
    hamdrm.send();
    QTRY_VERIFY_WITH_TIMEOUT(!pcm.empty(), 30'000);
    QSize size;
    dsp::hamdrm::Receiver receiver(16'000);
    receiver.onFile([&](const dsp::hamdrm::File& file) { size = app::sstvimage::decode(file.data).image.size(); });
    std::vector<float> audio(pcm.size() + 32'000, 0.0F);
    std::transform(pcm.begin(), pcm.end(), audio.begin(), [](std::int16_t v) { return float(v) / 32'768.0F; });
    receiver.feed(audio.data(), audio.size());
    QCOMPARE(size, QSize(1'280, 853));
    hamdrm.played(true);
    QSettings().remove(QStringLiteral("hamdrm"));
}

// One file of every kind from the disk over the audio to the disk of the other
// station, byte for byte. What is not on the list or does not fit stays here.
void TstApp::hamdrmSendsFiles() {
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir from;
    const QTemporaryDir to;
    const auto write = [&](const char* name, const QByteArray& content) {
        const QString path = from.filePath(QLatin1String(name));
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() ? path : QString();
    };
    const std::vector<std::pair<QString, QByteArray>> good{
        {write("gruß.txt", "Grüße aus JO31\r\n"), "Grüße aus JO31\r\n"},
        {write("log.adi", "<CALL:6>DL1EGL<EOR>\n"), "<CALL:6>DL1EGL<EOR>\n"},
        {write("liste.CSV", "call;loc\nDL1EGL;JO31\n"), "call;loc\nDL1EGL;JO31\n"},
        {write("weg.gpx", "<gpx version=\"1.1\"/>"), "<gpx version=\"1.1\"/>"},
        {write("blatt.pdf", QByteArray("%PDF-1.4\n\0\x01\xFF", 12)), QByteArray("%PDF-1.4\n\0\x01\xFF", 12)}};
    app::HamDrm::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                                 900};
    std::vector<std::vector<std::int16_t>> played;
    app::HamDrm sender;
    sender.setSender({[&] { return station; },
                      [&](std::vector<std::int16_t> pcm) {
                          played.push_back(std::move(pcm));
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    const auto info = [&](const char* key) { return sender.sendInfo().value(QLatin1String(key)); };
    for (const QString& bad : {write("prog.exe", "MZ"), write("falsch.pdf", "MZ")}) {
        sender.addSendFiles({QUrl::fromLocalFile(bad)});
        QTRY_COMPARE(info("failed").toString(), QFileInfo(bad).fileName());
        QCOMPARE(info("problem").toString(), QStringLiteral("none"));
        sender.removeSendFile(0);
    }
    for (const auto& [path, content] : good) {
        sender.addSendFiles({QUrl::fromLocalFile(path)});
    }
    QTRY_VERIFY(!info("preparing").toBool());
    QCOMPARE(info("count").toInt(), 5);
    QCOMPARE(info("failed").toString(), QString());
    sender.send();
    for (std::size_t i = 1; i <= good.size(); ++i) {
        QTRY_COMPARE_WITH_TIMEOUT(played.size(), i, 10'000);
        sender.played(true);
    }

    app::HamDrm receiver;
    receiver.setFolderSource([&] { return to.path(); });
    receiver.start();
    for (std::size_t n = 0; n < good.size(); ++n) {
        std::string pcm;
        for (const std::int16_t v : played[n]) {
            for (int k = 0; k < 3; ++k) { // 16 to 48 kHz
                pcm.append(reinterpret_cast<const char*>(&v), 2);
            }
        }
        play(receiver, pcm + std::string(192'000, '\0'));
        QTRY_COMPARE_WITH_TIMEOUT(receiver.received().size(), qsizetype(n + 1), 20'000);
        const QVariantMap shown = receiver.pictureInfo();
        QVERIFY(shown.value(QStringLiteral("file")).toBool() && shown.value(QStringLiteral("empty")).toBool());
        QCOMPARE(shown.value(QStringLiteral("error")).toString(), QString());
        const QFileInfo stored(shown.value(QStringLiteral("path")).toString());
        QCOMPARE(stored.path(), QFileInfo(receiver.fileFolder()).absoluteFilePath());
        QCOMPARE(stored.suffix(), QFileInfo(good[n].first).suffix().toLower());
        QFile file(stored.filePath());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), good[n].second);
    }
    QStringList kinds;
    for (const QVariant& entry : receiver.received()) {
        QCOMPARE(entry.toMap().value(QStringLiteral("callsign")).toString(), QStringLiteral("DL1EGL"));
        kinds << entry.toMap().value(QStringLiteral("kind")).toString();
    }
    kinds.sort();
    QCOMPARE(kinds.join(QLatin1Char(' ')), QStringLiteral("ADI CSV GPX PDF TXT"));
    QVERIFY(picturesIn(to).isEmpty());
}

// The panel: mode, the pictures to send, the lists and the large window.
void TstApp::hamdrmPanelShowsLists() {
    resetUiSettings();
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1600, 1000);
    app::HamDrm* hamdrm = radio.hamdrm();
    hamdrm->setFolderSource([&] { return dir.path(); });
    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("hamdrmSection"));
    QVERIFY(section != nullptr);
    QMetaObject::invokeMethod(section, "toggled", Q_ARG(bool, true));
    QTRY_VERIFY(section->isVisible());
    QQuickItem* panel = findItem(section, QStringLiteral("hamdrmPanel"));
    QVERIFY(panel != nullptr);
    const auto item = [&](const char* name) { return findItem(panel, QLatin1String(name)); };

    // List and picture keep their width whatever the window has.
    const auto widths = [&] {
        QList<double> all;
        for (const char* name : {"hamdrmSendList", "hamdrmPicture"}) {
            const QQuickItem* box = item(name)->parentItem();
            const double right = box->mapToItem(panel, QPointF(box->width(), 0.0)).x();
            all << (right <= panel->width() ? box->width() : -right);
        }
        return all;
    };
    const QList<double> same(2, panel->property("columnWidth").toDouble());
    window->resize(window->minimumWidth(), 1000);
    QTest::qWait(200);
    const double narrow = panel->width();
    const auto right = [&](const char* name) {
        return item(name)->mapToItem(panel, QPointF(item(name)->width(), 0.0)).x();
    };
    QVERIFY(right("hamdrmSegments") <= narrow && right("hamdrmSegments") > right("hamdrmPicture"));
    // The information about the signal stands in the frame, between picture and segments.
    const auto infoInFrame = [&] {
        const double x = item("hamdrmSignal")->mapToItem(panel, QPointF()).x();
        const double y = item("hamdrmSignal")->mapToItem(panel, QPointF()).y();
        const QQuickItem* box = item("hamdrmPicture")->parentItem();
        const double boxTop = box->mapToItem(panel, QPointF()).y();
        return x > right("hamdrmPicture") && right("hamdrmSignal") < right("hamdrmSegments") - 12.0 && y > boxTop &&
               y < boxTop + box->height();
    };
    QTRY_VERIFY(infoInFrame());
    QTRY_COMPARE(widths(), same);
    window->resize(1600, 1000);
    QTRY_VERIFY(panel->width() > narrow + 100);
    QTRY_VERIFY(infoInFrame());
    QTRY_COMPARE(widths(), same);

    // Top and height of the frame around a list or the picture.
    const auto frame = [&](const char* name) {
        const QQuickItem* box = item(name)->parentItem();
        return QPointF(box->mapToItem(panel, QPointF()).y(), box->height());
    };
    // The messages: below the columns, with more room to the right of the picture.
    const auto corner = [&](const char* name) { return item(name)->mapToItem(panel, QPointF()); };
    window->resize(window->minimumWidth(), 1000);
    QTRY_VERIFY(corner("hamdrmMessages").y() > corner("hamdrmMonitor").y());
    QTRY_COMPARE(corner("hamdrmMessages").x(), 0.0);
    for (const int wide : {1'920, 3'440}) {
        window->resize(wide, 1000);
        QTRY_COMPARE(corner("hamdrmMessages").y(), 0.0);
        // The three frames stand equally far apart.
        const auto left = [&](const char* name) { return item(name)->parentItem()->mapToItem(panel, QPointF()).x(); };
        const double gap = left("hamdrmPicture") - left("hamdrmSendList") - same.first();
        QCOMPARE(gap, 12.0);
        QTRY_COMPARE(left("hamdrmMessageList") - left("hamdrmPicture") - same.first(), gap);
        QTRY_VERIFY(infoInFrame());
        QTRY_VERIFY(right("hamdrmMessages") <= panel->width());
        QVERIFY(item("hamdrmMessages")->width() >= 270.0 && item("hamdrmMessages")->width() <= 666.0);
        QVERIFY(right("hamdrmMessageSend") <= right("hamdrmMessages"));
        // The list is level with the picture and the list to send, and as high.
        QTRY_COMPARE(frame("hamdrmMessageList"), frame("hamdrmPicture"));
        QCOMPARE(frame("hamdrmMessageList"), frame("hamdrmSendList"));
        QTRY_COMPARE(widths(), same);
    }
    window->resize(1600, 1000);
    QTRY_COMPARE(widths(), same);

    // The list and the picture stand level, below their buttons.
    QTRY_COMPARE(frame("hamdrmSendList"), frame("hamdrmPicture"));
    const auto top = [&](const char* name) { return item(name)->mapToItem(panel, QPointF()).y(); };
    QVERIFY(top("hamdrmAdd") < top("hamdrmSendList") && top("hamdrmFolder") < top("hamdrmPicture"));
    QCOMPARE(item("hamdrmSend")->width(), same.first());
    QVERIFY(top("hamdrmMonitor") > top("hamdrmSend"));
    QCOMPARE(item("hamdrmMonitor")->mapToItem(panel, QPointF()).x(),
             item("hamdrmSend")->mapToItem(panel, QPointF()).x());
    // The segments stand in the frame, at its right edge.
    const QQuickItem* bar = item("hamdrmSegments");
    QCOMPARE(QPointF(bar->mapToItem(panel, QPointF()).y() - 4.0, bar->height() + 8.0), frame("hamdrmPicture"));
    QCOMPARE(right("hamdrmSegments") + 4.0,
             item("hamdrmPicture")->parentItem()->mapToItem(panel, QPointF()).x() + same.first());
    QVERIFY(top("hamdrmRequest") < top("hamdrmAutoRequest"));
    QVERIFY(top("hamdrmSend") > top("hamdrmSendList") && top("hamdrmReceive") > top("hamdrmPicture"));
    QCOMPARE(top("hamdrmReceive"), top("hamdrmRequest"));
    QVERIFY(right("hamdrmReceive") < right("hamdrmRequest"));
    // Folder puts the received pictures in the place of the picture, and back.
    QVERIFY(item("hamdrmPicture")->isVisible() && !item("hamdrmReceivedList")->isVisible());
    QMetaObject::invokeMethod(item("hamdrmFolder"), "clicked");
    QVERIFY(!item("hamdrmPicture")->isVisible() && item("hamdrmReceivedList")->isVisible());
    QTRY_COMPARE(frame("hamdrmReceivedList"), frame("hamdrmSendList"));
    QMetaObject::invokeMethod(item("hamdrmFolder"), "clicked");
    QVERIFY(item("hamdrmPicture")->isVisible() && !item("hamdrmReceivedList")->isVisible());

    // Two pictures to send, the second one unticked; everything is remembered.
    const auto mode = [](const app::HamDrm& h) { return h.txFormat().value(QStringLiteral("mode")).toString(); };
    QCOMPARE(mode(*hamdrm), QStringLiteral("A"));
    const QUrl first = QUrl::fromLocalFile(dir.filePath(QStringLiteral("QSL-Card.jpg")));
    const QUrl second = QUrl::fromLocalFile(dir.filePath(QStringLiteral("Testbild.png")));
    hamdrm->addSendFiles({first, second, first});
    QTRY_COMPARE(item("hamdrmSendList")->property("count").toInt(), 2);
    hamdrm->setSendChecked(1, false);
    hamdrm->setTxFormat(QStringLiteral("mode"), QStringLiteral("E"));
    // Repeat stands to the right of REQ Ack Auto, in the same row.
    const auto middle = [&](const char* name) { return top(name) + item(name)->height() / 2.0; };
    QVERIFY(qAbs(middle("hamdrmRepeat") - middle("hamdrmAutoResend")) <= 1.0);
    QVERIFY(item("hamdrmRepeat")->mapToItem(panel, QPointF()).x() > right("hamdrmAutoResend"));
    // Repeat begins with "off"; the box shows what counts and sets it.
    const auto repeatText = [&] {
        const auto* box = item("hamdrmRepeat")->findChild<QQuickItem*>(QStringLiteral("choiceBox"));
        return box->property("displayText").toString();
    };
    const QString off = repeatText();
    QVERIFY(!hamdrm->repeat());
    QVERIFY(!off.contains(QStringLiteral("min")));
    QMetaObject::invokeMethod(item("hamdrmRepeat"), "chosen", Q_ARG(QVariant, 10));
    QVERIFY(hamdrm->repeat());
    QCOMPARE(hamdrm->repeatMinutes(), 10);
    QTRY_COMPARE(repeatText(), QStringLiteral("10 min"));
    QMetaObject::invokeMethod(item("hamdrmRepeat"), "chosen", Q_ARG(QVariant, 0));
    QVERIFY(!hamdrm->repeat());
    QTRY_COMPARE(repeatText(), off);
    QMetaObject::invokeMethod(item("hamdrmRepeat"), "chosen", Q_ARG(QVariant, 10));
    QVERIFY(right("hamdrmRepeat") - item("hamdrmSend")->mapToItem(panel, QPointF()).x() <= same.first());
    {
        const app::HamDrm again;
        QVERIFY(again.repeat());
        QCOMPARE(again.repeatMinutes(), 10);
        QCOMPARE(mode(again), QStringLiteral("E"));
        QCOMPARE(again.sendFiles().size(), 2);
        QVERIFY(again.sendFiles().first().toMap().value(QStringLiteral("checked")).toBool());
        QVERIFY(!again.sendFiles().last().toMap().value(QStringLiteral("checked")).toBool());
    }

    // Each row shows its picture, a file its extension; a tick does not scroll the list.
    const auto rowOf = [&](const char* list, int index) {
        QQuickItem* found = nullptr;
        QMetaObject::invokeMethod(item(list), "itemAtIndex", Q_RETURN_ARG(QQuickItem*, found), Q_ARG(int, index));
        return found;
    };
    const auto preview = [&](const char* list, int index) {
        QQuickItem* line = rowOf(list, index);
        return line ? findItem(line, QStringLiteral("hamdrmPreview"))->property("image").value<QImage>().size()
                    : QSize();
    };
    {
        const QUrl photo = QUrl::fromLocalFile(pictureFile(dir, "Foto.png", {900, 600}));
        const QUrl text = QUrl::fromLocalFile(dir.filePath(QStringLiteral("Log.adi")));
        hamdrm->addSendFiles({photo, text});
        QQuickItem* list = item("hamdrmSendList");
        QTRY_COMPARE(list->property("count").toInt(), 4);
        QCOMPARE(list->height(), 140.0); // three rows of 46
        QMetaObject::invokeMethod(list, "positionViewAtEnd");
        QTRY_COMPARE(preview("hamdrmSendList", 2), QSize(180, 120));
        const QQuickItem* kind = findItem(rowOf("hamdrmSendList", 3), QStringLiteral("hamdrmPreviewKind"));
        QVERIFY(kind->isVisible());
        QCOMPARE(kind->property("text").toString(), QStringLiteral("ADI"));
        const double y = list->property("contentY").toDouble();
        QVERIFY(y > 0.0);
        hamdrm->setSendChecked(3, false);
        QTest::qWait(50);
        QCOMPARE(list->property("contentY").toDouble(), y);
        hamdrm->removeSendFile(3);
        hamdrm->removeSendFile(2);
        QTRY_COMPARE(list->property("count").toInt(), 2);
    }

    // Real clicks: on the name of the second one, then on Remove.
    const auto click = [&](const QQuickItem* target, double x) {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          target->mapToScene(QPointF(x, target->height() / 2.0)).toPoint());
    };
    const auto row = [&](int index) { return rowOf("hamdrmSendList", index); };
    QTRY_VERIFY(row(1) != nullptr);
    QVERIFY(!item("hamdrmRemove")->isEnabled());
    click(row(1), 60.0);
    QTRY_VERIFY(item("hamdrmRemove")->isEnabled());
    click(item("hamdrmRemove"), 20.0);
    QTRY_COMPARE(hamdrm->sendFiles().size(), 1);
    QCOMPARE(hamdrm->sendFiles().first().toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("QSL-Card.jpg"));
    hamdrm->addSendFiles({second});

    // Not ready to send: the panel says so and offers what is missing.
    QVERIFY(!item("hamdrmSend")->isEnabled());
    QVERIFY(!item("hamdrmSendNote")->property("text").toString().isEmpty());

    // A message needs a text and a station that can send.
    QVERIFY(item("hamdrmMessages")->isVisible());
    QVERIFY(!item("hamdrmMessageLength")->isVisible());
    item("hamdrmMessageText")->setProperty("text", QStringLiteral("599, danke für das Bild, 73"));
    QTRY_VERIFY(item("hamdrmMessageLength")->isVisible());
    QVERIFY(!item("hamdrmMessageSend")->isEnabled());

    // Nothing missing and nobody asking.
    QVERIFY(!item("hamdrmRequest")->isEnabled());
    QVERIFY(!item("hamdrmResend")->isVisible());
    QMetaObject::invokeMethod(item("hamdrmAutoRequest"), "toggled", Q_ARG(bool, true));
    QVERIFY(hamdrm->autoRequest());
    QVERIFY(!app::HamDrm().autoRequest()); // not remembered
    hamdrm->setAutoRequest(false);
    // Sending again without a click ends with the panel: its Stop has to be in sight.
    QVERIFY(top("hamdrmAutoResend") > top("hamdrmSend") && top("hamdrmMonitor") > top("hamdrmRepeat"));
    QMetaObject::invokeMethod(item("hamdrmAutoResend"), "toggled", Q_ARG(bool, true));
    QVERIFY(hamdrm->autoResend());
    QVERIFY(!app::HamDrm().autoResend()); // not remembered
    panel->setVisible(false);
    QVERIFY(!hamdrm->autoResend());
    panel->setVisible(true);

    // Receive, on from the start, off and on again: the picture is in the panel and in the
    // large window.
    QVERIFY(item("hamdrmPictureNote")->isVisible() && hamdrm->running());
    QMetaObject::invokeMethod(item("hamdrmReceive"), "clicked");
    QTRY_VERIFY(!hamdrm->running());
    QCOMPARE(item("hamdrmPictureNote")->property("text").toString(), QStringLiteral("Empfang nicht eingeschaltet."));
    QMetaObject::invokeMethod(item("hamdrmReceive"), "clicked");
    QTRY_VERIFY(hamdrm->running());
    QTRY_COMPARE(item("hamdrmPictureNote")->property("text").toString(), QStringLiteral("Noch nichts empfangen."));
    const std::string pcm = receiveAudio("a25q64n_rs2.wav");
    play(*hamdrm, pcm.substr(0, pcm.size() / 2));
    QTRY_VERIFY(item("hamdrmSegments")->property("segments").toString().contains(QLatin1Char('1')));
    QTRY_VERIFY(item("hamdrmFileCount")->property("text").toString().contains(QStringLiteral("Segment")));
    QVERIFY(item("hamdrmDetails")->isVisible());
    // All lines fit into the frame.
    const QQuickItem* lines = item("hamdrmDetails")->parentItem();
    QTRY_VERIFY(lines->implicitHeight() <= item("hamdrmInfo")->height());
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/hamdrm_receiving.png"));
    }
    play(*hamdrm, pcm.substr(pcm.size() / 2));
    QTRY_COMPARE_WITH_TIMEOUT(item("hamdrmReceivedList")->property("count").toInt(), 1, 20'000);
    QTRY_VERIFY(!item("hamdrmPictureNote")->isVisible());
    QMetaObject::invokeMethod(item("hamdrmFolder"), "clicked");
    QTRY_VERIFY(!preview("hamdrmReceivedList", 0).isEmpty());
    const QQuickItem* line = findItem(rowOf("hamdrmReceivedList", 0), QStringLiteral("hamdrmReceivedText"));
    QVERIFY(!line->property("truncated").toBool());
    QVERIFY(line->property("contentWidth").toDouble() <= line->width());
    if (const QString folder = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !folder.isEmpty()) {
        window->grabWindow().save(folder + QStringLiteral("/hamdrm_folder.png"));
    }
    click(rowOf("hamdrmReceivedList", 0), 80.0); // a choice leads back to the picture
    QTRY_VERIFY(item("hamdrmPicture")->isVisible() && !item("hamdrmReceivedList")->isVisible());
    // Complete before the last segment: no count any more, the strip is full.
    const auto note = [&] { return item("hamdrmFileNote")->property("text").toString(); };
    const auto count = [&] { return item("hamdrmFileCount")->property("text").toString(); };
    const auto strip = [&] { return item("hamdrmSegments")->property("segments").toString(); };
    QTRY_VERIFY(count().endsWith(QStringLiteral("vollständig")));
    QVERIFY(!item("hamdrmFileCount")->property("truncated").toBool());
    QCOMPARE(strip(), QString(hamdrm->state().value(QStringLiteral("total")).toInt(), QLatin1Char('1')));
    // An older picture from the list has its file name and no strip.
    const QString path = hamdrm->pictureInfo().value(QStringLiteral("path")).toString();
    const QString older = QFileInfo(path).dir().filePath(QStringLiteral("20260101_120000UTC_10489630kHz_DL0ABC.jp2"));
    QVERIFY(QFile::copy(path, older));
    hamdrm->show(older);
    QTRY_COMPARE(note(), QFileInfo(older).fileName());
    QVERIFY(strip().isEmpty() && count().isEmpty());
    hamdrm->show(path);
    QTRY_VERIFY(count().endsWith(QStringLiteral("vollständig")));
    auto* large = window->findChild<QQuickWindow*>(QStringLiteral("hamdrmWindow"));
    QVERIFY(large != nullptr && !large->isVisible());
    QMetaObject::invokeMethod(item("hamdrmLarge"), "clicked");
    QTRY_VERIFY(large->isVisible());
    if (!shots.isEmpty()) {
        window->resize(1600, 1300);
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/hamdrm.png"));
        large->grabWindow().save(shots + QStringLiteral("/hamdrm_window.png"));
    }
    large->close();
    QVERIFY(hamdrm->running()); // the window is only a view

    // The recommendation: only through the satellite, after a monitored own transmission.
    const auto text = [&](const char* name) { return item(name)->property("text").toString(); };
    QVERIFY(!item("hamdrmAdvice")->isVisible());
    app::HamDrm::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                                 0};
    hamdrm->setSender({[&] { return station; }, [](std::vector<std::int16_t>) { return true; }, [] {},
                       [] { return 1.0; }, [](const QString&) {}});
    QTRY_VERIFY(item("hamdrmAdviceMissing")->isVisible());
    QVERIFY(!item("hamdrmApply")->isVisible());
    hamdrm->setRepeat(false);
    hamdrm->setMonitor(true);
    QVERIFY(!item("hamdrmSendStrip")->isVisible());
    hamdrm->sendMessage(QStringLiteral("Test"));
    QTRY_COMPARE(hamdrm->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    // Its progress: the bar runs empty, a few bytes are not rounded to 0 kB.
    QTRY_VERIFY(item("hamdrmSendStrip")->isVisible());
    const auto boxesLeft = [&] {
        return item("hamdrmSendStrip")->property("segments").toString().count(QLatin1Char('1'));
    };
    QTRY_VERIFY(boxesLeft() > 0 && boxesLeft() < 32); // a second of it is out
    QVERIFY2(text("hamdrmSendBytes").startsWith(QStringLiteral("zu senden ")) &&
                 text("hamdrmSendBytes").endsWith(QStringLiteral(" Byte")),
             qPrintable(text("hamdrmSendBytes")));
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/hamdrm_sending.png"));
    }
    hamdrm->setTransmitting(true);
    play(*hamdrm, fromSatellite(10.0));
    hamdrm->setTransmitting(false);
    hamdrm->played(true);
    QTRY_VERIFY(!item("hamdrmSendStrip")->isVisible());
    QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);
    play(*hamdrm, std::string(96'000, '\0'));
    QTRY_VERIFY_WITH_TIMEOUT(item("hamdrmApply")->isVisible(), 20'000);
    QVERIFY(!item("hamdrmAdviceMissing")->isVisible());
    const double measured = hamdrm->advice().value(QStringLiteral("snrDb")).toDouble();
    QVERIFY2(std::abs(measured - 10.0) < 1.5, qPrintable(QString::number(measured)));
    QCOMPARE(text("hamdrmAdviceText"), QStringLiteral("Empfohlen: A, 4-QAM, RS1"));
    QVERIFY(text("hamdrmAdviceNext").startsWith(QStringLiteral("Für 16-QAM fehlen ")));
    for (const char* name : {"hamdrmAdviceSnr", "hamdrmAdviceText", "hamdrmAdviceNext"}) {
        QVERIFY2(!item(name)->property("truncated").toBool() &&
                     item(name)->property("contentWidth").toDouble() <= item(name)->width(),
                 name);
    }
    QVERIFY(right("hamdrmApply") < item("hamdrmSendList")->mapToItem(panel, QPointF()).x());
    QMetaObject::invokeMethod(item("hamdrmApply"), "clicked");
    QCOMPARE(mode(*hamdrm), QStringLiteral("A")); // was E
    QTRY_VERIFY(!item("hamdrmApply")->isVisible());
    QCOMPARE(text("hamdrmAdviceText"), QStringLiteral("Einstellung passt."));
    station.power = QStringLiteral("0|50");
    hamdrm->stationChanged();
    QTRY_VERIFY(item("hamdrmAdviceMissing")->isVisible());
    hamdrm->stop();
}

// Photo of the section for the manual (7.8), like manualShots: only with
// STYXMTR_MANUAL_SHOTS, language from STYXMTR_SHOT_LANG, light design. A picture made
// here arrives without RS and is caught at three quarters; no rig is connected.
void TstApp::manualShotHamdrm() {
    const QString shots = qEnvironmentVariable("STYXMTR_MANUAL_SHOTS");
    if (shots.isEmpty()) {
        QSKIP("nur mit STYXMTR_MANUAL_SHOTS");
    }
    QDir().mkpath(shots);
    resetUiSettings();
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    const auto card = [&](const char* name, const QString& text, const QColor& top, const QColor& bottom) {
        QImage image(640, 480, QImage::Format_RGB32);
        QPainter painter(&image);
        QLinearGradient sky(0, 0, 0, 480);
        sky.setColorAt(0, top);
        sky.setColorAt(1, bottom);
        painter.fillRect(image.rect(), sky);
        const QColor bars[] = {Qt::white, Qt::yellow, Qt::cyan, Qt::green, Qt::magenta, Qt::red, Qt::blue, Qt::black};
        for (int i = 0; i < 8; ++i) {
            painter.fillRect(i * 80, 380, 80, 100, bars[i]);
        }
        QFont font = painter.font();
        font.setPixelSize(110);
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(Qt::white);
        painter.drawText(QRect(0, 60, 640, 180), Qt::AlignCenter, text);
        font.setPixelSize(48);
        painter.setFont(font);
        painter.drawText(QRect(0, 250, 640, 80), Qt::AlignCenter, QStringLiteral("QO-100 \u00b7 HamDRM"));
        painter.end();
        const QString path = dir.filePath(QLatin1String(name));
        image.save(path);
        return path;
    };

    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->setFlag(Qt::WindowTransparentForInput); // no tooltip where the mouse happens to be
    window->resize(1920, 1000); // the messages to the right of the picture
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(theme && translations);
    theme->setProperty("choice", QStringLiteral("hell"));
    translations->setProperty("language", qEnvironmentVariable("STYXMTR_SHOT_LANG", QStringLiteral("de")));

    app::HamDrm* hamdrm = radio.hamdrm();
    const double hz = 10'489'600'000.0;
    hamdrm->setFrequencySource([hz] { return hz; });
    hamdrm->setSender(
        {[hz] {
             return app::HamDrm::Station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), hz, 300};
         },
         [](std::vector<std::int16_t>) { return true; }, [] {}, [] { return 0.0; }, [](const QString&) {}});
    // One picture from before in the list.
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("HamDRM")));
    QVERIFY(QFile::copy(card("alt.jpg", QStringLiteral("F4XYZ"), Qt::darkRed, Qt::gray),
                        dir.filePath(QStringLiteral("HamDRM/20261223_091512UTC_10489600kHz_F4XYZ.jpg"))));
    hamdrm->setFolderSource([&] { return dir.path(); });
    hamdrm->addSendFiles({QUrl::fromLocalFile(card("QSL-Card.jpg", QStringLiteral("DL1EGL"), Qt::darkBlue, Qt::gray)),
                          QUrl::fromLocalFile(card("Station.jpg", QStringLiteral("DL1EGL"), Qt::black, Qt::gray))});
    hamdrm->setSendChecked(1, false);
    hamdrm->stationChanged();
    QTRY_VERIFY(!hamdrm->sendInfo().value(QStringLiteral("preparing")).toBool() &&
                hamdrm->sendInfo().value(QStringLiteral("problem")).toString().isEmpty());

    // The picture arriving.
    QFile source(card("an.png", QStringLiteral("G4ABC"), QColor(0, 90, 60), QColor(180, 220, 160)));
    QVERIFY(source.open(QIODevice::ReadOnly));
    const QByteArray bytes = source.readAll();
    const app::sstvimage::Prepared small = app::sstvimage::prepare({bytes.begin(), bytes.end()}, 320, 0.6);
    const auto audio = [](const dsp::hamdrm::TxFile& file, std::size_t quarters) {
        const dsp::hamdrm::Transmission sent = dsp::hamdrm::transmission({'A', 2.5, 4, false, 0}, file, {});
        std::string pcm;
        for (std::size_t i = 0; i + 1 < sent.audio.size() * quarters / 4; ++i) {
            for (int k = 0; k < 3; ++k) {
                const float next = sent.audio[i + 1];
                const auto v = std::int16_t(
                    std::lround(20'000.0 * double(sent.audio[i] + (next - sent.audio[i]) * float(k) / 3.0F)));
                char out[2];
                std::memcpy(out, &v, 2);
                pcm.append(out, 2);
            }
        }
        return pcm;
    };
    // An answer from G4ABC, one message back, then the picture.
    hamdrm->start();
    dsp::hamdrm::TxFile message;
    message.name = "261223091000-.txt";
    message.callsign = "G4ABC";
    message.data = app::datafile::encodeText(QStringLiteral("599 in IO91, nice picture! One from me follows."));
    play(*hamdrm, audio(message, 4) + std::string(192'000, '\0'));
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm->messages().size(), qsizetype(1), 20'000);
    hamdrm->setMonitor(true);
    hamdrm->setTxFormat(QStringLiteral("mode"), QStringLiteral("E")); // so that there is something to recommend
    hamdrm->sendMessage(QStringLiteral("Thank you, I am ready. 73"));
    QTRY_COMPARE(hamdrm->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    hamdrm->setTransmitting(true);
    play(*hamdrm, fromSatellite(10.0));
    hamdrm->setTransmitting(false);
    hamdrm->played(true);
    QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);
    play(*hamdrm, std::string(96'000, '\0'));
    QTRY_COMPARE(hamdrm->advice().value(QStringLiteral("state")).toString(), QStringLiteral("known"));
    QTRY_COMPARE(hamdrm->messages().size(), qsizetype(2));

    dsp::hamdrm::TxFile file;
    file.name = "g4abc.jp2";
    file.callsign = "G4ABC";
    file.data = small.data;
    play(*hamdrm, audio(file, 3));

    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("hamdrmSection"));
    QVERIFY(section != nullptr);
    // Alone in its row, so that it stands in view as a whole.
    for (QQuickItem* item : window->findChildren<QQuickItem*>()) {
        if (item != section &&
            QString::fromLatin1(item->metaObject()->className()).startsWith(QStringLiteral("Section"))) {
            item->setProperty("open", false);
        }
    }
    QMetaObject::invokeMethod(section, "toggled", Q_ARG(bool, true));
    QTRY_VERIFY(section->isVisible());
    QTest::qWait(1'500);
    const QImage image = window->grabWindow();
    const double ratio = window->effectiveDevicePixelRatio();
    const QRectF scene = section->mapRectToScene(QRectF(-6, -6, section->width() + 12, section->height() + 12));
    const QRect cut(int(scene.x() * ratio), int(scene.y() * ratio), int(scene.width() * ratio),
                    int(scene.height() * ratio));
    QVERIFY(image.copy(cut.intersected(image.rect())).save(shots + QStringLiteral("/hamdrm.png")));
    hamdrm->stop();
}
