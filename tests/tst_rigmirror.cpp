// RigMirror: what goes out (snapshotOf), and the sender against a server on this
// computer that behaves as agreed with rigmirror.de. No request leaves the machine.
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <functional>
#include <vector>

#include "app/rig_mirror.h"

using namespace styxmtr;
using app::RigMirror;
namespace mirror = app::mirror;

namespace {

struct Request {
    QString path;
    QByteArray head;
    QJsonObject body;
    qint64 ms = 0;
};

struct Answer {
    int status = 204;
    QByteArray headers;
    QByteArray body;
    bool silent = false; // take the request and never answer
};

class Website {
public:
    Website() {
        clock.start();
        server.listen(QHostAddress::LocalHost);
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (QTcpSocket* socket = server.nextPendingConnection()) {
                QObject::connect(socket, &QTcpSocket::readyRead, &server, [this, socket] { read(socket); });
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }
    QUrl url() const { return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())); }
    std::vector<Request> to(const QString& path) const {
        std::vector<Request> out;
        for (const Request& r : requests) {
            if (r.path == path) {
                out.push_back(r);
            }
        }
        return out;
    }
    std::vector<Request> states() const { return to(QStringLiteral("/api/v1/state")); }

    std::vector<Request> requests;
    std::function<Answer(const Request&)> answer = [](const Request&) { return Answer{}; };

private:
    void read(QTcpSocket* socket) {
        QByteArray& data = buffers[socket];
        data += socket->readAll();
        const qsizetype end = data.indexOf("\r\n\r\n");
        if (end < 0) {
            return;
        }
        qsizetype length = 0;
        for (const QByteArray& line : data.left(end).split('\n')) {
            if (line.toLower().startsWith("content-length:")) {
                length = line.mid(15).trimmed().toLongLong();
            }
        }
        if (data.size() < end + 4 + length) {
            return;
        }
        Request request;
        request.head = data.left(end);
        request.path = QString::fromLatin1(request.head.split(' ').value(1));
        request.body = QJsonDocument::fromJson(data.mid(end + 4, length)).object();
        request.ms = clock.elapsed();
        buffers.remove(socket);
        requests.push_back(request);
        const Answer reply = answer(request);
        if (!reply.silent) {
            socket->write("HTTP/1.1 " + QByteArray::number(reply.status) + " X\r\n" + reply.headers +
                          (reply.status == 204 ? QByteArray()
                                               : "Content-Length: " + QByteArray::number(reply.body.size()) + "\r\n") +
                          "\r\n" + reply.body);
        }
    }

    QTcpServer server;
    QElapsedTimer clock;
    QHash<QTcpSocket*, QByteArray> buffers;
};

mirror::Inputs station() {
    mirror::Inputs in;
    in.connected = true;
    in.canTransmit = true;
    in.describe = QStringLiteral("ADALM-Pluto ip:<adresse>, 768 kHz");
    in.frequencyHz = 10'489'712'500.0;
    in.txFrequencyHz = 10'489'712'500.0;
    in.mode = QStringLiteral("USB");
    in.snrDb = 15.83;
    in.band = {{QStringLiteral("band"), QStringLiteral("qo100")}};
    in.vfo = {{QStringLiteral("vfo"), QStringLiteral("a")},
              {QStringLiteral("split"), false},
              {QStringLiteral("freq_a_hz"), 10489712500LL},
              {QStringLiteral("freq_b_hz"), 10489680000LL},
              {QStringLiteral("rit"), false},
              {QStringLiteral("rit_offset"), 120.0},
              {QStringLiteral("xit"), false},
              {QStringLiteral("xit_offset"), 0.0}};
    in.rx = {{QStringLiteral("filter_width"), 2400},
             {QStringLiteral("agc"), QStringLiteral("slow")},
             {QStringLiteral("nr_mode"), QStringLiteral("omlsa")},
             {QStringLiteral("nr_level"), 40},
             {QStringLiteral("auto_notch"), false},
             {QStringLiteral("squelch"), 30}};
    in.sMeter = {{QStringLiteral("s"), 6.57}, {QStringLiteral("plus_db"), 0.0}, {QStringLiteral("dbm"), -93.0}};
    in.beacon = {{QStringLiteral("lock"), QStringLiteral("gelockt")}};
    in.txMeter = {{QStringLiteral("power_dbm"), -3.0}};
    in.health = {{QStringLiteral("fpga_temp_c"), 51.3}, {QStringLiteral("rf_temp_c"), 38.7}};
    return in;
}

