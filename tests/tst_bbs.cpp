// The BBS (app/bbs_*.h): what goes on the air, the store, the commands, and several
// stations on one simulated channel with losses and collisions.
#include <QtTest>

#include <algorithm>
#include <memory>
#include <random>
#include <vector>

#include <QFile>
#include <QTemporaryDir>
#include <QTimeZone>

#include "../tools/datalink_channel.h"
#include "app/bbs_commands.h"
#include "app/bbs_message.h"
#include "app/bbs_station.h"
#include "app/bbs_store.h"
#include "dsp/datalink.h"

using namespace styxmtr::app::bbs;
namespace datalink = styxmtr::dsp::datalink;

namespace {

const QDateTime kStart(QDate(2026, 12, 25), QTime(14, 30), QTimeZone::UTC);

Message direct(const QString& author, int number, const QStringList& to, const QDateTime& time = kStart) {
    Message m;
    m.kind = Kind::Direct;
    m.id = {author, number};
    m.time = time;
    m.to = to;
    m.subject = QStringLiteral("Treffen");
    m.text = QStringLiteral("Samstag, 15 Uhr UTC?\n73");
    return m;
}

Message bulletin(const QString& author, int number, const QDateTime& time = kStart) {
    Message m = direct(author, number, {QStringLiteral("QO100")}, time);
    m.kind = Kind::Bulletin;
    return m;
}

int waitingFor(const Station& station, Reason reason) {
    const QList<Pending> all = station.pending();
    return int(std::count_if(all.begin(), all.end(), [&](const Pending& p) { return p.reason == reason; }));
}

QByteArray releaseFirst(Station& station, Reason reason, const QDateTime& now) {
    const QList<Pending> all = station.pending();
    for (const Pending& p : all) {
        if (p.reason == reason) {
            return station.release(p.id, now);
        }
    }
    return {};
}

// Writes a message as the operator does.
void compose(Commands& commands, const QString& command, const QString& subject, const QDateTime& now) {
    commands.enter(command, now);
    commands.enter(subject, now);
    commands.enter(QStringLiteral("Text zu ") + subject, now);
    commands.enter(QStringLiteral("/EX"), now);
}

// A station with everything it needs. Without a file.
struct Node {
    Node(const QString& callsign, std::uint32_t seed)
        : random(seed), station(store, callsign, [this] { return double(random()) / 4294967296.0; }) {}

    std::mt19937 random;
    Store store{QString()};
    Station station;
    Commands commands{station};
    bool on = true;
    double sendingUntil = -1.0;
};

// A transponder: everyone hears everyone, themselves too, a quarter of a second later.
// Transmissions that overlap are lost.
class Channel {
public:
    explicit Channel(double loss = 0.0, std::uint32_t seed = 1) : loss_(loss), random_(seed) {}

    Node& add(const QString& callsign) {
        nodes_.push_back(std::make_unique<Node>(callsign, std::uint32_t(nodes_.size() + 7)));
        return *nodes_.back();
    }

