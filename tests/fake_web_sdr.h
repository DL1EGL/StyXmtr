// A KiwiSDR, an OpenWebRX and an UberSDR on this computer that answer like the real ones, as far as
// StyXmtr asks. For tst_web and tst_app.
#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>
#include <QWebSocket>
#include <QWebSocketServer>
#include <QtEndian>

#include <cmath>
#include <numbers>

namespace fake_web {

inline QByteArray tone(int samples, double rateHz, double hz, qint64& at, bool bigEndian) {
    QByteArray out(samples * 2, '\0');
    for (int i = 0; i < samples; ++i) {
        const auto v = qint16(8000.0 * std::sin(2.0 * std::numbers::pi * hz * double(at++) / rateHz));
        bigEndian ? qToBigEndian(v, out.data() + 2 * i) : qToLittleEndian(v, out.data() + 2 * i);
    }
    return out;
}

// One port for pages and WebSockets, as at the real ones.
class Server : public QObject {
public:
    Server() : sockets(QStringLiteral("test"), QWebSocketServer::NonSecureMode) {
        tcp.listen(QHostAddress::LocalHost);
        connect(&tcp, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* socket = tcp.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { look(socket); });
            }
        });
        connect(&sockets, &QWebSocketServer::newConnection, this, [this] {
            while (QWebSocket* socket = sockets.nextPendingConnection()) {
                socket->setParent(this);
                connect(socket, &QWebSocket::textMessageReceived, this, [this, socket](const QString& text) {
                    lines << text;
                    onText(socket, text);
                });
                onSocket(socket);
            }
        });
    }
    QString address() const { return QStringLiteral("127.0.0.1:%1").arg(tcp.serverPort()); }
    QStringList linesWith(const QString& start) const { return lines.filter(start); }
    QString last(const QString& start) const { return linesWith(start).value(linesWith(start).size() - 1); }

    QMap<QString, QByteArray> pages;
    QStringList lines;  // what came in over the WebSockets
    QStringList asked;  // pages
    QStringList agents; // what the client calls itself

protected:
    virtual void onSocket(QWebSocket*) {}
    virtual void onText(QWebSocket*, const QString&) {}
    // The answer to a POST; the page stays as it is without one.
    virtual QByteArray onPost(const QString&, const QByteArray&) { return {}; }

private:
    void look(QTcpSocket* socket) {
        const QByteArray head = socket->peek(8192);
        if (!head.contains("\r\n\r\n")) {
            return;
        }
        for (const QByteArray& line : head.split('\n')) {
            if (line.toLower().startsWith("user-agent:")) {
                agents << QString::fromLatin1(line.mid(11).trimmed());
            }
        }
        if (head.toLower().contains("upgrade: websocket")) {
            socket->disconnect(this);
            sockets.handleConnection(socket);
            return;
        }
        const qsizetype start = head.indexOf("\r\n\r\n") + 4;
        qsizetype length = 0;
        for (const QByteArray& line : head.first(start).split('\n')) {
            if (line.toLower().startsWith("content-length:")) {
                length = line.mid(15).trimmed().toInt();
            }
        }
        if (head.size() < start + length) {
            return;
        }
        socket->readAll();
        const QString path = QString::fromLatin1(head.split(' ').value(1));
        asked << path;
        if (head.startsWith("POST ")) {
            pages[path] = onPost(path, head.mid(start, length));
        }
        const bool known = pages.contains(path);
        const QByteArray body = known ? pages.value(path) : QByteArray("not found");
        socket->write(QByteArray("HTTP/1.1 ") + (known ? "200 OK" : "404 Not Found") +
                      "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" +
                      body);
        socket->disconnectFromHost();
    }

    QTcpServer tcp;
    QWebSocketServer sockets;
};

