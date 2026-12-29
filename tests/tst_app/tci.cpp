// The TCI server: protocol, control and audio over a real WebSocket, and above all
// that the transmitter is released on every path.
#include <QSignalSpy>
#include <QTcpServer>
#include <QWebSocket>
#include <QWebSocketHandshakeOptions>

#include <cmath>
#include <complex>
#include <cstring>
#include <mutex>

#include "app/tci_server.h"
#include "tst_app.h"

namespace tci = app::tci;

namespace {

// A rig that keys when asked and records the transmit audio.
class StreamRig : public app::RigClient {
public:
    void open() override {}
    wire::Value call(const std::string& name, std::vector<wire::Value> args) override {
        wire::Value out = wire::Value::map();
        const std::lock_guard lock(mutex);
        if (name == "set_ptt") {
            keyed = keys && args.at(0).asBool();
        } else if (name == "read_state") {
            out.set("tx", wire::Value::boolean(keyed));
        }
        return out;
    }
    wire::Value get(const std::string&) override { return {}; }
    bool has(const std::string& name) const override { return name == "set_tx"; }
    std::string readAudio(double) override { return {}; }
    void writeTx(const std::string& pcm, int rate) override {
        const std::lock_guard lock(mutex);
        sent += pcm;
        rateHz = rate;
    }
    void close() override {}
    bool isKeyed() {
        const std::lock_guard lock(mutex);
        return keyed;
    }
    int rate() {
        const std::lock_guard lock(mutex);
        return rateHz;
    }
    std::vector<std::int16_t> audio() {
        const std::lock_guard lock(mutex);
        std::vector<std::int16_t> out(sent.size() / 2);
        std::memcpy(out.data(), sent.data(), out.size() * 2);
        return out;
    }
    std::mutex mutex;
    std::string sent;
    int rateHz = 0;
    bool keys = true;
    bool keyed = false;
};

// The port as the Radio offers it: the PTT is that of Transmit.
class StreamPort : public ControlPort {
public:
    explicit StreamPort(app::Transmit& transmit) : tx_(transmit) {}
    app::rigctld::Reading reading() override {
        app::rigctld::Reading r = ControlPort::reading();
        r.tx = tx_.ptt();
        return r;
    }
    std::string setPtt(bool on) override {
        tx_.setPtt(on);
        return tx_.ptt() == on ? std::string() : tx_.note().toStdString();
    }

private:
    app::Transmit& tx_;
};

// A program on the other end. Answers requests for transmit audio if told to.
class Program {
public:
    explicit Program(int port) {
        QObject::connect(&socket, &QWebSocket::textMessageReceived, &socket, [this](const QString& text) {
            lines.append(text.split(QLatin1Char(';'), Qt::SkipEmptyParts));
        });
        QObject::connect(&socket, &QWebSocket::binaryMessageReceived, &socket, [this](const QByteArray& data) {
            const auto header = tci::unpackHeader(data.constData(), std::size_t(data.size()));
            if (!header) {
                return;
            }
            if (header->type == tci::Stream::RxAudio) {
                received.append(data);
            } else if (header->type == tci::Stream::Iq) {
                iq.append(data);
            } else if (header->type == tci::Stream::TxChrono) {
                requests.push_back(*header);
                if (answers) {
                    tci::Header reply = *header;
                    reply.type = tci::Stream::TxAudio;
                    if (!channelFields.empty()) {
                        reply.channels = channelFields[requests.size() % channelFields.size()];
                    }
                    std::string frame = tci::packHeader(reply);
                    for (std::uint32_t i = 0; i < header->length; ++i) {
                        const float value = i % 2 == 1 ? right : 0.25f;
                        frame.append(reinterpret_cast<const char*>(&value), 4);
                    }
                    // Some programs send twice the buffer; only `length` counts.
                    const float beyond = 0.9f;
                    for (std::uint32_t i = 0; i < header->length; ++i) {
                        frame.append(reinterpret_cast<const char*>(&beyond), 4);
                    }
                    socket.sendBinaryMessage(QByteArray(frame.data(), qsizetype(frame.size())));
                }
            }
        });
        socket.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(port)));
    }
    bool ready() {
        return QTest::qWaitFor([this] { return lines.contains(QStringLiteral("ready")); }, 5000);
    }
    // Sends and waits for this line.
    bool ask(const QString& command, const QString& expected, int timeoutMs = 1000) {
        lines.clear();
        socket.sendTextMessage(command);
        return QTest::qWaitFor([&] { return lines.contains(expected); }, timeoutMs);
    }
    QWebSocket socket;
    QStringList lines;
    QList<QByteArray> received;
    QList<QByteArray> iq;
    std::vector<tci::Header> requests;
    std::vector<std::uint32_t> channelFields; // written in turn instead of the right number
    float right = 0.25f;
    bool answers = false;
};

