// StyXmtr-Reporter: what goes out and when, against a server on this computer that
// answers like the real one. No request leaves the machine.
#include <QElapsedTimer>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QtTest>

#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

#include "app/reporter.h"

using namespace styxmtr;
using app::Reporter;
namespace report = app::report;

namespace {

struct Request {
    QByteArray head;
    QUrlQuery fields;
    qint64 ms = 0;
    QString field(const char* name) const { return fields.queryItemValue(QLatin1String(name)); }
};

struct Answer {
    int status = 200;
    QByteArray body = R"({"v":1,"now":"2027-01-01T08:33:10Z","poll_s":60,"stations":[]})";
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
    QUrl url() const { return QUrl(QStringLiteral("http://127.0.0.1:%1/Reporter").arg(server.serverPort())); }
    std::vector<Request> of(const char* action) const {
        std::vector<Request> out;
        for (const Request& r : requests) {
            if (r.field("action") == QLatin1String(action)) {
                out.push_back(r);
            }
        }
        return out;
    }
    std::size_t reports() const { return of("report").size(); }
    std::size_t offs() const { return of("off").size(); }
    std::size_t gets() const {
        return std::size_t(std::count_if(requests.begin(), requests.end(), [](const Request& r) {
            return r.head.startsWith("GET /Reporter/api.php ") && r.fields.isEmpty();
        }));
    }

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
        request.fields = QUrlQuery(QString::fromLatin1(data.mid(end + 4, length)));
        request.ms = clock.elapsed();
        buffers.remove(socket);
        requests.push_back(request);
        const Answer a = answer(request);
        if (a.silent) {
            return;
        }
        socket->write("HTTP/1.1 " + QByteArray::number(a.status) + " X\r\nConnection: close\r\nContent-Length: " +
                      QByteArray::number(a.body.size()) + "\r\n\r\n" + a.body);
        socket->disconnectFromHost();
    }

    QTcpServer server;
    QHash<QTcpSocket*, QByteArray> buffers;
    QElapsedTimer clock;
};

report::Inputs station() {
    report::Inputs in;
    in.connected = true;
    in.describe = QStringLiteral("ADALM-Pluto ip:<adresse>, 768 kHz");
    in.callsign = QStringLiteral("DL0TEST");
    in.frequencyHz = 10'489'870'100.0;
    in.mode = QStringLiteral("USB");
    return in;
}

// The rules at a hundredth and less of their length, far enough apart to tell them from
// each other on a slow machine.
report::Timing quick() {
    report::Timing t;
    t.tickMs = 10;
    t.settleMs = 100;
    t.gapMs = 800;
    t.periodMs = 2'400;
    t.keepMs = 60'000;
    t.requestMs = 400;
    t.backoffFirstMs = 300;
    t.backoffMaxMs = 1'200;
    t.pollMinMs = 500;
    t.pollMaxMs = 1'000;
    return t;
}

Answer refusal(int status, const char* reason) {
    return {status, QByteArray(R"({"v":1,"error":")") + reason + "\"}", false};
}

} // namespace

