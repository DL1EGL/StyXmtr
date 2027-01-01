// tst_app: Remote rig over the network and the rigctld output.
#include "tst_app.h"

#include <random>

#include "app/aux_feed.h"

namespace {
// A rig that only records the transmit audio that arrives.
class CaptureRig : public app::RigClient {
public:
    std::string sent;
    void open() override {}
    wire::Value call(const std::string&, std::vector<wire::Value> = {}) override { return {}; }
    wire::Value get(const std::string&) override { return {}; }
    bool has(const std::string& name) const override { return name == "set_tx"; }
    std::string readAudio(double) override { return {}; }
    void writeTx(const std::string& pcm, int) override { sent += pcm; }
    void close() override {}
};

double rmsDb(const std::string& pcm, std::size_t skip) {
    double sum = 0.0;
    std::size_t n = 0;
    for (std::size_t i = 2 * skip; i + 1 < pcm.size(); i += 2) {
        const auto v = std::int16_t(std::uint16_t(std::uint8_t(pcm[i])) |
                                    (std::uint16_t(std::uint8_t(pcm[i + 1])) << 8));
        sum += double(v) * double(v);
        ++n;
    }
    return 10.0 * std::log10(std::max(sum / double(std::max<std::size_t>(n, 1)), 1e-12));
}
} // namespace

// Bug: "EQ on or off makes no difference". The audio goes through the real chain from
// Transmit to writeTx: with the user's curve (+7 dB at 1.1 kHz) a 1.1 kHz tone must
// arrive about 7 dB louder.
void TstApp::micEqReachesTheRig() {
    QSettings().remove(QStringLiteral("mic"));
    const auto tone = [](std::size_t t) {
        return std::int16_t(3000.0 * std::sin(2.0 * std::numbers::pi * 1100.0 * double(t) / 16000.0));
    };
    // The same tone as a voice keyer recording (memory 3): playback must run through the
    // same chain as the microphone.
    const auto folder = std::filesystem::path(app::voiceKeyerFolder().toStdWString());
    std::vector<std::int16_t> recording(3 * 16000);
    for (std::size_t i = 0; i < recording.size(); ++i) {
        recording[i] = tone(i);
    }
    QVERIFY(app::VoiceKeyer::writeWav(folder / "m3.wav", recording));
    const auto measure = [&tone](bool eqOn, bool data, bool keyer) {
        app::Transmit tx(true, true, true);
        CaptureRig rig;
        tx.attach(&rig, nullptr);
        tx.setEqOn(eqOn);
        const double gains[] = {0, 0, 0, 0, 0, 2, 6, 7, 4.5, 6.5, 6.5};
        for (int band = 0; band < 11; ++band) {
            tx.setEqGain(band, gains[band]);
        }
        tx.setDataMode(data);
        if (keyer) {
            tx.keyerPlay(3);
        } else {
            tx.setPtt(true);
        }
        QCoreApplication::processEvents();
        std::vector<std::int16_t> chunk(app::AudioIn::kChunk);
        std::size_t t = 0;
        for (int round = 0; round < 100; ++round) { // 2 s
            for (auto& s : chunk) {
                s = keyer ? std::int16_t(0) : tone(t++); // with the keyer the microphone is silent
            }
            tx.feedMic(chunk);
            QCoreApplication::processEvents();
        }
        tx.setPtt(false);
        tx.detach();
        return rmsDb(rig.sent, 16000 / 2); // without the first half second
    };
    const double off = measure(false, false, false);
    const double on = measure(true, false, false);
    const double dataOn = measure(true, true, false);
    const double keyerOff = measure(false, false, true);
    const double keyerOn = measure(true, false, true);
    qInfo() << "1,1 kHz: EQ aus" << off << "dB, EQ an" << on << "dB, USB-D mit EQ" << dataOn << "dB"
            << "| Voice-Keyer: EQ aus" << keyerOff << "dB, EQ an" << keyerOn << "dB";
    QVERIFY2(on - off > 5.0, "der EQ wirkt nicht auf den Sendeton");
    QVERIFY2(std::abs(dataOn - (off)) < 1.0, "im Datenbetrieb wirkt der EQ, er sollte umgangen werden");
    QVERIFY2(keyerOn - keyerOff > 5.0, "der EQ wirkt nicht auf die Wiedergabe des Voice-Keyers");
    QVERIFY2(std::abs((keyerOn - keyerOff) - (on - off)) < 1.0, "Keyer und Mikrofon laufen durch verschiedene Ketten");
    QVERIFY(QFile::remove(QString::fromStdWString((folder / "m3.wav").wstring())));
    QSettings().remove(QStringLiteral("mic"));
}

// Mic NR only computes while someone hears the result: with PTT, Monitor, or VOX once
// the microphone reaches the threshold. On plain receive the level meter shows the unfiltered microphone.
void TstApp::micNrPausesOnReceive() {
    QSettings().remove(QStringLiteral("mic"));
    app::Transmit tx(true, true, true);
    CaptureRig rig;
    tx.attach(&rig, nullptr);
    tx.setMicNr(true);
    QVERIFY(tx.micNr());
    std::mt19937 random(5);
    std::normal_distribution<double> gauss(0.0, 600.0);
    const auto level = [&] { // of steady noise, after two seconds
        std::vector<std::int16_t> chunk(app::AudioIn::kChunk);
        for (int round = 0; round < 100; ++round) {
            for (auto& s : chunk) {
                s = std::int16_t(gauss(random));
            }
            tx.feedMic(chunk);
        }
        tx.poll(0);
        return tx.micLevelDbfs();
    };
    const double receive = level();
    tx.setPtt(true);
    const double ptt = level();
    tx.setPtt(false);
    const double again = level();
    // The noise peaks at about -30 dBFS per millisecond.
    tx.setVoxThresholdDbfs(-20.0);
    tx.setVox(true);
    const double voxBelow = level();
    tx.setVoxThresholdDbfs(-40.0);
    const double vox = level();
    tx.setVoxThresholdDbfs(-20.0);
    const double voxAgain = level();
    // The equalizer lifts the noise over the threshold: that counts, too.
    tx.setEqOn(true);
    for (int band = 0; band < int(dsp::kMicEqBands.size()); ++band) {
        tx.setEqGain(band, 12.0);
    }
    rig.sent.clear();
    level();
    const double voxEq = rmsDb(rig.sent, app::AudioIn::kRateHz) - 20.0 * std::log10(32768.0);
    tx.setEqOn(false);
    tx.setVox(false);
    tx.setMicMonitor(true);
    const double monitor = level();
    tx.setMicMonitor(false);
    tx.setMicNr(false);
    tx.detach();
    qInfo() << "Rauschen am Mikrofon: Empfang" << receive << "dBFS, PTT" << ptt << ", wieder Empfang" << again
            << ", VOX" << vox << ", VOX unter der Schwelle" << voxBelow << "/" << voxAgain << ", mit EQ" << voxEq
            << ", Monitor" << monitor;
    QVERIFY2(std::abs(receive + 34.7) < 1.0, "beim Empfang rechnet Mic NR mit");
    QVERIFY2(std::abs(again - receive) < 1.0, "nach dem Senden pausiert Mic NR nicht wieder");
    QVERIFY2(std::abs(voxBelow - receive) < 1.0, "unter der VOX-Schwelle rechnet Mic NR mit");
    QVERIFY2(std::abs(voxAgain - receive) < 1.0, "nach der VOX pausiert Mic NR nicht wieder");
    QVERIFY2(voxEq < receive - 6.0, "Mic NR übersieht, dass der Equalizer das Mikrofon anhebt");
    for (const double filtered : {ptt, vox, monitor}) {
        QVERIFY2(filtered < receive - 6.0, "Mic NR fehlt, obwohl jemand das Ergebnis hört");
    }
    QSettings().remove(QStringLiteral("mic"));
}