class FakeKiwi : public Server {
public:
    FakeKiwi() {
        pages[QStringLiteral("/VER")] = R"({"maj":1,"min":902})";
        connect(&timer, &QTimer::timeout, this, [this] { tick(); });
        timer.start(50);
    }
    void drop() {
        if (sound != nullptr) {
            sound->close();
        }
    }
    QByteArray refusal;  // instead of a place
    QString password;
    int place = 0; // from 2 on without a waterfall
    double signalHz = 7'101'500.0;
    int smeter = 540; // -73 dBm

protected:
    void onSocket(QWebSocket* socket) override {
        (socket->requestUrl().path().endsWith(QLatin1String("/SND")) ? sound : fall) = socket;
        connect(socket, &QWebSocket::disconnected, this, [this, socket] {
            sound = sound == socket ? nullptr : sound;
            fall = fall == socket ? nullptr : fall;
        });
    }
    void onText(QWebSocket* socket, const QString& text) override {
        if (text.startsWith(QLatin1String("SET auth"))) {
            if (socket == fall) {
                socket->sendBinaryMessage("MSG bandwidth=30000000");
                socket->sendBinaryMessage("MSG kiwi_up=1 rx_chan=" + QByteArray::number(place));
                socket->sendBinaryMessage("MSG zoom_max=14 rx_chans=8 wf_chans=2 wf_cal=-13 wf_setup");
                return;
            }
            socket->sendBinaryMessage("MSG center_freq=15000000 sample_rate=12001.135");
            if (!refusal.isEmpty()) {
                socket->sendBinaryMessage("MSG " + refusal);
            } else if (!text.endsWith(QStringLiteral("p=") + password)) {
                socket->sendBinaryMessage("MSG badp=1");
            } else {
                socket->sendBinaryMessage("MSG badp=0");
                socket->sendBinaryMessage("MSG audio_init=0 audio_rate=12000");
            }
        } else if (text.startsWith(QLatin1String("SET mod="))) {
            playing = true;
        } else if (text.startsWith(QLatin1String("SET zoom="))) {
            zoom = text.section(QLatin1Char('='), 1, 1).section(QLatin1Char(' '), 0, 0).toInt();
            centreHz = text.section(QLatin1Char('='), 2, 2).toDouble() * 1000.0;
        }
    }

private:
    void tick() {
        if (sound != nullptr && playing) {
            QByteArray packet("SND\0\0\0\0\0\0\0", 10);
            qToBigEndian(quint16(smeter), packet.data() + 8);
            sound->sendBinaryMessage(packet + tone(600, 12'001.135, 1'000.0, at, true));
        }
        if (fall != nullptr && zoom >= 0 && place < 2) {
            const double width = 30e6 / std::exp2(zoom);
            const double unit = 30e6 / (1024.0 * std::exp2(14));
            const auto start = quint32(std::max(0.0, (centreHz - width / 2.0) / unit));
            QByteArray packet("W/F", 3);
            packet.resize(16 + 1024);
            packet[3] = ' ';
            qToLittleEndian(start, packet.data() + 4);
            qToLittleEndian(quint32(zoom), packet.data() + 8);
            for (int i = 0; i < 1024; ++i) {
                const double low = start * unit + i * width / 1024.0;
                const bool on = signalHz >= low && signalHz < low + width / 1024.0;
                packet[16 + i] = char(255 + 13 + (on ? -60 : -110)); // 13 dB are taken off again
            }
            fall->sendBinaryMessage(packet);
        }
    }

    QTimer timer;
    QWebSocket* sound = nullptr;
    QWebSocket* fall = nullptr;
    bool playing = false;
    int zoom = -1;
    double centreHz = 0.0;
    qint64 at = 0;
};

class FakeOpenWebRx : public Server {
public:
    FakeOpenWebRx() {
        pages[QStringLiteral("/status.json")] =
            R"({"receiver":{"name":"x"},"version":"v1.2.2","sdrs":[{"name":"RTL","profiles":[)"
            R"({"name":"40m","center_freq":7100000,"sample_rate":250000},)"
            R"({"name":"2m","center_freq":145000000,"sample_rate":2400000}]}]})";
        connect(&timer, &QTimer::timeout, this, [this] { tick(); });
        timer.start(50);
    }
    void choose(const QString& id) {
        profile = id;
        const bool two = id == QLatin1String("rtl|2m");
        centreHz = two ? 145e6 : 7.1e6;
        rateHz = two ? 2.4e6 : 250e3;
        send({{"type", "config"},
              {"value", QJsonObject{{"sdr_id", "rtl"},
                                    {"profile_id", two ? "2m" : "40m"},
                                    {"center_freq", centreHz},
                                    {"samp_rate", rateHz},
                                    {"start_offset_freq", 25'000},
                                    {"audio_compression", "none"},
                                    {"fft_compression", "none"},
                                    {"waterfall_levels", QJsonObject{{"min", -100}, {"max", -20}}}}}});
    }
    void send(const QJsonObject& message) {
        if (socket != nullptr) {
            socket->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson()));
        }
    }
    QJsonObject demodulator() const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
            const QJsonObject m = QJsonDocument::fromJson(it->toUtf8()).object();
            if (m.value(QLatin1String("type")) == QLatin1String("dspcontrol") && m.contains(QLatin1String("params"))) {
                return m.value(QLatin1String("params")).toObject();
            }
        }
        return {};
    }
    QString profile;