    QDateTime now() const { return kStart.addMSecs(qint64(t_ * 1'000.0)); }

    void send(Node& from, const QByteArray& data) {
        QVERIFY(!data.isEmpty());
        const double seconds = datalink::txSeconds(datalink::Stage::Qpsk1_2, kFileName, std::size_t(data.size()));
        from.sendingUntil = t_ + seconds;
        Burst burst{&from, data, t_ + kDelay, t_ + seconds + kDelay, false};
        for (Burst& other : bursts_) {
            if (other.end > burst.start) {
                other.broken = burst.broken = true;
                ++collisions;
            }
        }
        bursts_.push_back(burst);
        ++sent;
    }

    void run(double seconds) {
        for (const double end = t_ + seconds; t_ < end; t_ += kStep) {
            for (std::size_t i = 0; i < bursts_.size();) {
                if (bursts_[i].end > t_) {
                    ++i;
                    continue;
                }
                const Burst burst = bursts_[i];
                bursts_.erase(bursts_.begin() + std::ptrdiff_t(i));
                deliver(burst);
            }
            const bool heard = std::any_of(bursts_.begin(), bursts_.end(), [&](const Burst& b) { return b.start <= t_; });
            for (const auto& node : nodes_) {
                if (!node->on) {
                    continue;
                }
                node->station.listening(now());
                const QByteArray data = node->station.next(now(), heard || node->sendingUntil > t_);
                if (!data.isEmpty()) {
                    send(*node, data);
                }
            }
        }
    }

    void skip(double seconds) { t_ += seconds; }

    int sent = 0;
    int collisions = 0;

private:
    static constexpr double kDelay = 0.27;
    static constexpr double kStep = 0.125;

    struct Burst {
        Node* from;
        QByteArray data;
        double start;
        double end;
        bool broken;
    };

    void deliver(const Burst& burst) {
        for (const auto& node : nodes_) {
            const bool lost = double(random_()) / 4294967296.0 < loss_;
            if (node->on && !burst.broken && !lost) {
                node->station.heard(burst.data, burst.from->station.callsign(), 6.0, now());
            }
        }
    }

    double loss_;
    std::mt19937 random_;
    double t_ = 0.0;
    std::vector<std::unique_ptr<Node>> nodes_;
    std::vector<Burst> bursts_;
};

} // namespace

class TstBbs : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // What goes on the air may not change unnoticed.
    void format() {
        QCOMPARE(write(direct(QStringLiteral("DL1EGL"), 42, {QStringLiteral("DL1ABC"), QStringLiteral("DB2XYZ")})),
                 QByteArray("B1 P DL1EGL-42 2612251430 DL1ABC,DB2XYZ\nTreffen\nSamstag, 15 Uhr UTC?\n73"));
        QCOMPARE(write(bulletin(QStringLiteral("DL1EGL"), 43)),
                 QByteArray("B1 B DL1EGL-43 2612251430 QO100\nTreffen\nSamstag, 15 Uhr UTC?\n73"));
        Message ack;
        ack.kind = Kind::Ack;
        ack.wanted = {{QStringLiteral("DL1EGL"), 42}, {QStringLiteral("DL1EGL/P"), 7}};
        QCOMPARE(write(ack), QByteArray("B1 A DL1EGL-42 DL1EGL/P-7"));
        Message request;
        request.kind = Kind::Request;
        request.time = kStart;
        QCOMPARE(write(request), QByteArray("B1 Q 2612251430"));
        request.to = {QStringLiteral("DL1ABC")};
        QCOMPARE(write(request), QByteArray("B1 Q 2612251430 DL1ABC"));
        request.have = {{QStringLiteral("DL1EGL"), 40, 44}, {QStringLiteral("DL1ABC"), 7, 7}};
        QCOMPARE(write(request), QByteArray("B1 Q 2612251430 DL1ABC DL1EGL-40:44 DL1ABC-7"));
        Message single;
        single.kind = Kind::Request;
        single.wanted = {{QStringLiteral("DL1ABC"), 42}};
        QCOMPARE(write(single), QByteArray("B1 Q DL1ABC-42"));

        for (const Message& m : {direct(QStringLiteral("DL1EGL"), 42, {QStringLiteral("DL1ABC")}), ack, request, single,
                                 bulletin(QStringLiteral("DL1EGL"), 43)}) {
            const std::optional<Message> back = read(write(m));
            QVERIFY(back);
            QCOMPARE(write(*back), write(m));
        }
    }

    void damagedIsRefused_data() {
        QTest::addColumn<QByteArray>("data");
        QTest::newRow("empty") << QByteArray();
        QTest::newRow("other version") << QByteArray("B2 P DL1EGL-42 2612251430 DL1ABC\na\nb");
        QTest::newRow("no receiver") << QByteArray("B1 P DL1EGL-42 2612251430 \na\nb");
        QTest::newRow("no callsign") << QByteArray("B1 P DL1EGL-42 2612251430 QO100\na\nb");
        QTest::newRow("no topic") << QByteArray("B1 B DL1EGL-42 2612251430 DL1ABC\na\nb");
        QTest::newRow("two topics") << QByteArray("B1 B DL1EGL-42 2612251430 DX,TECH\na\nb");
        QTest::newRow("six receivers")
            << QByteArray("B1 P DL1EGL-1 2612251430 DL1AA,DL1AB,DL1AC,DL1AD,DL1AE,DL1AF\na\nb");
        QTest::newRow("number 0") << QByteArray("B1 P DL1EGL-0 2612251430 DL1ABC\na\nb");
        QTest::newRow("month 13") << QByteArray("B1 P DL1EGL-42 2613251430 DL1ABC\na\nb");
        QTest::newRow("no content") << QByteArray("B1 P DL1EGL-42 2612251430 DL1ABC\n\n");
        QTest::newRow("no UTF-8") << QByteArray("B1 P DL1EGL-42 2612251430 DL1ABC\na\n\xFC");
        QTest::newRow("too long") << QByteArray("B1 P DL1EGL-42 2612251430 DL1ABC\na\n") + QByteArray(1'101, 'x');
        QTest::newRow("ack of nothing") << QByteArray("B1 A ");
        QTest::newRow("request, two stations") << QByteArray("B1 Q 2612251430 DL1ABC DL1ABD");
        QTest::newRow("range backwards") << QByteArray("B1 Q 2612251430 DL1ABC-7:5");
        QTest::newRow("picture") << QByteArray("\xFF\xD8\xFF\xE0", 4);
    }
    void damagedIsRefused() {
        QFETCH(QByteArray, data);
        QVERIFY(!read(data));
    }

    void textFromTheAirIsHarmless() {
        const std::optional<Message> m = read(QByteArray("B1 P DL1EGL-42 2612251430 DL1ABC\n") +
                                              QStringLiteral("a\u202Eb\x07 c\nx\x1B[2Jy\r\nz\u2066").toUtf8());
        QVERIFY(m);
        QCOMPARE(m->subject, QStringLiteral("ab c"));
        QCOMPARE(m->text, QStringLiteral("x [2Jy\nz"));
    }

    void callsignsAndTopics() {
        for (const char* call : {"DL1EGL", "DL1EGL/P", "OE/DL1ABC", "K1A", "9A1AA", "2E0ABC", "DL0IARU", "DR2024X"}) {
            QVERIFY2(isCallsign(QLatin1String(call)), call);
        }
        for (const char* call : {"", "QO100", "ALL", "STYXMTR", "DL1", "dl1egl", "DL1EGL/", "DL1EGL-1", "DL1ABC/DL1ABCDE"}) {
            QVERIFY2(!isCallsign(QLatin1String(call)), call);
        }
        QVERIFY(sameStation(QStringLiteral("OE/DL1ABC/P"), QStringLiteral("DL1ABC")));
        QVERIFY(!sameStation(QStringLiteral("DL1ABC"), QStringLiteral("DL1ABD")));
        QVERIFY(!sameStation(QString(), QString()));
        QVERIFY(isTopic(QStringLiteral("QO100")));
        QVERIFY(!isTopic(QStringLiteral("DL1ABC")));
        QVERIFY(!isTopic(QStringLiteral("ZULANGESWORT")));
    }

    void storeSurvivesRestart() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("BBS/messages.jsonl"));
        {
            Store store(path);
            Entry own;
            own.own = true;
            own.message = direct(QStringLiteral("DL1EGL"), 0, {QStringLiteral("DL1ABC")});
            const int local = store.add(own);
            QVERIFY(store.number(local, kStart));
            QVERIFY(!store.number(local, kStart)); // only once
            store.change(local, [](Entry& e) { e.acks << QStringLiteral("DL1ABC"); });
            Entry other;
            other.message = bulletin(QStringLiteral("DL1ABC"), 5);
            store.add(other);
            store.remove(store.add(other));
            QVERIFY(store.saved());
        }
        Store store(path);
        QCOMPARE(store.damagedLines(), 0);
        QCOMPARE(store.entries().size(), std::size_t(3));
        QCOMPARE(store.find(1)->message.id.number, 1);
        QCOMPARE(store.find(1)->acks, QStringList{QStringLiteral("DL1ABC")});
        QCOMPARE(store.find(2)->message.text, bulletin(QStringLiteral("DL1ABC"), 5).text);
        QVERIFY(store.find(3)->deleted);
        QVERIFY(store.find(3)->message.text.isEmpty());
        // The next own message gets the next number.
        Entry own;
        own.own = true;
        own.message = direct(QStringLiteral("DL1EGL"), 0, {QStringLiteral("DL1ABC")});
        const int local = store.add(own);
        QCOMPARE(local, 4);
        QVERIFY(store.number(local, kStart));
        QCOMPARE(store.find(local)->message.id.number, 2);
    }

