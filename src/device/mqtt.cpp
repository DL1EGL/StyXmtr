#include "device/mqtt.h"

#include <QElapsedTimer>
#include <QString>
#include <QTcpSocket>

#include <algorithm>
#include <set>

#include "base/log.h"

namespace styxmtr::device::mqtt {

namespace {

constexpr int kConnect = 1;
constexpr int kConnack = 2;
constexpr int kPublish = 3;
constexpr int kSubscribe = 8;
constexpr int kDisconnect = 14;
const char* const kCallTopics[] = {"cmd/pluto/call", "cmd/pluto/system/call"};

std::string varint(std::size_t n) {
    std::string out;
    do {
        unsigned char b = n & 0x7F;
        n >>= 7;
        out += static_cast<char>(n ? (b | 0x80) : b);
    } while (n);
    return out;
}

std::string str16(const std::string& text) {
    std::string out;
    out += static_cast<char>((text.size() >> 8) & 0xFF);
    out += static_cast<char>(text.size() & 0xFF);
    return out + text;
}

std::string pyRepr(const std::string& text) {
    // Python's repr for text without single quotes in it.
    return "'" + text + "'";
}

// Takes complete PUBLISH packets out of the buffer (like _verarbeite).
std::string consume(std::string buffer, std::map<std::string, std::string>& into) {
    while (buffer.size() >= 2) {
        const int type = static_cast<unsigned char>(buffer[0]) >> 4;
        std::size_t length = 0;
        std::size_t factor = 1;
        std::size_t i = 1;
        bool complete = false;
        while (i < buffer.size()) {
            const auto b = static_cast<unsigned char>(buffer[i]);
            length += (b & 0x7F) * factor;
            factor <<= 7;
            ++i;
            if (!(b & 0x80)) {
                complete = true;
                break;
            }
        }
        if (!complete || buffer.size() < i + length) {
            return buffer;
        }
        const std::string body = buffer.substr(i, length);
        buffer.erase(0, i + length);
        if (type == kPublish && body.size() >= 2) {
            const std::size_t topicLength = (std::size_t(static_cast<unsigned char>(body[0])) << 8) |
                                            static_cast<unsigned char>(body[1]);
            into[body.substr(2, topicLength)] = body.substr(2 + topicLength);
        }
    }
    return buffer;
}

} // namespace

std::optional<std::string> PlutoStatus::get(const std::string& path) const {
    const auto found = values.find(path);
    return found == values.end() ? std::nullopt : std::optional<std::string>(found->second);
}

bool PlutoStatus::passthrough() const {
    return get("tx/stream/mode") == std::optional<std::string>("pass") &&
           get("rx/stream/mode") == std::optional<std::string>("pass");
}

std::optional<std::string> PlutoStatus::rootMismatch(const std::string& callsign) const {
    const std::string expected = normaliseCallsign(callsign);
    if (expected.empty() || values.empty() || root == expected) {
        return std::nullopt;
    }
    return "die Firmware antwortet unter " + pyRepr(root) + ", erwartet war " + pyRepr(expected) +
           " - Befehle an den erwarteten Baum kämen nicht an";
}

std::vector<std::string> PlutoStatus::problems() const {
    if (values.empty()) {
        return {"kein Status empfangen - läuft die PlutoDVB2-Firmware?"};
    }
    std::vector<std::string> out;
    if (!passthrough()) {
        out.push_back("nicht im Durchreichemodus (tx=" + get("tx/stream/mode").value_or("None") + ", rx=" +
                      get("rx/stream/mode").value_or("None") + ") - als gewöhnliches SDR nur mit 'pass' brauchbar");
    }
    if (!callsignSet()) {
        out.emplace_back("kein Rufzeichen gesetzt: der Befehlsbaum heisst 'nocall'. Für den regulären Betrieb "
                         "einmalig cmd/pluto/call senden und neu starten");
    }
    return out;
}

std::string PlutoStatus::text() const {
    auto v = [this](const char* path) { return get(path).value_or("None"); };
    std::string out = "  Firmware   : " + get("system/version").value_or("unbekannt") + "\n";
    out += "  Gerät      : " + get("system/device").value_or("unbekannt") + "\n";
    out += "  Baumwurzel : " + root + (callsignSet() ? "" : "  (kein Rufzeichen)") + "\n";
    out += "  Durchreiche: tx=" + v("tx/stream/mode") + ", rx=" + v("rx/stream/mode") + "\n";
    out += "  TX         : gain=" + v("tx/gain") + " dB, mute=" + v("tx/mute") + ", f=" + v("tx/frequency") + " Hz\n";
    out += "  RX         : gain=" + v("rx/gain") + " dB, mode=" + v("rx/modegain") + ", f=" + v("rx/frequency") +
           " Hz, rssi=" + v("rx/rssi");
    for (const std::string& problem : problems()) {
        out += "\n  ! " + problem;
    }
    return out;
}

Session::Session(const std::string& host, int port, double timeoutS, const std::string& clientId, bool allowCommands)
    : socket_(std::make_unique<QTcpSocket>()), allowCommands_(allowCommands) {
    const int timeoutMs = static_cast<int>(timeoutS * 1000.0);
    socket_->connectToHost(QString::fromStdString(host), static_cast<quint16>(port));
    if (!socket_->waitForConnected(timeoutMs)) {
        throw MqttError("MQTT-Broker auf Port " + std::to_string(port) +
                        " nicht erreichbar: " + socket_->errorString().toStdString());
    }
    std::string body = str16("MQTT") + std::string("\x04\x02", 2) + std::string("\x00\x1e", 2) + str16(clientId);
    const std::string packet = std::string(1, static_cast<char>(kConnect << 4)) + varint(body.size()) + body;
    socket_->write(packet.data(), static_cast<qint64>(packet.size()));
    socket_->waitForBytesWritten(timeoutMs);
    QByteArray answer;
    QElapsedTimer clock;
    clock.start();
    while (answer.size() < 4 && clock.elapsed() < timeoutMs) {
        if (socket_->bytesAvailable() > 0 || socket_->waitForReadyRead(timeoutMs - static_cast<int>(clock.elapsed()))) {
            answer += socket_->read(4 - answer.size());
        }
    }
    if (answer.size() < 4 || (static_cast<unsigned char>(answer[0]) >> 4) != kConnack) {
        close();
        throw MqttError("keine CONNACK");
    }
    if (answer[3] != 0) {
        close();
        throw MqttError("Broker lehnt die Verbindung ab (Code " + std::to_string(int(answer[3])) + ")");
    }
}

Session::~Session() {
    close();
}

void Session::subscribe(const std::string& topicFilter) {
    ++packetId_;
    std::string body;
    body += static_cast<char>((packetId_ >> 8) & 0xFF);
    body += static_cast<char>(packetId_ & 0xFF);
    body += str16(topicFilter) + std::string(1, '\0');
    const std::string packet = std::string(1, static_cast<char>((kSubscribe << 4) | 0x02)) + varint(body.size()) + body;
    socket_->write(packet.data(), static_cast<qint64>(packet.size()));
    socket_->waitForBytesWritten(2000);
}

void Session::publish(const std::string& topic, const std::string& payload) {
    if (!allowCommands_) {
        throw MqttError("Senden nicht freigegeben (Thema " + pyRepr(topic) +
                        "). Sitzung mit allowCommands erzeugen - und vorher wissen, was es auslöst.");
    }
    const std::string body = str16(topic) + payload;
    const std::string packet = std::string(1, static_cast<char>(kPublish << 4)) + varint(body.size()) + body;
    socket_->write(packet.data(), static_cast<qint64>(packet.size()));
    socket_->waitForBytesWritten(2000);
    log::info(log::kRig, "MQTT -> " + topic + " = " + payload);
}

std::map<std::string, std::string> Session::poll(double seconds) {
    std::map<std::string, std::string> fresh;
    QElapsedTimer clock;
    clock.start();
    const qint64 limit = static_cast<qint64>(seconds * 1000.0);
    while (clock.elapsed() < limit) {
        if (socket_->bytesAvailable() > 0 || socket_->waitForReadyRead(static_cast<int>(limit - clock.elapsed()))) {
            buffer_ = consume(buffer_ + socket_->readAll().toStdString(), fresh);
        }
        if (socket_->state() != QAbstractSocket::ConnectedState) {
            break;
        }
    }
    return fresh;
}

void Session::close() {
    if (socket_ && socket_->state() == QAbstractSocket::ConnectedState) {
        const char bye[2] = {static_cast<char>(kDisconnect << 4), 0};
        socket_->write(bye, 2);
        socket_->waitForBytesWritten(500);
        socket_->disconnectFromHost();
    }
}

PlutoStatus summarise(const std::map<std::string, std::string>& raw) {
    PlutoStatus status;
    std::map<std::string, int> roots;
    for (const auto& [topic, value] : raw) {
        const QStringList parts = QString::fromStdString(topic).split('/');
        if (parts.size() >= 3 && parts[0] == QLatin1String("dt") && parts[1] == QLatin1String("pluto")) {
            ++roots[parts[2].toStdString()];
        }
    }
    if (!roots.empty()) {
        status.root = std::max_element(roots.begin(), roots.end(), [](const auto& a, const auto& b) {
                          return a.second < b.second;
                      })->first;
        if (roots.size() > 1) {
            std::string names;
            for (const auto& [name, count] : roots) {
                names += (names.empty() ? "" : ", ") + name;
            }
            log::warning(log::kRig, "mehrere MQTT-Wurzeln gesehen: " + names);
        }
    }
    const std::string prefix = "dt/pluto/" + status.root + "/";
    for (const auto& [topic, value] : raw) {
        if (topic.rfind(prefix, 0) == 0) {
            status.values[topic.substr(prefix.size())] = value;
        }
    }
    log::info(log::kRig, "MQTT: " + std::to_string(status.values.size()) + " Statuswerte unter " + status.root);
    return status;
}

std::vector<std::string> sendCallsign(const std::string& host, const std::string& callsign, int port) {
    const std::vector<std::string> problems = checkCallsign(callsign);
    if (!problems.empty()) {
        std::string text;
        for (const std::string& problem : problems) {
            text += (text.empty() ? "" : "; ") + problem;
        }
        throw MqttError(text);
    }
    const std::string call = normaliseCallsign(callsign);
    std::vector<std::string> sent;
    Session session(host, port, 5.0, "plutotrx-ruf", true);
    for (const char* topic : kCallTopics) {
        session.publish(topic, call);
        sent.emplace_back(topic);
    }
    return sent;
}

std::string sendReboot(const std::string& host, const std::string& root, int port) {
    const std::string topic = "cmd/pluto/" + root + "/system/reboot";
    Session session(host, port, 5.0, "plutotrx-neustart", true);
    session.publish(topic, "1");
    return topic;
}

PlutoStatus readStatus(const std::string& host, int port, double seconds) {
    std::map<std::string, std::string> raw;
    Session session(host, port, 5.0, "plutotrx-lesen", false);
    session.subscribe("dt/#");
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < static_cast<qint64>(seconds * 1000.0)) {
        for (auto& [topic, value] : session.poll(0.5)) {
            raw[topic] = value;
        }
    }
    return summarise(raw);
}

} // namespace styxmtr::device::mqtt
