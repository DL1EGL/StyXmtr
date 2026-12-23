// PTT via MIO (SSH) and MQTT status - without a Pluto: tests/fake_mio_remote.py plays
// the remote side for MIO, a QTcpServer in the test plays the MQTT broker.
// Callsign, script and SSH call against the reference values from plutotrx (the Python
// predecessor in the AdalmPluto project).
#include <QFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>
#include <QDir>

#include <functional>
#include <future>
#include <thread>
#include <utility>

#include "core/config.h"
#include "device/backend.h"
#include "device/cwkeyer.h"
#include "device/foot_switch.h"
#include "device/mio.h"
#include "device/mqtt.h"
#include "device/serial_lines.h"
#include "device/hid_relay.h"
#include "device/usb_relay.h"
#include "wire/json.h"

using namespace styxmtr;
using wire::Value;

namespace {

const Value& vectors() {
    static const Value data = [] {
        QFile file(QStringLiteral(STYXMTR_TEST_DATA_DIR "/core_vectors.json"));
        if (!file.open(QIODevice::ReadOnly)) {
            qFatal("core_vectors.json fehlt");
        }
        return wire::parseJson(file.readAll().toStdString());
    }();
    return data;
}

// Python for the remote side: STYXMTR_TEST_PYTHON, otherwise py/python in PATH.
QStringList pythonCommand() {
    const QByteArray env = qgetenv("STYXMTR_TEST_PYTHON");
    if (!env.isEmpty()) {
        return {QString::fromLocal8Bit(env)};
    }
    for (const char* name : {"python3", "python"}) {
        const QString found = QStandardPaths::findExecutable(QString::fromLatin1(name));
        if (!found.isEmpty() && !found.contains(QLatin1String("WindowsApps"))) {
            return {found};
        }
    }
    const QString py = QStandardPaths::findExecutable(QStringLiteral("py"));
    if (!py.isEmpty()) {
        return {py, QStringLiteral("-3")};
    }
    return {};
}

device::MioOptions fakeRemote(const char* mode, bool activeHigh = true) {
    device::MioOptions options;
    options.pin = 7;
    options.activeHigh = activeHigh;
    options.heartbeatS = 0.2;
    for (const QString& part : pythonCommand()) {
        options.command.push_back(part.toStdString());
    }
    options.command.push_back(STYXMTR_TEST_DIR "/fake_mio_remote.py");
    options.command.emplace_back(mode);
    return options;
}

std::string packet(int type, const std::string& body, int flags = 0) {
    std::string out(1, static_cast<char>((type << 4) | flags));
    std::size_t n = body.size();
    do {
        unsigned char b = n & 0x7F;
        n >>= 7;
        out += static_cast<char>(n ? (b | 0x80) : b);
    } while (n);
    return out + body;
}

std::string publishPacket(const std::string& topic, const std::string& payload) {
    std::string body;
    body += static_cast<char>((topic.size() >> 8) & 0xFF);
    body += static_cast<char>(topic.size() & 0xFF);
    return packet(3, body + topic + payload);
}

// An MQTT broker for exactly one connection, entirely in its own thread.
class Broker {
public:
    explicit Broker(std::function<void(QTcpSocket*)> body) {
        std::promise<quint16> ready;
        auto port = ready.get_future();
        thread_ = std::thread([body = std::move(body), &ready] {
            QTcpServer server;
            server.listen(QHostAddress::LocalHost, 0);
            ready.set_value(server.serverPort());
            if (server.waitForNewConnection(5000)) {
                QTcpSocket* client = server.nextPendingConnection();
                body(client);
                delete client;
            }
        });
        port_ = port.get();
    }
    quint16 port() const { return port_; }
    void join() {
        if (thread_.joinable()) {
            thread_.join();
        }
    }
    ~Broker() { join(); }

private:
    std::thread thread_;
    quint16 port_ = 0;
};

} // namespace

