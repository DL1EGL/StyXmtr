// tst_app: CW key inputs and MIDI controllers.
#include "tst_app.h"

// The PTT lease for control surfaces - whoever has keyed must check in.
// CW key: \cw_key <0|1> [age in us] goes to the rig with the age; a refusal means
// RPRT -9. When keyed it counts like PTT for the lease.
// An ESP32 CW keyer without hardware: answers QUERY with HELLO and CONFIG, accepts
// SET_CONFIG, sends heartbeats and, on request, edges.
namespace {
struct FakeKeyer {
    std::mutex mutex;
    device::cwkeyer::KeyerConfig config;
    device::cwkeyer::Bytes inbox;
    int setConfigs = 0;
    std::uint16_t seq = 0;
    bool down = false;

    static std::uint32_t micros() {
        return std::uint32_t(
            std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count());
    }
    void push(std::uint8_t type, const device::cwkeyer::Bytes& payload) {
        const auto frame = device::cwkeyer::encodeFrame(type, payload);
        inbox.insert(inbox.end(), frame.begin(), frame.end());
    }
    device::cwkeyer::Bytes keyPayload() const {
        const std::uint32_t t = micros();
        return {std::uint8_t(seq & 0xFF), std::uint8_t(seq >> 8),        std::uint8_t(down ? 1 : 0),
                std::uint8_t(t & 0xFF),   std::uint8_t((t >> 8) & 0xFF), std::uint8_t((t >> 16) & 0xFF),
                std::uint8_t(t >> 24)};
    }
    void key(bool on) {
        std::lock_guard lock(mutex);
        ++seq;
        down = on;
        push(0x02, keyPayload());
    }
};

class FakeKeyerStream : public device::ByteStream {
public:
    explicit FakeKeyerStream(std::shared_ptr<FakeKeyer> keyer) : keyer_(std::move(keyer)) {}
    std::size_t read(std::uint8_t* out, std::size_t max, int timeoutMs) override {
        const auto now = std::chrono::steady_clock::now();
        {
            std::lock_guard lock(keyer_->mutex);
            if (now - lastBeat_ > std::chrono::milliseconds(100)) {
                lastBeat_ = now;
                keyer_->push(0x03, keyer_->keyPayload());
            }
            if (!keyer_->inbox.empty()) {
                const std::size_t n = std::min(max, keyer_->inbox.size());
                std::copy_n(keyer_->inbox.begin(), n, out);
                keyer_->inbox.erase(keyer_->inbox.begin(), keyer_->inbox.begin() + std::ptrdiff_t(n));
                return n;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs));
        return 0;
    }
    void write(const std::vector<std::uint8_t>& bytes) override {
        std::lock_guard lock(keyer_->mutex);
        for (const auto& [type, payload] : decoder_.feed(bytes.data(), bytes.size())) {
            if (type == 0x82) {
                keyer_->push(0x01, {1, 0, 3});
                keyer_->push(0x04, keyer_->config.toBytes());
            } else if (type == 0x81) {
                ++keyer_->setConfigs;
                keyer_->config = *device::cwkeyer::KeyerConfig::fromBytes(payload);
                keyer_->push(0x04, keyer_->config.toBytes());
            }
        }
    }
    std::string port() const override { return "FAKE"; }

private:
    std::shared_ptr<FakeKeyer> keyer_;
    device::cwkeyer::FrameDecoder decoder_;
    std::chrono::steady_clock::time_point lastBeat_{};
};
} // namespace

// The keyer's settings are stored in the INI and in the ESP32. If nothing is in the INI
// yet, the keyer's settings apply; after that it gets the INI on connecting. Values are
// limited, edges go to the CW key.
void TstApp::cwKeyerEinstellung() {
    QSettings().remove(QStringLiteral("cw"));
    const auto cleanup = qScopeGuard([] { QSettings().remove(QStringLiteral("cw")); });
    FakePort rig;
    auto fake = std::make_shared<FakeKeyer>();
    fake->config.wpm = 22;
    fake->config.toneHz = 700;
    const auto factory = [&fake](const std::string&) { return std::make_unique<FakeKeyerStream>(fake); };
    const auto fakeConfig = [&fake] {
        std::lock_guard lock(fake->mutex);
        return fake->config;
    };
    const auto setConfigs = [&fake] {
        std::lock_guard lock(fake->mutex);
        return fake->setConfigs;
    };
    {
        app::CwKeyerInput keyer(rig);
        keyer.setStreamFactory(factory);
        keyer.setPort(QStringLiteral("FAKE"));
        QTRY_VERIFY(keyer.alive());
        QCOMPARE(keyer.openedPort(), QStringLiteral("FAKE"));
        QCOMPARE(keyer.firmware(), QStringLiteral("0.3"));
        // INI empty: StyXmtr adopts what the keyer reports and sends nothing.
        QTRY_COMPARE(keyer.wpm(), 22);
        QCOMPARE(keyer.toneHz(), 700);
        QTRY_VERIFY(keyer.configApplied());
        QCOMPARE(QSettings().value(QStringLiteral("cw/keyer_wpm")).toInt(), 22);
        QCOMPARE(setConfigs(), 0);
        // Changes go immediately to the keyer and into the INI, limited.
        keyer.setWpm(30);
        QTRY_COMPARE(fakeConfig().wpm, 30);
        keyer.setWpm(99);
        QCOMPARE(keyer.wpm(), 60);
        keyer.setMode(QStringLiteral("iambic_a"));
        keyer.setMode(QStringLiteral("quatsch")); // stays
        keyer.setSidetone(false);
        keyer.setVolume(150);
        QTRY_COMPARE(fakeConfig().wpm, 60);
        QTRY_COMPARE(fakeConfig().mode, 1);
        QTRY_VERIFY(!fakeConfig().sidetone);
        QTRY_COMPARE(fakeConfig().volume, 100);
        QTRY_VERIFY(keyer.configApplied());
        QCOMPARE(keyer.mode(), QStringLiteral("iambic_a"));
        QCOMPARE(QSettings().value(QStringLiteral("cw/keyer_mode")).toString(), QStringLiteral("iambic_a"));
        QCOMPARE(QSettings().value(QStringLiteral("cw/keyer_volume")).toInt(), 100);
        // An edge of the keyer reaches the CW key.
        fake->key(true);
        QTRY_VERIFY(keyer.down());
        fake->key(false);
        QTRY_COMPARE(rig.cwKeyCount(), std::size_t(2));
        {
            std::lock_guard lock(rig.cwMutex);
            QVERIFY(rig.cwKeys[0].first && !rig.cwKeys[1].first);
            QVERIFY(rig.cwKeys[0].second >= 0 && rig.cwKeys[0].second < 1'000'000);
        }
        keyer.setPort(QString());
        QVERIFY(!keyer.alive());
    }
    // Restarted, the keyer has something else in the meantime: it gets the INI.
    {
        std::lock_guard lock(fake->mutex);
        fake->config = device::cwkeyer::KeyerConfig();
        fake->setConfigs = 0;
    }
    app::CwKeyerInput keyer(rig);
    QCOMPARE(keyer.wpm(), 60);
    QCOMPARE(keyer.mode(), QStringLiteral("iambic_a"));
    keyer.setStreamFactory(factory);
    keyer.setPort(QStringLiteral("FAKE"));
    QTRY_COMPARE(fakeConfig().wpm, 60);
    QTRY_VERIFY(keyer.configApplied());
    QCOMPARE(fakeConfig().mode, 1);
    QCOMPARE(setConfigs(), 1);
    keyer.setPort(QString());
}

