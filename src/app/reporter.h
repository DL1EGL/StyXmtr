// StyXmtr-Reporter: tells the others on which QO-100 frequency this station listens.
//
// Off by default. Switched on, callsign, receive frequency and mode go to the website
// over HTTPS, where everyone can read them. Nothing else of the rig is sent, and the
// time is the server's. Switching off, disconnecting, leaving QO-100 and quitting sign
// off, so that the entry disappears at once.
//
// The list of the stations is public. It is fetched only while somebody looks at it
// (setWatching, or the labels above the waterfall with a radio connected), also without reporting; the age of an entry
// comes from the server's clock alone.
//
// Only the latest state counts: one request at a time, no queue, growing pauses when
// the server does not answer. The network part runs in Qt's own network thread, so
// nothing here waits, except shutdown() for a moment at the very end.
#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>
#include <vector>

class QJsonObject;
class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;
class QUrlQuery;

class TstApp; // the tests

namespace styxmtr::app {

namespace report {

// The values of the Radio a report is made from.
struct Inputs {
    bool connected = false;
    bool iqPlayback = false;
    QString describe; // of the rig, tells a real receiver from a simulated one
    QString callsign;
    double frequencyHz = 0.0;
    QString mode;
};

struct Snapshot {
    // Why nothing is reported: "disconnected", "simulated", "playback", "band"
    // (outside the narrowband transponder) or "callsign". Empty = it goes out.
    QString hidden;
    QString callsign;
    qint64 hz = 0;
    QString mode;
};

Snapshot snapshotOf(const Inputs& in);

// One line of the list.
struct Station {
    QString callsign;
    qint64 hz = 0;
    QString mode;
    QDateTime utc;
    qint64 ageMs = 0; // when the list came
};

// The list out of an answer of the server; lines that make no sense are left out.
std::vector<Station> stationsOf(const QJsonObject& answer);

struct Timing {
    int tickMs = 500;
    int settleMs = 5'000;        // the VFO has to rest this long
    int gapMs = 60'000;          // between two reports
    int periodMs = 300'000;      // without a change
    int keepMs = 3'600'000;      // after this the server drops the entry by itself
    int requestMs = 10'000;      // limit for one request
    int backoffFirstMs = 60'000; // the server does not answer
    int backoffMaxMs = 300'000;
    int pollMinMs = 15'000; // whatever distance the server asks for
    int pollMaxMs = 600'000;
};

} // namespace report

class Reporter : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Reporter kommt aus Radio")

    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    // Whether the operator has confirmed the note on what becomes public.
    Q_PROPERTY(bool noticed READ noticed WRITE setNoticed NOTIFY changed)
    // A keyword, the QML words it: off, starting, online, disconnected, simulated,
    // playback, band, callsign, blocked, rejected, rate, offline, http.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Time of the last accepted report by the server's clock, invalid = none yet.
    Q_PROPERTY(QDateTime reportedAt READ reportedAt NOTIFY changed)

    // The stations of the last `minutes`, newest first: call, hz, mode, utc.
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    Q_PROPERTY(int minutes READ minutes WRITE setMinutes NOTIFY stationsChanged)
    // The stations as labels above the waterfall, off by default.
    Q_PROPERTY(bool labels READ labels WRITE setLabels NOTIFY stationsChanged)
    // Of the list: "" (not fetched yet), ok, offline, http.
    Q_PROPERTY(QString listState READ listState NOTIFY stationsChanged)
    // The server's time of the list, invalid = none yet.
    Q_PROPERTY(QDateTime listedAt READ listedAt NOTIFY stationsChanged)

public:
    using Source = std::function<report::Snapshot()>;

    explicit Reporter(Source source, QObject* parent = nullptr);
    ~Reporter() override;

    bool enabled() const { return enabled_; }
    void setEnabled(bool on);
    bool noticed() const { return noticed_; }
    void setNoticed(bool on);
    QString state() const { return state_; }
    QDateTime reportedAt() const { return reportedAt_; }

    QVariantList stations() const;
    int minutes() const { return minutes_; }
    void setMinutes(int minutes);
    bool labels() const { return labels_; }
    void setLabels(bool on);
    // How long ago by the server's clock, whatever the one of this computer says.
    Q_INVOKABLE int minutesAgo(const QDateTime& utc) const;
    QString listState() const { return listState_; }
    QDateTime listedAt() const { return listedAt_; }
    // Somebody looks at the list: fetch it, and again every minute.
    Q_INVOKABLE void setWatching(bool on);

    // At the end of the program, after the rig is closed: signs off and waits for the
    // answer, at most this long. Works without a running event loop.
    void shutdown(int timeoutMs = 1'000);

    // HTTPS only; plain http is accepted for this computer (tests, test server).
    bool setBaseUrl(const QUrl& url);
    void setTiming(const report::Timing& timing);

Q_SIGNALS:
    void changed();
    void stationsChanged();

private:
    friend class ::TstApp; // puts a list into the window without a server

    void setState(const QString& state);
    void tick();
    void signOffIfNeeded(qint64 now);
    bool due(const report::Snapshot& current, qint64 now) const;
    void sendReport(const report::Snapshot& current, qint64 now);
    void sendOff();
    void post(const QUrlQuery& fields, bool isReport);
    void answered(QNetworkReply* reply, bool isReport);
    void refusedWith(const QString& reason);
    void backOff();
    void dropReply();
    QNetworkRequest requestTo() const;
    void fetchIfDue(qint64 now);
    bool listWanted() const;
    void listAnswered(QNetworkReply* reply);
    void takeList(const QJsonObject& answer);
    int visibleStations() const;

    Source source_;
    QUrl base_;
    report::Timing timing_;
    QNetworkAccessManager* net_ = nullptr;
    QTimer timer_;
    QElapsedTimer clock_;

    bool enabled_ = false;
    bool noticed_ = false;
    QString state_ = QStringLiteral("off");
    QDateTime reportedAt_;

    // New at every start. Only who knows it can remove the entry; the server never
    // gives it away.
    QString session_;
    QPointer<QNetworkReply> reply_;
    bool announced_ = false; // the server may have an entry of this session
    std::optional<qint64> lastReportAt_;
    qint64 notBefore_ = 0;
    int backoffMs_ = 0;
    qint64 quietUntil_ = 0; // the server had too many reports from here
    std::optional<report::Snapshot> watched_; // where the VFO rests, since restingSince_
    qint64 restingSince_ = 0;
    std::optional<report::Snapshot> sent_;    // nothing = report in any case
    std::optional<report::Snapshot> refused_; // the server does not take this one
    bool refusedCallsign_ = false;            // whatever the frequency

    // The list.
    bool watching_ = false;
    bool labels_ = false;
    int minutes_ = 15;
    QString listState_;
    QDateTime listedAt_;
    QPointer<QNetworkReply> listReply_;
    std::vector<report::Station> list_;
    qint64 listAt_ = 0; // by clock_
    int shown_ = 0;     // lines at the last stationsChanged
    qint64 nextList_ = 0;
    int listBackoffMs_ = 0;
};

} // namespace styxmtr::app