// Monitor: the microphone arrives with EQ at the speaker without anything going to the
// rig; without Monitor it stays silent.
void TstApp::micMonitorPlaysWithoutTransmitting() {
    QSettings().remove(QStringLiteral("mic"));
    bool sent = false;
    const auto play = [&sent](bool monitor, bool eqOn) {
        app::Transmit tx(true, true, true);
        CaptureRig rig;
        app::AudioOut speaker([](double) { return std::string(); }, true);
        tx.attach(&rig, &speaker);
        sent = sent || tx.micMonitor(); // always off after the start
        tx.setMicMonitor(monitor);
        tx.setEqOn(eqOn);
        const double gains[] = {0, 0, 0, 0, 0, 2, 6, 7, 4.5, 6.5, 6.5}; // the curve from micEqReachesTheRig
        for (int band = 0; band < 11; ++band) {
            tx.setEqGain(band, gains[band]);
        }
        std::vector<std::int16_t> chunk(app::AudioIn::kChunk);
        std::string heard;
        std::size_t t = 0;
        for (int round = 0; round < 50; ++round) { // 1 s, in step with the sound card
            for (auto& s : chunk) {
                s = std::int16_t(3000.0 * std::sin(2.0 * std::numbers::pi * 1100.0 * double(t++) / 16000.0));
            }
            tx.feedMic(chunk);
            std::int16_t out[960];
            speaker.render(out, 960);
            heard.append(reinterpret_cast<const char*>(out), sizeof(out));
        }
        sent = sent || !rig.sent.empty();
        tx.setEqOn(false);
        tx.detach();
        return rmsDb(heard, 48000 / 4); // without the first quarter second
    };
    const double off = play(false, false);
    const double on = play(true, false);
    const double onEq = play(true, true);
    QVERIFY2(!sent, "Monitor hat gesendet oder war nach dem Start an");
    qInfo() << "Monitor aus" << off << "dB, an" << on << "dB, an mit EQ" << onEq << "dB";
    QVERIFY2(off < -100.0, "ohne Monitor kommt das Mikrofon am Lautsprecher an");
    // 3000 peak as RMS value: 20*log10(3000/sqrt(2)) = 66.5 dB (raw values).
    QVERIFY2(std::abs(on - 66.5) < 1.5, "der Monitor spielt nicht in Mikrofonlautstaerke");
    QVERIFY2(onEq - on > 5.0, "der EQ wirkt nicht auf den Monitor");
    QSettings().remove(QStringLiteral("mic"));
}

// MM beacon as in PlutoTRX: history from the folder mmbeacon, newest first; displayed
// without scripts and without images from the network.
void TstApp::mmBeaconFilesShowSafely() {
    const QDir dir(QString::fromStdString(service::multimediaDir()));
    QVERIFY(dir.mkpath(QStringLiteral(".")));
    QVERIFY2(dir.absolutePath().startsWith(QDir(configDir_.path()).absolutePath()), "nur im Test-Datenordner");
    const auto write = [&dir](const QString& name, const QByteArray& data, int ageS) {
        QFile file(dir.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(data);
        file.close();
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(-ageS), QFileDevice::FileModificationTime));
    };
    write(QStringLiteral("bulletin.html"),
          "<h3>AMSAT</h3><script>alert(1)</script><img src=\"http://example.invalid/x.png\">"
          "<p onclick=\"steal()\">Text</p>",
          10);
    write(QStringLiteral("dx.txt"), "DL1EGL 10489.540", 100);
    write(QStringLiteral("bild.png"), QByteArray::fromHex("89504e470d0a1a0a"), 50);
    app::Radio radio(synthConfig(), {true, false});
    const QVariantList history = radio.mmHistory();
    QCOMPARE(history.size(), 3);
    QCOMPARE(history.at(0).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("bulletin.html"));
    QCOMPARE(history.at(1).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("image"));
    QCOMPARE(history.at(2).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("text"));
    const QVariantMap html = radio.mmOpen(QStringLiteral("bulletin.html"));
    QCOMPARE(html.value(QStringLiteral("kind")).toString(), QStringLiteral("html"));
    const QString text = html.value(QStringLiteral("text")).toString();
    QVERIFY(text.contains(QStringLiteral("AMSAT")) && text.contains(QStringLiteral("Text")));
    QVERIFY2(!text.contains(QStringLiteral("script"), Qt::CaseInsensitive), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("example.invalid")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("onclick")), qPrintable(text));
    QVERIFY(radio.mmOpen(QStringLiteral("bild.png"))
                .value(QStringLiteral("url"))
                .toString()
                .startsWith(QStringLiteral("file:")));
    QCOMPARE(radio.mmOpen(QStringLiteral("dx.txt")).value(QStringLiteral("text")).toString(),
             QStringLiteral("DL1EGL 10489.540"));
    QVERIFY(radio.mmOpen(QStringLiteral("../config.json")).contains(QStringLiteral("error")));
    QVERIFY(radio.mmOpen(QStringLiteral("gibtsnicht.txt")).contains(QStringLiteral("error")));
    for (const QString& name :
         {QStringLiteral("bulletin.html"), QStringLiteral("dx.txt"), QStringLiteral("bild.png")}) {
        QVERIFY(QFile::remove(dir.filePath(name)));
    }
}

void TstApp::hostAndPortSplit() {
    std::string host;
    std::uint16_t port = 0;
    app::splitHostPort("plutopi.local", 52100, host, port);
    QCOMPARE(QString::fromStdString(host), QStringLiteral("plutopi.local"));
    QCOMPARE(port, std::uint16_t(52100));
    app::splitHostPort("192.168.1.50:52101", 52100, host, port);
    QCOMPARE(QString::fromStdString(host), QStringLiteral("192.168.1.50"));
    QCOMPARE(port, std::uint16_t(52101));
    app::splitHostPort("[fe80::1]:6000", 52100, host, port);
    QCOMPARE(QString::fromStdString(host), QStringLiteral("fe80::1"));
    QCOMPARE(port, std::uint16_t(6000));
    app::splitHostPort("fe80::1", 52100, host, port); // without brackets: all of it is the address
    QCOMPARE(QString::fromStdString(host), QStringLiteral("fe80::1"));
    QCOMPARE(port, std::uint16_t(52100));
}