namespace {

// A rig that records: what was keyed, and whether it is currently transmitting.
struct FootRig {
    std::vector<bool> calls;
    bool tx = false;
    bool refuse = false;
    device::FootSwitchLogic logic{[this](bool on) {
                                      calls.push_back(on);
                                      if (refuse && on) {
                                          return false;
                                      }
                                      tx = on;
                                      return true;
                                  },
                                  [this] { return tx; }};
    device::FootSwitchLogic::Clock::time_point t{};
    // Report the line for `ms` milliseconds in 10 ms steps.
    void hold(std::optional<bool> line, int ms) {
        for (int i = 0; i < ms / 10; ++i) {
            t += std::chrono::milliseconds(10);
            logic.update(line, t);
        }
    }
};

// A simulated board: answers the commands with its state, as usbrelay reads it.
struct FakeHidBoard {
    std::vector<std::vector<std::uint8_t>> sent;
    std::uint8_t relays = 0;
    bool stuck = false;        // the relay does not follow
    bool withReportId = false; // report ID in front of the data (some systems)
    std::vector<std::uint8_t> report() const {
        std::vector<std::uint8_t> out{'A', 'B', 'C', '1', '2', 0, 0, relays, 0};
        if (withReportId) {
            out.insert(out.begin(), 0x00);
            out.pop_back();
        }
        return out;
    }
    void apply(const std::vector<std::uint8_t>& command) {
        sent.push_back(command);
        if (stuck) {
            return;
        }
        const auto bit = std::uint8_t(1u << (command[2] - 1));
        relays = command[1] == 0xFF ? std::uint8_t(relays | bit) : std::uint8_t(relays & ~bit);
    }
};

} // namespace