constexpr auto kKey = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

} // namespace

class TstRigMirror : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir_;
    QString keyFile() const { return dir_.filePath(QStringLiteral("rigmirror.key")); }
    void writeKey() const {
        QFile file(keyFile());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(kKey);
    }
    // A paired sender against the website, with the state in `in`.
    std::unique_ptr<RigMirror> sender(Website& site, mirror::Inputs& in, const mirror::Timing& timing) {
        writeKey();
        auto out = std::make_unique<RigMirror>(
            [&in](const mirror::Shares& shares) { return mirror::snapshotOf(in, shares); }, keyFile());
        out->setBaseUrl(site.url());
        out->setTiming(timing);
        return out;
    }
    static mirror::Timing quick() {
        mirror::Timing t;
        t.tickMs = 10;
        t.gapMs = 60;
        t.meterMs = 250;
        t.heartbeatMs = 600;
        t.silenceMs = 1'500;
        t.requestMs = 400;
        t.occupiedMs = 300;
        t.backoffFirstMs = 100;
        t.backoffMaxMs = 400;
        return t;
    }

private Q_SLOTS:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("DL1EGL-Test"));
        QCoreApplication::setApplicationName(QStringLiteral("tst_rigmirror"));
        QVERIFY(dir_.isValid());
    }
    void init() {
        QSettings().clear();
        QFile::remove(keyFile());
    }
    void cleanupTestCase() { QSettings().clear(); }

    // Exactly the agreed fields, nothing else of what the rig knows.
    void sendsOnlyTheAllowedFields() {
        const mirror::Snapshot shot = mirror::snapshotOf(station(), {});
        QCOMPARE(shot.hidden, QString());
        const QJsonObject expected{{QStringLiteral("frequencyHz"), 10489712500LL},
                                   {QStringLiteral("txFrequencyHz"), 10489712500LL},
                                   {QStringLiteral("band"), QStringLiteral("qo100")},
                                   {QStringLiteral("mode"), QStringLiteral("USB")},
                                   {QStringLiteral("onAir"), false},
                                   {QStringLiteral("vfo"), QStringLiteral("a")},
                                   {QStringLiteral("split"), false},
                                   {QStringLiteral("filterWidthHz"), 2400},
                                   {QStringLiteral("agc"), QStringLiteral("slow")},
                                   {QStringLiteral("nr"), 40},
                                   {QStringLiteral("autoNotch"), false},
                                   {QStringLiteral("beacon"), QStringLiteral("locked")}};
        QCOMPARE(shot.state, expected);
        const QJsonObject meters{
            {QStringLiteral("s"), 6.6}, {QStringLiteral("sPlusDb"), 0.0}, {QStringLiteral("snrDb"), 15.8}};
        QCOMPARE(shot.meters, meters);
        // Eleven digits stay an integer in the JSON.
        QVERIFY(QJsonDocument(shot.state).toJson(QJsonDocument::Compact).contains("\"frequencyHz\":10489712500,"));
    }

    void releasedValuesOnlyWhenReleased() {
        mirror::Shares all;
        all.power = all.temperatures = all.otherVfo = true;
        const QJsonObject open = mirror::snapshotOf(station(), all).state;
        QCOMPARE(open.value(QStringLiteral("powerDbm")).toDouble(), -3.0);
        QCOMPARE(open.value(QStringLiteral("fpgaTempC")).toDouble(), 51.3);
        QCOMPARE(open.value(QStringLiteral("rfTempC")).toDouble(), 38.7);
        QCOMPARE(open.value(QStringLiteral("otherVfoHz")).toInteger(), 10489680000LL);
    }

    // With split the transmit frequency would give the other VFO away.
    void splitHidesTheOtherVfo() {
        mirror::Inputs in = station();
        in.vfo[QStringLiteral("split")] = true;
        in.txFrequencyHz = 10'489'680'000.0;
        QVERIFY(!mirror::snapshotOf(in, {}).state.contains(QStringLiteral("txFrequencyHz")));
        QVERIFY(!mirror::snapshotOf(in, {}).state.contains(QStringLiteral("otherVfoHz")));
        mirror::Shares shares;
        shares.otherVfo = true;
        QCOMPARE(mirror::snapshotOf(in, shares).state.value(QStringLiteral("txFrequencyHz")).toInteger(),
                 10489680000LL);
        // Outside the five bands not even when released.
        in.vfo[QStringLiteral("freq_b_hz")] = 100'000'000LL;
        in.txFrequencyHz = 100'000'000.0;
        const QJsonObject outside = mirror::snapshotOf(in, shares).state;
        QVERIFY(!outside.contains(QStringLiteral("txFrequencyHz")));
        QVERIFY(!outside.contains(QStringLiteral("otherVfoHz")));
        // VFO B active: the other one is A.
        mirror::Inputs onB = station();
        onB.vfo[QStringLiteral("vfo")] = QStringLiteral("b");
        QCOMPARE(mirror::snapshotOf(onB, shares).state.value(QStringLiteral("otherVfoHz")).toInteger(), 10489712500LL);
    }

    void missingMeansOff() {
        mirror::Inputs in = station();
        in.vfo[QStringLiteral("rit")] = true;
        in.vfo[QStringLiteral("xit")] = true;
        in.rx[QStringLiteral("nr_mode")] = QStringLiteral("off");
        in.snrDb = std::numeric_limits<double>::quiet_NaN();
        in.sMeter.clear();
        const mirror::Snapshot shot = mirror::snapshotOf(in, {});
        QCOMPARE(shot.state.value(QStringLiteral("ritHz")).toInt(), 120);
        QVERIFY(shot.state.contains(QStringLiteral("xitHz"))); // on without an offset is 0, not missing
        QCOMPARE(shot.state.value(QStringLiteral("xitHz")).toInt(-1), 0);
        QVERIFY(!shot.state.contains(QStringLiteral("nr")));
        QVERIFY(shot.meters.isEmpty());
        // The beacon only on QO-100.
        in.frequencyHz = in.txFrequencyHz = 433'500'000.0;
        in.band[QStringLiteral("band")] = QStringLiteral("70cm");
        QVERIFY(!mirror::snapshotOf(in, {}).state.contains(QStringLiteral("beacon")));
    }

    void hiddenWhereNothingMayShow() {
        const auto why = [](const std::function<void(mirror::Inputs&)>& change) {
            mirror::Inputs in = station();
            change(in);
            const mirror::Snapshot shot = mirror::snapshotOf(in, {});
            return shot.state.isEmpty() && shot.meters.isEmpty() ? shot.hidden : QStringLiteral("leaks");
        };
        QCOMPARE(why([](auto& in) { in.connected = false; }), QStringLiteral("disconnected"));
        for (const char* name : {"ADALM-Pluto synth:, 768 kHz", "ADALM-Pluto fake:, qo100", "ADALM-Pluto replay:x",
                                 "SynthBackend", "MemoryBackend", "ADALM-Pluto"}) {
            QCOMPARE(why([name](auto& in) { in.describe = QLatin1String(name); }), QStringLiteral("simulated"));
        }
        for (const char* name : {"ADALM-Pluto ip:<adresse>, 768 kHz", "ADALM-Pluto usb:1.2.5, 768 kHz"}) {
            QCOMPARE(why([name](auto& in) { in.describe = QLatin1String(name); }), QStringLiteral("leaks"));
        }
        QCOMPARE(why([](auto& in) { in.describe.clear(); }), QStringLiteral("simulated"));
        QCOMPARE(why([](auto& in) { in.iqPlayback = true; }), QStringLiteral("playback"));
        QCOMPARE(why([](auto& in) { in.mode = QStringLiteral("WFM"); }), QStringLiteral("band"));
        QCOMPARE(why([](auto& in) {
                     in.frequencyHz = 100'000'000.0;
                     in.band[QStringLiteral("band")] = QStringLiteral("general");
                 }),
                 QStringLiteral("band"));
        // The frequency has already moved on, the band not yet.
        QCOMPARE(why([](auto& in) { in.frequencyHz = 100'000'000.0; }), QStringLiteral("band"));
    }

    void codesAndKeys() {
        QCOMPARE(mirror::normalizedCode(QStringLiteral(" ab3 k7q ")), QStringLiteral("AB3K7Q"));
        QVERIFY(mirror::normalizedCode(QStringLiteral("AB0K7Q")).isEmpty());
        QVERIFY(mirror::normalizedCode(QStringLiteral("AB3K7")).isEmpty());
        QCOMPARE(mirror::newKey().size(), 64);
        QVERIFY(mirror::newKey() != mirror::newKey());
        // SHA-256 over the text of the key, not over its bytes.
        QCOMPARE(mirror::keyDigest("abc"),
                 QByteArray("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    }

    // The key goes to https only, apart from this computer.
    void refusesPlainHttp() {
        RigMirror m([](const mirror::Shares&) { return mirror::Snapshot{}; }, keyFile());
        QVERIFY(!m.setBaseUrl(QUrl(QStringLiteral("http://rigmirror.de"))));
        QVERIFY(m.setBaseUrl(QUrl(QStringLiteral("https://rigmirror.de"))));
    }

    void pairs() {
        Website site;
        RigMirror m([](const mirror::Shares&) { return mirror::Snapshot{}; }, keyFile());
        m.setBaseUrl(site.url());
        m.setTiming(quick());
        m.setEnabled(true);
        QVERIFY2(!m.enabled(), "nothing may be switched on in advance");
        m.pair(QStringLiteral("12"));
        QCOMPARE(m.pairError(), QStringLiteral("code"));
        QVERIFY(site.requests.empty());

        // The first answer is lost: the same code goes out again with the same digest.
        int tries = 0;
        site.answer = [&tries](const Request&) {
            Answer a;
            a.silent = ++tries == 1;
            a.status = 200;
            a.body = R"({"callsign":"DL0TEST","device":"StyXmtr"})";
            return a;
        };
        m.setDeviceName(QStringLiteral("Shack-PC"));
        m.pair(QStringLiteral("ab3 k7q"));
        QVERIFY(m.pairing());
        QTRY_VERIFY(m.paired());
        QVERIFY(!m.pairing());
        QCOMPARE(site.requests.size(), 2u);
        QCOMPARE(site.requests[0].path, QStringLiteral("/api/v1/pair"));
        QCOMPARE(site.requests[0].body, site.requests[1].body);
        QCOMPARE(site.requests[0].body.value(QStringLiteral("code")).toString(), QStringLiteral("AB3K7Q"));
        QCOMPARE(site.requests[0].body.value(QStringLiteral("name")).toString(), QStringLiteral("Shack-PC"));
        QCOMPARE(m.callsign(), QStringLiteral("DL0TEST"));
        QVERIFY2(!m.enabled(), "pairing alone makes nothing public");

        QFile file(keyFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray key = file.readAll().trimmed();
        QCOMPARE(QString::fromLatin1(mirror::keyDigest(key)),
                 site.requests[0].body.value(QStringLiteral("keySha256")).toString());
        // Neither the settings nor the pairing request carry the key itself.
        const QSettings settings;
        for (const QString& name : settings.allKeys()) {
            QVERIFY(!settings.value(name).toString().contains(QString::fromLatin1(key)));
        }
        QVERIFY(!QJsonDocument(site.requests[0].body).toJson().contains(key));
#ifndef _WIN32
        QCOMPARE(QFileInfo(keyFile()).permissions() & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
#endif
    }

    void pairingFails() {
        Website site;
        site.answer = [](const Request&) { return Answer{404, {}, R"({"error":"code"})", false}; };
        RigMirror m([](const mirror::Shares&) { return mirror::Snapshot{}; }, keyFile());
        m.setBaseUrl(site.url());
        m.setTiming(quick());
        m.pair(QStringLiteral("AB3K7Q"));
        QTRY_COMPARE(m.pairError(), QStringLiteral("unknown"));
        QVERIFY(!m.paired());
        QVERIFY(!QFile::exists(keyFile()));
    }

    void sendsAndSignsOff() {
        Website site;
        mirror::Inputs in = station();
        auto m = sender(site, in, quick());
        QTest::qWait(100);
        QVERIFY2(site.requests.empty(), "off by default");
        m->setEnabled(true);
        QTRY_COMPARE(m->state(), QStringLiteral("online"));
        const Request first = site.states().front();
        QVERIFY(first.head.contains("Bearer " + QByteArray(kKey)));
        QCOMPARE(first.body.value(QStringLiteral("app")).toString(), QStringLiteral("StyXmtr"));
        QCOMPARE(first.body.value(QStringLiteral("seq")).toInteger(), 1);
        QCOMPARE(first.body.value(QStringLiteral("online")).toBool(), true);
        QCOMPARE(first.body.value(QStringLiteral("s")).toDouble(), 6.6);
        QVERIFY(!first.body.value(QStringLiteral("session")).toString().isEmpty());

        // WFM: one sign-off with nothing but the frame, then silence.
        in.mode = QStringLiteral("WFM");
        QTRY_COMPARE(m->state(), QStringLiteral("band"));
        QTRY_VERIFY(!site.states().back().body.value(QStringLiteral("online")).toBool(true));
        const std::size_t count = site.states().size();
        QTest::qWait(900); // longer than the heartbeat
        QCOMPARE(site.states().size(), count);
        const QStringList frame{QStringLiteral("app"), QStringLiteral("online"), QStringLiteral("seq"),
                                QStringLiteral("session"), QStringLiteral("version")};
        QCOMPARE(site.states().back().body.keys(), frame);

        // Back again: the same session goes on counting.
        in.mode = QStringLiteral("USB");
        QTRY_COMPARE(m->state(), QStringLiteral("online"));
        m->setEnabled(false);
        QTRY_VERIFY(!site.states().back().body.value(QStringLiteral("online")).toBool(true));
        QCOMPARE(m->state(), QStringLiteral("off"));
        QVERIFY2(m->paired(), "switching off keeps the key");
        qint64 seq = 0;
        for (const Request& r : site.states()) {
            QCOMPARE(r.body.value(QStringLiteral("seq")).toInteger(), ++seq);
            QCOMPARE(r.body.value(QStringLiteral("session")), first.body.value(QStringLiteral("session")));
        }
    }

    // With the agreed values: four a second while tuning, the meters once a second,
    // and a sign of life after five seconds.
    void keepsTheAgreedPace() {
        Website site;
        mirror::Inputs in = station();
        auto m = sender(site, in, mirror::Timing{});
        m->setEnabled(true);
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 2'000) {
            in.frequencyHz += 10.0; // turning the VFO, and the meter never stands still
            in.sMeter[QStringLiteral("s")] = 1.0 + double(clock.elapsed() % 80) / 10.0;
            QTest::qWait(15);
        }
        const std::vector<Request> turning = site.states();
        QVERIFY2(turning.size() >= 6 && turning.size() <= 9, qPrintable(QString::number(turning.size())));
        // Seen from the server: a message that arrives late shortens the pause to the next
        // one (up to 71 ms on the Mac runner). Over four pauses that hardly counts.
        for (std::size_t i = 1; i < turning.size(); ++i) {
            QVERIFY2(turning[i].ms - turning[i - 1].ms >= 100,
                     qPrintable(QString::number(turning[i].ms - turning[i - 1].ms)));
        }
        for (std::size_t i = 4; i < turning.size(); ++i) {
            QVERIFY2(turning[i].ms - turning[i - 4].ms >= 850,
                     qPrintable(QString::number(turning[i].ms - turning[i - 4].ms)));
        }
        int meterChanges = 0;
        for (std::size_t i = 1; i < turning.size(); ++i) {
            meterChanges += turning[i].body.value(QStringLiteral("s")) !=
                            turning[i - 1].body.value(QStringLiteral("s"));
        }
        QVERIFY2(meterChanges <= 2, qPrintable(QString::number(meterChanges)));
        QTest::qWait(1'500); // the last meter value goes out
        const std::size_t before = site.states().size();
        const qint64 last = site.states().back().ms;
        QTRY_VERIFY_WITH_TIMEOUT(site.states().size() > before, 6'000);
        const qint64 pause = site.states().back().ms - last;
        QVERIFY2(pause >= 4'800 && pause <= 5'600, qPrintable(QString::number(pause)));
    }

    // Never two at once, and only the latest state counts.
    void oneRequestAtATime() {
        Website site;
        mirror::Inputs in = station();
        // The limit far beyond the changes below, also where short waits take much longer
        // than asked for.
        mirror::Timing timing = quick();
        timing.requestMs = 3'000;
        auto m = sender(site, in, timing);
        site.answer = [](const Request&) {
            Answer a;
            a.silent = true;
            return a;
        };
        m->setEnabled(true);
        QTRY_COMPARE(site.states().size(), 1u);
        for (int i = 0; i < 10; ++i) {
            in.frequencyHz += 100.0;
            QTest::qWait(20);
        }
        QCOMPARE(site.states().size(), 1u);
        site.answer = [](const Request&) { return Answer{}; };
        // After the limit and the first pause.
        QTRY_COMPARE_WITH_TIMEOUT(site.states().size(), 2u, 10'000);
        QCOMPARE(site.states().back().body.value(QStringLiteral("frequencyHz")).toInteger(), 10489713500LL);
        QTRY_COMPARE(m->state(), QStringLiteral("online"));
    }

    void answersOfTheServer() {
        Website site;
        mirror::Inputs in = station();
        auto m = sender(site, in, quick());
        int status = 409;
        QByteArray headers;
        site.answer = [&](const Request&) { return Answer{status, headers, R"({"error":"x"})", false}; };
        m->setEnabled(true);

        // Another sender: waits and asks again.
        QTRY_COMPARE(m->state(), QStringLiteral("waiting"));
        std::size_t count = site.states().size();
        QTRY_VERIFY(site.states().size() > count);

        // Not understood: silent until the state is a new one.
        status = 422;
        QTRY_COMPARE(m->state(), QStringLiteral("rejected"));
        count = site.states().size();
        QTest::qWait(900);
        QCOMPARE(site.states().size(), count);
        status = 500;
        in.frequencyHz += 100.0;

        // Out of order: growing pauses.
        QTRY_COMPARE(m->state(), QStringLiteral("http"));
        QTest::qWait(1'300);
        const std::vector<Request> all = site.states();
        qint64 longest = 0; // of the last two, one that arrives late shortens only one of them
        for (std::size_t i = all.size() - 2; i < all.size(); ++i) {
            longest = std::max(longest, all[i].ms - all[i - 1].ms);
        }
        QVERIFY2(longest >= 350, qPrintable(QString::number(longest)));

        status = 429;
        headers = "Retry-After: 1\r\n";
        QTRY_COMPARE(m->state(), QStringLiteral("rate"));
        count = site.states().size();
        QTest::qWait(700);
        QCOMPARE(site.states().size(), count);
        QTRY_VERIFY(site.states().size() > count);
        headers.clear();

        // Revoked: stops for good, also over the heartbeat.
        status = 401;
        QTRY_COMPARE_WITH_TIMEOUT(m->state(), QStringLiteral("key"), 5'000);
        count = site.states().size();
        QTest::qWait(900);
        QCOMPARE(site.states().size(), count);

        status = 410;
        m->setEnabled(false);
        m->setEnabled(true);
        QTRY_COMPARE(m->state(), QStringLiteral("deleted"));
    }

    // The key must not follow a redirect to another address.
    void doesNotFollowRedirects() {
        Website site;
        Website other;
        mirror::Inputs in = station();
        auto m = sender(site, in, quick());
        site.answer = [&other](const Request&) {
            return Answer{307, "Location: " + other.url().toEncoded() + "/api/v1/state\r\n", {}, false};
        };
        m->setEnabled(true);
        QTRY_COMPARE(m->state(), QStringLiteral("http"));
        QTest::qWait(200);
        QVERIFY(other.requests.empty());
    }

    void unpairs() {
        Website site;
        mirror::Inputs in = station();
        auto m = sender(site, in, quick());
        m->setEnabled(true);
        QTRY_COMPARE(m->state(), QStringLiteral("online"));
        m->unpair();
        QVERIFY(!m->paired());
        QVERIFY(!m->enabled());
        QVERIFY(!QFile::exists(keyFile()));
        QTRY_COMPARE(site.to(QStringLiteral("/api/v1/unpair")).size(), 1u);
        QVERIFY(site.to(QStringLiteral("/api/v1/unpair")).front().head.contains("Bearer " + QByteArray(kKey)));
        QTest::qWait(100);
        QVERIFY(!m->revokeByHand());

        // Without the server the file goes as well, and the operator is told.
        auto offline = sender(site, in, quick());
        offline->setBaseUrl(QUrl(QStringLiteral("http://127.0.0.1:9")));
        offline->unpair();
        QVERIFY(!QFile::exists(keyFile()));
        QTRY_VERIFY_WITH_TIMEOUT(offline->revokeByHand(), 5'000);
    }

    // At the end of the program the event loop no longer runs.
    void signsOffAtTheEnd() {
        Website site;
        mirror::Inputs in = station();
        auto m = sender(site, in, quick());
        m->setEnabled(true);
        QTRY_COMPARE(m->state(), QStringLiteral("online"));
        m->shutdown();
        QVERIFY(!site.states().back().body.value(QStringLiteral("online")).toBool(true));
        QVERIFY2(QSettings().value(QStringLiteral("rigmirror/enabled")).toBool(), "on again at the next start");

        auto stuck = sender(site, in, quick());
        QTRY_COMPARE(stuck->state(), QStringLiteral("online"));
        site.answer = [](const Request&) {
            Answer a;
            a.silent = true;
            return a;
        };
        QElapsedTimer clock;
        clock.start();
        stuck->shutdown(300);
        QVERIFY2(clock.elapsed() < 1'000, qPrintable(QString::number(clock.elapsed())));
    }
};

QTEST_GUILESS_MAIN(TstRigMirror)
#include "tst_rigmirror.moc"