class TstReporter : public QObject {
    Q_OBJECT

private:
    static std::unique_ptr<Reporter> sender(Website& site, report::Inputs& in, const report::Timing& timing = quick()) {
        auto out = std::make_unique<Reporter>([&in] { return report::snapshotOf(in); });
        out->setBaseUrl(site.url());
        out->setTiming(timing);
        out->setNoticed(true);
        return out;
    }

private Q_SLOTS:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("DL1EGL-Test"));
        QCoreApplication::setApplicationName(QStringLiteral("tst_reporter"));
    }
    void init() { QSettings().clear(); }
    void cleanupTestCase() { QSettings().clear(); }

    void hiddenWhereNothingMayShow() {
        const auto why = [](const std::function<void(report::Inputs&)>& change) {
            report::Inputs in = station();
            change(in);
            return report::snapshotOf(in).hidden;
        };
        QCOMPARE(why([](auto&) {}), QString());
        QCOMPARE(why([](auto& in) { in.connected = false; }), QStringLiteral("disconnected"));
        QCOMPARE(why([](auto& in) { in.iqPlayback = true; }), QStringLiteral("playback"));
        for (const char* name : {"ADALM-Pluto synth:, 768 kHz", "ADALM-Pluto fake:, qo100", "ADALM-Pluto replay:x",
                                 "SynthBackend", "ADALM-Pluto", ""}) {
            QCOMPARE(why([name](auto& in) { in.describe = QLatin1String(name); }), QStringLiteral("simulated"));
        }
        for (const char* name : {"ADALM-Pluto usb:1.2.5, 768 kHz", "RTL-SDR rtl:0 (Tuner R820T2), 1536 kHz",
                                 "Airspy HF+ airspyhf:0 (1234), 768 kHz"}) {
            QCOMPARE(why([name](auto& in) { in.describe = QLatin1String(name); }), QString());
        }
        for (const double hz : {10'489'499'999.0, 10'490'000'001.0, 145'500'000.0}) {
            QCOMPARE(why([hz](auto& in) { in.frequencyHz = hz; }), QStringLiteral("band"));
        }
        for (const double hz : {10'489'500'000.0, 10'490'000'000.0}) {
            QCOMPARE(why([hz](auto& in) { in.frequencyHz = hz; }), QString());
        }
        for (const char* call : {"", "HALLO", "123", "DL/", "-1"}) {
            QCOMPARE(why([call](auto& in) { in.callsign = QLatin1String(call); }), QStringLiteral("callsign"));
        }
        report::Inputs in = station();
        in.callsign = QStringLiteral("dl0test/p-1");
        QCOMPARE(report::snapshotOf(in).callsign, QStringLiteral("DL0TEST/P"));
    }

    void offByDefaultAndOnlyAfterTheNote() {
        Website site;
        report::Inputs in = station();
        Reporter r([&in] { return report::snapshotOf(in); });
        r.setBaseUrl(site.url());
        r.setTiming(quick());
        QVERIFY(!r.enabled());
        r.setEnabled(true);
        QVERIFY(!r.enabled());
        QTest::qWait(400);
        QVERIFY(site.requests.empty());
        // A copied settings file does not replace the note either.
        QSettings().setValue(QStringLiteral("reporter/enabled"), true);
        QVERIFY(!Reporter([&in] { return report::snapshotOf(in); }).enabled());
        QSettings().setValue(QStringLiteral("reporter/noticed"), true);
        report::Inputs off;
        QVERIFY(Reporter([&off] { return report::snapshotOf(off); }).enabled());
    }

    void sendsOnlyTheAgreedFields() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QCOMPARE(r->state(), QStringLiteral("starting"));
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        const Request first = site.requests.at(0);
        QVERIFY(first.head.startsWith("POST /Reporter/api.php "));
        QCOMPARE(first.fields.queryItems().size(), 5);
        QCOMPARE(first.field("action"), QStringLiteral("report"));
        QCOMPARE(first.field("call"), QStringLiteral("DL0TEST"));
        QCOMPARE(first.field("hz"), QStringLiteral("10489870100"));
        QCOMPARE(first.field("mode"), QStringLiteral("USB"));
        static const QRegularExpression session(QStringLiteral("^[0-9a-f]{32}$"));
        QVERIFY(session.match(first.field("session")).hasMatch());
        QCOMPARE(r->reportedAt(), QDateTime(QDate(2027, 1, 1), QTime(8, 33, 10), QTimeZone::UTC));
    }

    void withoutAChangeOnlyTheRegularReport() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(site.reports(), std::size_t(1));
        in.frequencyHz += 99.0; // fine tuning
        QTest::qWait(1'500);    // past the gap, short of the period
        QCOMPARE(site.reports(), std::size_t(1));
        QTRY_COMPARE(site.reports(), std::size_t(2));
        const auto sent = site.of("report");
        QVERIFY(sent.at(1).ms - sent.at(0).ms >= 2'300);
        QCOMPARE(sent.at(1).field("hz"), QStringLiteral("10489870199")); // the exact value goes along
    }

    // Whoever turns the VFO within the gap causes one report, with the final frequency.
    void changesWaitForTheGap() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(site.reports(), std::size_t(1));
        for (int i = 0; i < 5; ++i) {
            in.frequencyHz += 1'000.0;
            QTest::qWait(40);
        }
        QTRY_COMPARE(site.reports(), std::size_t(2));
        const auto sent = site.of("report");
        QVERIFY(sent.at(1).ms - sent.at(0).ms >= 750);
        QCOMPARE(sent.at(1).field("hz"), QStringLiteral("10489875100"));
        in.mode = QStringLiteral("CW");
        QTRY_COMPARE(site.reports(), std::size_t(3));
        QCOMPARE(site.requests.back().field("mode"), QStringLiteral("CW"));
    }

    // The gap is over: not the first step goes out, but the frequency the VFO rests on.
    void waitsUntilTheVfoRests() {
        Website site;
        report::Inputs in = station();
        report::Timing timing = quick();
        timing.settleMs = 500;
        timing.gapMs = 600;
        timing.periodMs = 60'000;
        auto r = sender(site, in, timing);
        r->setEnabled(true);
        QTRY_COMPARE(site.reports(), std::size_t(1));
        QTest::qWait(700);
        for (int i = 0; i < 8; ++i) {
            in.frequencyHz += 500.0;
            QTest::qWait(50);
        }
        QCOMPARE(site.reports(), std::size_t(1));
        QTRY_COMPARE(site.reports(), std::size_t(2));
        QCOMPARE(site.requests.back().field("hz"), QStringLiteral("10489874100"));
    }

    void signsOffWhenSwitchedOffAndWhenHidden() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        in.frequencyHz = 145'500'000.0;
        QTRY_COMPARE(site.offs(), std::size_t(1));
        QCOMPARE(site.requests.back().field("session"), site.requests.front().field("session"));
        QCOMPARE(site.requests.back().fields.queryItems().size(), 2);
        QCOMPARE(r->state(), QStringLiteral("band"));
        // Back on QO-100 it reports again, and not without the gap.
        in.frequencyHz = 10'489'700'000.0;
        QTRY_COMPARE(site.reports(), std::size_t(2));
        const auto sent = site.of("report");
        QVERIFY(sent.at(1).ms - sent.at(0).ms >= 750);
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        r->setEnabled(false);
        QCOMPARE(r->state(), QStringLiteral("off"));
        QTRY_COMPARE(site.offs(), std::size_t(2));
        QTest::qWait(1'000);
        QCOMPARE(site.requests.size(), std::size_t(4)); // silent from now on
        QVERIFY(!QSettings().value(QStringLiteral("reporter/enabled")).toBool());
    }

    // Nothing reported, nothing to sign off.
    void noSignOffWithoutAReport() {
        Website site;
        report::Inputs in = station();
        in.connected = false;
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("disconnected"));
        r->setEnabled(false);
        r->shutdown();
        QTest::qWait(200);
        QVERIFY(site.requests.empty());
    }

    void shutdownSignsOffAfterTheReportUnderWay() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        r->shutdown();
        QCOMPARE(site.offs(), std::size_t(1));
        QCOMPARE(site.requests.back().field("action"), QStringLiteral("off"));
        QVERIFY(QSettings().value(QStringLiteral("reporter/enabled")).toBool()); // on again next time
        // A server that does not answer holds the end up only for a moment.
        auto second = sender(site, in);
        second->setEnabled(false);
        second->setEnabled(true);
        QTRY_COMPARE(second->state(), QStringLiteral("online"));
        site.answer = [](const Request&) { return Answer{200, {}, true}; };
        QElapsedTimer clock;
        clock.start();
        second->shutdown(300);
        QVERIFY(clock.elapsed() < 2'000);
    }

    void pausesWhenTheServerIsDown() {
        Website site;
        report::Inputs in = station();
        site.answer = [](const Request&) { return Answer{500, "x", false}; };
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("http"));
        // A hotspot answers with 200 and a login page: no report either.
        site.answer = [](const Request&) { return Answer{200, "<html>", false}; };
        QTRY_COMPARE(site.reports(), std::size_t(2));
        QTest::qWait(100);
        QCOMPARE(r->state(), QStringLiteral("http"));
        QVERIFY(!r->reportedAt().isValid());
        site.answer = [](const Request&) { return Answer{}; };
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
    }

    void noAnswerMeansOffline() {
        Website site;
        report::Inputs in = station();
        site.answer = [](const Request&) { return Answer{200, {}, true}; };
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("offline"));
        // The report may have arrived all the same: it is signed off.
        site.answer = [](const Request&) { return Answer{}; };
        r->setEnabled(false);
        QTRY_COMPARE(site.offs(), std::size_t(1));
    }

    void aRefusedCallsignIsNotRepeated() {
        Website site;
        report::Inputs in = station();
        site.answer = [](const Request&) { return refusal(403, "blocked"); };
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("blocked"));
        in.frequencyHz += 5'000.0;
        QTest::qWait(1'200);
        QCOMPARE(site.reports(), std::size_t(1));
        site.answer = [](const Request&) { return Answer{}; };
        in.callsign = QStringLiteral("DL0TEST/P");
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
    }

    void tooManyReportsMeanAPause() {
        Website site;
        report::Inputs in = station();
        site.answer = [](const Request&) { return refusal(429, "limit"); };
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("rate"));
        site.answer = [](const Request&) { return Answer{}; };
        // Off and on does not get around it.
        r->setEnabled(false);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("rate"));
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        const auto sent = site.of("report");
        QCOMPARE(sent.size(), std::size_t(2));
        QVERIFY(sent.at(1).ms - sent.at(0).ms >= 1'150);
    }

    // A sign-off turned away is tried again after the pause, not with every tick.
    void aSignOffTurnedAwayWaits() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        site.answer = [](const Request&) { return refusal(429, "limit"); };
        r->setEnabled(false);
        QTRY_COMPARE(site.offs(), std::size_t(1));
        QTest::qWait(500);
        QCOMPARE(site.offs(), std::size_t(1));
        site.answer = [](const Request&) { return Answer{}; };
        QTRY_COMPARE(site.offs(), std::size_t(2));
    }

    // Off and on again signs off and back on, and still keeps the gap.
    void offAndOnKeepsTheGap() {
        Website site;
        report::Inputs in = station();
        auto r = sender(site, in);
        r->setEnabled(true);
        QTRY_COMPARE(r->state(), QStringLiteral("online"));
        r->setEnabled(false);
        QTRY_COMPARE(site.offs(), std::size_t(1));
        r->setEnabled(true);
        QTRY_COMPARE(site.reports(), std::size_t(2));
        const auto sent = site.of("report");
        QVERIFY(sent.at(1).ms - sent.at(0).ms >= 750);
    }

    // -- The list ------------------------------------------------------------

    void listTakesOnlyWhatMakesSense() {
        const auto parse = [](const QByteArray& json) {
            return report::stationsOf(QJsonDocument::fromJson(json).object());
        };
        const auto list = parse(R"({"v":1,"now":"2027-01-01T08:33:10Z","stations":[
            {"call":"DL0OLD","hz":10489600000,"mode":"CW","utc":"2027-01-01T08:20:00Z"},
            {"call":"DL0TEST","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:32:10Z"},
            {"call":"DL0FUT","hz":10489870100,"mode":"USB-D","utc":"2027-01-01T09:00:00Z"},
            {"call":"<b>X1","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:32:10Z"},
            {"call":"DL0BAND","hz":145500000,"mode":"FM","utc":"2027-01-01T08:32:10Z"},
            {"call":"DL0MODE","hz":10489870100,"mode":"<i>","utc":"2027-01-01T08:32:10Z"},
            {"call":"DL0TIME","hz":10489870100,"mode":"USB","utc":"gestern"},
            7, {}]})");
        QCOMPARE(list.size(), std::size_t(3));
        QCOMPARE(list.at(0).callsign, QStringLiteral("DL0FUT")); // newest first, never younger than now
        QCOMPARE(list.at(0).ageMs, qint64(0));
        QCOMPARE(list.at(1).callsign, QStringLiteral("DL0TEST"));
        QCOMPARE(list.at(1).ageMs, qint64(60'000));
        QCOMPARE(list.at(1).hz, qint64(10'489'870'100));
        QCOMPARE(list.at(2).callsign, QStringLiteral("DL0OLD"));
        QVERIFY(parse(R"({"v":1})").empty());
    }

    // Reading along without reporting: only while somebody looks, in the server's rhythm.
    void fetchesOnlyWhileWatched() {
        Website site;
        site.answer = [](const Request&) {
            return Answer{200, R"({"v":1,"now":"2027-01-01T08:33:10Z","poll_s":0.7,"stations":[
                {"call":"DL0OLD","hz":10489600000,"mode":"CW","utc":"2027-01-01T08:13:10Z"},
                {"call":"DL0TEST","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:32:10Z"}]})",
                          false};
        };
        report::Inputs in = station();
        Reporter r([&in] { return report::snapshotOf(in); });
        r.setBaseUrl(site.url());
        r.setTiming(quick());
        QTest::qWait(300);
        QVERIFY(site.requests.empty());
        r.setWatching(true);
        QTRY_COMPARE(r.listState(), QStringLiteral("ok"));
        QCOMPARE(site.requests.size(), std::size_t(1));
        QCOMPARE(site.gets(), std::size_t(1));
        QCOMPARE(r.listedAt(), QDateTime(QDate(2027, 1, 1), QTime(8, 33, 10), QTimeZone::UTC));
        // Of the last 15 minutes, 20 minutes old is too old.
        QCOMPARE(r.stations().size(), qsizetype(1));
        QCOMPARE(r.stations().at(0).toMap().value(QStringLiteral("call")).toString(), QStringLiteral("DL0TEST"));
        r.setMinutes(30);
        QCOMPARE(r.stations().size(), qsizetype(2));
        r.setMinutes(7); // not on offer
        QCOMPARE(r.minutes(), 30);
        QCOMPARE(QSettings().value(QStringLiteral("reporter/minutes")).toInt(), 30);
        QTRY_COMPARE(site.gets(), std::size_t(2));
        QVERIFY(site.requests.at(1).ms - site.requests.at(0).ms >= 650);
        r.setWatching(false);
        QTest::qWait(1'000);
        QCOMPARE(site.requests.size(), std::size_t(2)); // nothing was ever reported either
        // Closed and opened at once does not ask more often.
        r.setWatching(true);
        QTRY_COMPARE(site.gets(), std::size_t(3));
        r.setWatching(false);
        r.setWatching(true);
        QTest::qWait(200);
        QCOMPARE(site.gets(), std::size_t(3));
    }

    // An answer to a report brings the list along, the next request moves back.
    void reportsBringTheListAlong() {
        Website site;
        report::Inputs in = station();
        report::Timing timing = quick();
        timing.pollMinMs = 60'000;
        timing.pollMaxMs = 60'000;
        auto r = sender(site, in, timing);
        r->setWatching(true);
        QTRY_COMPARE(site.gets(), std::size_t(1));
        site.answer = [](const Request&) {
            return Answer{200, R"({"v":1,"now":"2027-01-01T08:33:10Z","poll_s":60,"stations":[
                {"call":"DL0TEST","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:33:10Z"}]})",
                          false};
        };
        r->setEnabled(true);
        QTRY_COMPARE(r->stations().size(), qsizetype(1));
        QCOMPARE(site.gets(), std::size_t(1));
        QCOMPARE(site.reports(), std::size_t(1));
    }

    // The labels above the waterfall need the list too, but only with a radio.
    void labelsFetchWithARadio() {
        Website site;
        report::Inputs in = station();
        in.connected = false;
        in.describe = QStringLiteral("ADALM-Pluto synth:"); // watching works with the simulated one as well
        {
            Reporter r([&in] { return report::snapshotOf(in); });
            r.setBaseUrl(site.url());
            r.setTiming(quick());
            QVERIFY(!r.labels());
            r.setLabels(true);
            QTest::qWait(300);
            QVERIFY(site.requests.empty());
            in.connected = true;
            QTRY_COMPARE(site.gets(), std::size_t(1));
            QTRY_COMPARE(r.listState(), QStringLiteral("ok"));
        }
        // Remembered, and running without anyone touching it.
        Reporter r([&in] { return report::snapshotOf(in); });
        r.setBaseUrl(site.url());
        r.setTiming(quick());
        QVERIFY(r.labels());
        QTRY_COMPARE(site.gets(), std::size_t(2));
        QTRY_COMPARE(r.listState(), QStringLiteral("ok"));
        const QDateTime at = r.listedAt();
        QCOMPARE(r.minutesAgo(at.addSecs(-185)), 3);
        QCOMPARE(r.minutesAgo(at.addSecs(600)), 0);
        r.setLabels(false);
        QTest::qWait(1'200);
        QCOMPARE(site.requests.size(), std::size_t(2));
    }

    void listSurvivesAnOutage() {
        Website site;
        const QByteArray good = R"({"v":1,"now":"2027-01-01T08:33:10Z","poll_s":0,"stations":[
            {"call":"DL0TEST","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:33:10Z"}]})";
        site.answer = [good](const Request&) { return Answer{200, good, false}; };
        Reporter r([] { return report::Snapshot{}; });
        r.setBaseUrl(site.url());
        r.setTiming(quick());
        r.setWatching(true);
        QTRY_COMPARE(r.listState(), QStringLiteral("ok"));
        site.answer = [](const Request&) { return Answer{200, "<html>", false}; };
        QTRY_COMPARE(r.listState(), QStringLiteral("http"));
        QCOMPARE(r.stations().size(), qsizetype(1)); // the old lines stay
        site.answer = [](const Request&) { return Answer{200, {}, true}; };
        QTRY_COMPARE(r.listState(), QStringLiteral("offline"));
        site.answer = [good](const Request&) { return Answer{200, good, false}; };
        QTRY_COMPARE(r.listState(), QStringLiteral("ok"));
    }

    void refusesPlainHttp() {
        Reporter r([] { return report::Snapshot{}; });
        QVERIFY(!r.setBaseUrl(QUrl(QStringLiteral("http://logrunner.dl1egl.de"))));
        QVERIFY(r.setBaseUrl(QUrl(QStringLiteral("https://logrunner.dl1egl.de"))));
    }
};

QTEST_GUILESS_MAIN(TstReporter)
#include "tst_reporter.moc"
