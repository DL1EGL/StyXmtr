// The ALT-Modem in the program (app/alt_modem.h) and its panel. What it shares with
// HamDRM (app/file_modem.h) is tested in hamdrm.cpp.
#include "app/alt_modem.h"

#include <QPainter>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <cmath>
#include <cstring>
#include <vector>

#include "app/data_file.h"
#include "app/hamdrm.h"
#include "dsp/datalink_request.h"
#include "tst_app.h"

namespace {

// One second of audio every `msPerS`. The modem keeps ten seconds at most and drops the rest.
void play(app::FileModem& modem, const std::string& pcm, int msPerS = 20) {
    constexpr std::size_t kBlock = 1'920; // 20 ms
    for (std::size_t at = 0; at < pcm.size(); at += kBlock) {
        modem.feed(pcm.substr(at, kBlock));
        if (at / kBlock % 50 == 49) {
            QTest::qWait(msPerS);
        }
    }
}

// 16 to 48 kHz with two seconds of silence behind; from `hole` on three seconds are lost.
std::string onAir(const std::vector<std::int16_t>& pcm, double hole = -1.0) {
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
}

struct Node {
    explicit Node(const char* callsign)
        : station{true, true, false, QStringLiteral("USB-D"), QLatin1String(callsign), 10'489'600'000.0, 900} {
        modem.setFrequencySource([this] { return station.frequencyHz; });
        modem.setFolderSource([this] { return dir.path(); });
        modem.setSender({[this] { return station; },
                         [this](std::vector<std::int16_t> pcm) {
                             sent.push_back(std::move(pcm));
                             return true;
                         },
                         [] {}, [] { return 1.0; }, [](const QString&) {}});
        modem.start();
    }
    QString now(const char* key) const { return modem.sending().value(QLatin1String(key)).toString(); }
    QVariant state(const char* key) const { return modem.state().value(QLatin1String(key)); }
    QTemporaryDir dir;
    app::FileModem::Station station;
    std::vector<std::vector<std::int16_t>> sent;
    app::AltModem modem;
};

QUrl photo(const QTemporaryDir& dir, const char* name) {
    QImage picture(900, 600, QImage::Format_RGB32);
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            picture.setPixel(x, y, qRgb(x * 7 % 256, y % 256, (x ^ y) % 256));
        }
    }
    const QString path = dir.filePath(QString::fromUtf8(name));
    picture.save(path);
    return QUrl::fromLocalFile(path);
}

} // namespace