class TestPtt : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { Q_INIT_RESOURCE(core_resources); }

    void rufzeichen_wie_in_python() {
        const auto& list = vectors().get("callsigns").items();
        QCOMPARE(list.size(), std::size_t(9));
        for (const Value& entry : list) {
            const std::string text = entry.get("text").asString();
            QCOMPARE(device::mqtt::normaliseCallsign(text), entry.get("normalised").asString());
            std::vector<std::string> expected;
            for (const Value& p : entry.get("problems").items()) {
                expected.push_back(p.asString());
            }
            QCOMPARE(device::mqtt::checkCallsign(text), expected);
        }
    }

    void skript_auf_dem_pluto_wie_in_python() {
        QCOMPARE(device::mioRemoteScript(7, 1, 2), vectors().get("remote_script").asString());
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::mioRemoteScript(54, 0));
    }

    void ssh_aufruf_wie_in_python() {
        const auto& expected = vectors().get("ssh_args").items();
        const auto mine = device::mioSshArguments("192.168.2.1", "root", "~/.ssh/pluto_ecdsa", "/tmp/kh", "SKRIPT");
        QCOMPARE(mine.size(), expected.size());
        for (std::size_t i = 0; i < mine.size(); ++i) {
            const std::string& want = expected[i].asString();
            if (want.size() > 11 && want.compare(want.size() - 11, 11, "pluto_ecdsa") == 0) {
                // Python resolved "~" on the computer that wrote the reference
                // values - all that counts here: inside the own home directory.
                const std::string home = QDir::toNativeSeparators(QDir::homePath()).toStdString();
                const std::string tail = QDir::toNativeSeparators(QStringLiteral("/.ssh/pluto_ecdsa")).toStdString();
                QCOMPARE(mine[i], home + tail);
                continue;
            }
            const std::string knownHosts = "UserKnownHostsFile=";
            if (want.rfind(knownHosts, 0) == 0) {
                // Python also wrote this path in the form of its own system.
                QCOMPARE(mine[i], knownHosts + QDir::toNativeSeparators(QStringLiteral("/tmp/kh")).toStdString());
                continue;
            }
            QCOMPARE(mine[i], want);
        }
    }

    void mio_tastet_und_loest_mit_ruecklesung() {
        if (pythonCommand().isEmpty()) {
            QSKIP("kein Python fuer die Gegenstelle");
        }
        device::MioPtt ptt(fakeRemote("ok"));
        QVERIFY(!ptt.keyedAtDevice().has_value()); // not connected yet
        ptt.set(true);
        QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(true));
        // The heartbeat keeps the connection alive beyond the timeout (2 s).
        std::this_thread::sleep_for(std::chrono::milliseconds(2600));
        QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(true));
        ptt.set(false);
        QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(false));
        ptt.close();
        QVERIFY(!ptt.keyedAtDevice().has_value());
    }

    void mio_tief_aktiv_dreht_den_pegel() {
        if (pythonCommand().isEmpty()) {
            QSKIP("kein Python fuer die Gegenstelle");
        }
        device::MioPtt ptt(fakeRemote("ok", false));
        ptt.set(true);
        QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(true));
        ptt.close();
    }

    void gescheiterte_anmeldung_wird_gemeldet() {
        if (pythonCommand().isEmpty()) {
            QSKIP("kein Python fuer die Gegenstelle");
        }
        device::MioPtt ptt(fakeRemote("refuse"));
        try {
            ptt.set(true);
            QFAIL("set haette werfen muessen");
        } catch (const device::DeviceError& error) {
            QVERIFY2(std::string(error.what()).find("Anmeldung am Pluto gescheitert") != std::string::npos,
                     error.what());
        }
    }

    void klemmender_pin_wird_erkannt() {
        if (pythonCommand().isEmpty()) {
            QSKIP("kein Python fuer die Gegenstelle");
        }
        device::MioPtt ptt(fakeRemote("stuck"));
        QVERIFY_THROWS_EXCEPTION(device::DeviceError, ptt.set(true));
        ptt.close();
    }

    void mqtt_status_wird_gelesen_und_gesendet_wird_nichts() {
        std::string received;
        Broker broker([&](QTcpSocket* client) {
            client->waitForReadyRead(2000);
            received += client->readAll().toStdString(); // CONNECT
            client->write(QByteArray("\x20\x02\x00\x00", 4)); // CONNACK
            client->waitForBytesWritten(1000);
            client->waitForReadyRead(2000);
            received += client->readAll().toStdString(); // SUBSCRIBE
            const std::string data = publishPacket("dt/pluto/DL1EGL/system/version", "2.2.1") +
                                     publishPacket("dt/pluto/DL1EGL/tx/stream/mode", "pass") +
                                     publishPacket("dt/pluto/DL1EGL/rx/stream/mode", "pass") +
                                     publishPacket("dt/pluto/DL1EGL/tx/gain", "-40.00");
            // In two pieces: the reader must assemble packets across boundaries.
            client->write(data.substr(0, 17).data(), 17);
            client->waitForBytesWritten(1000);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            client->write(data.substr(17).data(), static_cast<qint64>(data.size() - 17));
            client->waitForBytesWritten(1000);
            while (client->waitForReadyRead(1500)) {
                received += client->readAll().toStdString();
            }
        });
        const auto status = device::mqtt::readStatus("127.0.0.1", broker.port(), 1.0);
        broker.join();
        QCOMPARE(status.root, std::string("DL1EGL"));
        QCOMPARE(status.values.size(), std::size_t(4));
        QVERIFY(status.passthrough());
        QVERIFY(status.problems().empty());
        QCOMPARE(status.rootMismatch("dl1egl"), std::optional<std::string>());
        QVERIFY(status.rootMismatch("DA0XX").has_value());
        QVERIFY(received.find(std::string("\x82", 1)) != std::string::npos); // SUBSCRIBE arrived
        QVERIFY(received.find("cmd/") == std::string::npos);                // no command
    }

    void ohne_freigabe_kein_befehl() {
        Broker broker([](QTcpSocket* client) {
            client->waitForReadyRead(2000);
            client->readAll();
            client->write(QByteArray("\x20\x02\x00\x00", 4));
            client->waitForBytesWritten(1000);
            client->waitForReadyRead(1000);
        });
        {
            device::mqtt::Session session("127.0.0.1", broker.port(), 2.0, "test", false);
            QVERIFY_THROWS_EXCEPTION(device::mqtt::MqttError, session.publish("cmd/pluto/x/tx/mute", "1"));
        }
        broker.join();
    }

    void kein_broker_ist_ein_klarer_fehler() {
        QTcpServer probe;
        QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
        const quint16 port = probe.serverPort();
        probe.close();
        QVERIFY_THROWS_EXCEPTION(device::mqtt::MqttError, device::mqtt::readStatus("127.0.0.1", port, 0.5));
    }

    // -- ESP32 CW keyer -------------------------------------------------------

    // The frames match those of the Python side in LogRunner byte for byte
    // (protocol.py): the same protocol, built twice.
    void cwKeyerRahmenWieInLogRunner() {
        namespace ck = device::cwkeyer;
        const auto hex = [](const ck::Bytes& b) {
            std::string out;
            for (const auto v : b) {
                static const char* digits = "0123456789abcdef";
                out += digits[v >> 4];
                out += digits[v & 15];
            }
            return out;
        };
        QCOMPARE(hex(ck::encodeFrame(0x82)), std::string("a582009c"));
        ck::KeyerConfig c;
        c.mode = 1;
        c.wpm = 28;
        c.weight = 55;
        c.reverse = true;
        c.sidetone = false;
        c.toneHz = 700;
        c.volume = 40;
        QCOMPARE(hex(c.toBytes()), std::string("011c3701bc022800"));
        QCOMPARE(hex(ck::encodeFrame(0x81, c.toBytes())), std::string("a58108011c3701bc022800c2"));
        QVERIFY(ck::KeyerConfig::fromBytes(c.toBytes()) == c);
        ck::KeyerConfig wild;
        wild.mode = 9;
        wild.wpm = 99;
        wild.weight = 10;
        wild.toneHz = 100;
        wild.volume = 200;
        const ck::KeyerConfig tame = wild.clamped();
        QCOMPARE(tame.mode, 2);
        QCOMPARE(tame.wpm, 60);
        QCOMPARE(tame.weight, 25);
        QCOMPARE(tame.toneHz, 300);
        QCOMPARE(tame.volume, 100);
        QCOMPARE(ck::modeName(3), std::string("bug"));
        QCOMPARE(ck::modeFromName("iambic_a").value_or(-1), 1);

        // Cut into pieces, with garbage in front and a corrupted frame in between.
        const ck::Bytes key = {0xa5, 0x02, 0x07, 0x34, 0x12, 0x01, 0xef, 0xbe, 0xad, 0xde, 0xb7};
        ck::Bytes stream = {0x00, 0xa5, 0x02};
        ck::Bytes broken = key;
        broken[5] ^= 1;
        stream.insert(stream.end(), broken.begin(), broken.end());
        stream.insert(stream.end(), key.begin(), key.end());
        ck::FrameDecoder decoder;
        std::vector<std::pair<std::uint8_t, ck::Bytes>> frames;
        for (std::size_t i = 0; i < stream.size(); i += 4) {
            const std::size_t n = std::min<std::size_t>(4, stream.size() - i);
            for (auto& f : decoder.feed(stream.data() + i, n)) {
                frames.push_back(f);
            }
        }
        QCOMPARE(frames.size(), std::size_t(1));
        QCOMPARE(int(frames[0].first), 0x02);
        QCOMPARE(frames[0].second, ck::Bytes(key.begin() + 3, key.end() - 1));
        QVERIFY(decoder.dropped() >= 1);
    }

    // The keyer's clock: the smallest gap between arrival and timestamp counts,
    // the 32-bit overflow after 71 minutes does no harm.
    void cwKeyerUhr() {
        namespace ck = device::cwkeyer;
        using namespace std::chrono;
        ck::KeyerClock clock;
        const ck::Clock::time_point base{seconds(1000)};
        // Timestamp 0xFFFF0000 arrives 2 ms later, the next one on time after 1 ms transit.
        clock.observe(0xFFFF0000u, base + milliseconds(2));
        clock.observe(0xFFFF0000u + 100'000u, base + microseconds(100'000 + 1'000));
        // After the overflow: 0x00000100 lies 0x10100 us after 0xFFFF0000.
        const auto host = clock.toHost(0x00000100u);
        QCOMPARE(duration_cast<microseconds>(host - base).count(), std::int64_t(0x10100 + 1'000));
    }

    // Edges come out in this computer's time; lost ones are counted,
    // the heartbeat makes up for a lost one, and without a heartbeat for
    // 0.5 s a key that is held down is released.
    void cwKeyerFlankenUndLebenszeichen() {
        namespace ck = device::cwkeyer;
        using namespace std::chrono;
        std::vector<std::pair<bool, ck::Clock::time_point>> edges;
        ck::KeyerLink link([&](bool down, ck::Clock::time_point t) { edges.emplace_back(down, t); });
        const ck::Clock::time_point base{seconds(500)};
        const auto payload = [](std::uint16_t seq, bool down, std::uint32_t t) {
            return ck::Bytes{std::uint8_t(seq & 0xFF), std::uint8_t(seq >> 8),        std::uint8_t(down ? 1 : 0),
                             std::uint8_t(t & 0xFF),   std::uint8_t((t >> 8) & 0xFF), std::uint8_t((t >> 16) & 0xFF),
                             std::uint8_t(t >> 24)};
        };
        link.handle(0x01, {1, 0, 3}, base);
        QCOMPARE(link.hello()->firmware, std::string("0.3"));
        link.handle(0x03, payload(0, false, 1'000'000), base + microseconds(1'500)); // transit 1.5 ms
        link.handle(0x03, payload(0, false, 1'100'000), base + microseconds(100'000 + 800)); // 0.8 ms
        // Edge at 1 150 000 us of the keyer: here 150 ms + 0.8 ms after base.
        link.handle(0x02, payload(7, true, 1'150'000), base + milliseconds(153));
        QCOMPARE(edges.size(), std::size_t(1));
        QVERIFY(edges[0].first);
        QCOMPARE(duration_cast<microseconds>(edges[0].second - base).count(), std::int64_t(150'800));
        // Sequence number 8 is missing (the release), 9 is a press again.
        link.handle(0x02, payload(9, true, 1'400'000), base + milliseconds(402));
        QCOMPARE(link.lostEdges(), std::int64_t(1));
        // Heartbeat says "up": made up for.
        link.handle(0x03, payload(9, false, 1'500'000), base + milliseconds(501));
        QVERIFY(!edges.back().first);
        QVERIFY(!link.down());
        // Key down, then silence: released after 0.5 s.
        link.handle(0x02, payload(10, true, 1'600'000), base + milliseconds(601));
        link.tick(base + milliseconds(1'000));
        QVERIFY(link.down());
        link.tick(base + milliseconds(1'200));
        QVERIFY(!link.down());
        QVERIFY(!edges.back().first);
        QCOMPARE(link.silentReleases(), std::int64_t(1));
        QVERIFY(!link.alive(base + milliseconds(1'200)));
        // Reconnected: everything forgotten.
        link.reset(base + seconds(2));
        QVERIFY(!link.hello());
    }

    // -- USB relay with CH340 -------------------------------------------------

    void relais_rahmen_wie_im_datenblatt() {
        QCOMPARE(device::relayFrame(1, true), (std::vector<std::uint8_t>{0xA0, 0x01, 0x01, 0xA2}));
        QCOMPARE(device::relayFrame(1, false), (std::vector<std::uint8_t>{0xA0, 0x01, 0x00, 0xA1}));
        QCOMPARE(device::relayFrame(2, true), (std::vector<std::uint8_t>{0xA0, 0x02, 0x01, 0xA3}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::relayFrame(0, true));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::relayFrame(9, true));
    }

    void relais_ruht_beim_start_tastet_und_loest_beim_schliessen() {
        std::vector<std::vector<std::uint8_t>> sent;
        device::UsbRelayOptions options;
        options.settleS = 0.0;
        options.sink = [&](const std::vector<std::uint8_t>& bytes) { sent.push_back(bytes); };
        {
            device::UsbRelayPtt ptt(options);
            QCOMPARE(sent.size(), std::size_t(1));
            QCOMPARE(sent.back(), device::relayFrame(1, false)); // at rest first
            ptt.set(true);
            QCOMPARE(sent.back(), device::relayFrame(1, true));
            QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>()); // the module does not answer
            ptt.set(false);
            ptt.set(true);
            ptt.close();
            QCOMPARE(sent.back(), device::relayFrame(1, false)); // released on close
            QVERIFY_THROWS_EXCEPTION(device::DeviceError, ptt.set(true));
        }
        QCOMPARE(sent.size(), std::size_t(5)); // the destructor sends nothing twice
    }

    void relais_schalten_alle_gemeinsam() {
        // Modules with 2, 4 and 8 relays (23 Dec 2026): every one gets its command.
        using Frames = std::vector<std::vector<std::uint8_t>>;
        const auto all = [](int count, bool on) {
            Frames out;
            for (int channel = 1; channel <= count; ++channel) {
                out.push_back(device::relayFrame(channel, on));
            }
            return out;
        };
        for (const int count : {2, 4, 8}) {
            Frames sent;
            device::UsbRelayOptions options;
            options.count = count;
            options.settleS = 0.0;
            options.gapS = 0.0;
            options.sink = [&](const std::vector<std::uint8_t>& bytes) { sent.push_back(bytes); };
            const auto taken = [&] { return std::exchange(sent, {}); };
            device::UsbRelayPtt ptt(options);
            QCOMPARE(taken(), all(count, false)); // at rest first
            ptt.set(true);
            QCOMPARE(taken(), all(count, true));
            ptt.set(false);
            QCOMPARE(taken(), all(count, false));
            ptt.set(true);
            taken();
            ptt.close();
            QCOMPARE(taken(), all(count, false));
        }
        // The third of four fails: keying fails and none stays pulled in.
        Frames sent;
        bool broken = false;
        device::UsbRelayOptions options;
        options.count = 4;
        options.settleS = 0.0;
        options.gapS = 0.0;
        options.sink = [&](const std::vector<std::uint8_t>& bytes) {
            if (broken && bytes == device::relayFrame(3, true)) {
                throw device::DeviceError("Test");
            }
            sent.push_back(bytes);
        };
        device::UsbRelayPtt ptt(options);
        broken = true;
        sent.clear();
        QVERIFY_THROWS_EXCEPTION(device::DeviceError, ptt.set(true));
        Frames expected = all(2, true);
        for (const auto& frame : all(4, false)) {
            expected.push_back(frame);
        }
        QCOMPARE(sent, expected);
        options.count = 9;
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::UsbRelayPtt{options});
    }

    void relais_wartet_nach_dem_tasten() {
        device::UsbRelayOptions options;
        options.settleS = 0.03;
        options.sink = [](const std::vector<std::uint8_t>&) {};
        device::UsbRelayPtt ptt(options);
        QElapsedTimer timer;
        timer.start();
        ptt.set(true);
        QVERIFY(timer.elapsed() >= 25); // power only once the contact is closed
        timer.restart();
        ptt.set(false);
        QVERIFY(timer.elapsed() < 25);
    }

    // -- USB relay with an ATtiny45 (HID, 21 Dec 2026) --------------------------

    void tiny_befehle_wie_usbrelay() {
        QCOMPARE(device::hidRelayCommand(1, true),
                 (std::vector<std::uint8_t>{0x00, 0xFF, 0x01, 0, 0, 0, 0, 0, 0}));
        QCOMPARE(device::hidRelayCommand(2, false),
                 (std::vector<std::uint8_t>{0x00, 0xFD, 0x02, 0, 0, 0, 0, 0, 0}));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::hidRelayCommand(0, true));
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, device::hidRelayCommand(9, true));
    }

    void tiny_zustand_lesen() {
        // Data from byte 0 (as usbrelay reads them) or behind the report ID.
        const std::vector<std::uint8_t> plain{'H', 'W', '3', '4', 'X', 0, 0, 0x02, 0};
        auto state = device::parseHidRelayReport(plain);
        QVERIFY(state);
        QCOMPARE(state->serial, std::string("HW34X"));
        QCOMPARE(int(state->relays), 2);
        const std::vector<std::uint8_t> withId{0x00, 'H', 'W', '3', '4', 'X', 0, 0, 0x05};
        state = device::parseHidRelayReport(withId);
        QVERIFY(state);
        QCOMPARE(state->serial, std::string("HW34X"));
        QCOMPARE(int(state->relays), 5);
        // Nothing sensible: no state, rather than a wrong one.
        QVERIFY(!device::parseHidRelayReport({}));
        QVERIFY(!device::parseHidRelayReport({0, 0, 0, 0, 0, 0, 0, 0xFF, 0}));
    }

    void tiny_ruht_tastet_liest_zurueck_und_loest() {
        for (const bool withId : {false, true}) {
            FakeHidBoard board;
            board.withReportId = withId;
            device::HidRelayOptions options;
            options.channel = 2;
            options.settleS = 0.0;
            options.send = [&](const std::vector<std::uint8_t>& c) { board.apply(c); };
            options.state = [&] { return board.report(); };
            {
                device::HidRelayPtt ptt(options);
                QCOMPARE(board.sent.size(), std::size_t(1));
                QCOMPARE(board.sent.back(), device::hidRelayCommand(2, false)); // at rest first
                ptt.set(true);
                QCOMPARE(board.sent.back(), device::hidRelayCommand(2, true));
                QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(true)); // the board answers
                ptt.set(false);
                QCOMPARE(ptt.keyedAtDevice(), std::optional<bool>(false));
                ptt.set(true);
                ptt.close();
                QCOMPARE(board.sent.back(), device::hidRelayCommand(2, false)); // released on close
                QCOMPARE(int(board.relays), 0);
                QVERIFY_THROWS_EXCEPTION(device::DeviceError, ptt.set(true));
            }
            QCOMPARE(board.sent.size(), std::size_t(5)); // the destructor sends nothing twice
        }
    }

    void tiny_zieht_nicht_an_dann_kein_senden() {
        FakeHidBoard board;
        board.stuck = true;
        device::HidRelayOptions options;
        options.settleS = 0.0;
        options.send = [&](const std::vector<std::uint8_t>& c) { board.apply(c); };
        options.state = [&] { return board.report(); };
        device::HidRelayPtt ptt(options);
        QVERIFY_THROWS_EXCEPTION(device::DeviceError, ptt.set(true));
        // Unreadable: no check, as with the CH340.
        options.state = [] { return std::vector<std::uint8_t>{}; };
        device::HidRelayPtt blind(options);
        blind.set(true);
        QCOMPARE(blind.keyedAtDevice(), std::optional<bool>());
    }

    void tiny_wartet_nach_dem_tasten() {
        FakeHidBoard board;
        device::HidRelayOptions options;
        options.settleS = 0.03;
        options.send = [&](const std::vector<std::uint8_t>& c) { board.apply(c); };
        options.state = [&] { return board.report(); };
        device::HidRelayPtt ptt(options);
        QElapsedTimer timer;
        timer.start();
        ptt.set(true);
        QVERIFY(timer.elapsed() >= 25); // power only once the contact is closed
        timer.restart();
        ptt.set(false);
        QVERIFY(timer.elapsed() < 25);
    }

    void tiny_konfiguration() {
        const core::Config defaults;
        QCOMPARE(defaults.text("ptt_hidrelay_board"), std::string("auto"));
        QCOMPARE(defaults.integer("ptt_hidrelay_channel"), std::int64_t(1));
        Value data = Value::map();
        data.set("ptt_output", Value::string("hidrelay"));
        QVERIFY(core::Config::fromDict(data).problemsPttOutput().empty());
        data.set("ptt_hidrelay_channel", Value::integer(9));
        const auto problems = core::Config::fromDict(data).problemsPttOutput();
        QCOMPARE(problems.size(), std::size_t(1));
        QCOMPARE(problems.front(), std::string("ptt_hidrelay_channel 9 gibt es nicht, nur 1 bis 8"));
    }

    // -- Foot switch on CTS/DSR/DCD -------------------------------------------

    void fuss_halten_tastet_und_loest() {
        FootRig rig;
        rig.hold(false, 50); // released first: armed
        QVERIFY(rig.logic.present());
        QVERIFY(!rig.logic.waitingForRelease());
        rig.hold(true, 50);
        QVERIFY(rig.logic.pressed());
        QCOMPARE(rig.calls, (std::vector<bool>{true}));
        QVERIFY(rig.logic.keyed());
        rig.hold(false, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false}));
        QVERIFY(!rig.logic.keyed());
        QVERIFY(!rig.tx);
    }

    void fuss_entprellt() {
        FootRig rig;
        rig.hold(false, 50);
        // Bounce: 10 ms on, 10 ms off, several times - nothing.
        for (int i = 0; i < 5; ++i) {
            rig.hold(true, 10);
            rig.hold(false, 10);
        }
        QVERIFY(rig.calls.empty());
        // If it stays pressed, it keys after 20 ms (plus the step that notices it).
        rig.hold(true, 30);
        QCOMPARE(rig.calls, (std::vector<bool>{true}));
    }

    void fuss_schon_gedrueckt_sendet_nicht() {
        FootRig rig;
        rig.hold(true, 500); // at start/plug-in the foot is already on it
        QVERIFY(rig.calls.empty());
        QVERIFY(rig.logic.pressed());
        QVERIFY(rig.logic.waitingForRelease());
        rig.hold(false, 50);
        QVERIFY(rig.calls.empty());
        rig.hold(true, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true}));
    }

    void fuss_umgekehrt_fuer_oeffner() {
        FootRig rig;
        rig.logic.setInverted(true);
        rig.hold(true, 50); // normally-closed contact closed = at rest
        QVERIFY(!rig.logic.pressed());
        rig.hold(false, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true}));
        // Switching while transmitting: back, and only again after release.
        rig.logic.setInverted(false);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false}));
        rig.hold(false, 50); // without inversion false now means released
        QVERIFY(!rig.logic.waitingForRelease());
        QCOMPARE(rig.calls.size(), std::size_t(2));
    }

    void fuss_rastend_wechselt_je_tritt() {
        FootRig rig;
        rig.logic.setMode(device::FootSwitchLogic::Mode::Toggle);
        rig.hold(false, 50);
        rig.hold(true, 50);
        rig.hold(false, 50); // releasing changes nothing
        QCOMPARE(rig.calls, (std::vector<bool>{true}));
        QVERIFY(rig.tx);
        rig.hold(true, 50);
        rig.hold(false, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false}));
        // If the rig switched off by itself, the next press keys again.
        rig.hold(true, 50);
        rig.hold(false, 50);
        rig.tx = false;
        rig.hold(true, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false, true, true}));
    }

    void fuss_halten_hoechstens_5_min() {
        FootRig rig;
        QCOMPARE(rig.logic.maxKeyed(), std::chrono::seconds(300)); // factory value
        rig.hold(false, 50);
        rig.hold(true, 50);
        QVERIFY(rig.logic.keyed());
        rig.t += device::FootSwitchLogic::kMaxKeyedDefault;
        rig.hold(true, 10);
        QVERIFY(!rig.logic.keyed());
        QVERIFY(rig.logic.timedOut());
        QCOMPARE(rig.calls, (std::vector<bool>{true, false}));
        rig.hold(true, 1000); // still pressed: nothing
        rig.hold(false, 50);
        QCOMPARE(rig.calls.size(), std::size_t(2));
        rig.hold(true, 50); // new press
        QVERIFY(!rig.logic.timedOut());
        QCOMPARE(rig.calls, (std::vector<bool>{true, false, true}));
    }

    // The maximum transmit time from the settings: also for latching, and 0 = none
    // of its own.
    void fuss_maximale_sendezeit_einstellbar() {
        FootRig rig;
        rig.logic.setMaxKeyed(std::chrono::seconds(600));
        rig.hold(false, 50);
        rig.hold(true, 50);
        rig.t += std::chrono::seconds(599);
        rig.hold(true, 10);
        QVERIFY(rig.logic.keyed());
        rig.t += std::chrono::seconds(1);
        rig.hold(true, 10);
        QVERIFY(!rig.logic.keyed() && rig.logic.timedOut());

        FootRig latch;
        latch.logic.setMode(device::FootSwitchLogic::Mode::Toggle);
        latch.hold(false, 50);
        latch.hold(true, 50);
        latch.hold(false, 50);
        QVERIFY(latch.tx);
        latch.t += device::FootSwitchLogic::kMaxKeyedDefault;
        latch.hold(false, 10);
        QVERIFY(!latch.tx && latch.logic.timedOut());
        QCOMPARE(latch.calls, (std::vector<bool>{true, false}));
        latch.hold(true, 50); // the next press keys again
        QVERIFY(latch.tx && !latch.logic.timedOut());

        FootRig open;
        open.logic.setMaxKeyed(std::chrono::seconds(0));
        open.hold(false, 50);
        open.hold(true, 50);
        open.t += std::chrono::minutes(30);
        open.hold(true, 10);
        QVERIFY(open.logic.keyed() && !open.logic.timedOut());
    }

    void fuss_abgezogen_loest() {
        FootRig rig;
        rig.hold(false, 50);
        rig.hold(true, 50);
        QVERIFY(rig.tx);
        rig.hold(std::nullopt, 10);
        QVERIFY(!rig.tx);
        QVERIFY(!rig.logic.present());
        QVERIFY(!rig.logic.pressed());
        // Plugged in again with the foot on it: release first.
        rig.hold(true, 100);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false}));
        rig.hold(false, 50);
        rig.hold(true, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true, false, true}));
        // Switching off (release) also releases.
        rig.logic.release();
        QVERIFY(!rig.tx);
    }

    void fuss_abgelehnt_wird_nicht_geloest() {
        FootRig rig;
        rig.refuse = true; // e.g. transmitting locked
        rig.hold(false, 50);
        rig.hold(true, 50);
        QVERIFY(!rig.logic.keyed());
        rig.hold(false, 50);
        QCOMPARE(rig.calls, (std::vector<bool>{true})); // no "off" for a foreign PTT
    }

    void fuss_leitungsnamen() {
        using device::ModemLine;
        for (const ModemLine line : {ModemLine::Cts, ModemLine::Dsr, ModemLine::Dcd}) {
            QCOMPARE(device::modemLineFromName(device::modemLineName(line)), std::optional<ModemLine>(line));
        }
        QCOMPARE(device::modemLineFromName("CTS"), std::optional<ModemLine>(ModemLine::Cts));
        QVERIFY(!device::modemLineFromName("rts")); // RTS is an output
        QCOMPARE(device::resolveFootSwitchPort("COM9"), std::string("COM9"));
        QVERIFY_THROWS_EXCEPTION(device::DeviceError, device::ModemLines("COM250"));
    }

    void relais_konfiguration() {
        const core::Config defaults;
        QCOMPARE(defaults.text("ptt_relay_port"), std::string("auto"));
        QCOMPARE(defaults.integer("ptt_relay_count"), std::int64_t(1));
        Value data = Value::map();
        data.set("ptt_output", Value::string("usbrelay"));
        data.set("ptt_relay_count", Value::integer(9));
        const auto problems = core::Config::fromDict(data).problemsPttOutput();
        QCOMPARE(problems.size(), std::size_t(1));
        QCOMPARE(problems.front(), std::string("ptt_relay_count 9 gibt es nicht, nur 1 bis 8"));
        data.set("ptt_relay_count", Value::integer(1));
        QVERIFY(core::Config::fromDict(data).problemsPttOutput().empty());
    }

    void relais_fester_port_wird_nicht_gesucht() {
        QCOMPARE(device::UsbRelayPtt::resolvePort("COM7"), std::string("COM7"));
    }
};

QTEST_GUILESS_MAIN(TestPtt)
#include "tst_ptt.moc"
