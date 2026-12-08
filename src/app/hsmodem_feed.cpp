#include "app/hsmodem_feed.h"

#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QWebSocket>
#include <QWebSocketServer>

#include <algorithm>

#include "base/log.h"

namespace styxmtr::app {

namespace {

const std::string kLog = "plutotrx.app";
constexpr char kSpot = 0;
constexpr char kNb = 1;
constexpr char kSkimmer = 2;
constexpr char kWb = 3;
constexpr char kBulletin = 16;
// How often to check whether something new is there.
constexpr int kLookEveryMs = 1000;
// No larger request is read; the page only asks for itself.
constexpr qsizetype kMaxRequest = 16 * 1024;

QByteArray latin1(const QString& text) {
    QByteArray out;
    out.reserve(text.size());
    for (const QChar c : text) {
        out.append(c.unicode() < 256 ? char(c.unicode()) : '?');
    }
    return out;
}

double newest(const QVariantList& items, double floor) {
    double out = floor;
    for (const QVariant& item : items) {
        out = std::max(out, item.toMap().value(QStringLiteral("received")).toDouble());
    }
    return out;
}

} // namespace

HsModemFeed::HsModemFeed(Streams streams, Bulletins bulletins, Page page, quint16 port, QObject* parent)
    : QObject(parent), streams_(std::move(streams)), bulletins_(std::move(bulletins)), page_(std::move(page)),
      wantedPort_(port) {
    timer_.setInterval(kLookEveryMs);
    connect(&timer_, &QTimer::timeout, this, &HsModemFeed::watch);
}

HsModemFeed::~HsModemFeed() {
    stop();
}

bool HsModemFeed::running() const {
    return tcp_ != nullptr && tcp_->isListening();
}

quint16 HsModemFeed::port() const {
    return running() ? tcp_->serverPort() : wantedPort_;
}

QUrl HsModemFeed::pageUrl() const {
    return QUrl(QStringLiteral("http://127.0.0.1:%1/qo100info.html").arg(port()));
}

QString HsModemFeed::pageCsp(quint16 port) {
    return QStringLiteral("default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data:; "
                          "connect-src ws://127.0.0.1:%1; form-action 'none'; frame-src 'none'; base-uri 'none'")
        .arg(port);
}

bool HsModemFeed::start() {
    if (running()) {
        return true;
    }
    stop();
    tcp_ = new QTcpServer(this);
    if (!tcp_->listen(QHostAddress::LocalHost, wantedPort_)) {
        error_ = tcp_->errorString();
        log::warning(kLog, "HSModem-Gegenstelle nicht gestartet, Port " + std::to_string(wantedPort_) +
                               " belegt (läuft HSModem?): " + error_.toStdString());
        delete tcp_;
        tcp_ = nullptr;
        return false;
    }
    error_.clear();
    ws_ = new QWebSocketServer(QStringLiteral("StyXmtr"), QWebSocketServer::NonSecureMode, this);
    connect(ws_, &QWebSocketServer::newConnection, this, &HsModemFeed::onWebSocket);
    connect(tcp_, &QTcpServer::newConnection, this, &HsModemFeed::onTcpConnection);
    // What is already there at start only goes to new connections as backlog.
    markCurrent();
    timer_.start();
    log::info(kLog, "HSModem-Gegenstelle läuft auf ws://127.0.0.1:" + std::to_string(port()));
    return true;
}

void HsModemFeed::stop() {
    timer_.stop();
    for (const QPointer<QWebSocket>& client : clients_) {
        if (client) {
            client->close();
            client->deleteLater();
        }
    }
    clients_.clear();
    if (ws_ != nullptr) {
        ws_->close();
        ws_->deleteLater();
        ws_ = nullptr;
    }
    if (tcp_ != nullptr) {
        tcp_->close();
        tcp_->deleteLater();
        tcp_ = nullptr;
    }
}

// A connection: first look at the headers (without consuming them), then
// either hand it over to the WebSocket part or serve the page.
void HsModemFeed::onTcpConnection() {
    while (QTcpSocket* socket = tcp_->nextPendingConnection()) {
        connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onSocketReady(socket); });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}