// Paddles on the FTDI without adapter. The test switches the lines, the thread runs the
// keyer with the settings of the ESP32 keyer, the edges arrive with their age at the
// CW key. Unplugged: released.
namespace {
struct FakeLines {
    std::mutex mutex;
    device::ModemLineState state;
    bool gone = false;
    void set(bool cts, bool dsr) {
        std::lock_guard lock(mutex);
        state.cts = cts;
        state.dsr = dsr;
    }
};
class FakeLinesSource : public app::CwPaddleInput::Lines {
public:
    explicit FakeLinesSource(std::shared_ptr<FakeLines> lines) : lines_(std::move(lines)) {}
    device::ModemLineState readAll() override {
        std::lock_guard lock(lines_->mutex);
        if (lines_->gone) {
            throw std::runtime_error("FAKE antwortet nicht mehr");
        }
        return lines_->state;
    }
    bool waitChange(int timeoutMs) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(timeoutMs, 1)));
        return true;
    }
    std::string port() const override { return "FAKE"; }

private:
    std::shared_ptr<FakeLines> lines_;
};
} // namespace

void TstApp::cwPaddleAmFtdi() {
    QSettings().remove(QStringLiteral("cw"));
    const auto cleanup = qScopeGuard([] { QSettings().remove(QStringLiteral("cw")); });
    FakePort rig;
    app::CwKeyerInput keyer(rig);
    keyer.setWpm(30); // dot 40 ms
    keyer.setMode(QStringLiteral("iambic_b"));
    app::CwPaddleInput paddle(rig, keyer);
    auto lines = std::make_shared<FakeLines>();
    paddle.setLinesFactory([&lines](const std::string&) { return std::make_unique<FakeLinesSource>(lines); });
    paddle.setPort(QStringLiteral("FAKE"));
    QCOMPARE(QSettings().value(QStringLiteral("cw/paddle_port")).toString(), QStringLiteral("FAKE"));
    QTRY_COMPARE(paddle.openedPort(), QStringLiteral("FAKE"));
    // Dot paddle 100 ms: dots of 40 ms, pauses 40 ms - two dots (at 0 and 80 ms).
    lines->set(true, false);
    QTest::qWait(100);
    lines->set(false, false);
    QTRY_COMPARE(rig.cwKeyCount(), std::size_t(4));
    QTest::qWait(200);
    QCOMPARE(rig.cwKeyCount(), std::size_t(4));
    {
        std::lock_guard lock(rig.cwMutex);
        for (std::size_t i = 0; i < rig.cwKeys.size(); ++i) {
            QCOMPARE(rig.cwKeys[i].first, i % 2 == 0);
            QVERIFY(rig.cwKeys[i].second >= 0 && rig.cwKeys[i].second < 100'000);
        }
    }
    QTRY_VERIFY(!paddle.down());
    // Dash paddle stays down, then the adapter is gone: the key releases.
    lines->set(false, true);
    QTRY_VERIFY(paddle.dah());
    {
        std::lock_guard lock(lines->mutex);
        lines->gone = true;
    }
    QTRY_VERIFY(!paddle.problem().isEmpty());
    {
        std::lock_guard lock(rig.cwMutex);
        QVERIFY(!rig.cwKeys.back().first);
    }
    QCOMPARE(paddle.openedPort(), QString());
    paddle.setPort(QString());
    QVERIFY(!QSettings().contains(QStringLiteral("cw/paddle_port")));
}

void TstApp::rigctldCwKey() {
    using Clock = app::rigctld::Session::Clock;
    FakePort rig;
    app::rigctld::Session session(rig);
    const auto say = [&session](const char* line) {
        return QString::fromStdString(session.answer(std::string(line) + "\n").value_or("<zu>"));
    };
    QCOMPARE(say("\\cw_key 1 1500"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\cw_key 0"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.cwKeys.size(), std::size_t(2));
    QCOMPARE(rig.cwKeys[0], std::make_pair(true, std::int64_t(1500)));
    QCOMPARE(rig.cwKeys[1], std::make_pair(false, std::int64_t(0)));
    QCOMPARE(say("\\cw_key"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\cw_key 1 -5"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\cw_key x"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\set_ptt_lease 500"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\cw_key 1"), QStringLiteral("RPRT 0\n"));
    QVERIFY(session.keyed());
    QVERIFY(session.leaseExpired(Clock::now() + std::chrono::milliseconds(700)));
    QCOMPARE(say("\\cw_key 0"), QStringLiteral("RPRT 0\n"));
    QVERIFY(!session.keyed());
    rig.cwRefusal = "In USB sendet die PTT.";
    QCOMPARE(say("\\cw_key 1"), QStringLiteral("RPRT -9\n"));
}

void TstApp::rigctldPttLease() {
    using Clock = app::rigctld::Session::Clock;
    FakePort rig;
    app::rigctld::Session session(rig);
    const auto say = [&session](const char* line) {
        return QString::fromStdString(session.answer(std::string(line) + "\n").value_or("<zu>"));
    };
    QCOMPARE(say("\\get_ptt_lease"), QStringLiteral("0\n"));
    QCOMPARE(say("\\set_ptt_lease 50"), QStringLiteral("RPRT -1\n"));    // too short
    QCOMPARE(say("\\set_ptt_lease 20000"), QStringLiteral("RPRT -1\n")); // too long
    QCOMPARE(say("\\set_ptt_lease x"), QStringLiteral("RPRT -1\n"));
    // Without a lease nothing expires.
    QCOMPARE(say("T 1"), QStringLiteral("RPRT 0\n"));
    QVERIFY(!session.leaseExpired(Clock::now() + std::chrono::hours(1)));
    QCOMPARE(say("T 0"), QStringLiteral("RPRT 0\n"));
    // With a lease: expired after 500 ms, \ptt_alive extends it.
    QCOMPARE(say("\\set_ptt_lease 500"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\get_ptt_lease"), QStringLiteral("500\n"));
    QVERIFY(!session.leaseExpired(Clock::now() + std::chrono::seconds(5))); // not keyed
    QCOMPARE(say("T 1"), QStringLiteral("RPRT 0\n"));
    QVERIFY(!session.leaseExpired(Clock::now() + std::chrono::milliseconds(300)));
    QVERIFY(session.leaseExpired(Clock::now() + std::chrono::milliseconds(700)));
    QCOMPARE(say("\\ptt_alive"), QStringLiteral("RPRT 0\n"));
    QVERIFY(!session.leaseExpired(Clock::now() + std::chrono::milliseconds(400)));
    session.released();
    QVERIFY(!session.keyed());
    QVERIFY(!session.leaseExpired(Clock::now() + std::chrono::seconds(5)));
    QCOMPARE(say("\\ptt_alive"), QStringLiteral("RPRT 0\n")); // without keying: nothing to do
    // A control surface reports the step of its last F (fine tuning view).
    QCOMPARE(say("\\tuned_step 10"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.tunedSteps.back(), 10);
    QCOMPARE(say("\\tuned_step 0"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\tuned_step"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(rig.tunedSteps.size(), std::size_t(1));
    // Both in one, over a gap in the receive range: it answers where the VFO is.
    rig.freqHz = 60'000'000;
    QCOMPARE(say("\\turn_vfo 59999900 100"), QStringLiteral("31000000\n"));
    QCOMPARE(rig.tunedSteps.back(), 100);
    QCOMPARE(say("\\turn_vfo 31001000 1000"), QStringLiteral("60000000\n"));
    QCOMPARE(say("\\turn_vfo 60000010 10"), QStringLiteral("60000010\n"));
    QCOMPARE(say("\\turn_vfo 1 10"), QStringLiteral("RPRT -9\n"));
    for (const char* line : {"\\turn_vfo", "\\turn_vfo 60000000", "\\turn_vfo 0 10", "\\turn_vfo 60000000 0"}) {
        QCOMPARE(say(line), QStringLiteral("RPRT -1\n"));
    }
    QCOMPARE(rig.tunedSteps.size(), std::size_t(4));

    // On the Radio over TCP: the connection stands, the control surface is silent -
    // receive.
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setRigctld(true, 0);
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, quint16(radio.rigctld().value(QStringLiteral("port")).toInt()));
    QVERIFY(socket.waitForConnected(3000));
    QCOMPARE(ask(socket, "\\set_ptt_lease 400"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "T 1"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.transmit()->ptt());
    // As long as it checks in, it stays keyed.
    QElapsedTimer held;
    held.start();
    while (held.elapsed() < 1000) {
        QCOMPARE(ask(socket, "\\ptt_alive"), QByteArray("RPRT 0\n"));
        QTest::qWait(150);
        QVERIFY(radio.transmit()->ptt());
    }
    // Then silence: at the latest after lease and tick (400 + 100 ms) it is released.
    QTRY_VERIFY_WITH_TIMEOUT(!radio.transmit()->ptt(), 1500);
    QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
    QCOMPARE(ask(socket, "t"), QByteArray("0\n"));
    radio.setRigctld(false, 4532);
    radio.close();
}

// Read MIDI messages and recognise the counting modes of the encoders.
void TstApp::midiReadsMessagesAndModes() {
    using namespace app::midi;
    const auto note = parse({0x91, 60, 100});
    QVERIFY(note && note->kind == Kind::Note && note->channel == 2 && note->number == 60 && note->pressed);
    QVERIFY(!parse({0x91, 60, 0})->pressed);  // Note On with velocity 0 = release
    QVERIFY(!parse({0x80, 60, 64})->pressed); // Note Off
    const auto cc = parse({0xB0, 7, 65});
    QVERIFY(cc && cc->kind == Kind::Control && cc->number == 7 && cc->value == 65 && cc->channel == 1);
    QCOMPARE(parse({0xE0, 0x7F, 0x7F})->value, 16383);
    QVERIFY(!parse({0xF8}));       // clock: too short and irrelevant
    QVERIFY(!parse({0xC0, 5, 0})); // StyXmtr does not know program change
    QCOMPARE(QString::fromStdString(describe(elementOf(*cc))), QStringLiteral("CC 7, Kanal 1"));

    QCOMPARE(relativeSteps(Mode::TwosComplement, 1), 1);
    QCOMPARE(relativeSteps(Mode::TwosComplement, 127), -1);
    QCOMPARE(relativeSteps(Mode::Offset64, 67), 3);
    QCOMPARE(relativeSteps(Mode::Offset64, 63), -1);
    QCOMPARE(relativeSteps(Mode::SignBit, 2), 2);
    QCOMPARE(relativeSteps(Mode::SignBit, 66), -2);

    // Detection while learning (turned right).
    QCOMPARE(detectMode(Kind::Note, {100}), Mode::Button);
    QCOMPARE(detectMode(Kind::Control, {127}), Mode::Button);
    QCOMPARE(detectMode(Kind::Control, {127, 0}), Mode::Button);
    QCOMPARE(detectMode(Kind::Control, {1, 1, 2, 1}), Mode::TwosComplement);
    QCOMPARE(detectMode(Kind::Control, {65, 65, 66}), Mode::Offset64);
    QCOMPARE(detectMode(Kind::Control, {40, 41, 43, 44}), Mode::Absolute); // steadily rising
    QCOMPARE(detectMode(Kind::Control, {3, 4, 5}), Mode::Absolute);        // also near 0
    QCOMPARE(detectMode(Kind::Control, {66, 67, 68}), Mode::Absolute);     // also near 64
    QCOMPARE(detectMode(Kind::Control, {65}), Mode::Offset64);
    QCOMPARE(detectMode(Kind::PitchBend, {8000}), Mode::Absolute);

    // The selection list: each function has a matching kind, names are unique.
    QSet<QString> ids;
    for (const Function& f : functions()) {
        QVERIFY2(f.button || f.relative || f.absolute, f.id.c_str());
        QVERIFY2(!ids.contains(QString::fromStdString(f.id)), f.id.c_str());
        ids.insert(QString::fromStdString(f.id));
    }
    QVERIFY(ids.contains(QStringLiteral("vfo")) && ids.contains(QStringLiteral("switch:NR")) &&
            ids.contains(QStringLiteral("level:AF")) && ids.contains(QStringLiteral("op:MEM_UP")));
    QVERIFY(!ids.contains(QStringLiteral("level:STRENGTH"))); // read-only
    QVERIFY(!ids.contains(QStringLiteral("op:TO_VFO")));
    QVERIFY(!ids.contains(QStringLiteral("op:MEM_STORE"))); // needs E: a long press on memory:1..10 stores
    QVERIFY(!ids.contains(QStringLiteral("store:1"))); // no function of its own any more
    QVERIFY(ids.contains(QStringLiteral("memory:10")) && ids.contains(QStringLiteral("op:TUNE_TWOTONE")));
}

// Learning and executing at the stub.
void TstApp::midiLearnsAndDrives() {
    using namespace app::midi;
    ControlPort rig;
    rig.values = {{"rx/af_gain", 100}, {"rx/filter", QStringLiteral("fil2")}, {"rx/nr_on", false}, {"radio/step", 10}};
    Engine engine(rig);
    const auto t0 = Clock::now();
    std::vector<Binding> learned;
    engine.onLearned = [&learned](const Binding& b) { learned.push_back(b); };

    // Learning a button: immediately on press.
    engine.learn("switch:NR");
    QVERIFY(engine.learning());
    engine.feed(*parse({0x90, 36, 127}), t0);
    QVERIFY(!engine.learning());
    QCOMPARE(learned.size(), std::size_t(1));
    QCOMPARE(learned[0].mode, Mode::Button);
    QVERIFY(!rig.values["rx/nr_on"].toBool()); // learning does not switch

    // Learning an encoder: collection time, then counting mode.
    engine.learn("level:AF");
    engine.feed(*parse({0xB0, 1, 65}), t0);
    engine.feed(*parse({0xB0, 1, 65}), t0 + std::chrono::milliseconds(50));
    engine.tick(t0 + std::chrono::milliseconds(300));
    QVERIFY(engine.learning()); // collection time not over yet
    engine.tick(t0 + std::chrono::milliseconds(700));
    QVERIFY(!engine.learning());
    QCOMPARE(learned.back().mode, Mode::Offset64);
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 100); // learning sets nothing

    // Executing.
    engine.feed(*parse({0x90, 36, 127}));
    QVERIFY(rig.values["rx/nr_on"].toBool());
    engine.feed(*parse({0x90, 36, 0})); // release does nothing
    QVERIFY(rig.values["rx/nr_on"].toBool());
    engine.feed(*parse({0x90, 36, 127}));
    QVERIFY(!rig.values["rx/nr_on"].toBool());
    engine.feed(*parse({0xB0, 1, 67})); // three notches right: +3 %
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 103);
    engine.feed(*parse({0xB0, 1, 63})); // one to the left
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 102);

    // Absolute fader on the volume: 0..127 over 0..200 %.
    engine.bind({"level:AF", {Kind::Control, 1, 7}, Mode::Absolute});
    engine.feed(*parse({0xB0, 7, 127}));
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 200);
    engine.feed(*parse({0xB0, 7, 0}));
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 0);

    // Selection on a button: one further, cycling.
    engine.bind({"level:FILTER", {Kind::Note, 1, 40}, Mode::Button});
    engine.feed(*parse({0x90, 40, 127}));
    QCOMPARE(rig.values["rx/filter"].toString(), QStringLiteral("fil3"));
    engine.feed(*parse({0x90, 40, 127}));
    QCOMPARE(rig.values["rx/filter"].toString(), QStringLiteral("fil0"));

    // Buttons and VFO.
    engine.bind({"op:XCHG", {Kind::Note, 1, 41}, Mode::Button});
    engine.bind({"vfo", {Kind::Control, 1, 2}, Mode::TwosComplement});
    engine.bind({"voice:2", {Kind::Note, 1, 42}, Mode::Button});
    engine.bind({"step:1000", {Kind::Note, 1, 43}, Mode::Button});
    engine.bind({"op:AF_UP", {Kind::Note, 1, 45}, Mode::Button});
    rig.acted.clear();
    engine.feed(*parse({0x90, 41, 127}));
    engine.feed(*parse({0xB0, 2, 2}));
    engine.feed(*parse({0xB0, 2, 127}));
    engine.feed(*parse({0x90, 42, 127}));
    engine.feed(*parse({0x80, 42, 0})); // voice keyer plays on release
    engine.feed(*parse({0x90, 43, 127}));
    engine.feed(*parse({0x90, 45, 127}));
    const std::vector<std::string> expected = {"vfo_swap",  "tune_up",      "tune_up",
                                               "tune_down", "keyer_play 2", "af_up"};
    QCOMPARE(rig.acted, expected);
    QCOMPARE(rig.values["radio/step"].toInt(), 1000);

    // An element moves instead of being bound twice.
    const std::size_t before = engine.bindings().size();
    engine.bind({"switch:NR", {Kind::Note, 1, 41}, Mode::Button});
    QCOMPARE(engine.bindings().size(), before);
    // Unbound elements do nothing.
    rig.acted.clear();
    engine.feed(*parse({0x90, 99, 127}));
    QVERIFY(rig.acted.empty());
}

// On the Radio: messages via Midi::inject reach the emulated transponder.
void TstApp::midiDrivesTheRadio() {
    QSettings().remove(QStringLiteral("midi"));
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Midi* midi = radio.midi();
    QVERIFY(midi != nullptr);
    QVERIFY(midi->functions().size() > 50);
    // Every fixed name of the list and every group is translatable.
    for (const app::midi::Function& f : app::midi::functions()) {
        const bool composite = f.id.rfind("step:", 0) == 0 || f.id.rfind("mode:", 0) == 0 ||
                               f.id.rfind("memory:", 0) == 0 ||
                               f.id.rfind("mr", 0) == 0 || (f.id.rfind("voice:", 0) == 0 && f.id != "voice:stop") ||
                               (f.id.rfind("level:EQ_", 0) == 0 && f.id != "level:EQ_LOWCUT");
        QVERIFY2(composite || app::Midi::translatable(QString::fromStdString(f.label)), f.label.c_str());
        QVERIFY2(app::Midi::translatable(QString::fromStdString(f.group)), f.group.c_str());
    }
    QCOMPARE(app::Midi::describe({app::midi::Kind::Control, 2, 7}), QStringLiteral("CC 7, Kanal 2"));

    midi->learn(QStringLiteral("switch:ANF"));
    QCOMPARE(midi->learning(), QStringLiteral("switch:ANF"));
    const bool anfBefore = radio.rx().value(QStringLiteral("auto_notch")).toBool();
    midi->inject(0x90, 50, 100);
    QCOMPARE(midi->learning(), QString());
    QCOMPARE(midi->lastMessage(), QStringLiteral("Note 50, Kanal 1, Wert 100"));
    QCOMPARE(radio.rx().value(QStringLiteral("auto_notch")).toBool(), anfBefore); // learning does not switch
    QCOMPARE(midi->bindings().size(), 1);
    QCOMPARE(midi->bindings()[0].toMap().value(QStringLiteral("mode")).toString(), QStringLiteral("button"));

    midi->inject(0x90, 50, 100);
    QCOMPARE(radio.rx().value(QStringLiteral("auto_notch")).toBool(), !anfBefore);
    midi->inject(0x80, 50, 0);
    midi->inject(0x90, 50, 100);
    QCOMPARE(radio.rx().value(QStringLiteral("auto_notch")).toBool(), anfBefore);

    // Learn an encoder on the VFO (two's complement) and tune.
    midi->learn(QStringLiteral("vfo"));
    midi->inject(0xB0, 16, 1);
    midi->inject(0xB0, 16, 1);
    QTRY_COMPARE_WITH_TIMEOUT(midi->learning(), QString(), 3000);
    QCOMPARE(midi->bindings()[1].toMap().value(QStringLiteral("mode")).toString(), QStringLiteral("twos"));
    radio.setStepHz(100);
    const double before = radio.frequencyHz();
    midi->inject(0xB0, 16, 3);
    QCOMPARE(radio.frequencyHz(), std::floor(before / 100.0) * 100.0 + 300.0);

    radio.close();

    // Remembered: a new Midi object reads the bindings again.
    ControlPort rig;
    app::Midi again(rig);
    QCOMPARE(again.bindings().size(), 2);
    QCOMPARE(again.bindings()[1].toMap().value(QStringLiteral("element")).toString(), QStringLiteral("CC 16, Kanal 1"));
    again.setMode(1, QStringLiteral("signbit"));
    again.remove(0);
    app::Midi third(rig);
    QCOMPARE(third.bindings().size(), 1);
    QCOMPARE(third.bindings()[0].toMap().value(QStringLiteral("mode")).toString(), QStringLiteral("signbit"));
    // A button offers only "Taste", an encoder on the VFO no button.
    QVERIFY(
        !third.bindings()[0].toMap().value(QStringLiteral("modes")).toStringList().contains(QStringLiteral("button")));
    QSettings().remove(QStringLiteral("midi"));
}

// VFO-DYN, VFO with its own step, repeat while held, long press on memory buttons, PTT
// only while held - with given times.
void TstApp::midiHoldsAndTunes() {
    using namespace app::midi;
    using std::chrono::milliseconds;
    QCOMPARE(Engine::nextStepSize(10, true), 100);
    QCOMPARE(Engine::nextStepSize(10, false), 1);
    QCOMPARE(Engine::nextStepSize(1, false), 1);
    QCOMPARE(Engine::nextStepSize(100'000'000, true), 100'000'000);
    QCOMPARE(Engine::tuneTarget(145'000'050, 1, 100), std::int64_t(145'000'100));
    QCOMPARE(Engine::tuneTarget(145'000'050, -2, 100), std::int64_t(144'999'900));

    ControlPort rig;
    rig.freqHz = 145'000'000;
    rig.values = {{"radio/step", 100}};
    Engine engine(rig);
    engine.bind({"vfo_dyn", {Kind::Control, 1, 3}, Mode::TwosComplement});
    engine.bind({"vfo", {Kind::Control, 1, 4}, Mode::TwosComplement});
    auto t = Clock::now();

    // VFO-DYN: slowly 1 Hz per notch, the underscore in StyXmtr at 1 Hz.
    engine.feed(*parse({0xB0, 3, 1}), t);
    QCOMPARE(rig.freqHz, std::int64_t(145'000'001));
    QCOMPARE(rig.values["radio/step"].toInt(), 1);
    // Reported as a turn by its step (fine tuning view in StyXmtr).
    QCOMPARE(rig.tunedSteps.back(), 1);
    QCOMPARE(engine.dynStepHz(), 1);
    // Cranked fast (one notch every 5 ms): via 10 and 100 Hz up to 1 kHz.
    for (int i = 1; i <= 20; ++i) {
        engine.feed(*parse({0xB0, 3, 1}), t + milliseconds(5 * i));
    }
    QCOMPARE(engine.dynStepHz(), 1000);
    QCOMPARE(rig.freqHz % 1000, std::int64_t(0));
    // Turned back: immediately 1 Hz again.
    t += milliseconds(105);
    engine.feed(*parse({0xB0, 3, 127}), t);
    QCOMPARE(engine.dynStepHz(), 1);
    // Fast, then pause: very fine again.
    for (int i = 1; i <= 20; ++i) {
        engine.feed(*parse({0xB0, 3, 1}), t + milliseconds(5 * i));
    }
    QVERIFY(engine.dynStepHz() > 1);
    t += milliseconds(100 + 500);
    const std::int64_t before = rig.freqHz;
    engine.feed(*parse({0xB0, 3, 1}), t);
    QCOMPARE(engine.dynStepHz(), 1);
    QCOMPARE(rig.freqHz, before + 1);

    // VFO tunes with its remembered step (100 Hz), not with 1 Hz.
    rig.acted.clear();
    engine.feed(*parse({0xB0, 4, 2}), t);
    QCOMPARE(rig.values["radio/step"].toInt(), 100);
    QCOMPARE(rig.acted, (std::vector<std::string>{"tune_up", "tune_up"}));

    // VFO STEP UP held: immediately, from 0.5 s every 0.4 s, release ends it.
    engine.bind({"stepsize:up", {Kind::Note, 1, 60}, Mode::Button});
    engine.bind({"stepsize:down", {Kind::Note, 1, 61}, Mode::Button});
    t += milliseconds(1000);
    engine.feed(*parse({0x90, 60, 127}), t);
    QCOMPARE(rig.values["radio/step"].toInt(), 1000);
    engine.tick(t + milliseconds(300));
    QCOMPARE(rig.values["radio/step"].toInt(), 1000);
    engine.tick(t + milliseconds(500));
    QCOMPARE(rig.values["radio/step"].toInt(), 10'000);
    engine.tick(t + milliseconds(700));
    QCOMPARE(rig.values["radio/step"].toInt(), 10'000);
    engine.tick(t + milliseconds(900));
    QCOMPARE(rig.values["radio/step"].toInt(), 100'000);
    engine.feed(*parse({0x80, 60, 0}), t + milliseconds(950));
    engine.tick(t + milliseconds(2000));
    QCOMPARE(rig.values["radio/step"].toInt(), 100'000);
    engine.feed(*parse({0x90, 61, 127}), t + milliseconds(2000));
    engine.feed(*parse({0x80, 61, 0}), t + milliseconds(2100));
    QCOMPARE(rig.values["radio/step"].toInt(), 10'000);
    // VFO adopts the new step.
    rig.acted.clear();
    engine.feed(*parse({0xB0, 4, 1}), t + milliseconds(2200));
    QCOMPARE(rig.acted, std::vector<std::string>{"tune_up"});

    // Step up as a button (CC 127/0): every 0.1 s while held.
    engine.bind({"op:UP", {Kind::Control, 1, 20}, Mode::Button});
    t += milliseconds(3000);
    rig.acted.clear();
    engine.feed(*parse({0xB0, 20, 127}), t);
    for (int ms = 20; ms <= 800; ms += 20) {
        engine.tick(t + milliseconds(ms));
    }
    engine.feed(*parse({0xB0, 20, 0}), t + milliseconds(810));
    engine.tick(t + milliseconds(1500));
    // 1 on press, then at 500, 600, 700, 800 ms.
    QCOMPARE(rig.acted.size(), std::size_t(5));
    // Button without repeat: once.
    engine.bind({"op:XCHG", {Kind::Note, 1, 21}, Mode::Button});
    rig.acted.clear();
    engine.feed(*parse({0x90, 21, 127}), t);
    engine.tick(t + milliseconds(1500));
    engine.feed(*parse({0x80, 21, 0}), t + milliseconds(1600));
    QCOMPARE(rig.acted, std::vector<std::string>{"vfo_swap"});

    // Memory button: short = recall on release, long = store.
    engine.bind({"memory:4", {Kind::Note, 1, 30}, Mode::Button});
    t += milliseconds(5000);
    rig.acted.clear();
    engine.feed(*parse({0x90, 30, 127}), t);
    QVERIFY(rig.acted.empty());
    engine.tick(t + milliseconds(200));
    engine.feed(*parse({0x80, 30, 0}), t + milliseconds(250));
    QCOMPARE(rig.acted, std::vector<std::string>{"memory_recall 4"});
    rig.acted.clear();
    engine.feed(*parse({0x90, 30, 127}), t + milliseconds(1000));
    engine.tick(t + milliseconds(1400));
    QVERIFY(rig.acted.empty());
    engine.tick(t + milliseconds(1520));
    engine.tick(t + milliseconds(1600));
    engine.feed(*parse({0x80, 30, 0}), t + milliseconds(1700));
    QCOMPARE(rig.acted, std::vector<std::string>{"memory_store 4"});

    // Voice keyer M3: short = play, long = record, the next press during recording stops it
    // immediately.
    engine.bind({"voice:3", {Kind::Note, 1, 31}, Mode::Button});
    t += milliseconds(5000);
    rig.acted.clear();
    engine.feed(*parse({0x90, 31, 127}), t);
    engine.feed(*parse({0x80, 31, 0}), t + milliseconds(200));
    QCOMPARE(rig.acted, std::vector<std::string>{"keyer_play 3"});
    rig.acted.clear();
    engine.feed(*parse({0x90, 31, 127}), t + milliseconds(1000));
    engine.tick(t + milliseconds(1550));
    engine.feed(*parse({0x80, 31, 0}), t + milliseconds(1700));
    QCOMPARE(rig.acted, std::vector<std::string>{"keyer_record 3"});
    rig.values["keyer/recording"] = 3; // is recording now
    rig.acted.clear();
    engine.feed(*parse({0x90, 31, 127}), t + milliseconds(5000));
    QCOMPARE(rig.acted, std::vector<std::string>{"keyer_record 3"}); // immediately: recording ends
    engine.tick(t + milliseconds(5600));
    engine.feed(*parse({0x80, 31, 0}), t + milliseconds(5700));
    QCOMPARE(rig.acted.size(), std::size_t(1)); // holding and releasing do nothing any more
    rig.values.erase("keyer/recording");

    // Memory receiver MR2: short switches it on release, half a second stores the
    // VFO once and does not switch; audio and MR > VFO act on the press.
    engine.bind({"mr:2", {Kind::Note, 1, 32}, Mode::Button});
    engine.bind({"mr_audio:2", {Kind::Note, 1, 35}, Mode::Button});
    engine.bind({"mr_recall:2", {Kind::Note, 1, 34}, Mode::Button});
    t += milliseconds(9000);
    rig.acted.clear();
    engine.feed(*parse({0x90, 32, 127}), t);
    QVERIFY(rig.acted.empty());
    engine.feed(*parse({0x80, 32, 0}), t + milliseconds(200));
    QCOMPARE(rig.acted, std::vector<std::string>{"mr_toggle 2"});
    engine.feed(*parse({0x90, 32, 127}), t + milliseconds(1000));
    engine.tick(t + milliseconds(1550));
    engine.tick(t + milliseconds(2500)); // still held: nothing more
    engine.feed(*parse({0x80, 32, 0}), t + milliseconds(2600));
    engine.feed(*parse({0x90, 35, 127}), t + milliseconds(2700));
    engine.feed(*parse({0x90, 34, 127}), t + milliseconds(2800));
    QCOMPARE(rig.acted, (std::vector<std::string>{"mr_toggle 2", "mr_store 2", "mr_audio 2", "mr_recall 2"}));
    QVERIFY(app::midi::findFunction("mr_store:2") == nullptr); // no function of its own any more

    // PTT: only while held.
    engine.bind({"ptt_hold", {Kind::Note, 1, 70}, Mode::Button});
    t += milliseconds(5000);
    engine.feed(*parse({0x90, 70, 127}), t);
    QVERIFY(rig.tx && engine.pttHeld());
    engine.tick(t + milliseconds(1000));
    QVERIFY(rig.tx);
    engine.feed(*parse({0x90, 70, 0}), t + milliseconds(1500)); // Note On with velocity 0 = release
    QVERIFY(!rig.tx && !engine.pttHeld());
    // Release never comes: back after the maximum transmit time (factory 5 minutes).
    QCOMPARE(engine.pttMax(), std::chrono::seconds(300));
    engine.feed(*parse({0x90, 70, 127}), t + milliseconds(2000));
    engine.tick(t + milliseconds(2000) + std::chrono::seconds(299));
    QVERIFY(rig.tx);
    engine.tick(t + milliseconds(2000) + std::chrono::seconds(300));
    QVERIFY(!rig.tx && engine.pttTimedOut());
    // A late release does nothing any more, the next press transmits again.
    engine.feed(*parse({0x80, 70, 0}), t + std::chrono::seconds(310));
    QVERIFY(!rig.tx);
    engine.feed(*parse({0x90, 70, 127}), t + std::chrono::seconds(311));
    QVERIFY(rig.tx && !engine.pttTimedOut());
    // Device gone: everything released.
    engine.releaseAll();
    QVERIFY(!rig.tx);
    // Learning never transmits, not even a PTT that is still held.
    engine.feed(*parse({0x90, 70, 127}), t + std::chrono::seconds(320));
    QVERIFY(rig.tx);
    engine.learn("switch:NR");
    QVERIFY(!rig.tx);
    engine.cancelLearn();

    // Latching PTT: first press transmits, second receives; release does nothing.
    // The same maximum transmit time as holding; 0 = none of its own.
    rig.tx = false;
    engine.bind({"ptt_toggle", {Kind::Note, 1, 71}, Mode::Button});
    t += std::chrono::seconds(400);
    engine.feed(*parse({0x90, 71, 127}), t);
    engine.feed(*parse({0x80, 71, 0}), t + milliseconds(100));
    QVERIFY(rig.tx && !engine.pttTimedOut());
    QVERIFY(engine.pttActive() && !engine.pttHeld()); // latched counts for the PTT button's count
    engine.tick(t + std::chrono::seconds(299));
    QVERIFY(rig.tx);
    engine.tick(t + std::chrono::seconds(300));
    QVERIFY(!rig.tx && engine.pttTimedOut());
    QVERIFY(!engine.pttActive());
    t += std::chrono::seconds(310);
    engine.setPttMax(std::chrono::seconds(0));
    engine.feed(*parse({0x90, 71, 127}), t);
    engine.feed(*parse({0x80, 71, 0}), t + milliseconds(100));
    QVERIFY(rig.tx && !engine.pttTimedOut());
    engine.tick(t + std::chrono::seconds(150));
    QVERIFY(rig.tx && !engine.pttTimedOut());
    engine.feed(*parse({0x90, 71, 127}), t + std::chrono::seconds(151));
    engine.feed(*parse({0x80, 71, 0}), t + std::chrono::seconds(151) + milliseconds(100));
    QVERIFY(!rig.tx);
    // Keyed elsewhere (PTT button in StyXmtr): a press goes to receive.
    rig.tx = true;
    engine.feed(*parse({0x90, 71, 127}), t + std::chrono::seconds(160));
    QVERIFY(!rig.tx);
    // Device gone while latched: receive.
    engine.feed(*parse({0x90, 71, 127}), t + std::chrono::seconds(170));
    QVERIFY(rig.tx);
    // The rig switches off by itself (TX guard after 900 s): the next press keys
    // immediately instead of only clearing the flag.
    engine.tick(t + std::chrono::seconds(171));
    rig.tx = false;
    engine.tick(t + std::chrono::seconds(172));
    engine.feed(*parse({0x80, 71, 0}), t + std::chrono::seconds(173));
    engine.feed(*parse({0x90, 71, 127}), t + std::chrono::seconds(174));
    QVERIFY(rig.tx);
    engine.releaseAll();
    QVERIFY(!rig.tx);
}

// LEDs and LED rings. Buttons 127/0 on the same note or the same CC, sliders the level;
// only changes, a moved slider gets nothing for 300 ms.
void TstApp::midiLightsTheController() {
    using namespace app::midi;
    using Bytes = std::vector<unsigned char>;
    using std::chrono::milliseconds;
    ControlPort rig;
    rig.values = {{"rx/nr_on", false},
                  {"radio/mode", QStringLiteral("USB")},
                  {"vfo/vfo", QStringLiteral("a")},
                  {"memory/active", 0},
                  {"keyer/playing", 0},
                  {"keyer/recording", 0},
                  {"radio/step", 100},
                  {"rx/af_gain", 100},
                  {"beacon/pinned", false},
                  {"tx/tx_tune", false},
                  {"tx/tx_tune_signal", QStringLiteral("twotone")}};
    Engine engine(rig);
    engine.bind({"switch:NR", {Kind::Note, 1, 36}, Mode::Button});
    engine.bind({"mode:USB", {Kind::Note, 1, 37}, Mode::Button});
    engine.bind({"mode:LSB", {Kind::Note, 1, 38}, Mode::Button});
    engine.bind({"vfo:B", {Kind::Note, 1, 39}, Mode::Button});
    engine.bind({"memory:2", {Kind::Note, 1, 40}, Mode::Button});
    engine.bind({"voice:3", {Kind::Control, 1, 41}, Mode::Button});
    engine.bind({"ptt_hold", {Kind::Note, 1, 42}, Mode::Button});
    engine.bind({"op:UP", {Kind::Note, 1, 43}, Mode::Button});
    engine.bind({"step:100", {Kind::Note, 1, 44}, Mode::Button});
    engine.bind({"op:BEACON_AUTO", {Kind::Note, 1, 45}, Mode::Button});
    engine.bind({"op:TUNE_TWOTONE", {Kind::Note, 1, 46}, Mode::Button});
    engine.bind({"level:AF", {Kind::Control, 1, 7}, Mode::Offset64});
    engine.bind({"level:AF", {Kind::PitchBend, 2, 0}, Mode::Absolute});
    engine.bind({"vfo", {Kind::Control, 1, 2}, Mode::TwosComplement});
    const auto has = [](const std::vector<Bytes>& out, const Bytes& bytes) {
        return std::find(out.begin(), out.end(), bytes) != out.end();
    };
    auto t = Clock::now();

    std::vector<Bytes> out = engine.feedback(t);
    QCOMPARE(out.size(), std::size_t(12)); // without step up and VFO
    QVERIFY(has(out, {0x90, 36, 0}));
    QVERIFY(has(out, {0x90, 37, 127}));
    QVERIFY(has(out, {0x90, 38, 0}));
    QVERIFY(has(out, {0x90, 39, 0}));
    QVERIFY(has(out, {0x90, 40, 0}));
    QVERIFY(has(out, {0xB0, 41, 0}));
    QVERIFY(has(out, {0x90, 42, 0}));
    QVERIFY(has(out, {0x90, 44, 127}));
    QVERIFY(has(out, {0x90, 45, 127}));
    QVERIFY(has(out, {0x90, 46, 0}));
    QVERIFY(has(out, {0xB0, 7, 64}));    // 100 of 200 %
    QVERIFY(has(out, {0xE1, 0, 64}));    // pitch bend centre, channel 2
    QVERIFY(engine.feedback(t).empty()); // nothing changed

    // States change: only what changed goes out.
    rig.values["rx/nr_on"] = true;
    rig.values["memory/active"] = 2;
    rig.values["tx/tx_tune"] = true;
    rig.values["beacon/pinned"] = true;
    out = engine.feedback(t);
    QCOMPARE(out.size(), std::size_t(4));
    QVERIFY(has(out, {0x90, 36, 127}));
    QVERIFY(has(out, {0x90, 40, 127}));
    QVERIFY(has(out, {0x90, 46, 127}));
    QVERIFY(has(out, {0x90, 45, 0}));
    rig.values["keyer/recording"] = 3;
    rig.values["vfo/vfo"] = QStringLiteral("b");
    out = engine.feedback(t);
    QVERIFY(has(out, {0xB0, 41, 127}) && has(out, {0x90, 39, 127}));

    // PTT lights up as long as transmitting; a button lights up immediately.
    engine.feed(*parse({0x90, 42, 127}), t);
    QVERIFY(has(engine.feedback(t), {0x90, 42, 127}));
    engine.feed(*parse({0x90, 42, 0}), t);
    QVERIFY(has(engine.feedback(t), {0x90, 42, 0}));

    // Encoder turned: its ring is silent for 300 ms, the fader follows immediately.
    engine.feed(*parse({0xB0, 7, 74}), t); // ten notches: 110 %
    QCOMPARE(rig.values["rx/af_gain"].toInt(), 110);
    out = engine.feedback(t + milliseconds(100));
    QCOMPARE(out.size(), std::size_t(1));
    QVERIFY(has(out, {0xE1, 51, 70})); // 110/200 * 16383 = 9011
    out = engine.feedback(t + milliseconds(400));
    QVERIFY(has(out, {0xB0, 7, 70})); // 110/200 * 127 = 69.85
    // Adjusted with the mouse in StyXmtr: ring and fader follow.
    rig.values["rx/af_gain"] = 200;
    out = engine.feedback(t + milliseconds(500));
    QVERIFY(has(out, {0xB0, 7, 127}) && has(out, {0xE1, 0x7F, 0x7F}));

    // Step button follows VFO STEP; a newly opened output gets everything.
    rig.values["radio/step"] = 1000;
    QVERIFY(has(engine.feedback(t + milliseconds(500)), {0x90, 44, 0}));
    engine.resetFeedback();
    QCOMPARE(engine.feedback(t + milliseconds(600)).size(), std::size_t(12));
    QCOMPARE(Engine::bytesOf({Kind::Control, 16, 5}, 1), (Bytes{0xBF, 5, 1}));
}

// Read and write templates, select by device name; the bundled ones are valid; own
// ones live in ~/StyXmtr/midi.
void TstApp::midiTemplates() {
    using namespace app::midi;
    std::string why;
    QVERIFY(!parseTemplate("kein json", &why) && !why.empty());
    QVERIFY(!parseTemplate(R"({"map": []})", &why)); // without a name
    const std::optional<Template> tpl = parseTemplate(R"({
        "name": "Probe", "match": "probe ctl", "encoder": "offset64", "on": 1,
        "map": [
          {"function": "vfo_dyn", "cc": 1, "channel": 2},
          {"function": "level:AF", "cc": 2, "mode": "absolute"},
          {"function": "switch:NR", "note": 8},
          {"function": "memory:1", "cc": 40},
          {"function": "level:AF", "pitch": 0, "channel": 3},
          {"function": "gibt_es_nicht", "note": 9},
          {"function": "switch:NR", "note": 10, "mode": "absolute"},
          {"function": "vfo", "note": 11},
          {"function": "op:UP", "cc": 200}
        ]})");
    QVERIFY(tpl);
    QCOMPARE(tpl->name, std::string("Probe"));
    QCOMPARE(tpl->onValue, 1);
    QCOMPARE(tpl->bindings.size(), std::size_t(5)); // four unusable ones skipped
    QCOMPARE(tpl->bindings[0].mode, Mode::Offset64); // counting mode of the template
    QCOMPARE(tpl->bindings[0].element.channel, 2);
    QCOMPARE(tpl->bindings[1].mode, Mode::Absolute);
    QCOMPARE(tpl->bindings[2].mode, Mode::Button);
    QCOMPARE(tpl->bindings[3].mode, Mode::Button); // CC on a button function
    QCOMPARE(tpl->bindings[4].element.kind, Kind::PitchBend);
    // There and back unchanged.
    const std::optional<Template> again = parseTemplate(templateJson(*tpl));
    QVERIFY(again);
    QCOMPARE(again->bindings.size(), tpl->bindings.size());
    for (std::size_t i = 0; i < tpl->bindings.size(); ++i) {
        QCOMPARE(again->bindings[i].function, tpl->bindings[i].function);
        QVERIFY(again->bindings[i].element == tpl->bindings[i].element);
        QCOMPARE(again->bindings[i].mode, tpl->bindings[i].mode);
    }
    QCOMPARE(again->match, std::string("probe ctl"));
    const std::vector<Template> list = {*tpl};
    QVERIFY(matchTemplate(list, "PROBE CTL 1") != nullptr);
    QVERIFY(matchTemplate(list, "anderes Geraet") == nullptr);

    // The bundled ones: every entry valid (otherwise it would silently drop out).
    for (const char* name : {":/midi/behringer_xtouch_mini.json", ":/midi/korg_nanokontrol2.json"}) {
        QFile file(QString::fromLatin1(name));
        QVERIFY2(file.open(QIODevice::ReadOnly), name);
        const QByteArray json = file.readAll();
        const std::optional<Template> builtIn = parseTemplate(json.toStdString(), &why);
        QVERIFY2(builtIn, why.c_str());
        const int entries = int(QJsonDocument::fromJson(json).object().value(QStringLiteral("map")).toArray().size());
        QCOMPARE(int(builtIn->bindings.size()), entries);
        QVERIFY(builtIn->name.find("ungeprüft") != std::string::npos);
    }

    // On the Midi object: list, apply, save own ones - in a test folder.
    QTemporaryDir home;
    const QByteArray saved = qgetenv("STYXMTR_HOME");
    qputenv("STYXMTR_HOME", home.path().toLocal8Bit());
    QSettings().remove(QStringLiteral("midi"));
    {
        ControlPort rig;
        app::Midi midi(rig);
        QVERIFY(midi.templates().contains(QStringLiteral("Behringer X-Touch Mini (ungeprüft)")));
        QVERIFY(midi.templates().contains(QStringLiteral("Korg nanoKONTROL2 (ungeprüft)")));
        // Language change: function list and bindings are reported anew.
        QSignalSpy functionsSpy(&midi, &app::Midi::functionsChanged);
        QEvent languageChange(QEvent::LanguageChange);
        QCoreApplication::sendEvent(QCoreApplication::instance(), &languageChange);
        QCOMPARE(functionsSpy.count(), 1);
        QVERIFY(!midi.applyTemplate(QStringLiteral("gibt es nicht")));
        QVERIFY(midi.applyTemplate(QStringLiteral("Korg nanoKONTROL2 (ungeprüft)")));
        QCOMPARE(midi.templateName(), QStringLiteral("Korg nanoKONTROL2 (ungeprüft)"));
        QVERIFY(midi.bindings().size() > 40);
        QCOMPARE(midi.engine().onValue(), 127);
        QVERIFY(midi.applyTemplate(QStringLiteral("Behringer X-Touch Mini (ungeprüft)")));
        QCOMPARE(midi.engine().onValue(), 1);
        // LED on with 1 instead of 127 (X-Touch Mini).
        rig.values = {{"rx/nr_on", true}};
        const auto out = midi.engine().feedback();
        QVERIFY(std::find(out.begin(), out.end(), std::vector<unsigned char>{0x9A, 2, 1}) != out.end());

        midi.remove(0);
        QCOMPARE(midi.saveTemplate(QStringLiteral("  ")), QStringLiteral("Bitte einen Namen angeben."));
        QCOMPARE(midi.saveTemplate(QStringLiteral("Mein Pult/1")), QString());
        QVERIFY(QFile::exists(QDir(app::Midi::templateFolder()).filePath(QStringLiteral("Mein_Pult_1.json"))));
        QVERIFY(midi.templates().contains(QStringLiteral("Mein Pult/1")));
        QCOMPARE(midi.templateName(), QStringLiteral("Mein Pult/1"));
    }
    {
        // Remembered: template, LED value and the changed binding.
        ControlPort rig;
        app::Midi midi(rig);
        QCOMPARE(midi.templateName(), QStringLiteral("Mein Pult/1"));
        QCOMPARE(midi.engine().onValue(), 1);
        const int count = midi.bindings().size();
        QVERIFY(midi.applyTemplate(QStringLiteral("Mein Pult/1")));
        QCOMPARE(midi.bindings().size(), count);
        // Nothing bound and a matching device: the template comes by itself - matchTemplate
        // above checks that; without a device it cannot be reproduced here.
    }
    QSettings().remove(QStringLiteral("midi"));
    if (saved.isEmpty()) {
        qunsetenv("STYXMTR_HOME");
    } else {
        qputenv("STYXMTR_HOME", saved);
    }
}