// A rig whose I/Q is a tone 5 kHz above 10489.8 MHz, whatever the centre.
class IqRig : public StreamRig {
public:
    static constexpr double kToneHz = 10'489'805'000.0;
    wire::Value call(const std::string& name, std::vector<wire::Value> args) override {
        if (name.rfind("iq_stream_", 0) != 0) {
            return StreamRig::call(name, std::move(args));
        }
        const std::lock_guard lock(mutex);
        if (name == "iq_stream_open") {
            rate = int(args.at(0).asInt());
            centre = args.at(1).asDouble();
            ++opened;
            return wire::Value::integer(opened);
        }
        if (name == "iq_stream_tune") {
            centre = args.at(1).asDouble();
        } else if (name == "iq_stream_close") {
            ++closed;
        } else {
            QThread::msleep(20);
            const double real = std::min(centre, edge);
            std::string data;
            for (int i = 0; i < rate / 50; ++i, ++n) {
                const double phase = 2.0 * 3.14159265358979 * (kToneHz - real) * double(n) / rate;
                for (const double v : {std::cos(phase), std::sin(phase)}) {
                    const auto s = std::int16_t(std::lround(v * 16'384.0));
                    data.append(reinterpret_cast<const char*>(&s), 2);
                }
            }
            wire::Value out = wire::Value::map();
            out.set("iq", wire::Value::bytes(data));
            out.set("rate_hz", wire::Value::integer(rate));
            out.set("centre_hz", wire::Value::number(real));
            out.set("state", wire::Value::string("receiving"));
            return out;
        }
        return {};
    }
    bool has(const std::string& name) const override {
        return StreamRig::has(name) || (offers && name == "iq_stream_open");
    }
    int count(int IqRig::*what) {
        const std::lock_guard lock(mutex);
        return this->*what;
    }
    bool offers = true;
    int rate = 0;
    int opened = 0;
    int closed = 0;
    std::int64_t n = 0;
    double centre = 0.0;
    double edge = 1e12; // the section cannot stand above this
};

// Frequency against the centre from the turn per sample, and the level.
std::pair<double, double> turnOf(const QByteArray& frame) {
    const auto header = tci::unpackHeader(frame.constData(), std::size_t(frame.size()));
    std::vector<std::complex<float>> z(header->length / 2);
    std::memcpy(z.data(), frame.constData() + tci::kHeaderBytes, z.size() * sizeof(z[0]));
    std::complex<double> sum;
    double power = 0.0;
    for (std::size_t i = 1; i < z.size(); ++i) {
        sum += std::complex<double>(z[i]) * std::conj(std::complex<double>(z[i - 1]));
        power += std::norm(z[i]);
    }
    return {std::arg(sum) / (2.0 * 3.14159265358979) * header->rateHz, std::sqrt(power / double(z.size() - 1))};
}

} // namespace

void TstApp::tciProtocol() {
    const auto commands = tci::parseCommands("VFO:0,0, 7100000 ;start;;modulation:0,;x:,,1");
    QCOMPARE(commands.size(), std::size_t(4));
    QCOMPARE(commands[0].name, std::string("vfo"));
    QCOMPARE(commands[0].args, (std::vector<std::string>{"0", "0", "7100000"}));
    QVERIFY(commands[1].args.empty());
    QCOMPARE(commands[2].args.size(), std::size_t(1)); // empty arguments do not count
    QCOMPARE(commands[3].args, std::vector<std::string>{"1"});
    QCOMPARE(tci::command("vfo", {"0", "1"}), std::string("vfo:0,1;"));
    QVERIFY(tci::parseBool("TRUE") && tci::parseBool("1") && !tci::parseBool("yes"));
    QCOMPARE(tci::parseInteger("-12").value(), 12 * -1);
    QCOMPARE(tci::parseInteger("7100000.0").value(), 7'100'000);
    QVERIFY(!tci::parseInteger("abc") && !tci::parseInteger(""));

    tci::Header header;
    header.rateHz = 12'000;
    header.channels = 2;
    header.count = 9;
    const std::vector<float> samples = {0.0f, 0.5f, -0.5f, -1.0f};
    for (const tci::Format format :
         {tci::Format::Int16, tci::Format::Int24, tci::Format::Int32, tci::Format::Float32}) {
        header.format = format;
        header.type = tci::Stream::TxAudio;
        const std::string frame = tci::packAudio(header, samples);
        QCOMPARE(frame.size(), 64 + 8 * tci::bytesPerSample(format));
        const auto back = tci::unpackHeader(frame.data(), frame.size());
        QVERIFY(back.has_value());
        QCOMPARE(back->length, 8u);
        QCOMPARE(back->rateHz, 12'000u);
        QCOMPARE(back->count, 9u);
        QVERIFY(back->type == tci::Stream::TxAudio && back->format == format);
        const auto pcm = tci::unpackAudio(*back, frame.data(), frame.size());
        QCOMPARE(pcm.size(), samples.size());
        for (std::size_t i = 0; i < pcm.size(); ++i) {
            QVERIFY(std::abs(double(pcm[i]) - double(samples[i]) * 32768.0) <= 1.0);
        }
        // Cut off: what is there, never beyond.
        QCOMPARE(tci::unpackAudio(*back, frame.data(), frame.size() - 1).size(), samples.size() - 1);
        QVERIFY(!tci::unpackHeader(frame.data(), 63));
    }
    QCOMPARE(tci::modeName("PKTUSB"), std::string("digu"));
    QCOMPARE(tci::modeName("CWR"), std::string("cw"));
    QCOMPARE(tci::hamlibMode("DIGL").value(), std::string("PKTLSB"));
    QVERIFY(!tci::hamlibMode("drm"));
}

void TstApp::tciControls() {
    app::Transmit tx(true, true, true);
    StreamRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx);
    port.values["vfo/split"] = false;
    port.values["tx/rf_power"] = 20;
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    QCOMPARE(server.status().value(QStringLiteral("host")).toString(), QStringLiteral("127.0.0.1"));

    Program program(server.port());
    QVERIFY(program.ready());
    QCOMPARE(program.lines.last(), QStringLiteral("ready"));
    QVERIFY(program.lines.contains(QStringLiteral("start")));
    QVERIFY(program.lines.contains(QStringLiteral("protocol:StyXmtr,2.1")));
    QVERIFY(program.lines.contains(QStringLiteral("vfo:0,0,10489800000")));
    QVERIFY(program.lines.contains(QStringLiteral("trx:0,false")));
    QTRY_COMPARE(server.clients(), 1);

    // Set, read, and an answer also when nothing changes or the rig refuses.
    QVERIFY(program.ask("VFO:0,0,10489540000;", "vfo:0,0,10489540000"));
    QCOMPARE(port.freqHz, 10'489'540'000);
    QVERIFY(program.ask("vfo:0,0,10489540000;", "vfo:0,0,10489540000"));
    QVERIFY(program.ask("vfo:0,0,1;", "vfo:0,0,10489540000"));
    QVERIFY(program.ask("vfo:0,0;", "vfo:0,0,10489540000"));
    QVERIFY(program.ask("modulation:0,DIGU;", "modulation:0,digu"));
    QCOMPARE(port.mode, std::string("PKTUSB"));
    QVERIFY(program.ask("drive:0,140;", "drive:0,100"));
    QCOMPARE(port.values["tx/rf_power"].toInt(), 100);
    // CW-R is "cw" as well and must survive.
    port.mode = "CWR";
    QTRY_VERIFY(program.lines.contains(QStringLiteral("modulation:0,cw")));
    QTest::qWait(250); // StyXmtr itself changed it: the hold time
    QVERIFY(program.ask("modulation:0,cw;", "modulation:0,cw"));
    QCOMPARE(port.mode, std::string("CWR"));
    // Split only off; a command without its value and nonsense do no harm.
    QVERIFY(program.ask("split_enable:0,true;", "split_enable:0,false"));
    QVERIFY(!port.values["vfo/split"].toBool());
    QVERIFY(program.ask("split_enable:false;vfo:7,0,5;nonsense:1;;:;start;", "start"));
    QCOMPARE(port.freqHz, 10'489'540'000);

    // The operator has priority: right after his change nobody else gets through.
    program.lines.clear();
    port.freqHz = 10'489'600'000;
    QTRY_VERIFY(program.lines.contains(QStringLiteral("vfo:0,0,10489600000")));
    QVERIFY(program.ask("vfo:0,0,10489700000;", "vfo:0,0,10489600000"));
    QCOMPARE(port.freqHz, 10'489'600'000);

    // A second program sees what the first one does.
    Program other(server.port());
    QVERIFY(other.ready());
    other.lines.clear();
    QTest::qWait(250);
    QVERIFY(program.ask("vfo:0,0,10489650000;", "vfo:0,0,10489650000"));
    QTRY_VERIFY(other.lines.contains(QStringLiteral("vfo:0,0,10489650000")));

    // The rig closes: the programs hear it, and START does not open it.
    port.connected = false;
    QTRY_VERIFY(program.lines.contains(QStringLiteral("stop")));
    QVERIFY(program.ask("start;", "stop"));

    // A web page does not get in.
    QWebSocket page(QStringLiteral("https://example.org"));
    QSignalSpy pageIn(&page, &QWebSocket::connected);
    QSignalSpy pageOut(&page, &QWebSocket::disconnected);
    page.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(server.port())));
    QTRY_VERIFY(!pageOut.isEmpty() || page.error() != QAbstractSocket::UnknownSocketError);
    QVERIFY(pageIn.isEmpty());

    // The port is taken: say so instead of failing silently.
    StreamPort second(tx);
    tci::Server blocked(second, tx);
    QVERIFY(!blocked.start(server.port()));
    QVERIFY(!blocked.error().isEmpty() && !blocked.running());
    server.stop();
    QTRY_COMPARE(program.socket.state(), QAbstractSocket::UnconnectedState);
    tx.detach();
}

void TstApp::tciReceiveAudio() {
    app::Transmit tx(true, true, true);
    StreamPort port(tx);
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    Program program(server.port());
    QVERIFY(program.ready());
    const std::string pcm = [] {
        std::string out;
        for (int i = 0; i < 4'800; ++i) {
            const std::int16_t v = 8'192;
            out.append(reinterpret_cast<const char*>(&v), 2);
        }
        return out;
    }();
    server.feedRx(pcm); // nobody asked for it
    QVERIFY(program.ask("audio_start:0;", "audio_start:0"));
    QVERIFY(program.received.isEmpty());

    // Factory values: 48 kHz, float, stereo, 2048 samples = 1024 per channel.
    server.feedRx(pcm);
    QTRY_COMPARE(program.received.size(), 4);
    for (int i = 0; i < 4; ++i) {
        const QByteArray& frame = program.received[i];
        const auto header = tci::unpackHeader(frame.constData(), std::size_t(frame.size()));
        QCOMPARE(header->rateHz, 48'000u);
        QCOMPARE(header->length, 2'048u);
        QCOMPARE(header->channels, 2u);
        QCOMPARE(header->count, std::uint32_t(i));
        QCOMPARE(frame.size(), qsizetype(64 + 2'048 * 4));
        float first = 0.0f;
        std::memcpy(&first, frame.constData() + 64, 4);
        QCOMPARE(first, 0.25f);
    }

    // The level to the program, limited to full scale.
    const auto firstSample = [&](double db) {
        program.received.clear();
        server.setLevelsDb(db, -30.0);
        server.feedRx(pcm);
        float value = 0.0f;
        if (QTest::qWaitFor([&] { return program.received.size() >= 4; }, 3000)) {
            // Not the first frame: it may still hold audio from before the change.
            std::memcpy(&value, program.received.last().constData() + 64, 4);
        }
        return value;
    };
    QVERIFY(std::abs(firstSample(6.0) - 0.4988f) < 1e-3f);
    QVERIFY(std::abs(firstSample(-30.0) - 0.0079f) < 1e-3f);
    QCOMPARE(firstSample(12.0), 0.25f * float(std::pow(10.0, 0.6)));
    {
        tci::Header loud;
        loud.type = tci::Stream::RxAudio;
        loud.format = tci::Format::Float32;
        loud.channels = 1;
        const std::string frame = tci::packAudio(loud, {1.5f, -1.5f});
        float limited[2] = {};
        std::memcpy(limited, frame.data() + 64, 8);
        QCOMPARE(limited[0], 1.0f);
        QCOMPARE(limited[1], -1.0f);
    }
    server.setLevelsDb(0.0, 0.0);

    QVERIFY(program.ask("audio_stream_sample_type:INT16;", "audio_stream_sample_type:int16"));
    QVERIFY(program.ask("audio_stream_channels:7;", "audio_stream_channels:2"));
    QVERIFY(program.ask("audio_stream_channels:1;", "audio_stream_channels:1"));
    QVERIFY(program.ask("audio_samplerate:44100;", "audio_samplerate:48000"));
    QVERIFY(program.ask("audio_samplerate:12000;", "audio_samplerate:12000"));
    QVERIFY(program.ask("audio_stream_samples:5;", "audio_stream_samples:100"));
    program.received.clear();
    for (int i = 0; i < 10; ++i) {
        server.feedRx(pcm); // one second
    }
    QTRY_VERIFY(program.received.size() >= 117);
    QTest::qWait(50);
    QVERIFY(program.received.size() <= 120);
    const QByteArray last = program.received.last();
    QCOMPARE(last.size(), qsizetype(64 + 200));
    std::int16_t level = 0;
    std::memcpy(&level, last.constData() + 64 + 100, 2);
    QVERIFY(std::abs(int(level) - 8'192) < 100);

    QVERIFY(program.ask("audio_stop:0;", "audio_stop:0"));
    program.received.clear();
    server.feedRx(pcm);
    QTest::qWait(100);
    QVERIFY(program.received.isEmpty());
}

void TstApp::tciIqStream() {
    app::Transmit tx(true, true, true);
    IqRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx); // at 10489.8 MHz
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    server.attach(&rig);
    Program program(server.port());
    QVERIFY(program.ready());
    QVERIFY(program.lines.contains(QStringLiteral("iq_samplerate:48000")));
    QVERIFY(program.lines.contains(QStringLiteral("dds:0,10489800000")));
    QTest::qWait(100);
    QCOMPARE(rig.count(&IqRig::opened), 0); // nobody asked for it

    // Rates: only the four of the protocol, the answer always names the valid one.
    QVERIFY(program.ask("iq_samplerate:44100;", "iq_samplerate:48000"));
    QVERIFY(program.ask("iq_samplerate:192000;", "if_limits:-96000,96000"));
    QVERIFY(program.ask("iq_samplerate;", "iq_samplerate:192000"));
    QVERIFY(program.ask("iq_start:0;", "iq_start:0"));
    QTRY_VERIFY(program.iq.size() >= 6);
    const auto header = tci::unpackHeader(program.iq[3].constData(), std::size_t(program.iq[3].size()));
    QCOMPARE(header->rateHz, 192'000u);
    QCOMPARE(header->length, 4'096u);
    QCOMPARE(header->channels, 2u);
    QCOMPARE(header->count, 3u);
    QVERIFY(header->format == tci::Format::Float32);
    QCOMPARE(program.iq[3].size(), qsizetype(64 + 16'384));
    // Above the centre is a positive frequency.
    const auto near = [](const QByteArray& frame, double hz) {
        const auto [turn, level] = turnOf(frame);
        return std::abs(turn - hz) < 5.0 && std::abs(level - 0.5) < 0.01;
    };
    QVERIFY(near(program.iq[3], 5'000.0));

    // Tuning within the section: the centre stands, the IF moves.
    QVERIFY(program.ask("vfo:0,0,10489830000;", "if:0,0,30000"));
    QVERIFY(program.ask("dds:0;", "dds:0,10489800000"));
    program.iq.clear();
    QTRY_VERIFY(program.iq.size() >= 2);
    QVERIFY(near(program.iq.last(), 5'000.0));
    // IF moves the frequency within it, DDS the section with the frequency.
    QVERIFY(program.ask("if:0,0,-20000;", "vfo:0,0,10489780000"));
    QCOMPARE(port.freqHz, 10'489'780'000);
    QVERIFY(program.ask("dds:0,10489820000;", "dds:0,10489820000"));
    QCOMPARE(port.freqHz, 10'489'800'000);
    QTRY_VERIFY(!program.iq.isEmpty() && near(program.iq.last(), -15'000.0));
    // Beyond 0.4 of the rate the centre follows.
    QTest::qWait(250);
    QVERIFY(program.ask("vfo:0,0,10489740000;", "dds:0,10489740000"));
    QTRY_VERIFY(near(program.iq.last(), 65'000.0));
    // The edge of what the Pluto samples: the true centre is announced.
    {
        const std::lock_guard lock(rig.mutex);
        rig.edge = 10'489'900'000.0;
    }
    QTest::qWait(250);
    program.lines.clear();
    program.socket.sendTextMessage(QStringLiteral("vfo:0,0,10489950000;"));
    QTRY_VERIFY(program.lines.contains(QStringLiteral("dds:0,10489900000")));
    QVERIFY(program.lines.contains(QStringLiteral("if:0,0,50000")));
    {
        const std::lock_guard lock(rig.mutex);
        rig.edge = 1e12;
    }
    QVERIFY(program.ask("dds:0,10489800000;", "dds:0,10489800000"));

    // A second program with its own rate; the rig delivers the higher one to both. The
    // narrowest section must hold the frequency.
    QTest::qWait(250);
    QVERIFY(program.ask("vfo:0,0,10489800000;", "vfo:0,0,10489800000"));
    Program other(server.port());
    QVERIFY(other.ready());
    QVERIFY(other.ask("iq_start:0;", "iq_start:0"));
    QVERIFY(program.ask("iq_samplerate:384000;", "iq_samplerate:384000"));
    QTRY_COMPARE(rig.count(&IqRig::rate), 384'000);
    program.iq.clear();
    other.iq.clear();
    QTRY_VERIFY(program.iq.size() >= 16 && other.iq.size() >= 2);
    QVERIFY(near(program.iq.last(), 5'000.0));
    QVERIFY(near(other.iq.last(), 5'000.0));
    QCOMPARE(tci::unpackHeader(other.iq.last().constData(), 64 + 4)->rateHz, 48'000u);

    // Stopped, nothing comes any more, and the rig's stream is closed.
    QVERIFY(program.ask("iq_stop:0;", "iq_stop:0"));
    QVERIFY(other.ask("iq_stop:0;", "iq_stop:0"));
    QTRY_COMPARE(rig.count(&IqRig::closed), rig.count(&IqRig::opened));
    program.iq.clear();
    QTest::qWait(100);
    QVERIFY(program.iq.isEmpty());
    QVERIFY(program.ask("if:0,0;", "if:0,0,0")); // the centre is the frequency again

    // The rig closes and comes back while the program waits; a vanished program ends it.
    QVERIFY(program.ask("iq_start:0;", "iq_start:0"));
    QTRY_VERIFY(!program.iq.isEmpty());
    server.detach();
    QCOMPARE(rig.count(&IqRig::closed), rig.count(&IqRig::opened));
    server.attach(&rig);
    program.iq.clear();
    QTRY_VERIFY(!program.iq.isEmpty());
    program.socket.abort();
    QTRY_COMPARE(rig.count(&IqRig::closed), rig.count(&IqRig::opened));

    // An older service has no I/Q: say so instead of leaving the program waiting.
    rig.offers = false;
    server.attach(&rig);
    QVERIFY(other.ask("iq_start:0;", "iq_stop:0"));
    server.detach();
    tx.detach();
}

void TstApp::tciTransmitsAndReleases() {
    app::Transmit tx(true, true, true);
    StreamRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx);
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    auto program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    program->answers = true;
    QVERIFY(program->ask("audio_start:0;", "audio_start:0"));

    // Without a source named: its own audio, at the pace of real time.
    QElapsedTimer clock;
    QVERIFY(program->ask("trx:0,true;", "trx:0,true"));
    QVERIFY(tx.ptt() && tx.streamActive());
    QTRY_VERIFY(!program->requests.empty());
    clock.start();
    while (clock.elapsed() < 2'000) {
        QVERIFY(rig.rate() == 48'000 || rig.audio().empty());
        tx.feedMic(std::vector<std::int16_t>(app::AudioIn::kChunk, -7)); // the input stays out
        QTest::qWait(20);
    }
    const double requestedS = double(program->requests.size()) * 1'024 / 48'000;
    QVERIFY2(requestedS > 2.0 && requestedS < 2.5, qPrintable(QString::number(requestedS)));
    QCOMPARE(program->requests.front().length, 2'048u);
    QCOMPARE(program->requests.back().count, std::uint32_t(program->requests.size() - 1));
    clock.start();
    QVERIFY(program->ask("trx:0,false;", "trx:0,false")); // programs wait one second
    QVERIFY(clock.elapsed() < 1'000);
    QVERIFY(!tx.ptt() && !rig.isKeyed() && !tx.streamActive());
    std::vector<std::int16_t> sent = rig.audio();
    QCOMPARE(sent.back(), std::int16_t(0)); // silence while the last audio is still on its way
    sent.erase(std::find(sent.begin(), sent.end(), std::int16_t(0)), sent.end());
    QVERIFY(sent.size() > 90'000);
    QVERIFY(std::all_of(sent.begin(), sent.end(), [](std::int16_t v) { return v == 8'192; }));

    const auto keyed = [&] {
        program->requests.clear();
        const bool answered = program->ask("trx:0,true,tci;", "trx:0,true");
        const bool ok = answered && QTest::qWaitFor([&] { return !program->requests.empty(); }, 3000);
        if (!ok) {
            qWarning() << "answered" << answered << "lines" << program->lines << "ptt" << tx.ptt() << "onAir"
                       << tx.onAir() << "stream" << tx.streamActive() << "rig" << rig.isKeyed() << "note" << tx.note();
        }
        return ok;
    };
    // The level from the program, changed during the transmission. +12 dB leaves
    // 0.25 just below full scale; a louder program is limited (below).
    const auto last = [&] {
        const std::vector<std::int16_t> all = rig.audio();
        return all.empty() ? 0 : int(all.back());
    };
    QVERIFY(keyed());
    QTRY_COMPARE(last(), 8'192);
    server.setLevelsDb(-30.0, -6.0);
    QTRY_COMPARE(last(), 4'106);
    server.setLevelsDb(-30.0, 12.0);
    QTRY_COMPARE(last(), 32'613);
    server.setLevelsDb(0.0, 0.0);
    {
        const float loud[2] = {0.5f, -0.5f};
        tci::Header header;
        header.type = tci::Stream::TxAudio;
        header.format = tci::Format::Float32;
        header.channels = 1;
        header.length = 2;
        std::string frame = tci::packHeader(header);
        frame.append(reinterpret_cast<const char*>(loud), 8);
        const std::vector<std::int16_t> limited = tci::unpackAudio(header, frame.data(), frame.size(), 4.0);
        QCOMPARE(limited, (std::vector<std::int16_t>{32'767, -32'768}));
    }
    QVERIFY(program->ask("trx:0,false;", "trx:0,false"));

    // A program that leaves the channel field unset: still stereo as agreed, neither
    // at half the pitch nor with gaps.
    program->channelFields = {0u, 2'643'439'521u, 2u};
    program->right = -0.25f;
    {
        const std::lock_guard lock(rig.mutex);
        rig.sent.clear();
    }
    QVERIFY(keyed());
    QTest::qWait(1'000);
    QVERIFY(program->ask("trx:0,false;", "trx:0,false"));
    sent = rig.audio();
    sent.erase(std::remove(sent.begin(), sent.end(), std::int16_t(0)), sent.end());
    QVERIFY(std::all_of(sent.begin(), sent.end(), [](std::int16_t v) { return v == 8'192; }));
    const double expected = double(program->requests.size()) * 1'024;
    QVERIFY2(double(sent.size()) > 0.9 * expected && double(sent.size()) <= expected,
             qPrintable(QStringLiteral("%1 of %2").arg(sent.size()).arg(expected)));
    program->channelFields.clear();
    program->right = 0.25f;

    // The operator's PTT button.
    QVERIFY(keyed());
    program->lines.clear();
    tx.setPtt(false);
    QVERIFY(!rig.isKeyed());
    QTRY_VERIFY(program->lines.contains(QStringLiteral("trx:0,false")));
    // The PTT timer of the rig.
    QVERIFY(keyed());
    {
        const std::lock_guard lock(rig.mutex);
        rig.keyed = false;
    }
    tx.poll(1);
    QVERIFY(!tx.ptt() && !tx.streamActive());
    // Keyed again at once, while the notice of the end may still be on its way.
    for (int i = 0; i < 5; ++i) {
        QVERIFY2(keyed(), qPrintable(QString::number(i)));
        {
            const std::lock_guard lock(rig.mutex);
            rig.keyed = false;
        }
        tx.poll(1);
        QVERIFY(!tx.ptt() && !tx.streamActive());
    }
    // The program hangs: no audio any more.
    program->answers = false;
    QVERIFY(keyed());
    QTRY_VERIFY_WITH_TIMEOUT(!rig.isKeyed() && !tx.ptt(), 5'000);
    // It is gone.
    QVERIFY(keyed());
    program->socket.abort();
    QTRY_VERIFY(!rig.isKeyed() && !tx.ptt());
    // The same without its own audio: an ordinary PTT.
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QVERIFY(program->ask("trx:0,true;", "trx:0,true"));
    QVERIFY(rig.isKeyed() && !tx.streamActive());
    program->socket.abort();
    QTRY_VERIFY(!rig.isKeyed() && !tx.ptt());
    // The server is switched off.
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QVERIFY(program->ask("audio_start:0;", "audio_start:0"));
    QVERIFY(keyed());
    server.stop();
    QVERIFY(!rig.isKeyed() && !tx.ptt());
    // The rig goes away.
    QVERIFY(server.start(0));
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QVERIFY(program->ask("audio_start:0;", "audio_start:0"));
    QVERIFY(keyed());
    tx.detach();
    QVERIFY(!rig.isKeyed() && !tx.ptt() && !tx.streamActive());
    tx.attach(&rig, nullptr);
    // It never goes on the air: nothing is asked for, and the PTT falls.
    {
        const std::lock_guard lock(rig.mutex);
        rig.keys = false;
    }
    program->requests.clear();
    QVERIFY(program->ask("trx:0,true,tci;", "trx:0,true"));
    QTRY_VERIFY_WITH_TIMEOUT(!tx.ptt(), 7'000);
    QVERIFY(program->requests.empty());
    server.stop();
    tx.detach();
}

// The whole way in the program: synthetic rig, setting, receive audio, transmission.
void TstApp::tciInTheRadio() {
    app::Radio radio(synthConfig(), {true, false, true});
    QCOMPARE(radio.tci().value(QStringLiteral("running")).toBool(), false); // off unless switched on
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setTci(true, 0);
    const int port = radio.tci().value(QStringLiteral("port")).toInt();
    Program program(port);
    QVERIFY(program.ready());
    program.answers = true;
    QVERIFY(program.ask("modulation:0,digu;", "modulation:0,digu"));
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
    QVERIFY(program.ask("audio_start:0;", "audio_start:0"));
    QTRY_VERIFY(program.received.size() > 20);
    // The levels: 0 dB by default, limited to the range, independent of USB-D's.
    QCOMPARE(radio.tciRxDb(), 0.0);
    QCOMPARE(radio.tciTxDb(), 0.0);
    radio.setTciRxDb(-40.0);
    radio.setTciTxDb(99.0);
    QCOMPARE(radio.tciRxDb(), app::Radio::kDataLevelMinDb);
    QCOMPARE(radio.tciTxDb(), app::Radio::kDataLevelMaxDb);
    QCOMPARE(radio.dataOutputDb(), 0.0);
    QCOMPARE(radio.dataInputDb(), 0.0);
    radio.setTciRxDb(0.0);
    radio.setTciTxDb(0.0);
    QVERIFY(program.ask("trx:0,true;", "trx:0,true"));
    QVERIFY(radio.transmit()->ptt());
    QTRY_VERIFY_WITH_TIMEOUT(program.requests.size() > 60, 6000);
    QVERIFY(program.ask("trx:0,false;", "trx:0,false"));
    QVERIFY(!radio.transmit()->ptt());
    radio.setTci(false, app::tci::kDefaultPort);
    QVERIFY(!radio.tci().value(QStringLiteral("running")).toBool());
    QSettings().remove(QStringLiteral("tci"));
    radio.close();
}

// The I/Q of the simulated transponder, in the own process and from the service on the
// network: the multimedia beacon and the CW beacon make it far from empty.
void TstApp::tciIqFromTheRadio() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int servicePort = service.port();
    QVERIFY2(servicePort > 0, qPrintable(service.log()));
    app::RemoteRig remote(QStringLiteral("127.0.0.1:%1").arg(servicePort).toStdString(),
                          service.token.toStdString(), synthConfig(), {});
    remote.open();
    const auto check = [](Program& program) {
        QVERIFY(program.ready());
        QVERIFY(program.ask("iq_samplerate:384000;", "iq_samplerate:384000"));
        QVERIFY(program.ask("iq_start:0;", "iq_start:0"));
        QTRY_VERIFY_WITH_TIMEOUT(!program.iq.isEmpty(), 5000);
        program.iq.clear();
        QElapsedTimer clock;
        clock.start();
        QTest::qWait(2000);
        const double seconds = double(program.iq.size()) * 2'048 / 384'000;
        QVERIFY2(std::abs(seconds - double(clock.elapsed()) / 1000.0) < 0.4, qPrintable(QString::number(seconds)));
        for (qsizetype i = 1; i < program.iq.size(); ++i) { // no gap
            const auto one = tci::unpackHeader(program.iq[i - 1].constData(), 64 + 4);
            const auto next = tci::unpackHeader(program.iq[i].constData(), 64 + 4);
            QCOMPARE(next->count, one->count + 1);
        }
        QVERIFY(turnOf(program.iq.last()).second > 1e-4);
    };
    {
        app::Transmit tx(true, true, true);
        StreamPort port(tx);
        tci::Server server(port, tx);
        QVERIFY(server.start(0));
        QVERIFY(remote.has("iq_stream_open"));
        server.attach(&remote);
        Program program(server.port());
        check(program);
        server.detach();
        remote.close();
    }
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setTci(true, 0);
    Program program(radio.tci().value(QStringLiteral("port")).toInt());
    check(program);
    // Closed with the stream running, then open again: it goes on by itself.
    radio.close();
    QTest::qWait(100);
    program.iq.clear();
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!program.iq.isEmpty(), 5000);
    radio.setTci(false, app::tci::kDefaultPort);
    QSettings().remove(QStringLiteral("tci"));
    radio.close();
}

// Settings > Schnittstellen: the switch, the port and what a taken port looks like.
void TstApp::mainWindowTciSwitch() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto* settings = findIn<QObject>(mainWindow_->window, QStringLiteral("settingsDialog"));
    auto* settingsWindow = qobject_cast<QQuickWindow*>(settings);
    QVERIFY(settingsWindow != nullptr);
    app::Radio& radio = *mainWindow_->radio;
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    const auto item = [&](const char* name) {
        return findItem(settingsWindow->contentItem(), QString::fromLatin1(name));
    };
    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(settingsWindow->isVisible());
    item("settingsTabs")->setProperty("currentIndex", 4);
    QQuickItem* box = item("tciEnabled");
    QQuickItem* port = item("tciPortField");
    QVERIFY(box != nullptr && port != nullptr);
    QTRY_VERIFY(box->isVisible());
    QCOMPARE(port->property("text").toString(), QStringLiteral("50001"));
    const auto running = [&] { return radio.tci().value(QStringLiteral("running")).toBool(); };
    const auto toggle = [&] {
        box->setProperty("checked", !box->property("checked").toBool());
        QVERIFY(QMetaObject::invokeMethod(box, "toggled"));
    };
    const auto enter = [&](const char* text) {
        port->setProperty("text", QString::fromLatin1(text));
        QVERIFY(QMetaObject::invokeMethod(port, "editingFinished"));
    };
    QVERIFY(!running());
    enter("80"); // needs special rights: stays as it was
    QCOMPARE(port->property("text").toString(), QStringLiteral("50001"));
    QTcpServer other; // somebody else has the port
    QVERIFY(other.listen(QHostAddress::LocalHost, 0));
    enter(qPrintable(QString::number(other.serverPort())));
    QVERIFY(!running()); // changing the port does not switch it on
    toggle();
    QVERIFY(!running());
    QCOMPARE(box->property("checked").toBool(), false);
    if (!shots.isEmpty()) {
        QTest::qWait(300);
        settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_tci_taken.png"));
    }
    other.close();
    toggle();
    QVERIFY(running());
    QCOMPARE(box->property("checked").toBool(), true);
    if (!shots.isEmpty()) {
        QTest::qWait(300);
        settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_tci.png"));
    }
    // The levels: the hint turns into a warning above 0 dB on transmit.
    QQuickItem* levels = item("tciLevelRow");
    QQuickItem* txLevel = item("tciTxDb");
    QVERIFY(levels != nullptr && txLevel != nullptr && item("tciRxDb") != nullptr);
    const QVariant calm = levels->property("hintColor");
    txLevel->setProperty("text", QStringLiteral("+3,5"));
    QVERIFY(QMetaObject::invokeMethod(txLevel, "editingFinished"));
    QCOMPARE(radio.tciTxDb(), 3.5);
    QCOMPARE(radio.tciRxDb(), 0.0);
    QVERIFY(levels->property("hintColor") != calm);
    if (!shots.isEmpty()) {
        QTest::qWait(300);
        settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_tci_levels.png"));
    }
    radio.setTciTxDb(0.0);
    QCOMPARE(levels->property("hintColor"), calm);
    toggle();
    QVERIFY(!running());
    QSettings().remove(QStringLiteral("tci"));
    item("settingsTabs")->setProperty("currentIndex", 0);
    QMetaObject::invokeMethod(settings, "close");
    QTRY_VERIFY(item("settingsCloseDiscard") != nullptr);
    if (settingsWindow->isVisible()) { // the question about the changed check box
        QVERIFY(QMetaObject::invokeMethod(item("settingsCloseApply"), "clicked"));
    }
    QTRY_VERIFY(!settingsWindow->isVisible());
}