void HsModemFeed::onSocketReady(QTcpSocket* socket) {
    const QByteArray head = socket->peek(kMaxRequest);
    if (!head.contains("\r\n\r\n")) {
        if (head.size() >= kMaxRequest) {
            socket->abort();
        }
        return; // the headers are not complete yet
    }
    if (head.toLower().contains("upgrade: websocket")) {
        disconnect(socket, &QTcpSocket::readyRead, this, nullptr);
        disconnect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        ws_->handleConnection(socket);
        return;
    }
    socket->readAll();
    const QByteArray firstLine = head.left(head.indexOf("\r\n"));
    const QList<QByteArray> parts = firstLine.split(' ');
    QByteArray path = parts.size() >= 2 ? parts.at(1) : QByteArray();
    path = path.left(path.indexOf('?') < 0 ? path.size() : path.indexOf('?'));
    QByteArray body;
    if (parts.value(0) == "GET" && (path == "/" || path == "/qo100info.html") && page_) {
        body = page_();
    }
    QByteArray response;
    if (body.isEmpty()) {
        response = "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 10\r\n"
                   "Connection: close\r\n\r\nNot found\n";
    } else {
        response = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                   "Content-Security-Policy: " +
                   pageCsp(port()).toUtf8() +
                   "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n"
                   "Content-Length: " +
                   QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    }
    socket->write(response);
    socket->disconnectFromHost();
}

void HsModemFeed::onWebSocket() {
    while (QWebSocket* client = ws_->nextPendingConnection()) {
        for (const QByteArray& message : backlog()) {
            client->sendBinaryMessage(message);
        }
        clients_.append(client);
        connect(client, &QWebSocket::disconnected, this, [this, client] {
            clients_.removeAll(QPointer<QWebSocket>(client));
            client->deleteLater();
        });
        // "alive" from the page: nothing to do.
    }
}

// -- Messages ------------------------------------------------------------------------

QByteArray HsModemFeed::frame(const QByteArray& payload) {
    const auto size = quint16(payload.size() & 0xFFFF); // HSModem knows no longer ones
    QByteArray out;
    out.append(char(0));
    out.append(char(size >> 8));
    out.append(char(size & 0xFF));
    return out + payload;
}

QByteArray HsModemFeed::spotMessage(const QVariantMap& spot) {
    const QVariant freq = spot.value(QStringLiteral("freq_khz"));
    const QStringList fields = {
        spot.value(QStringLiteral("spotter")).toString(),
        freq.isNull() || !freq.isValid() ? QString() : QString::number(freq.toDouble(), 'f', 1),
        spot.value(QStringLiteral("dx")).toString(),
        spot.value(QStringLiteral("comment")).toString(),
        spot.value(QStringLiteral("time")).toString(),
        spot.value(QStringLiteral("locator")).toString(),
    };
    QByteArray payload;
    payload.append(kSpot);
    payload.append(QByteArray::fromHex("d9"));
    payload.append(latin1(fields.join(QLatin1Char('~'))));
    payload.append(char(0));
    return frame(payload);
}

QByteArray HsModemFeed::skimmerMessage(const QVariantMap& line) {
    QByteArray payload;
    payload.append(kSkimmer);
    payload.append(latin1(line.value(QStringLiteral("text")).toString()));
    payload.append(char(0));
    return frame(payload);
}

QByteArray HsModemFeed::spectrumMessage(int kind, const QVariantList& values, int points) {
    QByteArray payload;
    payload.append(char(kind));
    for (int i = 0; i < points; ++i) {
        const int v = i < values.size() ? std::clamp(values.at(i).toInt(), 0, 63) : 0;
        payload.append(char(v));
    }
    return frame(payload);
}

QByteArray HsModemFeed::bulletinMessage(QByteArray data) {
    // The page decodes with decodeURIComponent; read anything that is not UTF-8 as Latin-1.
    if (QString::fromUtf8(data).contains(QChar::ReplacementCharacter)) {
        data = QString::fromLatin1(data).toUtf8();
    }
    QByteArray payload;
    payload.append(kBulletin);
    return frame(payload + data);
}

// -- Content -------------------------------------------------------------------------

QVariantMap HsModemFeed::readStreams() const {
    if (!streams_) {
        return {};
    }
    const QVariantMap all = streams_();
    // Like multimedia_beacon: the streams are under "data" or at the top level.
    return all.contains(QStringLiteral("data")) ? all.value(QStringLiteral("data")).toMap() : all;
}

std::vector<HsModemFeed::Bulletin> HsModemFeed::sortedBulletins() const {
    std::vector<Bulletin> out = bulletins_ ? bulletins_() : std::vector<Bulletin>();
    std::sort(out.begin(), out.end(), [](const Bulletin& a, const Bulletin& b) {
        return a.mtime != b.mtime ? a.mtime < b.mtime : a.name < b.name;
    });
    return out;
}

