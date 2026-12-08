// The HSModem counterpart for qo100info.html - same as in PlutoTRX (LogRunner
// api/_hsmodem_feed.py).
//
// AMSAT-DL sends the page qo100info.html via the multimedia beacon. It does
// not read files; instead it connects via WebSocket to an HSModem on the same
// computer (ws://127.0.0.1:40134) and shows what that sends: DX spots,
// CW skimmer, both transponder spectra and the bulletins. This counterpart
// speaks the same format (HSModem websocketserver.cpp ws_build_txframe,
// extdata.cpp): a binary frame of 0, length (2 bytes, most significant first)
// and the payload, whose first byte gives the type -
// 0 DX spot, 1 narrowband spectrum (275 values), 2 CW skimmer, 3 wideband
// spectrum (294 values), 16 bulletin.
//
// A new connection receives everything that is already there; after that,
// whatever is new is sent every second. The same address also serves the page
// itself (http://127.0.0.1:40134/qo100info.html), with a lock: the page's
// scripts and styles are allowed, images only embedded, connections only to here.
//
// 127.0.0.1 only. What the page sends ("alive") is not evaluated. If the port
// is taken (a real HSModem), the counterpart stays off.
#pragma once

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>

#include <functional>
#include <vector>

class QTcpServer;
class QTcpSocket;
class QWebSocket;
class QWebSocketServer;

namespace styxmtr::app {

class HsModemFeed : public QObject {
    Q_OBJECT

public:
    static constexpr quint16 kPort = 40134;
    static constexpr int kNbPoints = 275;
    static constexpr int kWbPoints = 294;
    static constexpr int kSpotsBacklog = 100;
    static constexpr int kSkimmerBacklog = 50;

    struct Bulletin {
        double mtime = 0.0;
        QString name;
        QByteArray data;
    };
    // Spots, skimmer and spectra (multimedia_beacon of the rig).
    using Streams = std::function<QVariantMap()>;
    // The stored bulletins (.blt).
    using Bulletins = std::function<std::vector<Bulletin>()>;
    // The content of qo100info.html (empty = not available).
    using Page = std::function<QByteArray()>;

    HsModemFeed(Streams streams, Bulletins bulletins, Page page, quint16 port = kPort, QObject* parent = nullptr);
    ~HsModemFeed() override;

    // Starts; false if the port is taken (is HSModem running?).
    bool start();
    void stop();
    bool running() const;
    QString error() const { return error_; }
    quint16 port() const;
    int clients() const { return int(clients_.size()); }
    QUrl pageUrl() const;

    // The messages as HSModem builds them (public for tests).
    static QByteArray frame(const QByteArray& payload);
    static QByteArray spotMessage(const QVariantMap& spot);
    static QByteArray skimmerMessage(const QVariantMap& line);
    static QByteArray spectrumMessage(int kind, const QVariantList& values, int points);
    static QByteArray bulletinMessage(QByteArray data);
    static QString pageCsp(quint16 port);

    // What is new since the last look (for all connections).
    QList<QByteArray> fresh();
    // Everything for a new connection: bulletins, spots, skimmer, spectra.
    QList<QByteArray> backlog();

private:
    void onTcpConnection();
    void onSocketReady(QTcpSocket* socket);
    void onWebSocket();
    void watch();
    void markCurrent();
    QVariantMap readStreams() const;
    std::vector<Bulletin> sortedBulletins() const;

    Streams streams_;
    Bulletins bulletins_;
    Page page_;
    quint16 wantedPort_;
    QTcpServer* tcp_ = nullptr;
    QWebSocketServer* ws_ = nullptr;
    QList<QPointer<QWebSocket>> clients_;
    QTimer timer_;
    QString error_;
    double lastSpot_ = 0.0;
    double lastSkimmer_ = 0.0;
    double lastNb_ = 0.0;
    double lastWb_ = 0.0;
    QMap<QString, double> seenBulletins_;
};

} // namespace styxmtr::app