protected:
    void onSocket(QWebSocket* now) override {
        socket = now;
        connect(now, &QWebSocket::disconnected, this, [this] { socket = nullptr; });
    }
    void onText(QWebSocket* from, const QString& text) override {
        if (text.startsWith(QLatin1String("SERVER DE CLIENT"))) {
            from->sendTextMessage(QStringLiteral("CLIENT DE SERVER server=openwebrx version=v1.2.2"));
            choose(QStringLiteral("rtl|40m"));
            send({{"type", "profiles"},
                  {"value", QJsonArray{QJsonObject{{"id", "rtl|40m"}, {"name", "RTL 40m"}},
                                       QJsonObject{{"id", "rtl|2m"}, {"name", "RTL 2m"}}}}});
            return;
        }
        const QJsonObject m = QJsonDocument::fromJson(text.toUtf8()).object();
        if (m.value(QLatin1String("type")) == QLatin1String("selectprofile")) {
            choose(m.value(QLatin1String("params")).toObject().value(QLatin1String("profile")).toString());
        }
    }

private:
    void tick() {
        if (socket == nullptr || rateHz == 0.0) {
            return;
        }
        socket->sendBinaryMessage(QByteArray(1, '\2') + tone(600, 12'000.0, 1'000.0, at, false));
        QByteArray line(1, '\1');
        line.resize(1 + 4 * 1024);
        for (int i = 0; i < 1024; ++i) {
            qToLittleEndian<float>(i == 512 ? -40.0F : -95.0F, line.data() + 1 + 4 * i);
        }
        socket->sendBinaryMessage(line);
        send({{"type", "smeter"}, {"value", 1e-3}});
    }

    QTimer timer;
    QWebSocket* socket = nullptr;
    double centreHz = 0.0;
    double rateHz = 0.0;
    qint64 at = 0;
};