// The whole path over the wire protocol: C++ service with synth:, Radio in network mode.
void TstApp::remoteRigRunsAgainstTheService() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY2(port > 0, qPrintable(service.log()));

    app::Radio radio(synthConfig(), {true, false});
    QSignalSpy sweeps(&radio, &app::Radio::sweep);
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
    QVERIFY2(radio.connected(), qPrintable(radio.errorText() + QLatin1Char('\n') + service.log()));
    QCOMPARE(radio.uri(), QStringLiteral("127.0.0.1:%1").arg(port));
    QVERIFY(!radio.serviceVersion().isEmpty());
    QVERIFY(radio.frequencyHz() > 10.4e9);
    QVERIFY(radio.describe().contains(QStringLiteral("synth:")));
    // More than two sweeps: without acknowledgement the service stops after two.
    QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() >= 10, 10000);

    const double dial = qo100::beaconMiddle().downlinkHz + 10'000.0;
    radio.setFrequency(dial);
    QCOMPARE(radio.frequencyHz(), dial);
    radio.setMode(QStringLiteral("CW"));
    QCOMPARE(radio.mode(), QStringLiteral("CW"));
    radio.setRx(QStringLiteral("filter"), QStringLiteral("fil3"));
    QCOMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil3"));
    // An error of the rig comes over the wire protocol with text.
    radio.setFrequency(radio.tuningHighHz() + 50'000.0);
    QVERIFY(radio.errorText().contains(QStringLiteral("erreicht StyXmtr nicht")));
    QCOMPARE(radio.frequencyHz(), dial);

    QVERIFY(radio.audio() != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(radio.audio()->stats().played > 48'000 / 2, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("dsp_dropped")), 5000);
    QCOMPARE(radio.status().value(QStringLiteral("dsp_dropped")).toLongLong(), 0LL);

    // Closing only ends the session - the service accepts the next one.
    radio.close();
    QVERIFY(!radio.connected());
    QCOMPARE(service.process.state(), QProcess::Running);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
    QVERIFY2(radio.connected(), qPrintable(radio.errorText()));
    radio.close();
}

// The auxiliary receivers over the wire protocol: the C++ service with synth: and
// RemoteRig, as with the Pluto on a Pi.
void TstApp::auxReceiversOverTheWire() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY2(port > 0, qPrintable(service.log()));
    app::RemoteRig rig(QStringLiteral("127.0.0.1:%1").arg(port).toStdString(), service.token.toStdString(),
                       synthConfig(), {});
    rig.open();
    QVERIFY(rig.has("aux_open"));
    const std::int64_t hz = std::int64_t(qo100::beaconMiddle().downlinkHz + 30'000.0);
    const wire::Value opened = rig.call("aux_open", {wire::Value::integer(0), wire::Value::integer(hz),
                                                     wire::Value::string("USB")});
    QCOMPARE(opened.get("freq_hz").asInt(), hz);
    QTRY_VERIFY_WITH_TIMEOUT(
        rig.call("aux_status").items().at(0).get("state").asString() == "receiving", 10000);
    std::string pcm;
    QTRY_VERIFY_WITH_TIMEOUT(
        (pcm += rig.call("aux_read_audio", {wire::Value::integer(0), wire::Value::number(0.2)}).asString(),
         pcm.size() > 48'000),
        10000);
    // The IF view comes across as well (its content is checked in tst_rig).
    QTRY_VERIFY_WITH_TIMEOUT(
        !rig.call("aux_detail", {wire::Value::integer(0), wire::Value::number(6000.0)}).isNull(), 10000);
    rig.call("aux_close", {wire::Value::integer(0)});
    QCOMPARE(rig.call("aux_status").items().at(0).get("state").asString(), std::string("off"));
    rig.close();
}

// Against LogRunner's Python service, if STYXMTR_PY_SERVICE names it:
// "python.exe;-m;logrunner;--pluto-service" (parts separated by ;).
void TstApp::remoteRigAgainstPythonService() {
    const QStringList command = qEnvironmentVariable("STYXMTR_PY_SERVICE").split(QLatin1Char(';'), Qt::SkipEmptyParts);
    if (command.isEmpty()) {
        QSKIP("STYXMTR_PY_SERVICE nicht gesetzt");
    }
    NetService service(command.first(), command.mid(1));
    const int port = service.port(60000);
    QVERIFY2(port > 0, qPrintable(service.log()));

    wire::Value config = wire::Value::map();
    config.set("uri", wire::Value::string("fake:"));
    app::Radio radio(config, {true, false});
    QSignalSpy sweeps(&radio, &app::Radio::sweep);
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 60000);
    QVERIFY2(radio.connected(), qPrintable(radio.errorText() + QLatin1Char('\n') + service.log()));
    QVERIFY(radio.frequencyHz() > 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() >= 5, 15000);
    radio.setMode(QStringLiteral("LSB"));
    QCOMPARE(radio.mode(), QStringLiteral("LSB"));
    QVERIFY(radio.audio() != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(radio.audio()->stats().played > 48'000 / 2, 15000);
    radio.close();
    QVERIFY(radio.errorText().isEmpty());
}

void TstApp::wrongTokenIsRefused() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    app::RemoteRig rig(QStringLiteral("127.0.0.1:%1").arg(port).toStdString(), "falsch", synthConfig(), {});
    try {
        rig.open();
        QFAIL("open ging mit falschem Schluessel durch");
    } catch (const rig::RigException& error) {
        QVERIFY2(QString::fromUtf8(error.what()).contains(QStringLiteral("Schl")), error.what());
    }
    QVERIFY(!rig.gone().empty());
}

void TstApp::nothingListeningFailsFast() {
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    probe.close(); // now nobody is listening there
    app::RemoteRig rig(QStringLiteral("127.0.0.1:%1").arg(port).toStdString(), "x", synthConfig(), {});
    QElapsedTimer timer;
    timer.start();
    QVERIFY_THROWS_EXCEPTION(rig::RigException, rig.open());
    QVERIFY2(timer.elapsed() < 5000, qPrintable(QString::number(timer.elapsed())));
}

void TstApp::lostLinkClosesTheRadio() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    app::Radio radio(synthConfig(), {true, false});
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
    QVERIFY(radio.connected());
    service.stop(); // the Pi fails
    QTRY_VERIFY_WITH_TIMEOUT(!radio.connected(), 5000);
    QVERIFY(radio.errorText().contains(QStringLiteral("Leitung")) ||
            radio.errorText().contains(QStringLiteral("StyXmtr-Bridge")));
}

// The link broke in the middle of the beacon query (29 Dec 2026): the radio took that for a
// service without a beacon and never asked again. After reconnecting, the S9 line and the
// S-meter stayed away until the program was restarted.
void TstApp::beaconReturnsAfterALostLink() {
    app::Radio radio(synthConfig(), {true, false});
    {
        NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
        const int port = service.port();
        QVERIFY(port > 0);
        radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
        QVERIFY(radio.connected());
        QTRY_VERIFY_WITH_TIMEOUT(!radio.beacon().isEmpty(), 5000);
        service.stop();
        radio.pollBeacon(true); // without the event loop in between: the query meets the dead link
        QVERIFY(radio.beacon().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(!radio.connected(), 5000);
    }
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
    QVERIFY2(radio.connected(), qPrintable(radio.errorText()));
    QTRY_VERIFY_WITH_TIMEOUT(!radio.beacon().isEmpty(), 5000);
    radio.close();
}

// Receive calibration over the network: the service measures, the values land in the
// settings of this PC, and the connection is back afterwards.
void TstApp::calibrationRunsAtTheService() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    QSettings().setValue(QStringLiteral("rig/sample_rate_hz"), 768'000.0);
    app::Radio radio(synthConfig(), {true, false});
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 20000);
    radio.setCalibrationTiming(0.25, 2, {30.0, 40.0});
    QStringList progress;
    connect(&radio, &app::Radio::calibrationChanged, this, [&] {
        const QString line = radio.calibration().value(QStringLiteral("progress")).toString();
        if (!line.isEmpty() && !progress.contains(line)) {
            progress.append(line);
        }
    });
    radio.startCalibration();
    QVERIFY(!radio.connected()); // the measurement needs the Pluto to itself
    QTRY_VERIFY_WITH_TIMEOUT(!radio.calibration().value(QStringLiteral("running")).toBool(), 30000);
    const QVariantMap cal = radio.calibration();
    QVERIFY2(cal.value(QStringLiteral("error")).toString().isEmpty(),
             qPrintable(cal.value(QStringLiteral("error")).toString() + QLatin1Char('\n') + service.log()));
    // Two gains, the announcement of the noise floor, two runs.
    QVERIFY2(progress.size() >= 5, qPrintable(progress.join(QLatin1Char('|'))));
    const QVariantMap report = cal.value(QStringLiteral("report")).toMap();
    QCOMPARE(report.value(QStringLiteral("rate_hz")).toDouble(), 768'000.0);
    QCOMPARE(report.value(QStringLiteral("runs")).toList().size(), 2);
    QCOMPARE(report.value(QStringLiteral("steps")).toList().size(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 20000); // and reconnects afterwards
    radio.applyCalibration();
    QCOMPARE(QSettings().value(QStringLiteral("calibration/gain_db")).toDouble(),
             report.value(QStringLiteral("gain_db")).toDouble());
    QCOMPARE(QSettings().value(QStringLiteral("calibration/noise_dbfs_per_hz")).toDouble(),
             report.value(QStringLiteral("noise_dbfs_per_hz")).toDouble());
    QVERIFY(!radio.connected()); // reopens so that the service gets the values
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 20000);
    radio.close();
    QSettings().remove(QStringLiteral("calibration"));
    QSettings().remove(QStringLiteral("rig/sample_rate_hz"));
}

// A service from before the request: the reason must say what to do.
void TstApp::oldServiceCannotCalibrate() {
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    connect(&server, &QTcpServer::newConnection, this, [&server] {
        QTcpSocket* socket = server.nextPendingConnection();
        auto reader = std::make_shared<wire::FrameReader>();
        connect(socket, &QTcpSocket::readyRead, socket, [socket, reader] {
            const QByteArray data = socket->readAll();
            reader->feed(data.constData(), std::size_t(data.size()));
            while (const auto message = reader->next()) {
                const std::string op = message->header.get("op").asString();
                wire::Value header = wire::Value::map();
                header.set("id", message->header.get("id"));
                if (op == "hello") {
                    wire::Value ok = wire::Value::map();
                    ok.set("version", wire::Value::string("0.8.4b3"));
                    header.set("ok", ok);
                } else if (op == "calibrate") {
                    wire::Value err = wire::Value::map();
                    err.set("type", wire::Value::string("ValueError"));
                    err.set("message", wire::Value::string("unbekannter Auftrag 'calibrate'"));
                    header.set("err", err);
                } else {
                    header.set("ok", wire::Value::boolean(true));
                }
                socket->write(QByteArray::fromStdString(wire::pack(header, {})));
            }
        });
    });
    app::Radio radio(synthConfig(), {true, false});
    radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(server.serverPort()), QStringLiteral("x"));
    radio.startCalibration();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.calibration().value(QStringLiteral("running")).toBool(), 15000);
    const QString error = radio.calibration().value(QStringLiteral("error")).toString();
    QVERIFY2(error.contains(QStringLiteral("0.8.4b3")) && error.contains(QStringLiteral("aktualisieren")),
             qPrintable(error));
    QVERIFY(radio.calibration().value(QStringLiteral("report")).toMap().isEmpty());
}

// Started straight into "service on the network", the radio has no uri of its own;
// the service then got none and answered "Keine Geräteadresse" (19 Dec 2026). Now
// the address saved under "Pluto direkt (USB oder Netzwerk)" goes along.
void TstApp::remoteSendsSavedPlutoAddress() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    const QVariant before = QSettings().value(QStringLiteral("local/uri"));
    QSettings().setValue(QStringLiteral("local/uri"), QStringLiteral("synth:"));
    {
        app::Radio radio(wire::Value::map(), {true, false});
        radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
        QVERIFY2(radio.connected(), qPrintable(radio.errorText() + QLatin1Char('\n') + service.log()));
        QVERIFY(radio.describe().contains(QStringLiteral("synth:")));
        radio.close();
    }
    if (before.isValid()) {
        QSettings().setValue(QStringLiteral("local/uri"), before);
    } else {
        QSettings().remove(QStringLiteral("local/uri"));
    }
}