// A picture from one station to another with a hole in it: shown on the way, the missing
// bytes asked for, sent again one stage sturdier, and complete afterwards.
void TstApp::altModemFillsGapsOnRequest() {
    QSettings().remove(QStringLiteral("altmodem"));
    Node a("DL1AAA");
    Node b("DL2BBB");
    QCOMPARE(a.modem.txFormat().value(QStringLiteral("stage")).toInt(), 1);
    a.modem.setTxFormat(QStringLiteral("stage"), 6); // does not exist
    a.modem.setTxFormat(QStringLiteral("qam"), 4);   // belongs to HamDRM
    QCOMPARE(a.modem.txFormat().value(QStringLiteral("stage")).toInt(), 1);
    a.modem.setTxFormat(QStringLiteral("stage"), 3);
    QCOMPARE(app::AltModem().txFormat().value(QStringLiteral("stage")).toInt(), 3); // remembered
    QCOMPARE(a.modem.txFormat().value(QStringLiteral("reserve")).toInt(), 10);
    a.modem.setTxFormat(QStringLiteral("reserve"), 15); // does not exist
    QCOMPARE(a.modem.txFormat().value(QStringLiteral("reserve")).toInt(), 10);
    a.modem.setTxFormat(QStringLiteral("reserve"), 0); // the hole has to stay
    a.modem.addSendFiles({photo(a.dir, "Straße.png")});
    QTRY_VERIFY(!a.modem.sendInfo().value(QStringLiteral("preparing")).toBool());
    QCOMPARE(a.modem.sendInfo().value(QStringLiteral("problem")).toString(), QString());
    const double promised = a.modem.sendInfo().value(QStringLiteral("seconds")).toDouble();
    a.modem.send();
    QTRY_COMPARE(a.sent.size(), std::size_t(1));
    QVERIFY(std::abs(double(a.sent[0].size()) / 16'000.0 - promised) < 0.01);
    a.modem.played(true);
    QCOMPARE(a.now("phase"), QString());

    int partial = 0;
    connect(&b.modem, &app::FileModem::pictureChanged, &b.modem, [&] {
        partial += b.modem.pictureInfo().value(QStringLiteral("partial")).toBool() && !b.modem.picture().isNull();
    });
    play(b.modem, onAir(a.sent[0], promised / 2.0));
    QTRY_VERIFY(b.state("missing").toInt() > 0);
    QTRY_VERIFY(b.state("signal").toString() != QLatin1String("receiving"));
    QVERIFY(partial > 0);
    // Below the hole it goes on: the last strip is there, sharper than the preview.
    // The picture is renewed once a second, and the audio came in faster than on the air.
    QTest::qWait(1'100);
    play(b.modem, std::string(96'000, '\0'));
    QTest::qWait(300);
    const QImage withHole = b.modem.picture().copy(0, 384, 640, 42);
    QCOMPARE(b.modem.picture().size(), QSize(640, 426));
    QCOMPARE(b.state("mode").toString(), QStringLiteral("8PSK 2/3"));
    QCOMPARE(b.state("callsign").toString(), QStringLiteral("DL1AAA"));
    QCOMPARE(b.state("received").toInt() + b.state("missing").toInt(), b.state("total").toInt());
    const QString boxes = b.state("segments").toString();
    QVERIFY(boxes.contains(QLatin1Char('0')) && boxes.startsWith(QLatin1Char('1')) && boxes.endsWith(QLatin1Char('1')));
    QVERIFY(b.modem.received().isEmpty() && b.sent.empty()); // nothing by itself

    b.modem.requestMissing();
    QTRY_COMPARE(b.sent.size(), std::size_t(1));
    QCOMPARE(b.now("kind"), QStringLiteral("request"));
    QVERIFY(b.sent[0].size() < 16'000 * 4);
    b.modem.played(true);
    play(a.modem, onAir(b.sent[0]));
    QTRY_COMPARE(a.modem.requests().size(), 1);
    const QVariantMap asked = a.modem.requests().first().toMap();
    QCOMPARE(asked.value(QStringLiteral("callsigns")).toString(), QStringLiteral("DL2BBB"));
    QCOMPARE(asked.value(QStringLiteral("name")).toString(), QStringLiteral("Straße.png"));
    QCOMPARE(asked.value(QStringLiteral("missing")), b.state("missing"));
    QCOMPARE(asked.value(QStringLiteral("total")), b.state("total"));
    QCOMPARE(a.sent.size(), std::size_t(1));
    QVERIFY(a.modem.received().isEmpty()); // a request is not kept
    // Heard by the one who sent it, or by a third station: nothing happens.
    // The picture with its gaps stays, and it can still be asked for.
    const QString name = b.state("name").toString();
    const QVariant missing = b.state("missing");
    QVERIFY(!name.isEmpty() && name != QLatin1String(dsp::datalink::kRequestName));
    play(b.modem, onAir(b.sent[0]));
    QTest::qWait(200);
    QVERIFY(b.modem.requests().isEmpty());
    QCOMPARE(b.state("name").toString(), name);
    QCOMPARE(b.state("callsign").toString(), QStringLiteral("DL1AAA"));
    QCOMPARE(b.state("missing"), missing);
    QCOMPARE(b.state("segments").toString(), boxes);
    QVERIFY(!b.state("done").toBool() && !b.modem.picture().isNull());

    a.modem.resend();
    QTRY_COMPARE(a.sent.size(), std::size_t(2));
    QCOMPARE(a.now("kind"), QStringLiteral("resend"));
    QVERIFY(std::abs(double(a.sent[1].size()) / 16'000.0 - asked.value(QStringLiteral("seconds")).toDouble()) < 0.01);
    a.modem.played(true);
    QVERIFY(a.modem.requests().isEmpty());
    play(b.modem, onAir(a.sent[1]));
    QTRY_COMPARE(b.modem.received().size(), 1);
    QCOMPARE(b.state("mode").toString(), QStringLiteral("QPSK 3/4"));
    QCOMPARE(b.state("missing").toInt(), 0);
    QCOMPARE(b.modem.picture().size(), QSize(640, 426));
    QVERIFY(b.modem.pictureFolder().endsWith(QStringLiteral("/ALT-Modem")));
    QCOMPARE(b.modem.picture().copy(0, 384, 640, 42), withHole);
    // Stored as something every program can open, with the same pixels.
    const QStringList files = QDir(b.modem.pictureFolder()).entryList(QDir::Files);
    QCOMPARE(files.size(), 1);
    QVERIFY(files[0].endsWith(QLatin1String(".png")));
    QCOMPARE(QImage(QDir(b.modem.pictureFolder()).filePath(files[0])).convertToFormat(QImage::Format_RGB32),
             b.modem.picture().convertToFormat(QImage::Format_RGB32));
}

// Three pictures, the first two with gaps: after the series they are asked for one after
// the other, by one click as well as without, though the last one is complete.
void TstApp::fileModemsAskForAWholeSeries_data() {
    QTest::addColumn<bool>("alt");
    QTest::newRow("ALT-Modem") << true;
    QTest::newRow("HamDRM") << false;
}

void TstApp::fileModemsAskForAWholeSeries() {
    QFETCH(const bool, alt);
    QSettings().remove(QStringLiteral("altmodem"));
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::AltModem altModems[2];
    app::HamDrm hamdrms[2];
    app::FileModem* modems[2];
    app::FileModem::Station stations[2];
    std::vector<std::vector<std::int16_t>> sent[2];
    for (int i = 0; i < 2; ++i) {
        modems[i] = alt ? static_cast<app::FileModem*>(&altModems[i]) : &hamdrms[i];
        stations[i] = {true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL%1AAA").arg(i + 1),
                       10'489'600'000.0, 900};
        modems[i]->setFolderSource([&dir, i] { return dir.filePath(QString::number(i)); });
        modems[i]->setSender({[&stations, i] { return stations[i]; },
                              [&sent, i](std::vector<std::int16_t> pcm) {
                                  sent[i].push_back(std::move(pcm));
                                  return true;
                              },
                              [] {}, [] { return 1.0; }, [](const QString&) {}});
        modems[i]->start();
    }
    app::FileModem& a = *modems[0];
    app::FileModem& b = *modems[1];
    if (alt) {
        a.setTxFormat(QStringLiteral("stage"), 3);
        a.setTxFormat(QStringLiteral("reserve"), 0);
    } else {
        a.setTxFormat(QStringLiteral("rs"), 0);
    }
    a.addSendFiles({photo(dir, "eins.png"), photo(dir, "zwei.png"), photo(dir, "drei.png")});
    QTRY_VERIFY_WITH_TIMEOUT(!a.sendInfo().value(QStringLiteral("preparing")).toBool(), 20'000);
    a.send();
    for (std::size_t n = 1; n <= 3; ++n) {
        QTRY_COMPARE_WITH_TIMEOUT(sent[0].size(), n, 20'000);
        a.played(true);
    }
    const auto state = [&](const char* key) { return b.state().value(QLatin1String(key)).toInt(); };
    const auto asked = [&] { return b.sending().value(QStringLiteral("name")).toString(); };
    const auto listens = [&](int ms) {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < ms) {
            play(b, std::string(48'000, '\0'));
            QTest::qWait(50);
        }
    };
    const auto series = [&] {
        for (std::size_t n = 0; n < 3; ++n) {
            const double length = double(sent[0][n].size()) / 16'000.0;
            QVERIFY2(length > 6.0, qPrintable(QString::number(length)));
            play(b, onAir(sent[0][n], n < 2 ? (alt ? length * 0.6 - 1.5 : length - 12.0) : -1.0), 100);
            QCOMPARE(b.state().value(QStringLiteral("droppedS")).toDouble(), 0.0);
        }
    };
    series();
    QTRY_COMPARE_WITH_TIMEOUT(b.received().size(), 1, 20'000);
    QTRY_COMPARE(state("open"), 2);
    QCOMPARE(state("missing"), 0); // of the picture shown
    b.setAutoTiming({0.2, 0.0, 1.5, 0.3, 60.0});
    listens(600);
    QVERIFY(sent[1].empty()); // nothing by itself

    // One click: the latest at once, the other one once no answer came.
    b.requestMissing();
    QTRY_COMPARE(sent[1].size(), std::size_t(1));
    QVERIFY2(asked().startsWith(QLatin1String("zwei")), qPrintable(asked()));
    b.played(true);
    listens(700);
    QCOMPARE(sent[1].size(), std::size_t(1)); // the answer may still come
    listens(2'000);
    QCOMPARE(sent[1].size(), std::size_t(2));
    QVERIFY2(asked().startsWith(QLatin1String("eins")), qPrintable(asked()));
    b.played(true);
    listens(2'500);
    QCOMPARE(sent[1].size(), std::size_t(2)); // each one once
    QCOMPARE(state("open"), 2);

    // Stop, another frequency or another mode: the other one is not asked for any more.
    for (int way = 0; way < 3; ++way) {
        const std::size_t before = sent[1].size();
        b.requestMissing();
        QTRY_COMPARE(sent[1].size(), before + 1);
        b.played(true);
        if (way == 0) {
            b.cancelAutoRequest();
        } else if (way == 1) {
            stations[1].frequencyHz += 1'000.0;
        } else {
            stations[1].mode = QStringLiteral("USB");
        }
        listens(500);
        stations[1].frequencyHz = 10'489'600'000.0;
        stations[1].mode = QStringLiteral("USB-D");
        listens(2'200);
        QCOMPARE(sent[1].size(), before + 1);
    }

    // Without a click, with the answers: each picture once, and all are complete.
    sent[1].clear();
    b.setAutoRequest(true);
    for (std::size_t n = 1; n <= 2; ++n) {
        listens(600);
        QCOMPARE(sent[1].size(), n);
        b.played(true);
        play(a, onAir(sent[1].back()));
        QTRY_COMPARE(a.requests().size(), 1);
        a.resend();
        QTRY_COMPARE_WITH_TIMEOUT(sent[0].size(), 3 + n, 20'000);
        a.played(true);
        play(b, onAir(sent[0].back()));
        QTRY_COMPARE_WITH_TIMEOUT(b.received().size(), qsizetype(1 + n), 20'000);
        QTRY_COMPARE(state("open"), 2 - int(n));
    }
    listens(2'500);
    QCOMPARE(sent[1].size(), std::size_t(2));
}

// The same alone over QO-100: every picture of the series gets its hole and is repeated.
void TstApp::altModemTestsAWholeSeries() {
    QSettings().remove(QStringLiteral("altmodem"));
    Node a("DL1AAA");
    a.modem.setAutoTiming({0.2, 0.0, 60.0, 0.3, 60.0});
    a.modem.setTxFormat(QStringLiteral("stage"), 3);
    a.modem.addSendFiles({photo(a.dir, "eins.png"), photo(a.dir, "zwei.png")});
    a.modem.setSelfTest(true);
    QTRY_VERIFY_WITH_TIMEOUT(!a.modem.sendInfo().value(QStringLiteral("preparing")).toBool(), 20'000);
    QStringList kinds;
    a.modem.send();
    for (std::size_t n = 1; n <= 6; ++n) {
        for (int i = 0; i < 200 && a.sent.size() < n; ++i) {
            play(a.modem, std::string(48'000, '\0'));
            QTest::qWait(50);
        }
        QCOMPARE(a.sent.size(), n);
        kinds << a.now("kind");
        a.modem.setTransmitting(true);
        play(a.modem, onAir(a.sent.back()));
        a.modem.setTransmitting(false);
        a.modem.played(true);
        QTest::qWait(int(app::FileModem::kAfterTxS * 1000) + 100);
        if (n == 2) {
            QTRY_COMPARE(a.state("open").toInt(), 2);
            a.modem.setAutoRequest(true);
            a.modem.setAutoResend(true);
        }
    }
    QTRY_COMPARE(a.state("open").toInt(), 0);
    kinds.sort();
    QCOMPARE(kinds.join(QLatin1Char(' ')), QStringLiteral("picture picture request request resend resend"));
}

// Enter sends a message only if nothing was heard for a while, the button always.
void TstApp::messagesGoOutWithEnterOnAFreeFrequency() {
    QSettings().remove(QStringLiteral("altmodem"));
    Node a("DL1AAA");
    app::FileModem::AutoTiming timing;
    timing.freeS = 0.3;
    a.modem.setAutoTiming(timing);
    const QString text = QStringLiteral("73");
    const auto listen = [&](double snrDb) {
        for (int i = 0; i < 5; ++i) {
            a.modem.listened(snrDb);
            QTest::qWait(80);
        }
    };
    QVERIFY(!a.modem.sendMessageIfFree(text)); // not listened yet
    listen(0.2);
    QVERIFY(a.modem.frequencyFree());
    listen(12.0); // somebody talks
    QVERIFY(!a.modem.sendMessageIfFree(text));
    listen(0.2);
    listen(std::nan("")); // not known
    QVERIFY(!a.modem.sendMessageIfFree(text));
    listen(0.2);
    a.station.frequencyHz += 5'000.0; // tuned: listen there first
    QVERIFY(!a.modem.frequencyFree());
    a.modem.listened(0.2);
    QVERIFY(!a.modem.frequencyFree());
    listen(0.2);
    QVERIFY(a.modem.frequencyFree());
    QVERIFY(a.sent.empty());

    // A signal of the modem counts, too, however weak it is.
    Node b("DL2BBB");
    b.modem.sendMessage(QStringLiteral("CQ"));
    QTRY_COMPARE(b.sent.size(), std::size_t(1));
    const std::string air = onAir(b.sent[0]);
    play(a.modem, air.substr(0, air.size() * 2 / 3));
    QTRY_COMPARE(a.state("signal").toString(), QStringLiteral("receiving"));
    a.modem.listened(0.0);
    QVERIFY(!a.modem.sendMessageIfFree(text));
    a.modem.sendMessage(text); // the button
    QTRY_COMPARE(a.sent.size(), std::size_t(1));
    a.modem.setTransmitting(true);
    a.modem.setTransmitting(false);
    a.modem.played(true);
    play(a.modem, std::string(192'000, '\0'));
    QTest::qWait(1'100);
    play(a.modem, std::string(192'000, '\0'));
    QTRY_VERIFY(a.state("signal").toString() != QLatin1String("receiving"));
    listen(0.2);
    QVERIFY(a.modem.sendMessageIfFree(text));
    QTRY_COMPARE(a.sent.size(), std::size_t(2));
    QCOMPARE(a.now("kind"), QStringLiteral("message"));
}

// The self test: one station alone over the satellite asks for what its own picture lost
// and sends it again, both without a click, and nothing is stored.
void TstApp::fileModemsAnswerThemselves_data() {
    QTest::addColumn<bool>("alt");
    QTest::addColumn<QVariantMap>("format");
    QTest::newRow("ALT-Modem") << true << QVariantMap{{QStringLiteral("stage"), 3}, {QStringLiteral("reserve"), 0}};
    QTest::newRow("ALT-Modem 10 %") << true << QVariantMap{{QStringLiteral("stage"), 3}};
    QTest::newRow("ALT-Modem 20 %") << true
                                    << QVariantMap{{QStringLiteral("stage"), 5}, {QStringLiteral("reserve"), 20}};
    QTest::newRow("HamDRM RS1") << false << QVariantMap{{QStringLiteral("rs"), 1}, {QStringLiteral("qam"), 4}};
    QTest::newRow("HamDRM RS4") << false << QVariantMap{{QStringLiteral("rs"), 4}, {QStringLiteral("qam"), 16}};
}

void TstApp::fileModemsAnswerThemselves() {
    QFETCH(const bool, alt);
    QFETCH(const QVariantMap, format);
    QSettings().remove(QStringLiteral("altmodem"));
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::FileModem::Station station{true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1AAA"),
                                    10'489'600'000.0, 900};
    std::vector<std::vector<std::int16_t>> sent;
    app::AltModem altModem;
    app::HamDrm hamdrm;
    app::FileModem* const modem = alt ? static_cast<app::FileModem*>(&altModem) : &hamdrm;
    modem->setFrequencySource([&] { return station.frequencyHz; });
    modem->setFolderSource([&] { return dir.path(); });
    modem->setSender({[&] { return station; },
                      [&](std::vector<std::int16_t> pcm) {
                          sent.push_back(std::move(pcm));
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    modem->setAutoTiming({0.2, 0.0, 60.0, 0.3, 60.0});
    for (auto it = format.cbegin(); it != format.cend(); ++it) {
        modem->setTxFormat(it.key(), it.value());
    }
    QVERIFY(!modem->selfTest());
    const auto state = [&](const char* key) { return modem->state().value(QLatin1String(key)); };
    const auto kind = [&] { return modem->sending().value(QStringLiteral("kind")).toString(); };
    // The transmission waiting in `sent`, back from the satellite while PTT is pressed.
    const auto onSatellite = [&] {
        const std::size_t count = sent.size();
        modem->setTransmitting(true);
        play(*modem, onAir(sent.back()));
        modem->setTransmitting(false);
        modem->played(true);
        QTest::qWait(int(app::FileModem::kAfterTxS * 1000) + 100);
        return sent.size() == count; // nothing goes out into the own transmission
    };
    // The silence behind a transmission, until the next one goes out.
    const auto nextOne = [&](std::size_t count, int most = 60) {
        for (int i = 0; i < most && sent.size() < count; ++i) {
            play(*modem, std::string(96'000, '\0'));
            QTest::qWait(50);
        }
        return sent.size() == count;
    };
    modem->addSendFiles({photo(dir, "bild.png")});
    modem->start();
    modem->setAutoRequest(true);
    modem->setAutoResend(true);
    modem->setSelfTest(true);
    std::size_t before = 0;
    for (int run = 0; run < (alt ? 2 : 1); ++run) { // the same picture once more is a new test
        modem->setSendChecked(0, true);
        QTRY_VERIFY_WITH_TIMEOUT(!modem->sendInfo().value(QStringLiteral("preparing")).toBool(), 20'000);
        modem->send();
        QTRY_COMPARE_WITH_TIMEOUT(sent.size(), before + 1, 20'000);
        const QString name = QString::fromStdString("seconds " + std::to_string(sent.back().size() / 16'000));
        QVERIFY(onSatellite());
        QTRY_VERIFY2(state("missing").toInt() > 0, qPrintable(name));
        QVERIFY(state("test").toBool() && !state("own").toBool() && !state("done").toBool());
        const QString file = state("name").toString();
        const int gaps = state("missing").toInt();
        QVERIFY(nextOne(before + 2));
        QCOMPARE(kind(), QStringLiteral("request"));
        QVERIFY(onSatellite());
        QTRY_COMPARE(modem->requests().size(), 1);
        QCOMPARE(modem->requests().first().toMap().value(QStringLiteral("callsigns")).toString(), station.callsign);
        // The request came back, too, but on the display is still the picture with its gaps.
        QCOMPARE(state("name").toString(), file);
        QVERIFY(!state("done").toBool() && state("segments").toString().contains(QLatin1Char('0')));
        QCOMPARE(state("missing").toInt(), gaps);
        QVERIFY(nextOne(before + 3));
        QCOMPARE(kind(), QStringLiteral("resend"));
        QVERIFY(sent.back().size() < sent[before].size());
        QVERIFY(onSatellite());
        QTRY_VERIFY(!modem->pictureInfo().value(QStringLiteral("partial")).toBool());
        QVERIFY(modem->pictureInfo().value(QStringLiteral("own")).toBool() && !modem->picture().isNull());
        QTRY_VERIFY(state("done").toBool());
        QCOMPARE(state("missing").toInt(), 0);
        QVERIFY(!nextOne(before + 4, 20)); // and that is all
        before += 3;
    }
    QVERIFY(modem->received().isEmpty() && modem->requests().isEmpty());
    QVERIFY(!QDir(modem->pictureFolder()).exists() || QDir(modem->pictureFolder()).isEmpty(QDir::Files));

    // An own message comes back whole and is listed twice: as sent and as received.
    modem->sendMessage(QStringLiteral("Grüße, 73"));
    QTRY_COMPARE_WITH_TIMEOUT(sent.size(), before + 1, 20'000);
    QVERIFY(onSatellite());
    ++before;
    QTRY_COMPARE(modem->messages().size(), 2);
    int own = 0;
    for (const QVariant& entry : modem->messages()) {
        QCOMPARE(entry.toMap().value(QStringLiteral("text")).toString(), QStringLiteral("Grüße, 73"));
        own += entry.toMap().value(QStringLiteral("own")).toBool() ? 1 : 0;
        QVERIFY(entry.toMap().value(QStringLiteral("own")).toBool() ||
                entry.toMap().value(QStringLiteral("callsign")).toString() == station.callsign);
    }
    QCOMPARE(own, 1);
    QVERIFY(modem->received().isEmpty());

    // Another station ends the test, and what it sends is received as usual.
    app::AltModem other;
    app::HamDrm otherDrm;
    app::FileModem* const second = alt ? static_cast<app::FileModem*>(&other) : &otherDrm;
    std::vector<std::int16_t> theirs;
    second->setSender({[] {
                           return app::FileModem::Station{true, true, false, QStringLiteral("USB-D"),
                                                          QStringLiteral("DL2BBB"), 10'489'600'000.0, 900};
                       },
                       [&](std::vector<std::int16_t> pcm) {
                           theirs = std::move(pcm);
                           return true;
                       },
                       [] {}, [] { return 1.0; }, [](const QString&) {}});
    QVERIFY(state("test").toBool());
    second->sendMessage(QStringLiteral("73"));
    QTRY_VERIFY(!theirs.empty());
    play(*modem, onAir(theirs));
    QTRY_COMPARE(modem->messages().size(), 3);
    QTRY_VERIFY(!state("test").toBool());
    // The message is listed at once, the callsign follows with the next report.
    QTRY_COMPARE(state("callsign").toString(), QStringLiteral("DL2BBB"));

    // Not without the satellite, and not once it is off.
    if (!alt) {
        return;
    }
    for (const bool off : {false, true}) {
        station.frequencyHz = off ? 10'489'600'000.0 : 145'500'000.0;
        modem->setSelfTest(!off);
        modem->setSendChecked(0, true);
        QTRY_VERIFY_WITH_TIMEOUT(!modem->sendInfo().value(QStringLiteral("preparing")).toBool(), 20'000);
        modem->send();
        QTRY_COMPARE_WITH_TIMEOUT(sent.size(), before + 1, 20'000);
        QVERIFY(onSatellite());
        QVERIFY(!nextOne(before + 2, 20));
        ++before;
        if (off) {
            QVERIFY(!state("test").toBool());
            QCOMPARE(state("missing").toInt(), 0);
        }
    }
}

// Text files and messages, in every mode.
void TstApp::altModemExchangesFilesAndMessages() {
    QSettings().remove(QStringLiteral("altmodem"));
    Node a("DL1AAA");
    Node b("DL2BBB");
    QFile log(a.dir.filePath(QStringLiteral("log.adi")));
    QVERIFY(log.open(QIODevice::WriteOnly) && log.write("<CALL:6>DL1EGL<EOR>\n") > 0);
    log.close();
    a.modem.addSendFiles({QUrl::fromLocalFile(log.fileName())});
    QTRY_VERIFY(!a.modem.sendInfo().value(QStringLiteral("preparing")).toBool());
    a.modem.send();
    QTRY_COMPARE(a.sent.size(), std::size_t(1));
    a.modem.played(true);
    play(b.modem, onAir(a.sent[0]));
    QTRY_COMPARE(b.modem.received().size(), 1);
    QCOMPARE(b.modem.received().first().toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("ADI"));

    QCOMPARE(a.modem.stages().size(), 6);
    for (int stage = 0; stage < a.modem.stages().size(); ++stage) {
        const QString text = QStringLiteral("Grüße %1, 73").arg(a.modem.stages()[stage]);
        a.modem.setTxFormat(QStringLiteral("stage"), stage);
        const double promised = a.modem.messageSeconds(text);
        a.modem.sendMessage(text);
        QTRY_COMPARE(a.sent.size(), std::size_t(stage) + 2);
        QVERIFY(std::abs(double(a.sent.back().size()) / 16'000.0 - promised) < 0.01);
        a.modem.played(true);
        play(b.modem, onAir(a.sent.back()));
        QTRY_COMPARE(b.modem.messages().size(), stage + 1);
        const QVariantMap newest = b.modem.messages().first().toMap();
        QCOMPARE(newest.value(QStringLiteral("text")).toString(), text);
        QCOMPARE(newest.value(QStringLiteral("callsign")).toString(), QStringLiteral("DL1AAA"));
    }
}

// What is recommended, and that a monitored own transmission leads to it.
void TstApp::altModemRecommendsAStage() {
    using app::AltModem;
    const auto stage = [](double db) { return AltModem::adviseFor(db).stage; };
    QVERIFY(AltModem::adviseFor(-3.0).weak && stage(-3.0) == 0);
    QVERIFY(!AltModem::adviseFor(0.0).weak && stage(0.0) == 0);
    QCOMPARE(stage(3.0), 1);
    QCOMPARE(stage(6.0), 2);
    QCOMPARE(stage(8.4), 3);
    QCOMPARE(stage(11.0), 4);
    QCOMPARE(stage(20.0), 5);
    QCOMPARE(AltModem::adviseFor(8.4).nextStage, 4);
    QVERIFY(std::abs(AltModem::adviseFor(8.4).missingDb - 1.9) < 0.01);
    QCOMPARE(AltModem::adviseFor(20.0).nextStage, -1);

    QSettings().remove(QStringLiteral("altmodem"));
    Node a("DL1AAA");
    QCOMPARE(a.modem.advice().value(QStringLiteral("state")).toString(), QStringLiteral("unknown"));
    // The end of a tone that was not from here changes nothing.
    a.modem.played(true);
    QCOMPARE(a.now("phase"), QString());
    a.modem.setMonitor(true);
    a.modem.sendMessage(QStringLiteral("Test"));
    QTRY_COMPARE(a.now("phase"), QStringLiteral("sending"));
    a.modem.setTransmitting(true);
    play(a.modem, onAir(a.sent[0]));
    a.modem.setTransmitting(false);
    a.modem.played(true);
    QTest::qWait(int(app::FileModem::kAfterTxS * 1000) + 100);
    play(a.modem, std::string(96'000, '\0'));
    QTRY_COMPARE(a.modem.advice().value(QStringLiteral("state")).toString(), QStringLiteral("known"));
    QCOMPARE(a.modem.advice().value(QStringLiteral("stage")).toInt(), 5); // without noise
    QCOMPARE(a.modem.messages().size(), 1);                               // only as sent, not as heard
    a.modem.applyAdvice();
    QCOMPARE(a.modem.txFormat().value(QStringLiteral("stage")).toInt(), 5);
    QVERIFY(a.modem.advice().value(QStringLiteral("fits")).toBool());
}

// The panel in both looks of the window: a button, its own names, everything readable.
// The waits of the two ticks belong together (FileModem::AutoTiming): a request neither
// goes into the next picture of a round, nor does the answer go out before all have asked.
void TstApp::fileModemWaitsFitTogether() {
    const app::AltModem alt;
    const app::HamDrm hamdrm;
    // Until a signal is noticed, measured with 25 requests each at 0 to 10 dB.
    const std::pair<const app::FileModem*, double> all[] = {{&alt, 0.5}, {&hamdrm, 1.2}};
    for (const auto& [modem, noticedS] : all) {
        const app::FileModem::AutoTiming& t = modem->autoTiming();
        // PTT and the way over the satellite take about 1 s.
        QVERIFY(t.waitS >= app::FileModem::kBetweenS + 1.0 + noticedS);
        QVERIFY(t.resendS >= t.waitS + t.spreadS + 2.0);
        QVERIFY(t.answerS >= t.resendS + 1.0 + noticedS + 2.0); // no second request into the answer
        QVERIFY(t.waitS + t.spreadS + t.resendS < 5.0 + 5.0 + 12.0); // as it was until 31 Dec 2026
    }
}

// Both modems receive from the first start on and each keeps what was chosen with Receive.
void TstApp::fileModemsReceiveFromTheStart() {
    const auto forget = [] {
        QSettings().remove(QStringLiteral("altmodem/receive"));
        QSettings().remove(QStringLiteral("hamdrm/receive"));
    };
    forget();
    const auto after = qScopeGuard(forget);
    {
        app::Radio radio(synthConfig(), {true, false, true});
        for (app::FileModem* modem : {static_cast<app::FileModem*>(radio.hamdrm()),
                                      static_cast<app::FileModem*>(radio.altModem())}) {
            QVERIFY(modem->running());
            QVERIFY(!modem->autoRequest() && !modem->autoResend()); // nothing goes out by itself
        }
        radio.altModem()->setReceive(false);
        QVERIFY(!radio.altModem()->running() && radio.hamdrm()->running());
    }
    {
        app::Radio radio(synthConfig(), {true, false, true});
        QVERIFY(!radio.altModem()->running() && radio.hamdrm()->running());
        radio.altModem()->setReceive(true);
        radio.hamdrm()->setReceive(false);
    }
    const app::Radio radio(synthConfig(), {true, false, true});
    QVERIFY(radio.altModem()->running() && !radio.hamdrm()->running());
}

// The rig reports the end of the PTT a moment after the end of the signal. In between a
// change of the list noted "busy"; it has to go once the PTT is off.
void TstApp::altModemFreeAfterThePtt() {
    Node node("DL1EGL");
    const auto station = [&] { return node.modem.sendInfo().value(QStringLiteral("station")).toString(); };
    node.modem.addSendFiles({photo(node.dir, "QSL.png")});
    QTRY_VERIFY(!node.modem.sendInfo().value(QStringLiteral("preparing")).toBool());
    node.modem.stationChanged();
    QCOMPARE(station(), QString());
    node.modem.send();
    QTRY_COMPARE(node.sent.size(), std::size_t(1));
    node.station.onAir = true;
    node.modem.stationChanged();
    node.modem.played(true); // the picture loses its tick, the PTT is still on
    QCOMPARE(station(), QStringLiteral("busy"));
    node.station.onAir = false;
    node.modem.stationChanged();
    QCOMPARE(station(), QString());
}

// USB-D for as long as one of the two modems is in use, then back.
void TstApp::fileModemsSwitchToUsbD() {
    for (const char* key : {"hamdrm", "altmodem", "radio", "rx_settings", "vfo_settings"}) {
        QSettings().remove(QLatin1String(key));
    }
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 5000);
    app::FileModem* alt = radio.altModem();
    app::FileModem* hamdrm = radio.hamdrm();
    const auto stays = [&](const char* mode) {
        QTest::qWait(400); // a report of the receivers comes four times a second
        return radio.mode() == QLatin1String(mode);
    };
    radio.setMode(QStringLiteral("USB"));
    QVERIFY(alt->running() && hamdrm->running());
    QVERIFY(stays("USB")); // Receive alone does not count

    alt->panelShown(true);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
    hamdrm->panelShown(true);
    alt->panelShown(false);
    QVERIFY(stays("USB-D")); // the other one still needs it
    hamdrm->setReceive(false);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
    hamdrm->setReceive(true);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));

    // The next start and the next connection know the mode from before.
    QTRY_COMPARE_WITH_TIMEOUT(QSettings().value(QStringLiteral("radio/mode")).toString(), QStringLiteral("USB"), 3000);
    QTest::qWait(1'300);
    QCOMPARE(QSettings().value(QStringLiteral("radio/mode")).toString(), QStringLiteral("USB"));
    radio.close();
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 5000);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
    hamdrm->panelShown(false);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));

    // Whoever chooses another mode meanwhile keeps it, also afterwards.
    alt->panelShown(true);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
    radio.setMode(QStringLiteral("CW"));
    QVERIFY(stays("CW"));
    alt->panelShown(false);
    QVERIFY(stays("CW"));
    // LSB-D fits as well, and with it nothing is to be undone.
    radio.setMode(QStringLiteral("LSB-D"));
    alt->panelShown(true);
    QVERIFY(stays("LSB-D"));
    alt->panelShown(false);
    QVERIFY(stays("LSB-D"));

    // Back to RADE on the same frequency, not on its calling frequency.
    if (radio.modes().contains(QStringLiteral("RADE"))) {
        radio.setMode(QStringLiteral("RADE"));
        radio.setFrequency(10'489'650'000.0);
        const double hz = radio.frequencyHz();
        alt->panelShown(true);
        QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
        alt->panelShown(false);
        QTRY_COMPARE(radio.mode(), QStringLiteral("RADE"));
        QCOMPARE(radio.frequencyHz(), hz);
    }

    // Something going out counts without Receive and without a panel.
    alt->setReceive(false);
    radio.setMode(QStringLiteral("USB"));
    const auto forget = qScopeGuard([] { QSettings().remove(QStringLiteral("station/callsign")); });
    QCOMPARE(radio.setStationCallsign(QStringLiteral("DL1EGL")), QString());
    QTRY_COMPARE(alt->sendInfo().value(QStringLiteral("station")).toString(), QString());
    QVERIFY(stays("USB"));
    alt->sendMessage(QStringLiteral("73"));
    QCOMPARE(radio.mode(), QStringLiteral("USB-D"));
    QTRY_COMPARE_WITH_TIMEOUT(alt->messages().size(), qsizetype(1), 20'000);
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
    QVERIFY(!radio.transmit()->onAir());
}

void TstApp::altModemPanel() {
    resetUiSettings();
    QSettings().remove(QStringLiteral("altmodem"));
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1920, 1000);
    app::AltModem* modem = radio.altModem();
    modem->setFolderSource([&] { return dir.path(); });
    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("altSection"));
    QVERIFY(section != nullptr);
    QMetaObject::invokeMethod(section, "toggled", Q_ARG(bool, true));
    QTRY_VERIFY(section->isVisible());
    const auto item = [&](const char* name) { return findItem(section, QLatin1String(name)); };
    const auto text = [&](const char* name) { return item(name)->property("text").toString(); };
    for (const char* name :
         {"altPanel",    "altStage",       "altSize",        "altQuality",     "altAdd",     "altRemove",
          "altReserve",
          "altSendList", "altSend",        "altRepeat",      "altAutoResend",  "altMonitor", "altFolder",
          "altSelfTest",
          "altLarge",    "altPicture",     "altSegments",    "altReceive",     "altRequest", "altAutoRequest",
          "altMessages", "altMessageList", "altMessageText", "altMessageSend", "altHint"}) {
        QVERIFY2(item(name) != nullptr, name);
    }
    QVERIFY(item("altRs") == nullptr && item("altKhz") == nullptr);

    // The choices fit into their column and set what goes out.
    const auto left = [&](const char* name) { return item(name)->mapToItem(section, QPointF()).x(); };
    const auto* box = item("altStage")->findChild<QQuickItem*>(QStringLiteral("choiceBox"));
    QCOMPARE(box->property("displayText").toString(), QStringLiteral("QPSK 1/2"));
    QCOMPARE(box->property("count").toInt(), 6);
    for (const char* name : {"altStage", "altReserve", "altSize", "altQuality"}) {
        QVERIFY2(left(name) + item(name)->width() <= left("altSendList") - 12.0, name);
    }
    QMetaObject::invokeMethod(item("altStage"), "chosen", Q_ARG(QVariant, 4));
    QTRY_COMPARE(box->property("displayText").toString(), QStringLiteral("16APSK 2/3"));
    QCOMPARE(modem->txFormat().value(QStringLiteral("stage")).toInt(), 4);
    // Its lists are its own.
    modem->addSendFiles({photo(dir, "QSL-Card.png")});
    QTRY_COMPARE(item("altSendList")->property("count").toInt(), 1);
    QVERIFY(radio.hamdrm()->sendFiles().isEmpty());

    // A picture arrives up to three quarters.
    app::AltModem sender;
    std::vector<std::int16_t> sent;
    sender.setSender({[] {
                          return app::FileModem::Station{
                              true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL1EGL"), 10'489'600'000.0,
                              900};
                      },
                      [&](std::vector<std::int16_t> pcm) {
                          sent = std::move(pcm);
                          return true;
                      },
                      [] {}, [] { return 1.0; }, [](const QString&) {}});
    QTRY_VERIFY(!sender.sendInfo().value(QStringLiteral("preparing")).toBool());
    sender.send();
    QTRY_VERIFY(!sent.empty());
    QVERIFY(modem->running()); // on from the start; the button switches it off and on
    QMetaObject::invokeMethod(item("altReceive"), "clicked");
    QTRY_VERIFY(!modem->running());
    QMetaObject::invokeMethod(item("altReceive"), "clicked");
    QTRY_VERIFY(modem->running());
    const std::string pcm = onAir(sent);
    play(*modem, pcm.substr(0, sent.size() * 6 * 3 / 4 / 2 * 2));
    QTRY_VERIFY(text("altFileCount").endsWith(QStringLiteral(" kB")));
    QTRY_VERIFY(text("altDetails").startsWith(QStringLiteral("16APSK 2/3\nS/N ")));
    const QQuickItem* lines = item("altDetails")->parentItem();
    QTRY_VERIFY(lines->implicitHeight() <= item("altInfo")->height());
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/alt_receiving.png"));
    }
    play(*modem, pcm.substr(sent.size() * 6 * 3 / 4 / 2 * 2));
    QTRY_COMPARE(item("altReceivedList")->property("count").toInt(), 1);
    QTRY_COMPARE(text("altFileCount"), QStringLiteral("vollständig"));
    QTRY_VERIFY(!item("altSegments")->property("segments").toString().contains(QLatin1Char('0')));

    // Someone asks for parts of a picture: counted in kB.
    double onAirS = 1.0;
    modem->setSender(
        {[] {
             return app::FileModem::Station{
                 true, true, false, QStringLiteral("USB-D"), QStringLiteral("DL2BBB"), 10'489'600'000.0, 900};
         },
         [](std::vector<std::int16_t>) { return true; }, [] {}, [&] { return onAirS; }, [](const QString&) {}});
    QTRY_VERIFY(!modem->sendInfo().value(QStringLiteral("preparing")).toBool());
    modem->send();
    // While it goes out: a bar that runs empty, the amounts and the time.
    const auto boxesLeft = [&] {
        return item("altSendStrip")->property("segments").toString().count(QLatin1Char('1'));
    };
    QVERIFY(!item("altSendStrip")->isVisible());
    QTRY_COMPARE(modem->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    QTRY_VERIFY(item("altSendStrip")->isVisible());
    const double length = modem->sending().value(QStringLiteral("lengthS")).toDouble();
    const double bytes = modem->sending().value(QStringLiteral("bytes")).toDouble();
    QVERIFY(length > 4.0 && bytes > 2'000.0);
    onAirS = 0.0;
    QTRY_COMPARE(boxesLeft(), 32);
    onAirS = length / 2.0;
    QTRY_COMPARE(boxesLeft(), 16);
    // The decimal sign is that of the system.
    const auto amount = [&](const char* name, double kB) {
        return text(name).replace(QLatin1Char(','), QLatin1Char('.')).contains(QString::number(kB, 'f', 1) + " kB");
    };
    QVERIFY2(amount("altSendBytes", bytes / 1000.0), qPrintable(text("altSendBytes")));
    QVERIFY2(amount("altSentBytes", bytes / 2000.0), qPrintable(text("altSentBytes")));
    QVERIFY(text("altSendLength").startsWith(QStringLiteral("Dauer ")));
    QVERIFY(text("altSendLeft").startsWith(QStringLiteral("noch ")));
    QCOMPARE(left("altSendStrip") + item("altSendStrip")->width() - left("altSendList"), 319.0); // at the edge
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/alt_sending.png"));
    }
    onAirS = length;
    QTRY_COMPARE(boxesLeft(), 0);
    modem->played(true);
    QTRY_VERIFY(!item("altSendStrip")->isVisible());
    // The same picture under the same number, so the received one tells it.
    dsp::datalink::Receiver ear(48'000);
    std::vector<float> audio;
    for (std::size_t i = 0; i + 1 < pcm.size() / 2; i += 2) {
        std::int16_t v = 0;
        std::memcpy(&v, pcm.data() + i, 2);
        audio.push_back(float(v) / 32'768.0F);
    }
    ear.feed(audio.data(), audio.size());
    const dsp::datalink::Status status = ear.status();
    QVERIFY(status.bytes > 2'000);
    const dsp::datalink::Transmission wish = dsp::datalink::transmission(
        dsp::datalink::Stage::Qpsk1_2,
        {dsp::datalink::kRequestName, "DL3CCC", dsp::datalink::writeRequest({status.id, status.bytes, {{0, 1'500}}})});
    std::vector<std::int16_t> wishPcm;
    for (const float v : wish.audio) {
        wishPcm.push_back(std::int16_t(v * 32'767.0F));
    }
    play(*modem, onAir(wishPcm));
    QTRY_VERIFY(item("altResend")->isVisible());
    // The decimal sign is that of the system.
    static const QRegularExpression asked(QStringLiteral("^DL3CCC fordert 1[.,]5 von .* kB an: QSL-Card.png"));
    QVERIFY2(text("altAsked").contains(asked), qPrintable(text("altAsked")));
    modem->stop();

    // Enter in the text field: not on a busy frequency, and the text stays.
    app::FileModem::AutoTiming timing;
    timing.freeS = 0.2;
    modem->setAutoTiming(timing);
    QQuickItem* field = item("altMessageText");
    const auto enter = [&] {
        field->forceActiveFocus();
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
        QCoreApplication::sendEvent(field, &press);
    };
    field->setProperty("text", QStringLiteral("73"));
    QTRY_VERIFY(item("altMessageSend")->isEnabled());
    modem->listened(20.0);
    enter();
    QTRY_VERIFY(item("altMessageHeld")->isVisible());
    QCOMPARE(modem->sending().value(QStringLiteral("phase")).toString(), QString());
    QCOMPARE(field->property("text").toString(), QStringLiteral("73"));
    QTest::qWait(300);
    modem->listened(0.0);
    enter();
    QTRY_COMPARE(modem->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    QVERIFY(!item("altMessageHeld")->isVisible());
    modem->played(true);
    QTRY_VERIFY(field->property("text").toString().isEmpty());

    auto* large = window->findChild<QQuickWindow*>(QStringLiteral("altWindow"));
    QVERIFY(large != nullptr && !large->isVisible());
    QCOMPARE(large->title(), QStringLiteral("ALT-Modem"));
    QMetaObject::invokeMethod(item("altLarge"), "clicked");
    QTRY_VERIFY(large->isVisible());
    QVERIFY(!window->findChild<QQuickWindow*>(QStringLiteral("hamdrmWindow"))->isVisible());
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/alt.png"));
    }
    large->close();
}

// Photo of the section for the manual (7.9), as manualShotHamdrm takes that of HamDRM.
void TstApp::manualShotAltModem() {
    const QString shots = qEnvironmentVariable("STYXMTR_MANUAL_SHOTS");
    if (shots.isEmpty()) {
        QSKIP("nur mit STYXMTR_MANUAL_SHOTS");
    }
    QDir().mkpath(shots);
    resetUiSettings();
    QSettings().remove(QStringLiteral("altmodem"));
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
        painter.drawText(QRect(0, 250, 640, 80), Qt::AlignCenter, QStringLiteral("QO-100"));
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
    window->resize(1920, 1000);                     // the messages to the right of the picture
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(theme && translations);
    theme->setProperty("choice", QStringLiteral("hell"));
    translations->setProperty("language", qEnvironmentVariable("STYXMTR_SHOT_LANG", QStringLiteral("de")));

    Node other("G4ABC"); // before the list below is remembered
    app::AltModem* modem = radio.altModem();
    const auto station = [](const char* callsign) {
        return app::FileModem::Station{
            true, true, false, QStringLiteral("USB-D"), QLatin1String(callsign), 10'489'600'000.0, 300};
    };
    double onAirS = 0.0;
    modem->setFolderSource([&] { return dir.path(); });
    modem->setSender({[&] { return station("DL1EGL"); }, [](std::vector<std::int16_t>) { return true; }, [] {},
                      [&] { return onAirS; }, [](const QString&) {}});
    modem->addSendFiles({QUrl::fromLocalFile(card("QSL-Card.jpg", QStringLiteral("DL1EGL"), Qt::darkBlue, Qt::gray)),
                         QUrl::fromLocalFile(card("Station.jpg", QStringLiteral("DL1EGL"), Qt::black, Qt::gray))});
    modem->setSendChecked(1, false);
    QTRY_VERIFY(!modem->sendInfo().value(QStringLiteral("preparing")).toBool() &&
                modem->sendInfo().value(QStringLiteral("problem")).toString().isEmpty());

    // The other station: a message, then a picture, caught at three quarters.
    other.modem.setTxFormat(QStringLiteral("stage"), 3);
    modem->setTxFormat(QStringLiteral("stage"), 1);
    other.modem.sendMessage(QStringLiteral("599 in IO91, nice picture! One from me follows."));
    QTRY_COMPARE(other.sent.size(), std::size_t(1));
    other.modem.played(true);
    modem->start();
    play(*modem, onAir(other.sent[0]));
    QTRY_COMPARE(modem->messages().size(), qsizetype(1));
    modem->sendMessage(QStringLiteral("Thank you, I am ready. 73"));
    QTRY_COMPARE(modem->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    modem->played(true);
    QTRY_COMPARE(modem->messages().size(), qsizetype(2));
    other.modem.addSendFiles(
        {QUrl::fromLocalFile(card("G4ABC.png", QStringLiteral("G4ABC"), QColor(0, 90, 60), QColor(180, 220, 160)))});
    QTRY_VERIFY(!other.modem.sendInfo().value(QStringLiteral("preparing")).toBool());
    other.modem.send();
    QTRY_COMPARE(other.sent.size(), std::size_t(2));
    const std::vector<std::int16_t>& all = other.sent[1];
    const std::string pcm = onAir({all.begin(), all.begin() + std::ptrdiff_t(all.size() * 3 / 4)});
    // Without the silence behind. The end after a pause, as the picture follows once a second.
    const std::size_t end = pcm.size() - 32'000 * 6;
    play(*modem, pcm.substr(0, end - 96'000));
    QTest::qWait(1'500);
    play(*modem, pcm.substr(end - 96'000, 96'000));

    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("altSection"));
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
    QVERIFY(image.copy(cut.intersected(image.rect())).save(shots + QStringLiteral("/alt_modem.png")));
    modem->stop();

    // The own picture on its way, only the column with the list.
    QTRY_VERIFY(!modem->sendInfo().value(QStringLiteral("preparing")).toBool());
    modem->send();
    QTRY_COMPARE(modem->sending().value(QStringLiteral("phase")).toString(), QStringLiteral("sending"));
    onAirS = modem->sending().value(QStringLiteral("lengthS")).toDouble() * 0.4;
    QTest::qWait(1'500);
    const QQuickItem* strip = findItem(window->contentItem(), QStringLiteral("altSendStrip"));
    QVERIFY(strip != nullptr && strip->isVisible());
    const QQuickItem* frame = strip->parentItem(); // around the list and the bar
    const QRectF column = frame->mapRectToScene(QRectF(-6, -36, frame->width() + 12, frame->height() + 72));
    const QRect part(int(column.x() * ratio), int(column.y() * ratio), int(column.width() * ratio),
                     int(column.height() * ratio));
    QVERIFY(window->grabWindow().copy(part).save(shots + QStringLiteral("/alt_modem_tx.png")));
    modem->played(true);
}