    // The own number may not come back, even if the message it belonged to is gone.
    void numbersAreNotUsedTwice() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("messages.jsonl"));
        {
            Store store(path);
            for (int i = 0; i < 3; ++i) {
                Entry own;
                own.own = true;
                own.message = direct(QStringLiteral("DL1EGL"), 0, {QStringLiteral("DL1ABC")});
                QVERIFY(store.number(store.add(own), kStart));
            }
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QByteArray meta;
        const QList<QByteArray> lines = file.readAll().split('\n');
        file.close();
        for (const QByteArray& line : lines) {
            meta = line.contains("\"next\"") ? line : meta;
        }
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(meta + '\n');
        file.close();
        Store store(path);
        Entry own;
        own.own = true;
        own.message = direct(QStringLiteral("DL1EGL"), 0, {QStringLiteral("DL1ABC")});
        const int local = store.add(own);
        QCOMPARE(local, 4);
        QVERIFY(store.number(local, kStart));
        QCOMPARE(store.find(local)->message.id.number, 4);
    }

    // The computer went off within a line: the rest is still there, and so is what
    // follows, and the file is not written anew.
    void storeWithDamagedLine() {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("messages.jsonl"));
        Entry entry;
        entry.message = bulletin(QStringLiteral("DL1ABC"), 5);
        {
            Store store(path);
            store.add(entry);
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::Append));
        file.write("{\"n\":2,\"kind\":\"P\",\"auth");
        file.close();
        {
            Store store(path);
            QCOMPARE(store.damagedLines(), 1);
            QCOMPARE(store.entries().size(), std::size_t(1));
            entry.message.id.number = 6;
            store.add(entry);
        }
        Store store(path);
        QCOMPARE(store.damagedLines(), 1);
        QCOMPARE(store.entries().size(), std::size_t(2));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("\"auth\n"));
    }

    // Without a number on the disk nothing goes out.
    void nothingIsSentWithoutStorage() {
        const QTemporaryDir folder;
        QFile block(folder.filePath(QStringLiteral("block")));
        QVERIFY(block.open(QIODevice::WriteOnly));
        block.close();
        Store store(folder.filePath(QStringLiteral("block/messages.jsonl")));
        Station station(store, QStringLiteral("DL1EGL"));
        Commands commands(station);
        compose(commands, QStringLiteral("SP DL1ABC"), QStringLiteral("a"), kStart);
        QVERIFY(!store.saved());
        QCOMPARE(waitingFor(station, Reason::Own), 1);
        QVERIFY(releaseFirst(station, Reason::Own, kStart).isEmpty());
        QCOMPARE(waitingFor(station, Reason::Own), 1);
    }

    void gapsAreNoticed() {
        Store store{QString()};
        const auto add = [&](int number, int minutes) {
            Entry e;
            e.message = bulletin(QStringLiteral("DL1ABC"), number, kStart.addSecs(minutes * 60));
            store.add(e);
        };
        add(41, 0);
        add(43, 10);
        QCOMPARE(store.missing(kStart), (QList<Id>{{QStringLiteral("DL1ABC"), 42}}));
        add(42, 5); // it comes later, but in the middle
        QVERIFY(store.missing(kStart).isEmpty());
        add(500, 20);
        QCOMPARE(store.missing(kStart).size(), kMaxMissing);
        QCOMPARE(store.missing(kStart).last().number, 499);
        QVERIFY(store.missing(kStart.addDays(kValidDays + 1)).isEmpty());
        add(1, 30); // installed anew
        add(3, 40);
        QCOMPARE(store.missing(kStart), (QList<Id>{{QStringLiteral("DL1ABC"), 2}}));
    }

    void requestSaysWhatIsHere() {
        Node node(QStringLiteral("DL1EGL"), 1);
        for (const int number : {3, 5, 6, 7}) {
            node.station.heard(write(bulletin(QStringLiteral("DL1ABC"), number)), QStringLiteral("DL1ABC"), 5.0, kStart);
        }
        node.station.heard(write(bulletin(QStringLiteral("DK5XYZ"), 1)), QStringLiteral("DK5XYZ"), 5.0, kStart);
        node.commands.enter(QStringLiteral("REQ"), kStart);
        QCOMPARE(releaseFirst(node.station, Reason::Request, kStart),
                 QByteArray("B1 Q 2612241430 DK5XYZ-1 DL1ABC-3 DL1ABC-5:7"));

        Node other(QStringLiteral("DB2XYZ"), 2);
        for (int number = 1; number <= 8; ++number) {
            other.station.heard(write(bulletin(QStringLiteral("DL1ABC"), number)), QStringLiteral("DL1ABC"), 5.0, kStart);
        }
        other.station.heard("B1 Q 2612241430 DK5XYZ-1 DL1ABC-3 DL1ABC-5:7", QStringLiteral("DL1EGL"), 5.0, kStart);
        QCOMPARE(waitingFor(other.station, Reason::Answer), 4); // 1, 2, 4 and 8
    }

    void listeningKnowsWhatWasMissed() {
        Store store{QString()};
        store.listening(kStart);
        QCOMPARE(store.askSince(kStart), kStart.addDays(-kValidDays)); // never here before
        store.asked();
        QDateTime now = kStart;
        for (int i = 0; i < 100; ++i) {
            now = now.addSecs(60);
            store.listening(now);
        }
        const QDateTime off = now;
        now = now.addSecs(7'200);
        store.listening(now);
        QCOMPARE(store.askSince(now), off);
        // Off once more before anyone was asked: the first gap still counts.
        store.listening(now.addSecs(7'200));
        QCOMPARE(store.askSince(now.addSecs(7'200)), off);
        store.asked();
        QCOMPARE(store.askSince(now.addSecs(7'260)), off); // asking again asks for the same
    }

    void commandsReadAndDelete() {
        Node node(QStringLiteral("DL1EGL"), 1);
        const auto enter = [&](const char* line) { return node.commands.enter(QString::fromUtf8(line), kStart); };
        QCOMPARE(enter("l"), QStringLiteral("Keine Nachrichten."));
        node.station.heard(write(direct(QStringLiteral("DL1ABC"), 41, {QStringLiteral("DL1EGL")})),
                           QStringLiteral("DL1ABC"), 5.6, kStart);
        node.station.heard(write(bulletin(QStringLiteral("DL1ABC"), 43)), QStringLiteral("DK5XYZ"), 5.6, kStart);
        node.station.heard(write(direct(QStringLiteral("DL1ABC"), 44, {QStringLiteral("DB2XYZ")})),
                           QStringLiteral("DL1ABC"), 5.6, kStart);
        QCOMPARE(enter("L"), QStringLiteral("1  P  N  25.12. 14:30  DL1ABC  DL1EGL  Treffen\n"
                                            "2  B  N  25.12. 14:30  DL1ABC über DK5XYZ  QO100  Treffen\n"
                                            "DL1ABC-42 fehlt. Nachholen mit REQ DL1ABC-42"));
        QVERIFY(enter("L").startsWith(QStringLiteral("Keine Nachrichten.")));
        QCOMPARE(enter("LM").count(QLatin1Char('\n')), 0);
        QCOMPARE(enter("LC"), QStringLiteral("QO100  1"));
        QVERIFY(enter("lc qo100").startsWith(QLatin1Char('2')));
        QVERIFY(enter("L<dl1abc").contains(QLatin1Char('\n')));
        QVERIFY(enter("L> DL1EGL").startsWith(QLatin1Char('1')));
        QVERIFY(enter("LS treff").contains(QLatin1Char('\n')));
        QVERIFY(enter("LL 1").startsWith(QLatin1Char('2')));
        QVERIFY(enter("R 1").endsWith(QStringLiteral("Treffen\n\nSamstag, 15 Uhr UTC?\n73")));
        QCOMPARE(enter("LN"), QStringLiteral("Keine Nachrichten."));
        // The message to somebody else is kept, but not shown.
        QCOMPARE(node.store.entries().size(), std::size_t(3));
        QCOMPARE(enter("R 3"), QStringLiteral("Nachricht 3 gibt es nicht."));
        QVERIFY(enter("J").contains(QStringLiteral("DK5XYZ")));
        QCOMPARE(enter("K 2"), QStringLiteral("Nachricht 2 gelöscht."));
        QCOMPARE(enter("LB"), QStringLiteral("Keine Nachrichten."));
        enter("KM");
        QCOMPARE(enter("n"), QStringLiteral("Nichts gelöscht."));
        enter("KM");
        QCOMPARE(enter("j"), QStringLiteral("1 gelöscht."));
        QCOMPARE(enter("LM"), QStringLiteral("Keine Nachrichten."));
        // Deleted here means deleted, also when it is heard once more.
        node.station.heard(write(bulletin(QStringLiteral("DL1ABC"), 43)), QStringLiteral("DL1ABC"), 5.6, kStart);
        QCOMPARE(enter("LB"), QStringLiteral("Keine Nachrichten."));
        QVERIFY(enter("XYZ").contains(QStringLiteral("XYZ")));
        QCOMPARE(enter("H").count(QLatin1Char('\n')), 14);
        QCOMPARE(enter("H SP").count(QLatin1Char('\n')), 3);
    }

    void commandsWrite() {
        Node node(QStringLiteral("DL1EGL"), 1);
        const auto enter = [&](const QString& line) { return node.commands.enter(line, kStart); };
        for (const char* wrong : {"SP", "SP QO100", "SB DL1ABC", "SB DX TECH", "SP DL1AA DL1AB DL1AC DL1AD DL1AE DL1AF",
                                  "SP DL1ABC @ DL1AA", "SR 9", "SC 9 DL1ABC"}) {
            enter(QLatin1String(wrong));
            QVERIFY2(node.commands.asks() == Commands::Asks::Command, wrong);
        }
        enter(QStringLiteral("s dl1abc db2xyz dl1abc/p"));
        QVERIFY(node.commands.asks() == Commands::Asks::Subject);
        QVERIFY(enter(QString(61, QLatin1Char('x'))).contains(QStringLiteral("60")));
        enter(QStringLiteral("Größe"));
        enter(QStringLiteral("erste Zeile"));
        QVERIFY(!enter(QString(1'000, QLatin1Char('x'))).isEmpty()); // refused, the first line stays
        enter(QStringLiteral("zweite"));
        QCOMPARE(enter(QStringLiteral("/ex")), QStringLiteral("Nachricht 1 liegt im Ausgang."));
        const Message& m = node.store.find(1)->message;
        QCOMPARE(m.to, (QStringList{QStringLiteral("DL1ABC"), QStringLiteral("DB2XYZ")}));
        QCOMPARE(m.text, QStringLiteral("erste Zeile\nzweite"));
        QVERIFY(enter(QStringLiteral("LL")).contains(QStringLiteral("wartet")));
        // It gets number and time when it goes out.
        const QDateTime later = kStart.addSecs(3'600);
        QCOMPARE(releaseFirst(node.station, Reason::Own, later),
                 QByteArray("B1 P DL1EGL-1 2612251530 DL1ABC,DB2XYZ\nGröße\nerste Zeile\nzweite"));

        enter(QStringLiteral("S QO100"));
        enter(QStringLiteral("/AB"));
        QVERIFY(node.commands.asks() == Commands::Asks::Command);
        QCOMPARE(waitingFor(node.station, Reason::Own), 0);

        node.station.heard(write(direct(QStringLiteral("DL1ABC"), 41, {QStringLiteral("DL1EGL")})),
                           QStringLiteral("DL1ABC"), 5.6, kStart);
        enter(QStringLiteral("SR 2"));
        enter(QStringLiteral("Passt."));
        enter(QStringLiteral("/EX"));
        QCOMPARE(node.store.find(3)->message.subject, QStringLiteral("Re: Treffen"));
        QCOMPARE(node.store.find(3)->message.to, QStringList{QStringLiteral("DL1ABC")});
        enter(QStringLiteral("SC 2 DK5XYZ"));
        QVERIFY(node.store.find(4)->message.text.startsWith(QStringLiteral("[DL1ABC-41, 25.12. 14:30 UTC]\nSamstag")));
        // Deleting what was not sent leaves no gap in the numbers.
        enter(QStringLiteral("K 3"));
        QVERIFY(!node.store.find(3));
        QVERIFY(releaseFirst(node.station, Reason::Own, later).startsWith("B1 P DL1EGL-2 "));
    }

    void nothingGoesOutByItself() {
        Channel channel;
        Node& a = channel.add(QStringLiteral("DL1EGL"));
        Node& b = channel.add(QStringLiteral("DL1ABC"));
        compose(a.commands, QStringLiteral("SP DL1ABC"), QStringLiteral("a"), channel.now());
        b.commands.enter(QStringLiteral("REQ"), channel.now());
        channel.run(60.0);
        QCOMPARE(channel.sent, 0);
        channel.send(a, releaseFirst(a.station, Reason::Own, channel.now()));
        channel.run(60.0);
        b.on = false;
        compose(a.commands, QStringLiteral("SB QO100"), QStringLiteral("b"), channel.now());
        channel.send(a, releaseFirst(a.station, Reason::Own, channel.now()));
        channel.run(60.0);
        b.on = true;
        channel.send(b, releaseFirst(b.station, Reason::Request, channel.now()));
        channel.run(60.0);
        QCOMPARE(channel.sent, 3);
        QCOMPARE(waitingFor(b.station, Reason::Ack), 1);
        QCOMPARE(waitingFor(a.station, Reason::Answer), 1);
    }

    void severalReceiversConfirmInTurn() {
        Channel channel;
        Node& a = channel.add(QStringLiteral("DL1EGL"));
        std::vector<Node*> others;
        for (const char* call : {"DL1ABC", "DB2XYZ", "OE3AAA", "DK5XYZ"}) {
            others.push_back(&channel.add(QLatin1String(call)));
            others.back()->station.setAutoAck(true, channel.now());
        }
        compose(a.commands, QStringLiteral("SP DB2XYZ DL1ABC OE3AAA"), QStringLiteral("a"), channel.now());
        channel.send(a, releaseFirst(a.station, Reason::Own, channel.now()));
        channel.run(3.0);
        QVERIFY(a.store.find(1)->heardBack);
        channel.run(13.0);
        QCOMPARE(a.store.find(1)->acks,
                 (QStringList{QStringLiteral("DB2XYZ"), QStringLiteral("DL1ABC"), QStringLiteral("OE3AAA")}));
        QCOMPARE(channel.collisions, 0);
        QCOMPARE(channel.sent, 4);
        QVERIFY(a.commands.enter(QStringLiteral("LL"), channel.now()).contains(QStringLiteral("3 von 3 bestätigt")));
    }

    void switchesTurnThemselvesOff() {
        Channel channel;
        Node& a = channel.add(QStringLiteral("DL1EGL"));
        Node& b = channel.add(QStringLiteral("DL1ABC"));
        QVERIFY(!b.station.autoAck() && !b.station.autoAnswer());
        b.station.setAutoAck(true, channel.now());
        b.station.setAutoAnswer(true, channel.now());
        channel.run(29 * 60.0);
        QVERIFY(b.station.autoAck() && b.station.autoAnswer());
        channel.run(2 * 60.0);
        QVERIFY(!b.station.autoAck() && !b.station.autoAnswer());
        compose(a.commands, QStringLiteral("SP DL1ABC"), QStringLiteral("a"), channel.now());
        channel.send(a, releaseFirst(a.station, Reason::Own, channel.now()));
        channel.run(60.0);
        QCOMPARE(channel.sent, 1);
    }

    // The author is off the air, somebody else has the messages.
    void missedMessagesComeFromOthers() {
        Channel channel;
        Node& author = channel.add(QStringLiteral("DL1EGL"));
        std::vector<Node*> helpers;
        for (const char* call : {"DL1ABC", "DK5XYZ", "OE3AAA", "F1ABC"}) {
            helpers.push_back(&channel.add(QLatin1String(call)));
        }
        Node& late = channel.add(QStringLiteral("DB2XYZ"));
        channel.run(60.0);
        late.on = false;
        channel.run(900.0);
        for (const char* command : {"SB QO100", "SP DB2XYZ", "SP DL1ABC", "SB TECH"}) {
            compose(author.commands, QLatin1String(command), QLatin1String(command), channel.now());
            channel.send(author, releaseFirst(author.station, Reason::Own, channel.now()));
            channel.run(30.0);
        }
        author.on = false;
        late.on = true;
        channel.run(5.0);
        for (Node* helper : helpers) {
            helper->station.setAutoAnswer(true, channel.now());
        }
        const int before = channel.sent;
        late.commands.enter(QStringLiteral("REQ"), channel.now());
        channel.send(late, releaseFirst(late.station, Reason::Request, channel.now()));
        channel.run(300.0);
        // The two bulletins and the message to this station, not the one to DL1ABC.
        QCOMPARE(late.store.entries().size(), std::size_t(3));
        QCOMPARE(channel.sent - before, 1 + 3);
        QCOMPARE(channel.collisions, 0);
        const Entry& entry = late.store.entries().begin()->second;
        QCOMPARE(entry.message.id.author, QStringLiteral("DL1EGL"));
        QVERIFY(!entry.via.isEmpty());
        QCOMPARE(waitingFor(late.station, Reason::Ack), 1);
        // The one to DL1ABC shows up as a gap and can be asked for.
        QCOMPARE(late.store.missing(channel.now()), (QList<Id>{{QStringLiteral("DL1EGL"), 3}}));
        for (const Node* helper : helpers) {
            QCOMPARE(waitingFor(helper->station, Reason::Answer), 0);
        }
    }

    // A receiver who was away is heard later: everyone who has the message may pass it
    // on, and after the first one did, nobody else needs to.
    void waitingMessagesArePassedOn() {
        Channel channel;
        Node& a = channel.add(QStringLiteral("DL1EGL"));
        Node& b = channel.add(QStringLiteral("DL1ABC"));
        Node& c = channel.add(QStringLiteral("DK5XYZ"));
        Node& late = channel.add(QStringLiteral("DB2XYZ"));
        late.on = false;
        compose(a.commands, QStringLiteral("SP DB2XYZ"), QStringLiteral("a"), channel.now());
        channel.send(a, releaseFirst(a.station, Reason::Own, channel.now()));
        channel.run(600.0);
        a.on = false;
        late.on = true;
        compose(late.commands, QStringLiteral("SB ALL"), QStringLiteral("bin da"), channel.now());
        channel.send(late, releaseFirst(late.station, Reason::Own, channel.now()));
        channel.run(5.0);
        QCOMPARE(waitingFor(b.station, Reason::PassOn), 1);
        QCOMPARE(waitingFor(c.station, Reason::PassOn), 1);
        channel.send(b, releaseFirst(b.station, Reason::PassOn, channel.now()));
        channel.run(5.0);
        QCOMPARE(waitingFor(c.station, Reason::PassOn), 0);
        QCOMPARE(late.store.entries().rbegin()->second.via, QStringLiteral("DL1ABC"));
        channel.send(late, releaseFirst(late.station, Reason::Ack, channel.now()));
        channel.run(200.0);
        // Confirmed, so it is not offered again. The author, back again, learns nothing
        // of it and offers it once more; the second confirmation settles that.
        compose(late.commands, QStringLiteral("SB ALL"), QStringLiteral("noch da"), channel.now());
        a.on = true;
        channel.send(late, releaseFirst(late.station, Reason::Own, channel.now()));
        channel.run(5.0);
        QCOMPARE(waitingFor(b.station, Reason::PassOn), 0);
        QCOMPARE(waitingFor(a.station, Reason::PassOn), 1);
        channel.send(a, releaseFirst(a.station, Reason::PassOn, channel.now()));
        channel.run(5.0);
        channel.send(late, releaseFirst(late.station, Reason::Ack, channel.now()));
        channel.run(5.0);
        QCOMPARE(a.store.find(1)->acks, QStringList{QStringLiteral("DB2XYZ")});
        QCOMPARE(late.store.entries().size(), std::size_t(3)); // it is there only once
    }

    // A busy evening on a bad path: a quarter of everything is lost, and operators press
    // Send without looking. Asking again brings the boards together in the end.
    void lossesAndCollisionsHeal_data() {
        QTest::addColumn<int>("seed");
        for (int seed = 1; seed <= 20; ++seed) {
            QTest::addRow("%d", seed) << seed;
        }
    }
    void lossesAndCollisionsHeal() {
        QFETCH(int, seed);
        Channel channel(0.25, std::uint32_t(seed));
        std::vector<Node*> nodes;
        for (const char* call : {"DL1EGL", "DL1ABC", "DK5XYZ", "OE3AAA", "F1ABC"}) {
            nodes.push_back(&channel.add(QLatin1String(call)));
            nodes.back()->station.setAutoAck(true, channel.now());
            nodes.back()->station.setAutoAnswer(true, channel.now());
        }
        channel.run(5.0);
        std::mt19937 random(std::uint32_t(seed) + 100U);
        for (int i = 0; i < 20; ++i) {
            Node& node = *nodes[std::size_t(i) % nodes.size()];
            compose(node.commands, QStringLiteral("SB QO100"), QStringLiteral("Nr %1").arg(i), channel.now());
            channel.send(node, releaseFirst(node.station, Reason::Own, channel.now()));
            channel.run(1.0 + double(random() % 8U));
        }
        QVERIFY(channel.collisions > 0);
        const auto complete = [&] {
            return std::all_of(nodes.begin(), nodes.end(), [](const Node* n) { return n->store.entries().size() == 20; });
        };
        int rounds = 0;
        for (; rounds < 12 && !complete(); ++rounds) {
            for (Node* node : nodes) {
                node->commands.enter(QStringLiteral("REQ"), channel.now());
                channel.send(*node, releaseFirst(node->station, Reason::Request, channel.now()));
                channel.run(180.0);
            }
        }
        qInfo("%d transmissions, %d collisions, %d rounds of asking", channel.sent, channel.collisions, rounds);
        QVERIFY(complete());
        // Everyone answering everything would take more than a thousand.
        QVERIFY(channel.sent < 250);
    }

    void oneStationCannotFillTheStore() {
        Node node(QStringLiteral("DL1EGL"), 1);
        for (int i = 1; i <= 80; ++i) {
            node.station.heard(write(bulletin(QStringLiteral("DL1ABC"), i)), QStringLiteral("DL1ABC"), 5.0, kStart);
        }
        QCOMPARE(node.store.entries().size(), std::size_t(kMaxPerDay));
        node.station.heard(write(bulletin(QStringLiteral("DL1ABC"), 81)), QStringLiteral("DL1ABC"), 5.0,
                           kStart.addDays(2));
        QCOMPARE(node.store.entries().size(), std::size_t(kMaxPerDay + 1));
    }

    // After a new installation the own messages come back from others, and their numbers
    // are not given away again.
    void ownNumbersComeBack() {
        Node node(QStringLiteral("DL1EGL"), 1);
        node.station.heard(write(bulletin(QStringLiteral("DL1EGL"), 17)), QStringLiteral("DL1ABC"), 5.0, kStart);
        QVERIFY(node.store.find(1)->own);
        compose(node.commands, QStringLiteral("SB ALL"), QStringLiteral("a"), kStart);
        QVERIFY(releaseFirst(node.station, Reason::Own, kStart).startsWith("B1 B DL1EGL-18 "));
    }

    // Through the real modem with noise, there and back.
    void throughTheModem() {
        Node a(QStringLiteral("DL1EGL"), 1);
        Node b(QStringLiteral("DL1ABC"), 2);
        const auto transmit = [](const Node& from, Node& to, const QByteArray& data, std::uint32_t seed) {
            datalink::TxFile file{kFileName, from.station.callsign().toStdString(), {data.begin(), data.end()}};
            datalink::Transmission t = datalink::transmission(datalink::Stage::Qpsk1_2, file);
            t.audio.insert(t.audio.end(), std::size_t(datalink::kTxRateHz), 0.0F);
            const styxmtr::dsp::FVec audio = styxmtr::datalinkchannel::pass(
                t.audio, datalink::kTxRateHz, {.snrDb = 0.0, .offsetHz = 12.0, .driftHzS = 0.2, .seed = seed});
            datalink::Receiver receiver(datalink::kTxRateHz);
            int files = 0;
            receiver.onFile([&](const datalink::File& f) {
                ++files;
                QCOMPARE(QString::fromStdString(f.name), QString::fromLatin1(kFileName));
                QVERIFY(to.station.heard(QByteArray(reinterpret_cast<const char*>(f.data.data()), qsizetype(f.data.size())),
                                         QString::fromStdString(f.callsign), receiver.status().snrDb, kStart));
            });
            receiver.feed(audio.data(), audio.size());
            QCOMPARE(files, 1);
        };
        compose(a.commands, QStringLiteral("SP DL1ABC"), QStringLiteral("Grüße"), kStart);
        transmit(a, b, releaseFirst(a.station, Reason::Own, kStart), 1);
        QCOMPARE(b.store.find(1)->message.subject, QStringLiteral("Grüße"));
        transmit(b, a, releaseFirst(b.station, Reason::Ack, kStart), 2);
        QCOMPARE(a.store.find(1)->acks, QStringList{QStringLiteral("DL1ABC")});
    }
};

QTEST_GUILESS_MAIN(TstBbs)
#include "tst_bbs.moc"