// USB relays on the network: a list of their own (ptt/relays_net) goes to the service,
// which keys the modules at its computer, the GPOs as well. The modules of this PC stay
// apart.
void TstApp::remoteRelaysGoToTheService() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY(port > 0);
    const QString hereKey = QStringLiteral("ptt/relays");
    const QString netKey = QStringLiteral("ptt/relays_net");
    const QVariant hereBefore = QSettings().value(hereKey);
    const QVariant netBefore = QSettings().value(netKey);
    QSettings().setValue(hereKey, QStringLiteral("ch340:COM251 ptt:30"));
    QSettings().setValue(netKey, QStringLiteral("ch340:COM250 ptt:30"));
    const auto keys = [](const app::Radio& radio) {
        QStringList out;
        for (const QVariant& module : radio.pttRelays()) {
            out << module.toMap().value(QStringLiteral("key")).toString();
        }
        return out;
    };
    const auto event = [](const app::Radio& radio, const QString& key) {
        for (const QVariant& module : radio.pttRelays()) {
            const QVariantMap map = module.toMap();
            if (map.value(QStringLiteral("key")).toString() == key) {
                const QVariantMap first = map.value(QStringLiteral("channels")).toList().value(0).toMap();
                return first.value(QStringLiteral("event")).toString();
            }
        }
        return QString();
    };
    {
        app::Radio radio(synthConfig(), {true, false});
        radio.refreshPttRelays();
        QVERIFY(keys(radio).contains(QStringLiteral("ch340:COM251")));
        radio.setRemote(QStringLiteral("127.0.0.1:%1").arg(port), service.token);
        QCOMPARE(keys(radio), QStringList{QStringLiteral("ch340:COM250")});
        QCOMPARE(radio.pttRelayCheck(QStringLiteral("ch340:COM250")),
                 QStringLiteral("Erst mit dem Dienst verbinden, dann prüfen."));

        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
        QVERIFY2(radio.connected(), qPrintable(radio.errorText() + QLatin1Char('\n') + service.log()));
        // The service looked at its computer: the port is not there.
        QCOMPARE(keys(radio), QStringList{QStringLiteral("ch340:COM250")});
        QVERIFY(!radio.pttRelays().value(0).toMap().value(QStringLiteral("found")).toBool());
        // The check runs in the service's rig, which holds the module and cannot open it.
        const QString checked = radio.pttRelayCheck(QStringLiteral("ch340:COM250"));
        QVERIFY2(checked.contains(QStringLiteral("COM250")), qPrintable(checked + QLatin1Char('\n') + service.log()));
        // A GPO on the network: the button goes to the service, which switches the module
        // at its computer - here one that is not there, so the GPO falls off again and
        // says so. The modules of this PC stay out of it.
        radio.setPttRelayEvent(QStringLiteral("ch340:COM250"), 0, QStringLiteral("gpo1"));
        QCOMPARE(event(radio, QStringLiteral("ch340:COM250")), QStringLiteral("gpo1"));
        QTRY_VERIFY_WITH_TIMEOUT(!radio.busy() && radio.connected(), 20000);
        QVERIFY(radio.gpos().value(0).toMap().value(QStringLiteral("assigned")).toBool());
        radio.setGpo(1, true);
        QTRY_VERIFY_WITH_TIMEOUT(!radio.gpos().value(0).toMap().value(QStringLiteral("on")).toBool(), 10000);
        QVERIFY2(radio.errorText().contains(QStringLiteral("GPO 1")), qPrintable(radio.errorText()));
        radio.setPttRelayEvent(QStringLiteral("ch340:COM250"), 0, QStringLiteral("connect"));
        QCOMPARE(QSettings().value(netKey).toString(), QStringLiteral("ch340:COM250 connect:0"));
        QCOMPARE(QSettings().value(hereKey).toString(), QStringLiteral("ch340:COM251 ptt:30"));
        radio.close();

        radio.setRemote({}, {});
        QVERIFY(keys(radio).contains(QStringLiteral("ch340:COM251")));
        QVERIFY(!keys(radio).contains(QStringLiteral("ch340:COM250")));
    }
    for (const auto& [key, before] : {std::pair{hereKey, hereBefore}, std::pair{netKey, netBefore}}) {
        if (before.isValid()) {
            QSettings().setValue(key, before);
        } else {
            QSettings().remove(key);
        }
    }
}

// The service keeps key and log next to StyXmtr.ini, not in a LogRunner folder;
// a key from the old place comes along once (author, 19 Dec 2026).
void TstApp::serviceKeyLivesWithStyXmtr() {
    QTemporaryDir styx;
    QTemporaryDir lr;
    QVERIFY(styx.isValid() && lr.isValid());
    const QByteArray savedStyx = qgetenv("STYXMTR_HOME");
    const QByteArray savedLr = qgetenv("LOGRUNNER_HOME");
    qputenv("STYXMTR_HOME", styx.path().toLocal8Bit());
    qputenv("LOGRUNNER_HOME", lr.path().toLocal8Bit());
    const QString expected = QDir(styx.path()).filePath(QStringLiteral("StyXmtr/PlutoService"));
    // Nothing at the old place: just the new folder, no key yet.
    QCOMPARE(QDir::cleanPath(QString::fromStdString(service::serviceDir())), QDir::cleanPath(expected));
    QVERIFY(!QFileInfo::exists(QDir(expected).filePath(QStringLiteral("schluessel.txt"))));
    // An old key is copied over, and a new one is never overwritten.
    QVERIFY(QDir().mkpath(QDir(lr.path()).filePath(QStringLiteral("pluto-service"))));
    {
        QFile old(QDir(lr.path()).filePath(QStringLiteral("pluto-service/schluessel.txt")));
        QVERIFY(old.open(QIODevice::WriteOnly));
        old.write("alt123\n");
    }
    service::serviceDir();
    QFile copied(QDir(expected).filePath(QStringLiteral("schluessel.txt")));
    QVERIFY(copied.open(QIODevice::ReadOnly));
    QCOMPARE(copied.readAll(), QByteArray("alt123\n"));
    copied.close();
    {
        QFile old(QDir(lr.path()).filePath(QStringLiteral("pluto-service/schluessel.txt")));
        QVERIFY(old.open(QIODevice::WriteOnly | QIODevice::Truncate));
        old.write("anders\n");
    }
    service::serviceDir();
    QVERIFY(copied.open(QIODevice::ReadOnly));
    QCOMPARE(copied.readAll(), QByteArray("alt123\n"));
    savedStyx.isEmpty() ? qunsetenv("STYXMTR_HOME") : qputenv("STYXMTR_HOME", savedStyx);
    savedLr.isEmpty() ? qunsetenv("LOGRUNNER_HOME") : qputenv("LOGRUNNER_HOME", savedLr);
}

// The session line by line like LogRunner's rigctld_server.py
// (tools/make_rigctld_vectors.py).
void TstApp::rigctldSessionLikeLogRunner() {
    QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/rigctld_vectors.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const wire::Value data = wire::parseJson(file.readAll().toStdString());
    QCOMPARE(QString::fromStdString(app::rigctld::dumpState()),
             QString::fromStdString(styxmtrDumpState(data.get("dump_state").asString())));
    FakePort rig;
    app::rigctld::Session session(rig);
    for (const wire::Value& step : data.get("steps").items()) {
        const std::string line = step.get("line").asString();
        const std::optional<std::string> reply = session.answer(line + "\n");
        const QByteArray where = QByteArray("Zeile '") + line.c_str() + "'";
        QVERIFY2(reply.has_value() == !step.get("answer").isNull(), where);
        if (reply) {
            const std::string expected = line == "\\dump_state" ? styxmtrDumpState(step.get("answer").asString())
                                                                : step.get("answer").asString();
            QVERIFY2(*reply == expected, where + " -> " + QByteArray::fromStdString(*reply));
        }
        QVERIFY2(session.keyed() == step.get("keyed").asBool(), where);
        QCOMPARE(rig.freqHz, step.get("freq_hz").asInt());
        QCOMPARE(QString::fromStdString(rig.mode), QString::fromStdString(step.get("mode").asString()));
        QCOMPARE(rig.tx, step.get("tx").asBool());
    }
    FakePort offline;
    offline.connected = false;
    app::rigctld::Session quiet(offline);
    for (const wire::Value& step : data.get("disconnected").items()) {
        QCOMPARE(QString::fromStdString(quiet.answer(step.get("line").asString() + "\n").value_or("?")),
                 QString::fromStdString(step.get("answer").asString()));
    }
    // The names: data modes of the Pluto as PKTUSB/PKTLSB, RADE like a data mode.
    const wire::Value& names = data.get("rig_to_hamlib");
    QVERIFY(!names.keys().empty());
    for (std::size_t i = 0; i < names.keys().size(); ++i) {
        QCOMPARE(QString::fromStdString(app::rigctld::hamlibName(std::string(names.keys()[i]))),
                 QString::fromStdString(names.items()[i].asString()));
    }
    QCOMPARE(app::rigctld::rigModeFor("PKTUSB").value_or(""), std::string("USB-D"));
    QCOMPARE(app::rigctld::rigModeFor("pktlsb").value_or(""), std::string("LSB-D"));
    QCOMPARE(app::rigctld::rigModeFor("CWR").value_or(""), std::string("CW-R"));
    QCOMPARE(app::rigctld::hamlibName("CW-D"), std::string("CW"));
    QCOMPARE(app::rigctld::hamlibName("CW-R-D"), std::string("CWR"));
    QVERIFY(!app::rigctld::rigModeFor("SSTV"));
}

