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
        } else if (name == "tx_meter") {
            out.set("peak", wire::Value::number(0.5));
            out.set("power_dbm", wire::Value::number(0.0));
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
    int count(int IqRig::* what) {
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

    // Volume: 0 dB is 100 %, more than that does not show, -60 is silent.
    QCOMPARE(tci::volumeDb(100.0), 0);
    QCOMPARE(tci::volumeDb(200.0), 0);
    QCOMPARE(tci::volumeDb(0.0), -60);
    QCOMPARE(tci::afPercent(0), 100);
    QCOMPARE(tci::afPercent(12), 100);
    QCOMPARE(tci::afPercent(-60), 0);
    for (int db = -40; db <= 0; ++db) {
        QVERIFY(std::abs(tci::volumeDb(tci::afPercent(db)) - db) <= 1);
    }
    QCOMPARE(tci::squelchDb(0.0), -140);
    QCOMPARE(tci::squelchDb(100.0), 0);
    for (int percent = 0; percent <= 100; ++percent) {
        QCOMPARE(tci::squelchPercent(tci::squelchDb(percent)), percent);
    }
    QCOMPARE(tci::rigAgc("NORMAL").value(), std::string("slow"));
    QVERIFY(!tci::rigAgc("long"));
    // The outer edge goes where it is asked for, the inner one stays.
    QCOMPARE(tci::filterWidth({200, 2600}, 30, 2700).value(), 2500);
    QCOMPARE(tci::filterWidth({-2600, -200}, -2900, -70).value(), 2700);
    QCOMPARE(tci::filterWidth({-250, 250}, -100, 100).value(), 200);
    QVERIFY(!tci::filterWidth({200, 2600}, 2700, 30));
    QVERIFY(!tci::filterWidth({200, 2600}, -500, 100));
    QCOMPARE(tci::rxSensors(-71.46), std::string("rx_sensors:0,-71.5;rx_channel_sensors:0,0,-71.5;"));
}

// Everything on the receiver, and Tune with its release on every path.
void TstApp::tciReceiverAndTune() {
    app::Transmit tx(true, true, true);
    StreamRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx);
    port.values = {{"rx/af_gain", 150},       {"rx/af_mute", false},     {"rx/nr_on", false},
                   {"rx/auto_notch", false},  {"rx/squelch_on", false},  {"rx/squelch", 0},
                   {"rx/agc", "slow"},        {"rx/filter_low", 200},    {"rx/filter_high", 2600},
                   {"rx/filter_width", 2400}, {"tx/tx_tune", false},     {"tx/tx_tune_power", 40},
                   {"vfo/vfo", "a"},          {"vfo/split", false},      {"vfo/freq_b_hz", 10'489'900'000.0},
                   {"vfo/xit", false},        {"vfo/xit_offset", 300.0}, {"rx/rf_gain", 55}};
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    auto program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    for (const char* line :
         {"volume:0", "rx_volume:0,0,0", "mute:false", "rx_mute:0,false", "rx_nr_enable:0,false",
          "rx_anf_enable:0,false", "sql_enable:0,false", "sql_level:0,-140", "agc_mode:0,normal",
          "rx_filter_band:0,200,2600", "tune:0,false", "tune_drive:0,40", "tx_frequency:10489800000"}) {
        QVERIFY2(program->lines.contains(QString::fromLatin1(line)), line);
    }
    // Above 100 % the volume reads 0 dB; the echo of that leaves it alone.
    QVERIFY(program->ask("volume:0;", "volume:0"));
    QCOMPARE(port.values["rx/af_gain"].toInt(), 150);
    QVERIFY(program->ask("VOLUME:-12;", "volume:-12"));
    QCOMPARE(port.values["rx/af_gain"].toInt(), 50);
    QVERIFY(program->ask("volume;", "volume:-12"));
    QVERIFY(program->ask("rx_volume:0,0,-60;", "rx_volume:0,0,-60"));
    QCOMPARE(port.values["rx/af_gain"].toInt(), 0);
    program->socket.sendTextMessage(QStringLiteral("rx_volume:0,1,0;")); // there is no channel B
    QVERIFY(program->ask("mute:true;", "rx_mute:0,true"));
    QCOMPARE(port.values["rx/af_gain"].toInt(), 0);
    QVERIFY(port.values["rx/af_mute"].toBool());
    QVERIFY(program->ask("rx_mute:0,false;", "mute:false"));
    QVERIFY(program->ask("rx_nr_enable:0,true;", "rx_nr_enable:0,true"));
    QVERIFY(port.values["rx/nr_on"].toBool());
    QVERIFY(program->ask("rx_anf_enable:0,1;", "rx_anf_enable:0,true"));
    QVERIFY(program->ask("sql_enable:0,true;", "sql_enable:0,true"));
    QVERIFY(program->ask("sql_level:0,-70;", "sql_level:0,-70"));
    QCOMPARE(port.values["rx/squelch"].toInt(), 50);
    QVERIFY(program->ask("agc_mode:0,FAST;", "agc_mode:0,fast"));
    QCOMPARE(port.values["rx/agc"].toString(), QStringLiteral("fast"));
    QVERIFY(program->ask("agc_mode:0,long;", "agc_mode:0,fast"));
    // The gain only exists with the AGC off: until then no value and no effect.
    const auto gains = [&program] { return program->lines.filter(QStringLiteral("agc_gain:")); };
    program->socket.sendTextMessage(QStringLiteral("agc_gain:0;agc_gain:0,20;"));
    QTest::qWait(300);
    QVERIFY(gains().isEmpty());
    QCOMPARE(port.values["rx/rf_gain"].toInt(), 55);
    QVERIFY(program->ask("agc_mode:0,off;", "agc_gain:0,55"));
    QVERIFY(program->ask("AGC_GAIN:0,40;", "agc_gain:0,40"));
    QCOMPARE(port.values["rx/rf_gain"].toInt(), 40);
    QVERIFY(program->ask("agc_gain:0;", "agc_gain:0,40"));
    QVERIFY(program->ask("agc_gain:0,120;", "agc_gain:0,70"));
    QVERIFY(program->ask("agc_gain:0,-20;", "agc_gain:0,0"));
    QVERIFY(program->ask("agc_gain:0,loud;", "agc_gain:0,0"));
    program->socket.sendTextMessage(QStringLiteral("agc_gain:1,33;")); // there is no receiver 1
    // AGC off and the gain in one go: both arrive.
    QVERIFY(program->ask("agc_mode:0,normal;", "agc_mode:0,normal"));
    QVERIFY(program->ask("agc_mode:0,off;agc_gain:0,25;", "agc_gain:0,25"));
    QCOMPARE(port.values["rx/rf_gain"].toInt(), 25);
    QVERIFY(program->ask("agc_mode:0,fast;", "agc_mode:0,fast"));
    // The filter: both edges are needed, otherwise it is a question.
    QVERIFY(program->ask("rx_filter_band:0,30;", "rx_filter_band:0,200,2600"));
    QVERIFY(program->ask("rx_filter_band:0,30,2700;", "rx_filter_band:0,200,2600"));
    QCOMPARE(port.values["rx/filter_width"].toInt(), 2500);
    // What the rig refuses stays as it is.
    port.refuse = "rx/nr_on";
    QVERIFY(program->ask("rx_nr_enable:0,false;", "rx_nr_enable:0,true"));
    port.refuse.clear();
    // The transmit frequency with split and XIT.
    program->lines.clear();
    port.values["vfo/split"] = true;
    port.values["vfo/xit"] = true;
    QTRY_VERIFY(program->lines.contains(QStringLiteral("tx_frequency:10489900300")));

    const auto tuning = [&port] { return port.values["tx/tx_tune"].toBool(); };
    QVERIFY(program->ask("tune_drive:0,130;", "tune_drive:0,100"));
    QVERIFY(program->ask("tune:0,true;", "tune:0,true"));
    QVERIFY(tuning());
    QVERIFY(program->ask("tune:0,false;", "tune:0,false"));
    QVERIFY(!tuning());
    // On, on, off in one go stays off.
    program->socket.sendTextMessage(QStringLiteral("tune:0,true;tune:0,true;tune:0,false;"));
    QTest::qWait(300);
    QVERIFY(!tuning());
    // Another program may switch it off, at once.
    Program other(server.port());
    QVERIFY(other.ready());
    QVERIFY(program->ask("tune:0,true;", "tune:0,true"));
    QVERIFY(other.ask("tune:0,false;", "tune:0,false"));
    QVERIFY(!tuning());
    // Whoever switched it on and disappears switches it off, also with a second
    // request still waiting.
    QTest::qWait(250);
    QVERIFY(program->ask("tune:0,true;", "tune:0,true"));
    program->socket.sendTextMessage(QStringLiteral("tune:0,true;tune:0,true;tune:0,true;"));
    program->socket.flush();
    program->socket.close();
    QTRY_VERIFY(!tuning());
    QTest::qWait(200);
    QVERIFY(!tuning());
    // The operator's own Tune outlives a program that leaves.
    port.values["tx/tx_tune"] = true;
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QVERIFY(program->ask("tune:0,true;", "tune:0,true"));
    program->socket.close();
    QTest::qWait(200);
    QVERIFY(tuning());
    QVERIFY(other.ask("tune:0,false;", "tune:0,false"));
    // Not while something is on the air, and off when the server stops.
    QTest::qWait(250);
    tx.setPtt(true);
    QVERIFY(tx.ptt());
    QVERIFY(other.ask("tune:0,true;", "tune:0,false"));
    tx.setPtt(false);
    QVERIFY(other.ask("tune:0,true;", "tune:0,true"));
    server.stop();
    QVERIFY(!tuning());
    tx.detach();
}

// Both VFOs, and split from outside.
void TstApp::tciSplit() {
    app::Transmit tx(true, true, true);
    StreamRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx);
    port.values = {{"vfo/vfo", "a"},
                   {"vfo/split", false},
                   {"vfo/freq_b_hz", 10'489'900'000.0},
                   {"vfo/other_hz", 10'489'900'000.0}};
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    const auto split = [&port] { return port.values["vfo/split"].toBool(); };
    const auto other = [&port] { return std::llround(port.values["vfo/other_hz"].toDouble()); };
    auto program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    for (const char* line : {"channels_count:2", "vfo:0,0,10489800000", "vfo:0,1,10489900000", "if:0,1,100000",
                             "rx_channel_enable:0,0,true", "rx_channel_enable:0,1,false", "split_enable:0,false"}) {
        QVERIFY2(program->lines.contains(QString::fromLatin1(line)), line);
    }
    // Channel 1 is the VFO that is not heard; channel 0 stays where it is.
    QVERIFY(program->ask("vfo:0,1,10489910000;", "vfo:0,1,10489910000"));
    QCOMPARE(other(), 10'489'910'000LL);
    QCOMPARE(port.freqHz, std::int64_t(10'489'800'000));
    QVERIFY(program->ask("vfo:0,1;", "vfo:0,1,10489910000"));
    QVERIFY(program->ask("if:0,1,-5000;", "vfo:0,1,10489795000"));
    QVERIFY(program->ask("vfo:0,1,0;", "vfo:0,1,10489795000"));
    QVERIFY(program->ask("rx_channel_enable:0,1,true;", "rx_channel_enable:0,1,false"));
    // Both in one go, several times: the last of each counts, neither displaces the other.
    program->socket.sendTextMessage(QStringLiteral("vfo:0,0,10489801000;vfo:0,1,10489901000;vfo:0,0,10489802000;"
                                                   "vfo:0,1,10489902000;vfo:0,0,10489803000;vfo:0,1,10489903000;"));
    QTRY_COMPARE(port.freqHz, std::int64_t(10'489'803'000));
    QTRY_COMPARE(other(), 10'489'903'000LL);
    // As the programs do it: split on, then the transmit frequency. Off also without the
    // number of the receiver.
    QVERIFY(program->ask("split_enable:0,true;", "split_enable:0,true"));
    QVERIFY(split());
    QVERIFY(program->ask("vfo:0,1,10489904000;", "vfo:0,1,10489904000"));
    QVERIFY(program->ask("split_enable:false;", "split_enable:0,false"));
    QVERIFY(!split());
    // What the rig refuses stays as it is, and the program hears it.
    port.refuse = "vfo/other_hz";
    QVERIFY(program->ask("vfo:0,1,10489950000;", "vfo:0,1,10489904000"));
    port.refuse.clear();
    // On the air neither split nor its frequency move.
    QVERIFY(program->ask("split_enable:0,true;", "split_enable:0,true"));
    tx.setPtt(true);
    QVERIFY(tx.ptt());
    QVERIFY(program->ask("vfo:0,1,10489950000;", "vfo:0,1,10489904000"));
    QVERIFY(program->ask("split_enable:0,false;", "split_enable:0,true"));
    QCOMPARE(other(), 10'489'904'000LL);
    // The program disappears while somebody transmits: split ends after that, not before.
    program->socket.close();
    QTRY_COMPARE(server.clients(), 0);
    QTest::qWait(150);
    QVERIFY(split());
    tx.setPtt(false);
    QTRY_VERIFY(!split());
    // The operator's own split outlives a program that leaves.
    port.values["vfo/split"] = true;
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QVERIFY(program->ask("split_enable:0,true;", "split_enable:0,true"));
    program->socket.close();
    QTRY_COMPARE(server.clients(), 0);
    QTest::qWait(150);
    QVERIFY(split());
    port.values["vfo/split"] = false;
    // The server stops: what a program switched on goes off.
    program = std::make_unique<Program>(server.port());
    QVERIFY(program->ready());
    QTest::qWait(250); // the hold time
    QVERIFY(program->ask("split_enable:0,true;", "split_enable:0,true"));
    server.stop();
    QVERIFY(!split());
    tx.detach();
}

// The simulated rig: the same path as on the Pluto, with VFO A and with VFO B active.
void TstApp::tciSplitInTheRadio() {
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QVERIFY(radio.canSetOtherVfo());
    radio.setTci(true, 0);
    Program program(radio.tci().value(QStringLiteral("port")).toInt());
    QVERIFY(program.ready());
    const auto vfo = [&radio](const char* key) { return radio.vfo().value(QString::fromLatin1(key)); };
    const auto hz = [&vfo](const char* key) { return std::llround(vfo(key).toDouble()); };
    QVERIFY(program.ask("vfo:0,0,10489650000;", "vfo:0,0,10489650000"));
    QVERIFY(program.ask("split_enable:0,true;", "split_enable:0,true"));
    QVERIFY(program.ask("vfo:0,1,10489655000;", "tx_frequency:10489655000"));
    QCOMPARE(hz("freq_b_hz"), 10'489'655'000LL);
    QCOMPARE(std::llround(radio.frequencyHz()), 10'489'650'000LL);
    // On VFO B the channels keep their meaning: 0 is heard, 1 transmits.
    program.lines.clear();
    radio.setVfo(QStringLiteral("vfo_b"));
    QTRY_VERIFY(program.lines.contains(QStringLiteral("vfo:0,0,10489655000")));
    QTRY_VERIFY(program.lines.contains(QStringLiteral("vfo:0,1,10489650000")));
    QTest::qWait(250); // the hold time
    QVERIFY(program.ask("vfo:0,1,10489660000;", "tx_frequency:10489660000"));
    QCOMPARE(hz("freq_a_hz"), 10'489'660'000LL);
    QCOMPARE(std::llround(radio.frequencyHz()), 10'489'655'000LL);
    // Out of reach: refused, the frequency stays.
    QVERIFY(program.ask("vfo:0,1,10600000000;", "vfo:0,1,10489660000"));
    program.socket.close();
    QTRY_VERIFY(!vfo("split").toBool());
    radio.setVfo(QStringLiteral("vfo_a"));
    radio.setTci(false, app::tci::kDefaultPort);
    QSettings().remove(QStringLiteral("tci"));
    radio.close();
}

void TstApp::tciMeters() {
    app::Transmit tx(true, true, true);
    StreamRig rig;
    tx.attach(&rig, nullptr);
    StreamPort port(tx);
    port.values["meter/db_over_s9"] = -12.0;
    tci::Server server(port, tx);
    QVERIFY(server.start(0));
    Program program(server.port());
    Program silent(server.port());
    QVERIFY(program.ready() && silent.ready());
    // S7 is 12 dB below S9 = -93 dBm. Only who asks gets it, and only changes.
    const QString level = QStringLiteral("rx_sensors:0,-105.0");
    QVERIFY(program.ask("rx_sensors_enable:true,30;", level));
    QVERIFY(program.lines.contains(QStringLiteral("rx_channel_sensors:0,0,-105.0")));
    QTest::qWait(300);
    QCOMPARE(program.lines.count(level), 1);
    port.values["meter/db_over_s9"] = 20.4;
    QTRY_VERIFY(program.lines.contains(QStringLiteral("rx_sensors:0,-72.6")));
    // The transmit values only while transmitting. 0 dBm at half the amplitude: 0.25 mW.
    program.socket.sendTextMessage(QStringLiteral("tx_sensors_enable:1,50;"));
    QTest::qWait(200);
    const auto values = [&program] { return program.lines.filter(QStringLiteral("tx_sensors:")); };
    QVERIFY(values().isEmpty());
    tx.setPtt(true);
    tx.poll(1);
    QTRY_VERIFY(values().size() > 3);
    const QStringList parts = values().last().split(QLatin1Char(','));
    QCOMPARE(parts.size(), 5);
    QVERIFY(std::abs(parts[2].toDouble() - 0.00025) < 1e-6);
    QCOMPARE(parts[3], parts[2]);
    QCOMPARE(parts[4].toDouble(), 0.0); // not measured
    QCOMPARE(parts[1].toDouble(), -120.0);
    tx.setPtt(false);
    tx.poll(1);
    QTest::qWait(150);
    program.lines.clear();
    port.values["meter/db_over_s9"] = 0.0;
    QTRY_VERIFY(program.lines.contains(QStringLiteral("rx_sensors:0,-93.0")));
    QVERIFY(values().isEmpty());
    program.socket.sendTextMessage(QStringLiteral("rx_sensors_enable:false;"));
    QTest::qWait(100);
    program.lines.clear();
    port.values["meter/db_over_s9"] = 5.0;
    QTest::qWait(300);
    QVERIFY(program.lines.isEmpty());
    QVERIFY(silent.lines.filter(QStringLiteral("sensors")).isEmpty());
    server.stop();
    tx.detach();
}

// The server of a memory receiver: it listens and tunes, and nothing makes it transmit.
void TstApp::tciReceiveOnly() {
    ControlPort port;
    port.values["rx/nr_on"] = false;
    port.values["rx/af_mute"] = false;
    port.values["rx/rf_gain"] = 30.0;
    port.values["tx/rf_power"] = 40.0;
    port.values["tx/tx_tune"] = false;
    port.values["tx/tx_tune_power"] = 10.0;
    port.values["vfo/rit"] = false;
    tci::Server server(port);
    QVERIFY(server.receiveOnly());
    QVERIFY(server.start(0));
    Program program(server.port());
    QVERIFY(program.ready());
    QVERIFY(program.lines.contains(QStringLiteral("receive_only:true")));
    QVERIFY(program.lines.contains(QStringLiteral("tx_enable:0,false")));
    program.answers = true;
    // What it may: tune the receiver and listen.
    QVERIFY(program.ask("vfo:0,0,10489700000;", "vfo:0,0,10489700000"));
    QCOMPARE(port.freqHz, std::int64_t(10'489'700'000));
    QVERIFY(program.ask("modulation:0,digu;", "modulation:0,digu"));
    QVERIFY(program.ask("rx_nr_enable:0,true;", "rx_nr_enable:0,true"));
    QVERIFY(program.ask("audio_start:0;", "audio_start:0"));
    QTRY_VERIFY(server.clients() == 1);
    QTest::qWait(50);
    server.feedRx(std::string(48'000, '\1'));
    QTRY_VERIFY(!program.received.isEmpty());
    // What it may not, however it asks: every request gets the unchanged state.
    for (const char* key : {"trx:0,true;", "trx:0,true,tci;", "trx:0,true,mic1;"}) {
        QVERIFY(program.ask(QString::fromLatin1(key), "trx:0,false"));
    }
    QVERIFY(program.ask("tune:0,true;", "tune:0,false"));
    QVERIFY(program.ask("drive:0,90;", "drive:0,40"));
    QVERIFY(program.ask("tune_drive:0,90;", "tune_drive:0,10"));
    QVERIFY(program.ask("rit_enable:0,true;", "rit_enable:0,false"));
    QVERIFY(program.ask("mute:true;", "mute:false"));
    QVERIFY(program.ask("iq_start:0;", "iq_stop:0"));
    std::string frame = tci::packHeader([] {
        tci::Header header;
        header.type = tci::Stream::TxAudio;
        header.length = 256;
        return header;
    }());
    frame.append(1024, '\0');
    program.socket.sendBinaryMessage(QByteArray(frame.data(), qsizetype(frame.size())));
    program.socket.sendTextMessage(QStringLiteral("trx:0,true,tci;"));
    QTest::qWait(400);
    QVERIFY(!port.tx);
    QVERIFY(!port.values["tx/tx_tune"].toBool());
    QCOMPARE(port.values["tx/rf_power"].toDouble(), 40.0);
    QCOMPARE(port.values["vfo/rit"].toBool(), false);
    QCOMPARE(port.values["rx/af_mute"].toBool(), false);
    QVERIFY(program.requests.empty()); // never asked for transmit audio
    QVERIFY(program.iq.isEmpty());
    server.stop();
}

// Settings > Darstellung > Memory-Receiver: a port per receiver, which tunes only it.
void TstApp::mainWindowMemoryRxTci() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    app::Radio& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QQuickItem* column = findItem(mainWindow_->window->contentItem(), QStringLiteral("memoryRxColumn"));
    QObject* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    QObject* store = theme->property("store").value<QObject*>();
    QVERIFY(column && store);
    const bool mutedBefore = radio.muted();
    const int shownBefore = store->property("memoryReceivers").toInt();
    const auto cleanup = qScopeGuard([&] {
        radio.setMuted(mutedBefore);
        store->setProperty("memoryReceivers", shownBefore);
        for (int slot = 0; slot < 2; ++slot) {
            radio.setMemoryRxTci(slot, false, 50011 + slot);
            QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, slot), Q_ARG(QVariant, QVariant()));
        }
        QSettings settings;
        for (int number = 1; number <= 2; ++number) {
            settings.remove(QStringLiteral("tci/memory_rx%1_enabled").arg(number));
            settings.remove(QStringLiteral("tci/memory_rx%1_port").arg(number));
        }
    });
    const auto entry = [&radio](int slot, const char* key) {
        return radio.memoryRxTci()[slot].toMap().value(QString::fromLatin1(key));
    };
    const auto holds = [&radio](int slot, const char* key) {
        return radio.memoryReceivers().value(slot).toMap().value(QString::fromLatin1(key));
    };
    const auto put = [&](int slot, const QVariantMap& values) {
        return QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, slot), Q_ARG(QVariant, QVariant(values)));
    };
    store->setProperty("memoryReceivers", 2);
    QTRY_COMPARE(radio.memoryReceivers().size(), 2);
    const double hz = std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0;
    const QVariantMap m{{QStringLiteral("hz"), hz},
                        {QStringLiteral("mode"), QStringLiteral("USB")},
                        {QStringLiteral("filter"), QStringLiteral("fil2")},
                        {QStringLiteral("on"), true}};
    QVERIFY(put(0, m) && put(1, m));
    const double vfo = radio.frequencyHz();
    const QString vfoMode = radio.mode();
    QVERIFY(!entry(0, "running").toBool()); // off unless switched on
    radio.setMuted(true);
    radio.setMemoryRxTci(0, true, 0);
    radio.setMemoryRxTci(1, true, 0);
    QVERIFY(entry(0, "running").toBool() && entry(1, "running").toBool());
    QVERIFY(!radio.memoryRxRead(0)); // nobody there yet, nothing is fetched
    Program one(entry(0, "port").toInt());
    Program two(entry(1, "port").toInt());
    QVERIFY(one.ready() && two.ready());
    QVERIFY(one.lines.contains(QStringLiteral("vfo:0,0,%1").arg(qint64(hz))));
    QVERIFY(one.lines.contains(QStringLiteral("start")));
    // Tuning reaches this receiver and nothing else.
    QVERIFY(one.ask(QStringLiteral("vfo:0,0,%1;").arg(qint64(hz) + 5000),
                    QStringLiteral("vfo:0,0,%1").arg(qint64(hz) + 5000)));
    QCOMPARE(holds(0, "hz").toDouble(), hz + 5000);
    QCOMPARE(holds(1, "hz").toDouble(), hz);
    QVERIFY(one.ask("rx_nr_enable:0,true;", "rx_nr_enable:0,true"));
    QCOMPARE(holds(0, "nr_mode").toString(), QStringLiteral("omlsa"));
    QVERIFY(one.ask("sql_enable:0,true;", "sql_enable:0,true"));
    QVERIFY(one.ask("sql_enable:0,false;", "sql_enable:0,false"));
    // A data mode takes no NR, squelch or filter along.
    QVERIFY(one.ask("modulation:0,digu;", "modulation:0,digu"));
    QCOMPARE(holds(0, "mode").toString(), QStringLiteral("USB-D"));
    QVERIFY(!holds(0, "nr_mode").isValid() && !holds(0, "filter").isValid());
    QVERIFY(one.ask("rx_nr_enable:0,true;", "rx_nr_enable:0,false"));
    QVERIFY(one.ask("modulation:0,wfm;", "modulation:0,digu"));
    QCOMPARE(holds(1, "mode").toString(), QStringLiteral("USB"));
    QCOMPARE(radio.frequencyHz(), vfo);
    QCOMPARE(radio.mode(), vfoMode);
    // The rig follows, and the audio arrives with the speaker muted.
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxSlots().value(0).toMap().value(QStringLiteral("mode")).toString(),
                              QStringLiteral("USB-D"), 5000);
    QVERIFY(one.ask("audio_start:0;", "audio_start:0"));
    QVERIFY(two.ask("audio_start:0;", "audio_start:0"));
    QTRY_VERIFY_WITH_TIMEOUT(one.received.size() > 40 && two.received.size() > 40, 10000);
    // 48 kHz without a gap or a second reader taking a part of it.
    one.received.clear();
    QElapsedTimer clock;
    clock.start();
    QTest::qWait(3000);
    const double seconds = double(one.received.size()) * 1024 / 48'000;
    QVERIFY2(std::abs(seconds - double(clock.elapsed()) / 1000.0) < 0.6, qPrintable(QString::number(seconds)));
    one.socket.sendTextMessage(QStringLiteral("rx_sensors_enable:true,100;"));
    QTRY_VERIFY_WITH_TIMEOUT(one.lines.join(QLatin1Char(' ')).contains(QStringLiteral("rx_sensors:0,")), 5000);
    // The transmitter stays off.
    QVERIFY(one.ask("trx:0,true,tci;", "trx:0,false"));
    QTest::qWait(200);
    QVERIFY(!radio.transmit()->ptt() && !radio.transmit()->onAir());
    // Off: a radio that is switched off; what it held stays.
    one.lines.clear();
    QVERIFY(QMetaObject::invokeMethod(column, "switchOn", Q_ARG(QVariant, 0), Q_ARG(QVariant, false)));
    QTRY_VERIFY(one.lines.contains(QStringLiteral("stop")));
    QVERIFY(!radio.memoryRxRead(0) && radio.memoryRxRead(1));
    // Hidden: its port closes, and opens again with it.
    store->setProperty("memoryReceivers", 1);
    QTRY_VERIFY(!entry(1, "running").toBool());
    QVERIFY(entry(1, "enabled").toBool() && entry(0, "running").toBool());
    QTRY_COMPARE(two.socket.state(), QAbstractSocket::UnconnectedState);
    store->setProperty("memoryReceivers", 2);
    QTRY_VERIFY(entry(1, "running").toBool());
    // A taken port says so.
    radio.setMemoryRxTci(1, true, entry(0, "port").toInt());
    QVERIFY(!entry(1, "running").toBool() && !entry(1, "error").toString().isEmpty());
    radio.setMemoryRxTci(1, false, 50012);
    QVERIFY(entry(1, "error").toString().isEmpty());
}

// The simulated rig: the same path as on the Pluto, without a transmitter.
void TstApp::tciTuneInTheRadio() {
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setTci(true, 0);
    auto program = std::make_unique<Program>(radio.tci().value(QStringLiteral("port")).toInt());
    QVERIFY(program->ready());
    QVERIFY(program->ask("modulation:0,usb;", "modulation:0,usb"));
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
    QTRY_VERIFY(!program->lines.filter(QStringLiteral("rx_filter_band:0,")).isEmpty() ||
                program->ask("rx_filter_band:0;", "rx_filter_band:0,200,2600"));
    const int low = radio.rx().value(QStringLiteral("filter_low")).toInt();
    QVERIFY(program->ask("rx_filter_band:0,0,2400;", QStringLiteral("rx_filter_band:0,%1,2400").arg(low)));
    QCOMPARE(radio.rx().value(QStringLiteral("filter_high")).toInt(), 2400);
    QVERIFY(program->ask("volume:-20;", "volume:-20"));
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 32);
    QVERIFY(program->ask("agc_mode:0,off;", "agc_mode:0,off"));
    QVERIFY(program->ask("agc_gain:0,33;", "agc_gain:0,33"));
    QCOMPARE(radio.rx().value(QStringLiteral("rf_gain")).toInt(), 33);
    program->socket.sendTextMessage(QStringLiteral("rx_sensors_enable:true;tx_sensors_enable:true;"));
    QTRY_VERIFY_WITH_TIMEOUT(!program->lines.filter(QStringLiteral("rx_sensors:0,")).isEmpty(), 30000);
    const auto tuning = [&radio] { return radio.transmit()->settings().value(QStringLiteral("tx_tune")).toBool(); };
    QVERIFY(program->ask("tune:0,true;", "tune:0,true", 5000));
    QVERIFY(tuning());
    QTRY_VERIFY_WITH_TIMEOUT(!program->lines.filter(QStringLiteral("tx_sensors:0,")).isEmpty(), 15000);
    program->socket.close();
    QTRY_VERIFY(!tuning());
    QTRY_VERIFY(!radio.transmit()->onAir());
    radio.setTci(false, app::tci::kDefaultPort);
    QSettings().remove(QStringLiteral("tci"));
    radio.close();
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
    // This rig cannot set the other VFO: no channel 1, split only off; a command without its value and nonsense do no
    // harm.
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
    app::RemoteRig remote(QStringLiteral("127.0.0.1:%1").arg(servicePort).toStdString(), service.token.toStdString(),
                          synthConfig(), {});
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