QList<QByteArray> HsModemFeed::backlog() {
    QList<QByteArray> out;
    for (const Bulletin& b : sortedBulletins()) {
        out << bulletinMessage(b.data);
    }
    const QVariantMap data = readStreams();
    const QVariantList spots = data.value(QStringLiteral("spots")).toList();
    for (qsizetype i = std::max<qsizetype>(0, spots.size() - kSpotsBacklog); i < spots.size(); ++i) {
        out << spotMessage(spots.at(i).toMap());
    }
    const QVariantList lines = data.value(QStringLiteral("skimmer")).toList();
    for (qsizetype i = std::max<qsizetype>(0, lines.size() - kSkimmerBacklog); i < lines.size(); ++i) {
        out << skimmerMessage(lines.at(i).toMap());
    }
    const QVariantMap nb = data.value(QStringLiteral("nb")).toMap();
    if (!nb.isEmpty()) {
        out << spectrumMessage(kNb, nb.value(QStringLiteral("values")).toList(), kNbPoints);
    }
    const QVariantMap wb = data.value(QStringLiteral("wb")).toMap();
    if (!wb.isEmpty()) {
        out << spectrumMessage(kWb, wb.value(QStringLiteral("values")).toList(), kWbPoints);
    }
    return out;
}

void HsModemFeed::markCurrent() {
    const QVariantMap data = readStreams();
    lastSpot_ = newest(data.value(QStringLiteral("spots")).toList(), 0.0);
    lastSkimmer_ = newest(data.value(QStringLiteral("skimmer")).toList(), 0.0);
    lastNb_ = data.value(QStringLiteral("nb")).toMap().value(QStringLiteral("received")).toDouble();
    lastWb_ = data.value(QStringLiteral("wb")).toMap().value(QStringLiteral("received")).toDouble();
    seenBulletins_.clear();
    for (const Bulletin& b : sortedBulletins()) {
        seenBulletins_.insert(b.name, b.mtime);
    }
}

QList<QByteArray> HsModemFeed::fresh() {
    QList<QByteArray> out;
    for (const Bulletin& b : sortedBulletins()) {
        if (!seenBulletins_.contains(b.name) || seenBulletins_.value(b.name) != b.mtime) {
            seenBulletins_.insert(b.name, b.mtime);
            out << bulletinMessage(b.data);
        }
    }
    const QVariantMap data = readStreams();
    const QVariantList spots = data.value(QStringLiteral("spots")).toList();
    for (const QVariant& s : spots) {
        if (s.toMap().value(QStringLiteral("received")).toDouble() > lastSpot_) {
            out << spotMessage(s.toMap());
        }
    }
    lastSpot_ = newest(spots, lastSpot_);
    const QVariantList lines = data.value(QStringLiteral("skimmer")).toList();
    for (const QVariant& l : lines) {
        if (l.toMap().value(QStringLiteral("received")).toDouble() > lastSkimmer_) {
            out << skimmerMessage(l.toMap());
        }
    }
    lastSkimmer_ = newest(lines, lastSkimmer_);
    const QVariantMap nb = data.value(QStringLiteral("nb")).toMap();
    if (!nb.isEmpty() && nb.value(QStringLiteral("received")).toDouble() > lastNb_) {
        lastNb_ = nb.value(QStringLiteral("received")).toDouble();
        out << spectrumMessage(kNb, nb.value(QStringLiteral("values")).toList(), kNbPoints);
    }
    const QVariantMap wb = data.value(QStringLiteral("wb")).toMap();
    if (!wb.isEmpty() && wb.value(QStringLiteral("received")).toDouble() > lastWb_) {
        lastWb_ = wb.value(QStringLiteral("received")).toDouble();
        out << spectrumMessage(kWb, wb.value(QStringLiteral("values")).toList(), kWbPoints);
    }
    return out;
}

void HsModemFeed::watch() {
    if (clients_.isEmpty()) {
        // Without a connection, only remember the state so a later one gets nothing twice.
        markCurrent();
        return;
    }
    const QList<QByteArray> messages = fresh();
    for (const QPointer<QWebSocket>& client : clients_) {
        if (client) {
            for (const QByteArray& message : messages) {
                client->sendBinaryMessage(message);
            }
        }
    }
}

} // namespace styxmtr::app