// The server over TCP on the Radio with the synthetic transponder: tuning, mode, PTT
// only with --allow-tx, and whoever disappears while keyed releases.
void TstApp::rigctldServesWsjtx() {
    app::Radio::Options options{true, false, true};
    app::Radio radio(synthConfig(), options);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setRigctld(true, 0); // port chosen by the system
    QVERIFY(radio.rigctld().value(QStringLiteral("running")).toBool());
    const auto port = quint16(radio.rigctld().value(QStringLiteral("port")).toInt());
    QVERIFY(port != 0);
    // Taken means taken: a second server on the same port fails with a text.
    FakePort other;
    app::rigctld::Server second(other);
    QVERIFY(!second.start(port));
    QVERIFY(second.error().contains(QStringLiteral("belegt")));

    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, port);
    QVERIFY(socket.waitForConnected(3000));
    QTRY_COMPARE_WITH_TIMEOUT(radio.rigctld().value(QStringLiteral("clients")).toInt(), 1, 3000);
    QCOMPARE(ask(socket, "\\chk_vfo"), QByteArray("0\n"));
    QCOMPARE(ask(socket, "f"), QByteArray::number(qlonglong(std::llround(radio.frequencyHz()))) + "\n");
    const qlonglong dial = qlonglong(qo100::beaconMiddle().downlinkHz) + 20'000;
    QCOMPARE(ask(socket, "F " + QByteArray::number(dial)), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.frequencyHz(), double(dial));
    QCOMPARE(ask(socket, "f"), QByteArray::number(dial) + "\n");
    // Outside the reachable range: rejected, the frequency stays.
    QCOMPARE(ask(socket, "F 9000000000"), QByteArray("RPRT -9\n"));
    QCOMPARE(radio.frequencyHz(), double(dial));
    QCOMPARE(ask(socket, "M PKTUSB 3000"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.mode(), QStringLiteral("USB-D"));
    QCOMPARE(ask(socket, "m", 2), QByteArray("PKTUSB\n3000\n"));
    QCOMPARE(ask(socket, "M USB 0"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.mode(), QStringLiteral("USB"));
    // Keying and releasing via the transmit area.
    QCOMPARE(ask(socket, "T 1"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.transmit()->ptt());
    QCOMPARE(ask(socket, "t"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "T 0"), QByteArray("RPRT 0\n"));
    QVERIFY(!radio.transmit()->ptt());
    // Keyed and gone: the server takes PTT back.
    QCOMPARE(ask(socket, "T 1"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.transmit()->ptt());
    socket.abort();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.transmit()->ptt(), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.rigctld().value(QStringLiteral("clients")).toInt(), 0, 3000);
    radio.setRigctld(false, 4532);
    QVERIFY(!radio.rigctld().value(QStringLiteral("running")).toBool());
    radio.close();

    // Without --allow-tx the transmit area refuses, and WSJT-X reads RPRT -9.
    app::Radio locked(synthConfig(), {true, false, false});
    locked.open();
    QTRY_VERIFY_WITH_TIMEOUT(locked.connected(), 10000);
    locked.setRigctld(true, 0);
    QTcpSocket second2;
    second2.connectToHost(QHostAddress::LocalHost, quint16(locked.rigctld().value(QStringLiteral("port")).toInt()));
    QVERIFY(second2.waitForConnected(3000));
    QCOMPARE(ask(second2, "T 1"), QByteArray("RPRT -9\n"));
    QVERIFY(!locked.transmit()->ptt());
    QCOMPARE(ask(second2, "q"), QByteArray());
    locked.setRigctld(false, 4532);
    locked.close();
}

// Setters and buttons via L/l, U/u, J/j, N/n, G, E and the voice memories - conversion,
// limits and answers at the stub.
void TstApp::rigctldControlsProtocol() {
    ControlPort rig;
    rig.values = {{"rx/af_gain", 100},
                  {"vox/delay_s", 0.6},
                  {"rx/agc", QStringLiteral("slow")},
                  {"rx/filter", QStringLiteral("fil2")},
                  {"rx/fm_deviation", 2500},
                  {"tx/tx_presence", 0.0},
                  {"rx/nr_on", false},
                  {"meter/strength", -12.0},
                  {"vfo/rit_offset", 0},
                  {"radio/step", 10},
                  {"vfo/vfo", QStringLiteral("a")},
                  {"vfo/split", false},
                  {"mic/gain_db", 0.0},
                  {"tx/tbw", QStringLiteral("mid")},
                  {"radio/band", QStringLiteral("2m")}};
    app::rigctld::Session session(rig);
    const auto say = [&session](const char* line) {
        return QString::fromStdString(session.answer(std::string(line) + "\n").value_or("<zu>"));
    };

    // Hamlib levels: 0..1 over the range of the user interface.
    QCOMPARE(say("l AF"), QStringLiteral("0.500000\n"));
    QCOMPARE(say("\\set_level AF 0.25"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["rx/af_gain"], QVariant(50));
    QCOMPARE(say("L AF 1.5"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("L af 1"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["rx/af_gain"], QVariant(200));
    QCOMPARE(say("L MICGAIN 0.5"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["mic/gain_db"].toDouble(), 5.0);
    // Tenths of a second and Hamlib's AGC numbers.
    QCOMPARE(say("l VOXDELAY"), QStringLiteral("6\n"));
    QCOMPARE(say("L VOXDELAY 12"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["vox/delay_s"].toDouble(), 1.2);
    QCOMPARE(say("L VOXDELAY 30"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("l AGC"), QStringLiteral("3\n"));
    QCOMPARE(say("L AGC 2"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["rx/agc"].toString(), QStringLiteral("fast"));
    QCOMPARE(say("L AGC 4"), QStringLiteral("RPRT -1\n"));
    // Own levels: units and keys of the user interface.
    QCOMPARE(say("L FILTER FIL1"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("l FILTER"), QStringLiteral("fil1\n"));
    QCOMPARE(say("L FILTER fil9"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("L FM_DEVIATION 5000"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(rig.values["rx/fm_deviation"].toLongLong(), 5000);
    QCOMPARE(say("l FM_DEVIATION"), QStringLiteral("5000\n"));
    QCOMPARE(say("L PRESENCE 2.3"), QStringLiteral("RPRT 0\n")); // onto the 0.5 dB grid
    QCOMPARE(say("l PRESENCE"), QStringLiteral("2.5\n"));
    QCOMPARE(say("L PRESENCE 11"), QStringLiteral("RPRT -1\n"));
    // Switches.
    QCOMPARE(say("U NR 1"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("u NR"), QStringLiteral("1\n"));
    QCOMPARE(say("U NR 2"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("u ANF"), QStringLiteral("RPRT -11\n")); // does not exist on this stub
    QCOMPARE(say("U ANF 1"), QStringLiteral("RPRT -11\n"));
    // Read-only, unknown, rejected.
    QCOMPARE(say("l STRENGTH"), QStringLiteral("-12\n"));
    QCOMPARE(say("L STRENGTH 5"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("l NOPE"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("L"), QStringLiteral("RPRT -1\n"));
    rig.refuse = "tx/tbw";
    QCOMPARE(say("L TBW narrow"), QStringLiteral("RPRT -9\n"));
    QVERIFY(say("l ?").startsWith(QStringLiteral("AF RF SQL NR AGC")));
    QVERIFY(!say("L ?").contains(QStringLiteral("STRENGTH")));
    QVERIFY(say("U ?").contains(QStringLiteral("AUTO_RIT")));

    // RIT, step, VFO and split.
    QCOMPARE(say("J 120"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\get_rit"), QStringLiteral("120\n"));
    QCOMPARE(say("J 3000"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("N 100000000"), QStringLiteral("RPRT 0\n")); // 100 MHz: largest step
    QCOMPARE(say("n"), QStringLiteral("100000000\n"));
    QCOMPARE(say("N 100000001"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("N 100"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("n"), QStringLiteral("100\n"));
    QCOMPARE(say("N 0"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("V VFOB"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("V VFOA"), QStringLiteral("RPRT 0\n")); // already on A: nothing to do
    rig.values["vfo/vfo"] = QStringLiteral("b");
    QCOMPARE(say("v"), QStringLiteral("VFOB\n"));
    QCOMPARE(say("V VFOA"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("S 1 VFOB"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("s"), QStringLiteral("1\nVFOA\n"));

    // VFO operations, memories and voice keyer.
    QCOMPARE(say("G CPY"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("G band_up"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("G FOO"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("E 3"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("e"), QStringLiteral("3\n"));
    QCOMPARE(say("E 51"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\vfo_op TO_VFO"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\send_voice_mem 2"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\stop_voice_mem"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\rec_voice_mem 1"), QStringLiteral("RPRT 0\n"));
    QCOMPARE(say("\\send_voice_mem x"), QStringLiteral("RPRT -1\n"));
    QCOMPARE(say("\\load_eq_preset Mein Preset"), QStringLiteral("RPRT 0\n"));
    const std::vector<std::string> expected = {"vfo_b",      "vfo_a",           "vfo_equalize",
                                               "band_up",    "memory_recall 3", "keyer_play 2",
                                               "keyer_stop", "keyer_record 1",  "eq_preset Mein Preset"};
    QCOMPARE(rig.acted, expected);
    QVERIFY(say("G ?").contains(QStringLiteral("XCHG")));

    // The list for control surfaces.
    const QString dump = say("\\dump_controls");
    QVERIFY(dump.endsWith(QStringLiteral("RPRT 0\n")));
    QVERIFY(dump.contains(QStringLiteral("level AF unit 0..200 rw hamlib\n")));
    QVERIFY(dump.contains(QStringLiteral("level AGC agc off,fast,slow rw hamlib\n")));
    QVERIFY(dump.contains(QStringLiteral("level BAND choice 2m,70cm,qo100 rw styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("level PRESENCE number -6..10 step 0.5 rw styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("level STRENGTH number -54..60 step 1 ro hamlib\n")));
    QVERIFY(dump.contains(QStringLiteral("func TX_TUNE bool rw styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("level KEYER_PLAYING number 0..8 step 1 ro styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("level KEYER_RECORDING number 0..8 step 1 ro styxmtr\n")));
    QCOMPARE(say("L KEYER_PLAYING 1"), QStringLiteral("RPRT -1\n")); // read-only
    QVERIFY(dump.contains(QStringLiteral("func BEACON_PINNED bool ro styxmtr\n")));
    QCOMPARE(say("U BEACON_PINNED 1"), QStringLiteral("RPRT -1\n")); // read-only; back with G BEACON_AUTO
    QVERIFY(dump.contains(QStringLiteral("level MEMORY_ACTIVE number 0..50 step 1 ro styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("MEM_DOWN,MEM_STORE,MEM_UP")));
    QVERIFY(dump.contains(QStringLiteral("AF_DOWN,AF_SET1,AF_SET2,AF_UP")));
    QVERIFY(dump.contains(QStringLiteral("level AF_SET number 1..2 step 1 ro styxmtr\n")));
    QVERIFY(dump.contains(QStringLiteral("TUNE_NOISE,TUNE_PULSE,TUNE_SINE,TUNE_SPEECH,TUNE_TWOTONE")));

    // Without setters (WSJT-X stub): everything as before.
    FakePort plain;
    app::rigctld::Session bare(plain);
    QCOMPARE(QString::fromStdString(*bare.answer("v\n")), QStringLiteral("VFOA\n"));
    QCOMPARE(QString::fromStdString(*bare.answer("s\n")), QStringLiteral("0\nNone\n"));
    QCOMPARE(QString::fromStdString(*bare.answer("i\n")), QStringLiteral("RPRT -11\n")); // says no transmit frequency
    QCOMPARE(QString::fromStdString(*bare.answer("l AF\n")), QStringLiteral("RPRT -11\n"));
    plain.connected = false;
    QCOMPARE(QString::fromStdString(*bare.answer("l AF\n")), QStringLiteral("RPRT -6\n"));
    QCOMPARE(QString::fromStdString(*bare.answer("i\n")), QStringLiteral("RPRT -6\n"));
    class TransmitPort : public FakePort {
        app::rigctld::Reading reading() override {
            app::rigctld::Reading r = FakePort::reading();
            r.txFreqHz = freqHz + 300;
            return r;
        }
    } sender;
    app::rigctld::Session withTx(sender);
    QCOMPARE(QString::fromStdString(*withTx.answer("i\n")), QStringLiteral("10489800300\n"));
    sender.receiver = true; // a receiver transmits nowhere
    QCOMPARE(QString::fromStdString(*withTx.answer("i\n")), QStringLiteral("RPRT -11\n"));
}

// On the real Radio (emulated transponder): set over TCP what the user interface
// otherwise sets, and check it on Radio and Transmit.
void TstApp::rigctldControlsReachTheRadio() {
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setRigctld(true, 0);
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, quint16(radio.rigctld().value(QStringLiteral("port")).toInt()));
    QVERIFY(socket.waitForConnected(3000));
    const auto rx = [&radio](const char* key) { return radio.rx().value(QLatin1String(key)); };

    // Receive.
    QCOMPARE(ask(socket, "L AF 0.75"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("af_gain").toInt(), 150);
    QCOMPARE(ask(socket, "l AF"), QByteArray("0.750000\n"));
    QCOMPARE(ask(socket, "U ANF 1"), QByteArray("RPRT 0\n"));
    QVERIFY(rx("auto_notch").toBool());
    QCOMPARE(ask(socket, "u ANF"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "U NR 1"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("nr_mode").toString(), QStringLiteral("omlsa"));
    QCOMPARE(ask(socket, "L NR 0.3"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("nr_level").toInt(), 30);
    QCOMPARE(ask(socket, "L FILTER fil1"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("filter").toString(), QStringLiteral("fil1"));
    QCOMPARE(ask(socket, "L FILTER_WIDTH 1800"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("filter_width").toInt(), 1800);
    QCOMPARE(ask(socket, "L AGC 2"), QByteArray("RPRT 0\n"));
    QCOMPARE(rx("agc").toString(), QStringLiteral("fast"));
    QCOMPARE(ask(socket, "U MUTE 1"), QByteArray("RPRT 0\n"));
    QVERIFY(rx("af_mute").toBool());
    QCOMPARE(ask(socket, "U MUTE 0"), QByteArray("RPRT 0\n"));

    // Scope.
    QCOMPARE(ask(socket, "L SCOPE_SPAN s25"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.scope().value(QStringLiteral("scope_span")).toString(), QStringLiteral("s25"));
    QCOMPARE(ask(socket, "L SCOPE_RANGE 50"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.scope().value(QStringLiteral("scope_range")).toInt(), 50);

    // VFO, RIT, step, band and mode.
    QCOMPARE(ask(socket, "N 100"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.stepHz(), 100);
    const double before = radio.frequencyHz();
    QCOMPARE(ask(socket, "G UP"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.frequencyHz(), std::floor(before / 100.0) * 100.0 + 100.0);
    QCOMPARE(ask(socket, "J 200"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "U RIT 1"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.vfo().value(QStringLiteral("rit")).toBool());
    QCOMPARE(radio.vfo().value(QStringLiteral("rit_offset")).toInt(), 200);
    QCOMPARE(ask(socket, "j"), QByteArray("200\n"));
    QCOMPARE(ask(socket, "U RIT 0"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "V VFOB"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.vfo().value(QStringLiteral("vfo")).toString(), QStringLiteral("b"));
    QCOMPARE(ask(socket, "v"), QByteArray("VFOB\n"));
    QCOMPARE(ask(socket, "G TOGGLE"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.vfo().value(QStringLiteral("vfo")).toString(), QStringLiteral("a"));
    QCOMPARE(ask(socket, "S 1 VFOB"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.vfo().value(QStringLiteral("split")).toBool());
    QCOMPARE(ask(socket, "s", 2), QByteArray("1\nVFOB\n"));
    QCOMPARE(ask(socket, "S 0 VFOA"), QByteArray("RPRT 0\n"));
    // The transmit frequency: alone the dial, with XIT its offset, with split the other VFO.
    const qlonglong txA = qlonglong(qo100::beaconMiddle().downlinkHz) + 20'000;
    const qlonglong txB = txA + 35'000;
    QCOMPARE(ask(socket, "V VFOB"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "F " + QByteArray::number(txB)), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "V VFOA"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "F " + QByteArray::number(txA)), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "i"), QByteArray::number(txA) + "\n");
    QCOMPARE(ask(socket, "Z 300"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "U XIT 1"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "i"), QByteArray::number(txA + 300) + "\n");
    QCOMPARE(ask(socket, "S 1 VFOB"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "\\get_split_freq"), QByteArray::number(txB + 300) + "\n");
    QCOMPARE(ask(socket, "f"), QByteArray::number(txA) + "\n");
    QCOMPARE(ask(socket, "U XIT 0"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "S 0 VFOA"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "i"), QByteArray::number(txA) + "\n");
    QCOMPARE(ask(socket, "L MODE am"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.mode(), QStringLiteral("AM"));
    QCOMPARE(ask(socket, "L MODE SSTV"), QByteArray("RPRT -9\n"));
    QCOMPARE(ask(socket, "L MODE USB"), QByteArray("RPRT 0\n"));
    QStringList bands;
    for (const QVariant& b : radio.band().value(QStringLiteral("bands")).toList()) {
        bands << b.toMap().value(QStringLiteral("key")).toString();
    }
    QVERIFY(!bands.isEmpty());
    QCOMPARE(ask(socket, "L BAND " + bands.first().toUtf8()), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.band().value(QStringLiteral("band")).toString(), bands.first());
    QCOMPARE(ask(socket, "l BAND"), bands.first().toUtf8() + "\n");
    QCOMPARE(ask(socket, "L BAND qo100"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.band().value(QStringLiteral("band")).toString(), QStringLiteral("qo100"));

    // Transmit, microphone, EQ - without keying.
    QCOMPARE(ask(socket, "L RFPOWER 0.4"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->settings().value(QStringLiteral("rf_power")).toInt(), 40);
    QCOMPARE(ask(socket, "L TBW narrow"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->settings().value(QStringLiteral("tbw")).toString(), QStringLiteral("narrow"));
    QCOMPARE(ask(socket, "L TUNE_POWER 30"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->settings().value(QStringLiteral("tx_tune_power")).toInt(), 30);
    QCOMPARE(ask(socket, "U MIC_BOOST 1"), QByteArray("RPRT 0\n"));
    QVERIFY(radio.transmit()->micBoost());
    QCOMPARE(ask(socket, "U MIC_BOOST 0"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "L EQ_3 3.5"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->eqGains().value(2).toDouble(), 3.5);
    QCOMPARE(ask(socket, "G EQ_FLAT"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->eqGains().value(2).toDouble(), 0.0);
    QCOMPARE(ask(socket, "L VOXDELAY 8"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.transmit()->voxDelayS(), 0.8);
    QVERIFY(!radio.transmit()->ptt());
    // The voice keyer is idle: no memory plays or records.
    QCOMPARE(ask(socket, "l KEYER_PLAYING"), QByteArray("0\n"));
    QCOMPARE(ask(socket, "l KEYER_RECORDING"), QByteArray("0\n"));
    // The beacon: searched automatically on the emulated transponder (0) - or, as long as
    // it does not report a beacon state yet, not available.
    const QByteArray pinned = ask(socket, "u BEACON_PINNED");
    QVERIFY2(pinned == "0\n" || pinned == "RPRT -11\n", pinned.constData());

    // Memory buttons: which one applies, and up/down cycling over the occupied ones.
    const qlonglong here = std::llround(radio.frequencyHz());
    const qlonglong there = here + 20'000;
    QSettings().setValue(
        QStringLiteral("ui/memories/slots"),
        QStringLiteral(R"([{"hz":%1,"mode":"USB"},null,{"hz":%2,"mode":"USB"}])").arg(here).arg(there));
    QCOMPARE(ask(socket, "l MEMORY_ACTIVE"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "L MEMORY_ACTIVE 3"), QByteArray("RPRT -1\n")); // read-only
    QCOMPARE(ask(socket, "G MEM_UP"), QByteArray("RPRT 0\n"));
    QCOMPARE(std::llround(radio.frequencyHz()), there);
    QCOMPARE(ask(socket, "l MEMORY_ACTIVE"), QByteArray("3\n"));
    QCOMPARE(ask(socket, "G MEM_UP"), QByteArray("RPRT 0\n")); // past the end: M1 again
    QCOMPARE(std::llround(radio.frequencyHz()), here);
    QCOMPARE(ask(socket, "G MEM_DOWN"), QByteArray("RPRT 0\n")); // backwards in the cycle: M3
    QCOMPARE(std::llround(radio.frequencyHz()), there);
    QCOMPARE(ask(socket, "F " + QByteArray::number(here + 5)), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "l MEMORY_ACTIVE"), QByteArray("0\n")); // off a memory: none
    QCOMPARE(ask(socket, "G MEM_DOWN"), QByteArray("RPRT 0\n")); // from the last recalled M3: M1
    QCOMPARE(std::llround(radio.frequencyHz()), here);
    // Storing (long press on the keypad): E selects the button, MEM_STORE stores frequency
    // and mode there; the window fetches the list again.
    QSignalSpy stored(&radio, &app::Radio::memoriesStored);
    QCOMPARE(ask(socket, "F " + QByteArray::number(here + 300)), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "E 5"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "G MEM_STORE"), QByteArray("RPRT 0\n"));
    QCOMPARE(stored.count(), 1);
    {
        const QJsonArray slots = QJsonDocument::fromJson(radio.memorySlotsJson().toUtf8()).array();
        QCOMPARE(slots.size(), 5);
        QVERIFY(slots[3].isNull());
        QCOMPARE(std::llround(slots[4].toObject().value(QStringLiteral("hz")).toDouble()), here + 300);
        QCOMPARE(slots[4].toObject().value(QStringLiteral("mode")).toString(), radio.mode());
        // Filter and NR are stored too.
        QCOMPARE(slots[4].toObject().value(QStringLiteral("filter")).toString(),
                 radio.rx().value(QStringLiteral("filter")).toString());
        QCOMPARE(slots[4].toObject().value(QStringLiteral("nr_mode")).toString(),
                 radio.rx().value(QStringLiteral("nr_mode")).toString());
        QVERIFY(slots[2].isObject()); // the others stay
    }
    // Recall via rigctld restores filter and NR.
    {
        const QString filterBefore = radio.rx().value(QStringLiteral("filter")).toString();
        const QString other = filterBefore == QLatin1String("fil2") ? QStringLiteral("fil0") : QStringLiteral("fil2");
        radio.setRx(QStringLiteral("filter"), other);
        QCOMPARE(ask(socket, "E 5"), QByteArray("RPRT 0\n"));
        QCOMPARE(ask(socket, "G TO_VFO"), QByteArray("RPRT 0\n"));
        QCOMPARE(radio.rx().value(QStringLiteral("filter")).toString(), filterBefore);
    }
    QCOMPARE(ask(socket, "l MEMORY_ACTIVE"), QByteArray("5\n"));
    // The occupied buttons in one line, for the labels on the keypad.
    {
        const QByteArray memories = ask(socket, "\\get_memories");
        QVERIFY2(memories.contains(" 5:" + QByteArray::number(here + 300) + ":" + radio.mode().toUtf8() + "\n"),
                 memories.constData());
        QVERIFY(memories.startsWith("1:") && !memories.contains(" 4:"));
    }
    QSettings().remove(QStringLiteral("ui/memories/slots"));
    QCOMPARE(ask(socket, "\\get_memories"), QByteArray("0\n"));
    QCOMPARE(ask(socket, "G MEM_UP"), QByteArray("RPRT -9\n")); // nothing occupied

    // Volume in steps of 5 %, limited at the ends.
    QCOMPARE(ask(socket, "L AF 0.5"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "G AF_UP"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 105);
    QCOMPARE(ask(socket, "G AF_DOWN"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "G AF_DOWN"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 95);
    QCOMPARE(ask(socket, "L AF 0.99"), QByteArray("RPRT 0\n"));
    QCOMPARE(ask(socket, "G AF_UP"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 200);

    // AF set 1 and 2 like the buttons under AF; AF_SET read-only.
    QCOMPARE(ask(socket, "l AF_SET"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "G AF_SET2"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.afSet(), 2);
    QCOMPARE(ask(socket, "l AF_SET"), QByteArray("2\n"));
    QCOMPARE(ask(socket, "L AF_SET 1"), QByteArray("RPRT -1\n"));
    QCOMPARE(ask(socket, "G AF_SET1"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.afSet(), 1);

    // Tune with a fixed signal: on, another signal, off again with the same one.
    const auto txValue = [&radio](const char* key) { return radio.transmit()->settings().value(QLatin1String(key)); };
    QCOMPARE(ask(socket, "G TUNE_TWOTONE"), QByteArray("RPRT 0\n"));
    QVERIFY(txValue("tx_tune").toBool());
    QCOMPARE(txValue("tx_tune_signal").toString(), QStringLiteral("twotone"));
    QCOMPARE(ask(socket, "u TX_TUNE"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "G TUNE_SINE"), QByteArray("RPRT 0\n"));
    QVERIFY(txValue("tx_tune").toBool());
    QCOMPARE(txValue("tx_tune_signal").toString(), QStringLiteral("sine1000"));
    QCOMPARE(ask(socket, "G TUNE_SINE"), QByteArray("RPRT 0\n"));
    QVERIFY(!txValue("tx_tune").toBool());
    QCOMPARE(ask(socket, "G TUNE_PULSE"), QByteArray("RPRT 0\n"));
    QCOMPARE(txValue("tx_tune_signal").toString(), QStringLiteral("pulse"));
    // Sine 50 % and 25 % are gone.
    QVERIFY(ask(socket, "G TUNE_SINE50").startsWith("RPRT -"));
    QCOMPARE(ask(socket, "U TX_TUNE 0"), QByteArray("RPRT 0\n"));
    QVERIFY(!txValue("tx_tune").toBool());
    // Noise and speech noise likewise.
    QCOMPARE(ask(socket, "G TUNE_NOISE"), QByteArray("RPRT 0\n"));
    QCOMPARE(txValue("tx_tune_signal").toString(), QStringLiteral("noise"));
    QCOMPARE(ask(socket, "G TUNE_SPEECH"), QByteArray("RPRT 0\n"));
    QCOMPARE(txValue("tx_tune_signal").toString(), QStringLiteral("speech"));
    QVERIFY(txValue("tx_tune").toBool());
    QCOMPARE(ask(socket, "G TUNE_SPEECH"), QByteArray("RPRT 0\n"));
    QVERIFY(!txValue("tx_tune").toBool());
    // TX offset calibration: this configuration has no callsign, so TX_CAL is
    // refused before anything is sent (the run itself: tst_rig txAbgleichImRig).
    QCOMPARE(ask(socket, "u TX_CAL_RUNNING"), QByteArray("0\n"));
    QVERIFY(ask(socket, "G TX_CAL_APPLY").startsWith("RPRT -"));
    QVERIFY(ask(socket, "G TX_CAL").startsWith("RPRT -"));
    QCOMPARE(ask(socket, "u TX_CAL_RUNNING"), QByteArray("0\n"));
    QVERIFY(radio.txCalibration().value(QStringLiteral("reason")).toString().contains(QStringLiteral("Rufzeichen")));
    QVERIFY(ask(socket, "G TX_CAL_APPLY").startsWith("RPRT -"));
    QVERIFY(!txValue("tx_tune").toBool());

    // Roger beep and CW ID exclude each other; without a callsign no CW ID. QTOC-Decode
    // is the check box beside QTOC.
    QCOMPARE(ask(socket, "U ROGER 1"), QByteArray("RPRT 0\n"));
    QCOMPARE(txValue("roger_peep").toString(), QStringLiteral("quindar"));
    QCOMPARE(ask(socket, "u ROGER"), QByteArray("1\n"));
    QCOMPARE(ask(socket, "u CW_ID"), QByteArray("0\n"));
    QVERIFY(ask(socket, "U CW_ID 1").startsWith("RPRT -"));
    QCOMPARE(txValue("roger_peep").toString(), QStringLiteral("quindar"));
    QCOMPARE(ask(socket, "U ROGER 0"), QByteArray("RPRT 0\n"));
    QCOMPARE(txValue("roger_peep").toString(), QStringLiteral("off"));
    const bool decodeWas = radio.qtocDecode();
    QCOMPARE(ask(socket, decodeWas ? "U QTOC_DECODE 0" : "U QTOC_DECODE 1"), QByteArray("RPRT 0\n"));
    QCOMPARE(radio.qtocDecode(), !decodeWas);
    radio.setQtocDecode(decodeWas);

    // The list names the rig's band buttons.
    socket.write("\\dump_controls\n");
    QByteArray dump;
    QTRY_VERIFY_WITH_TIMEOUT((dump += socket.readAll()).endsWith("RPRT 0\n"), 3000);
    QVERIFY(dump.contains("level BAND choice " + bands.first().toUtf8()));
    QVERIFY(dump.contains("qo100 rw styxmtr\n"));
    QVERIFY(dump.contains("level MODE choice USB,LSB,"));

    radio.setRigctld(false, 4532);
    radio.close();
}

namespace {

// Answers only aux_read_audio, with what the test queued, and counts the reads.
class ScriptedAux : public app::RigClient {
public:
    std::string queued;
    int reads = 0;
    void open() override {}
    wire::Value call(const std::string& name, std::vector<wire::Value> args) override {
        if (name != "aux_read_audio") {
            throw std::runtime_error("unexpected: " + name);
        }
        ++reads;
        lastSlot = int(args.at(0).asInt());
        return wire::Value::bytes(std::exchange(queued, std::string()));
    }
    wire::Value get(const std::string&) override { return {}; }
    bool has(const std::string&) const override { return true; }
    std::string readAudio(double) override { return {}; }
    void writeTx(const std::string&, int) override {}
    void close() override {}
    int lastSlot = -1;
};

} // namespace

// The speaker's share of a memory receive window: the main audio unchanged
// without a slot; with one, the slot's audio in the same block length, its
// backlog dropped, playback after one and a half blocks.
void TstApp::auxFeedSwapsTheSpeakerAudio() {
    ScriptedAux client;
    app::AuxFeed feed;
    const std::string main(960, 'm'); // 10 ms at 48 kHz, 16 bit
    QCOMPARE(feed.replace(client, -1, main), main);
    QCOMPARE(client.reads, 0);
    // Switching over: the backlog goes, the reserve is not there yet: silence.
    client.queued = std::string(96'000, 'o');
    QCOMPARE(feed.replace(client, 2, main), std::string(960, '\0'));
    QCOMPARE(client.lastSlot, 2);
    client.queued = std::string(1000, 'a');
    QCOMPARE(feed.replace(client, 2, main), std::string(960, '\0')); // 1000 < 1440
    client.queued = std::string(1000, 'a');
    QCOMPARE(feed.replace(client, 2, main), std::string(960, 'a')); // 2000 there, 1040 left
    client.queued = std::string(960, 'a');
    QCOMPARE(feed.replace(client, 2, main), std::string(960, 'a'));
    // Ran dry: the rest, then silence until the reserve is back.
    const std::string partial = feed.replace(client, 2, main);
    QCOMPARE(partial, std::string(960, 'a')); // 80 left
    const std::string dry = feed.replace(client, 2, main);
    QCOMPARE(dry, std::string(80, 'a') + std::string(880, '\0'));
    QCOMPARE(feed.replace(client, 2, main), std::string(960, '\0'));
    // Back to the main receiver: its audio again, nothing read.
    const int reads = client.reads;
    QCOMPARE(feed.replace(client, -1, main), main);
    QCOMPARE(client.reads, reads);
}

// A receiver that plays on a cable of its own and is heard at the speaker as well:
// the cable alone reads from the rig, the speaker gets the copy, both the whole audio.
void TstApp::auxFeedSharesWithTheCable() {
    ScriptedAux client;
    app::AuxTaps taps;
    app::AuxFeed feed(&taps);
    const std::string main(960, 'm');
    taps[2].setActive(true);
    taps[2].push(std::string(5000, 'o')); // backlog, dropped on switching over
    QCOMPARE(feed.replace(client, 2, main), std::string(960, '\0'));
    taps[2].push(std::string(11'000, 'a')); // 1440 plus the reserve of 9600 not reached
    QCOMPARE(feed.replace(client, 2, main), std::string(960, '\0'));
    taps[2].push(std::string(1000, 'a'));
    QCOMPARE(feed.replace(client, 2, main), std::string(960, 'a'));
    QCOMPARE(client.reads, 0);
    // Another receiver without a cable, and this one after the cable is gone: from the rig.
    QCOMPARE(feed.replace(client, 3, main), std::string(960, '\0'));
    QVERIFY(client.reads > 0);
    QCOMPARE(client.lastSlot, 3);
    taps[2].setActive(false);
    feed.replace(client, 2, main);
    QCOMPARE(client.lastSlot, 2);
}

// A cable that is not there must not end up on the system default, i.e. the speaker.
void TstApp::audioOutRequiresTheDevice() {
    app::AudioOut out([](double) { return std::string(); }, false, 120, 500, "StyXmtr no such sound card");
    out.setDeviceRequired(true);
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, out.start());
    QVERIFY(!out.running());
}