class FakeUberSdr : public Server {
public:
    FakeUberSdr() {
        pages[QStringLiteral("/api/description")] =
            R"({"description":{},"software":"UberSDR","version":"0.1.71",)"
            R"("tuning_range":{"min_frequency":10000,"max_frequency":30000000}})";
        pages[QStringLiteral("/status.json")] = R"({"receiver":{}})"; // has one as well
        connect(&timer, &QTimer::timeout, this, [this] { tick(); });
        timer.start(50);
    }
    void drop() {
        if (sound != nullptr) {
            sound->close();
        }
    }
    QJsonObject refusal; // instead of a place
    QString password;
    QByteArray packed; // the audio of a real encoder instead of its own
    QUrlQuery asking;  // of the WebSocket for the audio
    double signalHz = 7'101'500.0;
    double level = -73.0;
    int fullLines = 0;

protected:
    QByteArray onPost(const QString&, const QByteArray& body) override {
        const QJsonObject in = QJsonDocument::fromJson(body).object();
        session = in.value(QLatin1String("user_session_id")).toString();
        QJsonObject out = refusal;
        if (out.isEmpty() && !password.isEmpty() && in.value(QLatin1String("password")).toString() != password) {
            out.insert(QLatin1String("reason"), in.contains(QLatin1String("password"))
                                                    ? "Invalid bypass password"
                                                    : "This receiver requires a password to access");
        }
        out.insert(QLatin1String("allowed"), out.isEmpty());
        return QJsonDocument(out).toJson();
    }
    void onSocket(QWebSocket* socket) override {
        const QUrlQuery query(socket->requestUrl());
        if (query.queryItemValue(QStringLiteral("user_session_id")) != session) {
            socket->close();
            return;
        }
        const bool line = socket->requestUrl().path().endsWith(QLatin1String("/user-spectrum"));
        (line ? fall : sound) = socket;
        connect(socket, &QWebSocket::disconnected, this, [this, socket] {
            sound = sound == socket ? nullptr : sound;
            fall = fall == socket ? nullptr : fall;
        });
        if (line) {
            view(query.queryItemValue(QStringLiteral("frequency")).toDouble(),
                 query.queryItemValue(QStringLiteral("bin_bandwidth")).toDouble());
        } else {
            asking = query;
            setMode(query.queryItemValue(QStringLiteral("mode")));
            socket->sendBinaryMessage(gzip(R"({"type":"status"})"));
        }
    }
    void onText(QWebSocket*, const QString& text) override {
        const QJsonObject m = QJsonDocument::fromJson(text.toUtf8()).object();
        if (m.value(QLatin1String("type")) == QLatin1String("tune")) {
            setMode(m.value(QLatin1String("mode")).toString());
        } else if (m.value(QLatin1String("type")) == QLatin1String("zoom")) {
            view(m.value(QLatin1String("frequency")).toDouble(), m.value(QLatin1String("binBandwidth")).toDouble());
        }
    }

private:
    // Without packing anything: both formats allow it.
    static QByteArray gzip(const QByteArray& plain) {
        QByteArray out = QByteArray::fromHex("1f8b080000000000000301");
        const auto size = quint16(plain.size());
        out += QByteArray::fromStdString(
            {char(size & 0xFF), char(size >> 8), char(~size & 0xFF), char((~size >> 8) & 0xFF)});
        return out + plain + QByteArray(8, '\0');
    }
    static QByteArray zstd(const QByteArray& plain) { // from 256 bytes on
        QByteArray out = QByteArray::fromHex("28b52ffd600000000000");
        qToLittleEndian(quint16(plain.size() - 256), out.data() + 5);
        const auto block = quint32(plain.size()) << 3 | 1U;
        for (int i = 0; i < 3; ++i) {
            out[7 + i] = char(block >> (8 * i) & 0xFF);
        }
        return out + plain;
    }
    void setMode(const QString& mode) {
        rateHz = mode == QLatin1String("am") || mode == QLatin1String("nfm") ? 24'000 : 12'000;
        packets = 0;
    }
    void view(double hz, double bin) {
        centreHz = hz;
        binHz = bin;
        count = 0;
        fall->sendBinaryMessage(
            gzip(QJsonDocument(
                     QJsonObject{{"type", "config"}, {"centerFreq", hz}, {"binCount", 1024}, {"binBandwidth", bin}})
                     .toJson(QJsonDocument::Compact)));
    }
    void tick() {
        if (sound != nullptr) {
            QByteArray head(packets++ % 10 == 0 ? 37 : 13, '\0'); // the long one now and then
            head.replace(0, 2, head.size() == 37 ? "CP" : "MP");
            if (head.size() == 37) {
                head[2] = 3;
                qToLittleEndian(quint32(rateHz), head.data() + 20);
                head[24] = 1;
                qToLittleEndian(float(level), head.data() + 25);
            }
            sound->sendBinaryMessage(packed.isEmpty() ? zstd(head + tone(rateHz / 20, rateHz, 1'000.0, at, true))
                                                      : packed);
        }
        if (fall != nullptr) { // a line of noise, then the signal as a change
            QByteArray line = QByteArray::fromHex("53504543010300000000000000000000000000000000");
            qToLittleEndian(quint64(centreHz), line.data() + 14);
            if (count++ == 0) {
                ++fullLines;
                line += QByteArray(1024, char(-120));
            } else {
                line[5] = 4;
                const int bin = int(std::floor((signalHz - centreHz) / binHz + 512.0));
                const bool there = count == 2 && bin >= 0 && bin < 1024;
                line += QByteArray(there ? 5 : 2, '\0');
                line[22] = there ? 1 : 0;
                if (there) {
                    qToLittleEndian(quint16((bin + 512) % 1024), line.data() + 24); // the upper half first
                    line[26] = char(-60);
                }
            }
            fall->sendBinaryMessage(line);
        }
    }

    QTimer timer;
    QWebSocket* sound = nullptr;
    QWebSocket* fall = nullptr;
    QString session;
    int rateHz = 12'000;
    int packets = 0;
    int count = 0;
    double centreHz = 0.0;
    double binHz = 1.0;
    qint64 at = 0;
};

} // namespace fake_web
