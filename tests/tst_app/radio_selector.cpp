// The radios of Settings > Radio: migration, their own values, and that a
// receiver never transmits.
#include <QJSValue>

#include "tst_app.h"

#include "app/console_face.h"
#include "app/radio_profiles.h"
#include "../fake_web_sdr.h"

namespace {

// Every test starts without radios and leaves none behind, and none of their values.
void forgetRadios() {
    QSettings settings;
    settings.remove(QStringLiteral("radios"));
    settings.remove(QStringLiteral("connection"));
    for (const QString& key : app::RadioProfiles::valueKeys()) {
        settings.remove(key);
    }
}

QString idAt(const app::Radio& radio, int index) {
    return radio.radios().at(index).toMap().value(QStringLiteral("id")).toString();
}

QVariant now(const app::Radio& radio, const char* key) {
    return radio.activeRadio().value(QLatin1String(key));
}

} // namespace

// The settings so far become the first radio, once. What was connected last stays in use.
void TstApp::radiosTakeOverTheSettings() {
    const auto clean = qScopeGuard(forgetRadios);
    const wire::Value plain = wire::Value::map(); // without uri, as without --uri
    forgetRadios();
    {
        app::Radio radio(plain, {true, false});
        radio.useActiveRadio();
        QCOMPARE(radio.uri(), QStringLiteral("synth:")); // nothing remembered: simulated
        QCOMPARE(radio.radios().size(), 2);
        QCOMPARE(radio.radios().at(1).toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("ADALM-Pluto USB"));
    }
    for (const bool bridge : {false, true}) {
        forgetRadios();
        QSettings settings;
        settings.setValue(QStringLiteral("local/uri"), QStringLiteral("ip:192.0.2.7"));
        settings.setValue(QStringLiteral("remote/address"), QStringLiteral("192.0.2.8:52100"));
        settings.setValue(QStringLiteral("remote/token"), QStringLiteral("geheim"));
        settings.setValue(QStringLiteral("station/xo_ppm"), 1.5);
        settings.setValue(QStringLiteral("connection/last"), bridge ? QStringLiteral("remote") : QStringLiteral("local"));
        for (int start = 0; start < 2; ++start) { // the second start finds the radios
            app::Radio radio(plain, {true, false});
            radio.useActiveRadio();
            QCOMPARE(radio.radios().size(), 3);
            QCOMPARE(now(radio, "link").toString(), bridge ? QStringLiteral("bridge") : QStringLiteral("ethernet"));
            QCOMPARE(radio.remoteAddress(), bridge ? QStringLiteral("192.0.2.8:52100") : QString());
            QCOMPARE(radio.savedLocalUri(), QStringLiteral("ip:192.0.2.7")); // the bridge opens it
            QCOMPARE(now(radio, "suggested").toString(),
                     bridge ? QStringLiteral("ADALM-Pluto 192.0.2.8:52100") : QStringLiteral("ADALM-Pluto 192.0.2.7"));
            QCOMPARE(QSettings().value(QStringLiteral("station/xo_ppm")).toDouble(), 1.5);
        }
    }
    // The key of a radio not in use stays out of the diagnostics as well.
    QSettings settings;
    settings.setValue(QStringLiteral("radios/r1/values/remote/token"), QStringLiteral("geheim456"));
    QVERIFY(!app::diagnostics::settingsText(settings).contains(QStringLiteral("geheim456")));
}

// New, copy, change and delete: each radio finds its own values again.
void TstApp::radiosKeepTheirValues() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    QSettings settings;
    settings.setValue(QStringLiteral("tx/power_max_dbm"), -5.0);
    settings.setValue(QStringLiteral("station/xo_ppm"), 2.0);
    settings.setValue(QStringLiteral("calibration/gain_db"), 40.0);
    app::Radio radio(wire::Value::map(), {true, false});
    radio.useActiveRadio();
    QVERIFY(!radio.copyRadio()); // the simulated transponder is fixed
    QVERIFY(!radio.removeRadio());
    QVERIFY(!radio.updateRadio({{QStringLiteral("name"), QStringLiteral("x")}}));

    const QString first = idAt(radio, 1);
    QVERIFY(radio.selectRadio(first));
    QVERIFY(radio.updateRadio({{QStringLiteral("name"), QStringLiteral("Dach")}}));

    QVERIFY(radio.copyRadio());
    const QString copy = now(radio, "id").toString();
    QCOMPARE(now(radio, "name").toString(), QStringLiteral("Dach (2)"));
    QCOMPARE(radio.powerMaxDbm().toDouble(), -5.0);
    QVERIFY(!QSettings().contains(QStringLiteral("station/xo_ppm")));
    QVERIFY(!QSettings().contains(QStringLiteral("calibration/gain_db")));

    QVERIFY(radio.addRadio());
    const QString added = now(radio, "id").toString();
    QCOMPARE(radio.powerMaxDbm().toDouble(), app::RadioProfiles::kNewPowerMaxDbm);
    QVERIFY(radio.updateRadio({{QStringLiteral("link"), QStringLiteral("ethernet")},
                               {QStringLiteral("address"), QStringLiteral("192.0.2.9")},
                               {QStringLiteral("model"), QStringLiteral("LibreSDR")}}));
    QCOMPARE(now(radio, "suggested").toString(), QStringLiteral("LibreSDR 192.0.2.9"));
    // Without a name of its own the radio follows model and address; twins get a number.
    const auto shown = [&] { return radio.radios().last().toMap().value(QStringLiteral("name")).toString(); };
    QCOMPARE(shown(), QStringLiteral("LibreSDR 192.0.2.9"));
    QVERIFY(radio.copyRadio());
    QCOMPARE(shown(), QStringLiteral("LibreSDR 192.0.2.9 (2)"));
    QVERIFY(radio.removeRadio());
    QCOMPARE(now(radio, "id").toString(), added);

    QVERIFY(radio.selectRadio(first));
    QCOMPARE(radio.powerMaxDbm().toDouble(), -5.0);
    QCOMPARE(QSettings().value(QStringLiteral("station/xo_ppm")).toDouble(), 2.0);
    QCOMPARE(QSettings().value(QStringLiteral("calibration/gain_db")).toDouble(), 40.0);
    QVERIFY(radio.selectRadio(added));
    QCOMPARE(now(radio, "address").toString(), QStringLiteral("192.0.2.9"));
    QCOMPARE(radio.powerMaxDbm().toDouble(), app::RadioProfiles::kNewPowerMaxDbm);

    QVERIFY(radio.selectRadio(copy));
    QVERIFY(radio.removeRadio()); // the next one takes over, with its values
    QCOMPARE(now(radio, "id").toString(), added);
    QCOMPARE(radio.powerMaxDbm().toDouble(), app::RadioProfiles::kNewPowerMaxDbm);
    QSettings check;
    check.beginGroup(QStringLiteral("radios/") + copy);
    QVERIFY(check.allKeys().isEmpty());
}

// Connect opens the radio in use; a change closes the connection and waits.
void TstApp::radioInUseIsTheTarget() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const QString pluto = now(radio, "id").toString();
    QVERIFY(radio.updateRadio({{QStringLiteral("address"), QString()}}));
    radio.open(); // without an address it does not silently open the simulated transponder
    QVERIFY(!radio.busy() && !radio.connected());
    QVERIFY(!radio.errorText().isEmpty());
    QVERIFY(radio.updateRadio({{QStringLiteral("address"), QStringLiteral("fake:")}}));
    QVERIFY(radio.localDevice());
    radio.open();
    QTRY_VERIFY2_WITH_TIMEOUT(radio.connected(), qPrintable(radio.errorText()), 10000);
    QVERIFY(!radio.updateRadio({{QStringLiteral("address"), QStringLiteral("ip:192.0.2.1")}}));
    QCOMPARE(now(radio, "address").toString(), QStringLiteral("fake:"));
    QVERIFY(radio.updateRadio({{QStringLiteral("name"), QStringLiteral("Test")}})); // a name is only a name

    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->onAir(), 5000);
    QVERIFY(!radio.selectRadio(QStringLiteral("synth")));
    QVERIFY(!radio.removeRadio());
    QCOMPARE(now(radio, "id").toString(), pluto);
    QVERIFY(radio.connected());
    radio.transmit()->setPtt(false);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.transmit()->onAir(), 5000);

    QVERIFY(radio.selectRadio(QStringLiteral("synth")));
    QVERIFY(!radio.connected() && !radio.busy());
    QCOMPARE(radio.uri(), QStringLiteral("synth:"));
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.close();
}

// A radio of the kind receiver: the rig is opened without transmitting.
void TstApp::radioReceiverNeverTransmits() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.transmit()->allowed());
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio(
        {{QStringLiteral("address"), QStringLiteral("fake:")}, {QStringLiteral("receiver"), true}}));
    QVERIFY(!radio.transmit()->allowed());
    radio.open();
    QTRY_VERIFY2_WITH_TIMEOUT(radio.connected(), qPrintable(radio.errorText()), 10000);
    QVERIFY(!radio.transmit()->available());
    radio.transmit()->setPtt(true);
    QTest::qWait(300);
    QVERIFY(!radio.transmit()->onAir());
    radio.close();
    QVERIFY(radio.selectRadio(QStringLiteral("synth")));
    QVERIFY(radio.transmit()->allowed());
    // --no-tx holds for every radio.
    app::Radio locked(wire::Value::map(), {true, false, false});
    locked.useActiveRadio();
    QVERIFY(!locked.transmit()->allowed());
}

// Keyer, console, MIDI and Hamlib go through the same port: on a receiver whatever only
// serves transmitting is not there, receiving stays.
void TstApp::radioReceiverHasNoTransmitControls() {
    using app::rigctld::Control;
    // Against the table: exactly these areas are for transmitting.
    QStringList kept;
    for (const Control& c : app::rigctld::controls()) {
        if (!c.key.empty() && !app::rigctld::transmitControl(c.key)) {
            kept << QString::fromStdString(c.key).section(QLatin1Char('/'), 0, 0);
        }
    }
    kept.removeDuplicates();
    kept.sort();
    QCOMPARE(kept, (QStringList{QStringLiteral("audio"), QStringLiteral("auto"), QStringLiteral("beacon"),
                                QStringLiteral("memory"), QStringLiteral("meter"), QStringLiteral("radio"),
                                QStringLiteral("rx"), QStringLiteral("scope"), QStringLiteral("tune"),
                                QStringLiteral("vfo")}));

    const std::string full = app::rigctld::dumpState(false);
    const std::string receiver = app::rigctld::dumpState(true);
    QVERIFY(full.find("1800000.000000") != std::string::npos && full.find("ptt_type=0x1") != std::string::npos);
    QVERIFY(receiver.find("1800000.000000") == std::string::npos && receiver.find("ptt_type=0x0") != std::string::npos);
    QCOMPARE(std::count(receiver.begin(), receiver.end(), '\n') + 1, std::count(full.begin(), full.end(), '\n'));

    using app::console::transmitFunction;
    for (const char* id : {"ptt_hold", "ptt_toggle", "offset:XIT", "voice:3", "switch:VOX", "switch:XIT", "switch:SPLIT",
                           "level:MICGAIN", "op:REC_PLAY", "op:TUNE_SINE"}) {
        QVERIFY2(transmitFunction(id), id);
    }
    for (const char* id : {"vfo", "offset:RIT", "switch:NR", "switch:RIT", "level:AF", "op:REC", "op:BAND_UP", "memory:1"}) {
        QVERIFY2(!transmitFunction(id), id);
    }

    // At a radio, over the network.
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio(
        {{QStringLiteral("address"), QStringLiteral("fake:")}, {QStringLiteral("receiver"), true}}));
    radio.open();
    QTRY_VERIFY2_WITH_TIMEOUT(radio.connected(), qPrintable(radio.errorText()), 10000);
    radio.setRigctld(true, 0);
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, quint16(radio.rigctld().value(QStringLiteral("port")).toInt()));
    QVERIFY(socket.waitForConnected(3000));
    const QByteArray done("RPRT 0\n");
    QCOMPARE(ask(socket, "L AF 0.75"), done);
    QCOMPARE(ask(socket, "U RIT 1"), done);
    for (const char* line : {"U VOX 1", "U XIT 1", "L MICGAIN 0.5", "G TUNE_SINE", "T 1", "L POWER_MAX -10"}) {
        const QByteArray answer = ask(socket, line);
        QVERIFY2(answer.startsWith("RPRT -"), QByteArray(line) + " -> " + answer);
    }
    QVERIFY(!radio.transmit()->onAir());
    QVERIFY(!radio.vfo().value(QStringLiteral("xit")).toBool());
    radio.setRigctld(false, 0);
    radio.close();
}

// The receive range only narrows what the chip reaches. That it holds when tuning:
// tst_rig, receiveRangeHoldsAtTheDevice.
void TstApp::radioRangeOnlyNarrows() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const auto range = [](double low, double high) {
        return QVariantMap{{QStringLiteral("low_mhz"), low}, {QStringLiteral("high_mhz"), high}};
    };
    QVERIFY(!radio.updateRadio(range(60, 3800)));
    QVERIFY(!radio.updateRadio(range(400, 6001)));
    QVERIFY(!radio.updateRadio(range(800, 400)));
    QVERIFY(radio.updateRadio(range(400, 800)));
    QCOMPARE(now(radio, "low_mhz").toDouble(), 400.0);
    QVERIFY(radio.selectRadio(QStringLiteral("synth")));
    QCOMPARE(now(radio, "high_mhz").toDouble(), app::RadioProfiles::kHighMhz);
}

// The stick at the computer of a StyXmtr-Bridge: address and key are those of the bridge, the
// stick goes along as its device.
void TstApp::radioStickAtTheBridge() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const auto change = [&](const char* key, const QVariant& value) {
        return radio.updateRadio({{QLatin1String(key), value}});
    };
    QVERIFY(change("link", QStringLiteral("bridge")));
    QVERIFY(change("address", QStringLiteral("192.0.2.5:52100")));
    QVERIFY(change("token", QStringLiteral("geheim")));
    QVERIFY(change("device", QStringLiteral("ip:192.0.2.9")));
    // Another device at the same bridge: its address and key stay.
    QVERIFY(change("model", QStringLiteral("RTL-SDR")));
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("bridge"));
    QVERIFY(now(radio, "bridge_possible").toBool());
    QCOMPARE(radio.uri(), QStringLiteral("192.0.2.5:52100"));
    QCOMPARE(now(radio, "token").toString(), QStringLiteral("geheim"));
    QCOMPARE(now(radio, "device").toString(), QStringLiteral("rtl:0"));
    QCOMPARE(now(radio, "suggested").toString(), QStringLiteral("RTL-SDR 192.0.2.5:52100"));
    QVERIFY(radio.receiveOnly());
    // The stick belongs under "device", the bridge under "address".
    QVERIFY(!change("address", QStringLiteral("rtl:0")));
    QVERIFY2(radio.errorText().contains(QStringLiteral("Gerät")), qPrintable(radio.errorText()));
    QVERIFY(!change("device", QStringLiteral("ip:192.0.2.9")));
    QVERIFY(change("device", QStringLiteral("00000001")));
    QCOMPARE(now(radio, "device").toString(), QStringLiteral("rtl:00000001"));
    QVERIFY(change("address", QStringLiteral("plutopi.local"))); // no "rtl:" in front
    QCOMPARE(radio.uri(), QStringLiteral("plutopi.local"));
    {
        app::Radio again(wire::Value::map(), {true, false, true}); // the next start
        again.useActiveRadio();
        QCOMPARE(again.uri(), QStringLiteral("plutopi.local"));
        QCOMPARE(now(again, "link").toString(), QStringLiteral("bridge"));
        QCOMPARE(now(again, "device").toString(), QStringLiteral("rtl:00000001"));
        QVERIFY(again.receiveOnly());
    }
    // Plugged into this computer instead, and back.
    QVERIFY(change("link", QStringLiteral("usb")));
    QCOMPARE(radio.uri(), QStringLiteral("rtl:00000001"));
    QVERIFY(change("link", QStringLiteral("bridge")));
    QCOMPARE(radio.uri(), QStringLiteral("plutopi.local"));
    // The Pluto has its own address behind the bridge; the Airspy is not offered there.
    QVERIFY(change("model", QStringLiteral("ADALM-Pluto")));
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("bridge"));
    QCOMPARE(now(radio, "device").toString(), QStringLiteral("ip:192.0.2.9"));
    QVERIFY(change("model", QStringLiteral("Airspy HF+ Discovery")));
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("usb"));
    QVERIFY(change("link", QStringLiteral("bridge")));
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("usb"));
    QCOMPARE(radio.uri(), QStringLiteral("airspyhf:0"));
    // Turning passes over the gap of the Airspy, unless the receive range ends before it.
    QCOMPARE(radio.turnTo(40e6), 60e6);
    QCOMPARE(radio.turnTo(20e6), 20e6);
    QVERIFY(change("high_mhz", 31.0));
    QCOMPARE(radio.turnTo(40e6), 40e6);
}

// An RTL-SDR stick at the computer of the service. Without one the service has to look for it
// by the address sent along; with STYXMTR_RTL_LIVE=rtl:0 a real stick has to receive.
void TstApp::stickOverTheService() {
    NetService service(QStringLiteral(STYXMTR_SERVICE_EXE), {});
    const int port = service.port();
    QVERIFY2(port > 0, qPrintable(service.log()));
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio({{QStringLiteral("model"), QStringLiteral("RTL-SDR")}}));
    QVERIFY(radio.updateRadio({{QStringLiteral("link"), QStringLiteral("bridge")}}));
    const QString live = qEnvironmentVariable("STYXMTR_RTL_LIVE");
    QVERIFY(radio.updateRadio({{QStringLiteral("address"), QStringLiteral("127.0.0.1:%1").arg(port)},
                               {QStringLiteral("token"), service.token},
                               {QStringLiteral("device"), live.isEmpty() ? QStringLiteral("rtl:keiner-da") : live}}));
    QSignalSpy sweeps(&radio, &app::Radio::sweep);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(!radio.busy(), 20000);
    if (live.isEmpty()) {
        QVERIFY(!radio.connected());
        // Without librtlsdr that name, otherwise that there is no such stick.
        QVERIFY2(radio.errorText().contains(QStringLiteral("RTL-SDR-Stick")) ||
                     radio.errorText().contains(QStringLiteral("librtlsdr")),
                 qPrintable(radio.errorText()));
        return;
    }
    QVERIFY2(radio.connected(), qPrintable(radio.errorText() + QLatin1Char('\n') + service.log()));
    QVERIFY(radio.describe().contains(QStringLiteral("RTL")));
    QVERIFY(!radio.transmit()->available());
    QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() >= 30, 10000);
    QVERIFY(radio.audio() != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(radio.audio()->stats().played > 48'000, 10000);
    qInfo("%s, %.0f Hz, %d Bilder", qPrintable(radio.describe()), radio.frequencyHz(), int(sweeps.count()));
    radio.close();
}

// An RTL-SDR stick: a receiver on USB with a reach, an address and rates of its own. What
// belongs to the Pluto is kept until the model changes back.
void TstApp::radioStickIsAReceiver() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const auto change = [&](const char* key, const QVariant& value) {
        return radio.updateRadio({{QLatin1String(key), value}});
    };
    QVERIFY(change("address", QStringLiteral("ip:192.0.2.9")));
    QVERIFY(!change("address", QStringLiteral("rtl:0"))); // the model says what it is
    radio.setXoPpm(1.5);
    QVERIFY(change("model", QStringLiteral("RTL-SDR")));
    QVERIFY(radio.receiveOnly());
    QVERIFY(!radio.transmit()->allowed());
    QVERIFY(now(radio, "usb_receiver").toBool());
    QCOMPARE(radio.uri(), QStringLiteral("rtl:0"));
    QCOMPARE(now(radio, "suggested").toString(), QStringLiteral("RTL-SDR USB"));
    QCOMPARE(now(radio, "low_mhz").toDouble(), 24.0);
    QCOMPARE(now(radio, "high_mhz").toDouble(), 1766.0);
    QCOMPARE(radio.xoPpm().toDouble(), 0.0);
    QVERIFY(radio.xoApply()); // the stick forgets it with every connection
    QCOMPARE(radio.sampleRateChoices().size(), 3);
    QCOMPARE(radio.sampleRateHz().toDouble(), 768'000.0);

    // Always a receiver without a network socket, whatever is asked for.
    QVERIFY(change("receiver", false));
    QVERIFY(change("link", QStringLiteral("ethernet")));
    QVERIFY(radio.receiveOnly());
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("usb"));
    QVERIFY(!change("high_mhz", 2000));
    QVERIFY(change("low_mhz", 24));
    QVERIFY(!change("address", QStringLiteral("ip:192.168.2.1")));
    QVERIFY(change("address", QStringLiteral("00000001"))); // the serial number alone
    QCOMPARE(radio.uri(), QStringLiteral("rtl:00000001"));

    // The next start finds it the same.
    {
        app::Radio again(wire::Value::map(), {true, false, true});
        again.useActiveRadio();
        QVERIFY(again.receiveOnly());
        QCOMPARE(again.uri(), QStringLiteral("rtl:00000001"));
        QCOMPARE(now(again, "low_mhz").toDouble(), 24.0);
    }
    // Back to a Pluto with its own values; it transmits only once somebody says so.
    QVERIFY(change("model", QStringLiteral("Pluto Plus")));
    QCOMPARE(radio.uri(), QStringLiteral("ip:192.0.2.9"));
    QCOMPARE(radio.xoPpm().toDouble(), 1.5);
    QCOMPARE(now(radio, "low_mhz").toDouble(), app::RadioProfiles::kLowMhz);
    QVERIFY(radio.receiveOnly());
    QVERIFY(change("model", QStringLiteral("RTL-SDR")));
    QCOMPARE(radio.uri(), QStringLiteral("rtl:00000001"));
}

// An Airspy HF+ Discovery: values of its own, apart from those of a stick and of a Pluto.
void TstApp::radioAirspyHasItsOwnReach() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const auto change = [&](const char* key, const QVariant& value) {
        return radio.updateRadio({{QLatin1String(key), value}});
    };
    QVERIFY(change("address", QStringLiteral("ip:192.0.2.9")));
    QVERIFY(!change("address", QStringLiteral("airspyhf:0")));
    QVERIFY2(radio.errorText().contains(QStringLiteral("Airspy HF+")), qPrintable(radio.errorText()));
    QVERIFY(change("model", QStringLiteral("RTL-SDR")));
    QVERIFY(change("address", QStringLiteral("7")));
    QVERIFY(change("model", QStringLiteral("Airspy HF+ Discovery")));
    QVERIFY(radio.receiveOnly());
    QVERIFY(now(radio, "usb_receiver").toBool());
    QCOMPARE(radio.uri(), QStringLiteral("airspyhf:0"));
    QCOMPARE(now(radio, "device_name").toString(), QStringLiteral("Airspy HF+"));
    QCOMPARE(now(radio, "low_mhz").toDouble(), 0.0005);
    QCOMPARE(now(radio, "high_mhz").toDouble(), 260.0);
    QCOMPARE(radio.sampleRateChoices(), QVariantList{768'000.0});
    QVERIFY(radio.xoApply());
    QVERIFY(!change("address", QStringLiteral("rtl:0")));
    QVERIFY(change("address", QStringLiteral("3B52ABCD12345678")));
    QCOMPARE(radio.uri(), QStringLiteral("airspyhf:3B52ABCD12345678"));
    QVERIFY(change("low_mhz", 1.8));
    QVERIFY(!change("high_mhz", 300));
    QVERIFY(change("model", QStringLiteral("RTL-SDR")));
    QCOMPARE(radio.uri(), QStringLiteral("rtl:7"));
    QCOMPARE(now(radio, "low_mhz").toDouble(), 24.0);
    QVERIFY(change("model", QStringLiteral("LibreSDR")));
    QCOMPARE(radio.uri(), QStringLiteral("ip:192.0.2.9"));
    QVERIFY(change("model", QStringLiteral("Airspy HF+ Discovery")));
    QCOMPARE(radio.uri(), QStringLiteral("airspyhf:3B52ABCD12345678"));
}

// Without the CMake option STYXMTR_WEBSDR: not on the list, a stored one stays but is not opened.
void TstApp::radioWebSdrNotOffered() {
    const bool offered = app::RadioProfiles::webOffered();
    const auto clean = qScopeGuard([&] {
        app::RadioProfiles::offerWeb(offered);
        forgetRadios();
    });
    forgetRadios();
    const QString web = QStringLiteral("Web-SDR");
    fake_web::FakeKiwi kiwi;
    app::RadioProfiles::offerWeb(true);
    {
        app::Radio radio(wire::Value::map(), {true, false, true});
        radio.useActiveRadio();
        QVERIFY(radio.radioModels().contains(web));
        QVERIFY(radio.addRadio());
        QVERIFY(radio.updateRadio({{QStringLiteral("model"), web}}));
        QVERIFY(radio.updateRadio({{QStringLiteral("address"), kiwi.address()}}));
    }
    app::RadioProfiles::offerWeb(false);
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(!radio.radioModels().contains(web));
    QCOMPARE(now(radio, "model").toString(), web);
    QCOMPARE(now(radio, "address").toString(), kiwi.address());
    radio.open();
    QVERIFY(!radio.busy());
    QVERIFY2(radio.errorText().contains(QStringLiteral("nicht über einen Web-SDR")), qPrintable(radio.errorText()));
    QVERIFY(radio.updateRadio({{QStringLiteral("model"), QStringLiteral("RTL-SDR")}}));
    QVERIFY(radio.updateRadio({{QStringLiteral("model"), web}})); // not offered: nothing changes
    QCOMPARE(now(radio, "model").toString(), QStringLiteral("RTL-SDR"));
}

// A KiwiSDR on the Internet: the address as in the browser, its password apart from it, and
// the connection with everything the program asks a radio for.
void TstApp::radioWebSdr() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    const auto change = [&](const char* key, const QVariant& value) {
        return radio.updateRadio({{QLatin1String(key), value}});
    };
    QVERIFY(radio.modes().contains(QStringLiteral("WFM")));
    QVERIFY(change("model", QStringLiteral("Web-SDR")));
    QVERIFY(radio.receiveOnly());
    QVERIFY(now(radio, "web").toBool());
    QVERIFY(!now(radio, "usb_receiver").toBool());
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("web"));
    QVERIFY(!radio.modes().contains(QStringLiteral("RADE")));
    QCOMPARE(now(radio, "address").toString(), QString());
    radio.open();
    QVERIFY2(radio.errorText().contains(QStringLiteral("fehlt die Adresse")), qPrintable(radio.errorText()));
    QVERIFY(!change("address", QStringLiteral("ftp://a.example")));
    QVERIFY(change("link", QStringLiteral("bridge"))); // stays what it is
    QCOMPARE(now(radio, "link").toString(), QStringLiteral("web"));

    // A password in the address goes where it is not shown, and not to another server.
    QVERIFY(change("address", QStringLiteral("http://:geheim@a.example:8073/")));
    QCOMPARE(now(radio, "address").toString(), QStringLiteral("http://a.example:8073/"));
    QCOMPARE(now(radio, "token").toString(), QStringLiteral("geheim"));
    QVERIFY(change("address", QStringLiteral("b.example")));
    QCOMPARE(now(radio, "token").toString(), QString());
    QCOMPARE(now(radio, "suggested").toString(), QStringLiteral("Web-SDR b.example"));

    fake_web::FakeKiwi kiwi;
    QVERIFY(change("address", kiwi.address()));
    QSettings().setValue(QStringLiteral("radio/frequency_hz"), 10'489'750'000.0); // not there
    QSettings().setValue(QStringLiteral("scope/scope_resolution"), QStringLiteral("fine"));
    radio.setShare(false);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QCOMPARE(radio.frequencyHz(), 7'100'000.0);
    QCOMPARE(QSettings().value(QStringLiteral("scope/scope_resolution")).toString(), QStringLiteral("fine"));
    radio.setFrequency(7'101'000.0);
    radio.setMode(QStringLiteral("LSB"));
    QTRY_VERIFY(kiwi.last(QStringLiteral("SET mod=")).startsWith(QLatin1String("SET mod=lsb")));
    QVERIFY(kiwi.last(QStringLiteral("SET mod=")).endsWith(QLatin1String("freq=7101.000")));
    QTest::qWait(1'500); // several rounds of polling
    QCOMPARE(radio.errorText(), QString());
    radio.setShare(true); // not for somebody else's receiver: no new connection
    QVERIFY(radio.connected());
    radio.setShare(false);
    kiwi.drop();
    QTRY_VERIFY(!radio.connected());
    QVERIFY2(radio.errorText().contains(QStringLiteral("beendet")), qPrintable(radio.errorText()));
}

// The remembered frequency is out of reach of the radio: it starts where its range begins.
// Within reach it stays (requested by the author, 31 Dec 2026).
void TstApp::radioStartsWhereItsRangeBegins() {
    const QString key = QStringLiteral("radio/frequency_hz");
    const QVariant before = QSettings().value(key);
    const auto clean = qScopeGuard([&] {
        forgetRadios();
        QSettings().setValue(key, before);
    });
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio({{QStringLiteral("address"), QStringLiteral("synth:1")},
                               {QStringLiteral("low_mhz"), 144.0},
                               {QStringLiteral("high_mhz"), 146.0}}));
    const auto startsAt = [&](double remembered) {
        QSettings().setValue(key, remembered);
        radio.open();
        [&] { QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000); }();
        const double hz = radio.frequencyHz();
        radio.close();
        return hz;
    };
    QCOMPARE(startsAt(10'489'750'000.0), 144e6); // QO-100: 739 MHz at the device
    QCOMPARE(startsAt(145'500'000.0), 145.5e6);
    QCOMPARE(startsAt(7'100'000.0), 144e6);
    QVERIFY(radio.updateRadio({{QStringLiteral("low_mhz"), 70.0}, {QStringLiteral("high_mhz"), 6000.0}}));
    QCOMPARE(startsAt(10'489'750'000.0), 10'489.75e6);
}

// Each radio comes back on the frequency last used with it (requested by the author, 31 Dec 2026).
void TstApp::radioKeepsItsFrequency() {
    const QString key = QStringLiteral("radio/frequency_hz");
    const QVariant before = QSettings().value(key);
    const auto clean = qScopeGuard([&] {
        forgetRadios();
        QSettings().setValue(key, before);
    });
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    const auto addBetween = [&](double low, double high) {
        return radio.addRadio() && radio.updateRadio({{QStringLiteral("address"), QStringLiteral("synth:1")},
                                                      {QStringLiteral("low_mhz"), low},
                                                      {QStringLiteral("high_mhz"), high}});
    };
    const auto connected = [&] {
        radio.open();
        [&] { QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000); }();
        return radio.frequencyHz();
    };
    QSettings().setValue(key, 145'500'000.0);
    QVERIFY(addBetween(70.0, 6000.0));
    const QString wide = now(radio, "id").toString();
    QCOMPARE(connected(), 145.5e6);
    radio.setFrequency(10'489'800'000.0);
    QTRY_COMPARE(radio.frequencyHz(), 10'489.8e6);

    // A second one that cannot receive it; switching while connected, the last step not yet written.
    QVERIFY(addBetween(144.0, 146.0));
    const QString narrow = now(radio, "id").toString();
    QCOMPARE(connected(), 144e6);
    radio.setFrequency(145'300'000.0);
    QTRY_COMPARE(radio.frequencyHz(), 145.3e6);

    QVERIFY(radio.selectRadio(wide));
    QCOMPARE(connected(), 10'489.8e6);
    QVERIFY(radio.selectRadio(narrow));
    QCOMPARE(connected(), 145.3e6);

    // The same frequency with both, and a radio never tuned goes on where the one before was.
    QVERIFY(radio.selectRadio(wide));
    QCOMPARE(connected(), 10'489.8e6);
    radio.setFrequency(145'300'000.0);
    QTRY_COMPARE(radio.frequencyHz(), 145.3e6);
    QVERIFY(addBetween(70.0, 6000.0));
    QCOMPARE(connected(), 145.3e6);
    radio.setFrequency(145'400'000.0);
    QTRY_COMPARE(radio.frequencyHz(), 145.4e6);
    QVERIFY(radio.selectRadio(wide));
    QCOMPARE(connected(), 145.3e6);
    radio.close();
}

// The mode goes with the radio as the frequency does, and with it a filter width set by
// hand: that of AM does not end up in the USB of the other radio.
void TstApp::radioKeepsItsMode() {
    const QStringList keys = {QStringLiteral("radio/frequency_hz"), QStringLiteral("radio/mode"),
                              QStringLiteral("rx_settings/filter_width")};
    QVariantList before;
    for (const QString& key : keys) {
        before << QSettings().value(key);
        QSettings().remove(key);
    }
    const auto clean = qScopeGuard([&] {
        forgetRadios();
        for (qsizetype i = 0; i < keys.size(); ++i) {
            if (before[i].isValid()) {
                QSettings().setValue(keys[i], before[i]);
            } else {
                QSettings().remove(keys[i]);
            }
        }
    });
    forgetRadios();
    QSettings().setValue(keys[0], 145'500'000.0);
    QSettings().setValue(keys[1], QStringLiteral("USB"));
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    const auto add = [&] {
        return radio.addRadio() && radio.updateRadio({{QStringLiteral("address"), QStringLiteral("synth:1")}});
    };
    const auto connected = [&] {
        radio.open();
        [&] { QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000); }();
        return radio.mode();
    };
    const auto width = [&] { return radio.rx().value(QStringLiteral("filter_width")).toInt(); };
    QVERIFY(add());
    const QString first = now(radio, "id").toString();
    QCOMPARE(connected(), QStringLiteral("USB"));
    const int usbWidth = width();

    // The second one takes over USB, then goes to AM without another step of the VFO.
    QVERIFY(add());
    const QString second = now(radio, "id").toString();
    QCOMPARE(connected(), QStringLiteral("USB"));
    radio.setMode(QStringLiteral("AM"));
    QTRY_COMPARE(radio.mode(), QStringLiteral("AM"));
    radio.setRx(QStringLiteral("filter_width"), 5000);
    const int amWidth = width();
    QVERIFY(amWidth != usbWidth);

    QVERIFY(radio.selectRadio(first));
    QCOMPARE(connected(), QStringLiteral("USB"));
    QCOMPARE(width(), usbWidth);
    QVERIFY(radio.selectRadio(second));
    QCOMPARE(connected(), QStringLiteral("AM"));
    QCOMPARE(width(), amWidth);
    radio.close();
}

// Switched off with one radio (a stick that hears no beacon), the beacon correction stays on
// with the others: there the reception would lie off by the whole LNB error.
void TstApp::radioKeepsItsBeaconCorrection() {
    const QString key = QStringLiteral("station/beacon_correction");
    const QVariant before = QSettings().value(key);
    const auto clean = qScopeGuard([&] {
        forgetRadios();
        if (before.isValid()) {
            QSettings().setValue(key, before);
        } else {
            QSettings().remove(key);
        }
    });
    forgetRadios();
    QSettings().remove(key);
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    const auto add = [&] {
        return radio.addRadio() && radio.updateRadio({{QStringLiteral("address"), QStringLiteral("synth:1")}});
    };
    QVERIFY(add());
    const QString first = now(radio, "id").toString();
    QVERIFY(radio.beaconCorrection());
    radio.setBeaconCorrection(false);

    // A new radio starts with the correction on, whatever the one before has.
    QVERIFY(add());
    const QString second = now(radio, "id").toString();
    QVERIFY(radio.beaconCorrection());
    QSignalSpy told(&radio, &app::Radio::stationChanged);
    QVERIFY(radio.selectRadio(first));
    QVERIFY(!told.isEmpty()); // the check box follows
    QVERIFY(!radio.beaconCorrection());
    QVERIFY(radio.selectRadio(second));
    QVERIFY(radio.beaconCorrection());

    // Set before a radio kept it for itself: it stays with the active one, the others are on.
    QSettings().remove(QStringLiteral("radios/%1/values/%2").arg(first, key));
    radio.setBeaconCorrection(false);
    QVERIFY(radio.selectRadio(first));
    QVERIFY(radio.beaconCorrection());
    QVERIFY(radio.selectRadio(second));
    QVERIFY(!radio.beaconCorrection());
}

// Pinned by hand, the beacon holds the error of one LNB and one oscillator: another radio
// searches on its own, and the first one is pinned again when it opens.
void TstApp::radioKeepsItsPinnedBeacon() {
    const QString key = QStringLiteral("radio/beacon_pin");
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    const auto add = [&] {
        return radio.addRadio() && radio.updateRadio({{QStringLiteral("address"), QStringLiteral("synth:1")}});
    };
    const auto pinned = [&] { return radio.beacon().value(QStringLiteral("pinned")).toBool(); };
    // Until the first report of this radio the display holds that of the one before.
    const auto opensWith = [&](bool wanted) {
        radio.open();
        return QTest::qWaitFor(
            [&] {
                return radio.connected() && radio.beacon().contains(QStringLiteral("pinned")) && pinned() == wanted;
            },
            10000);
    };
    QVERIFY(add());
    const QString first = now(radio, "id").toString();
    QVERIFY(opensWith(false));
    radio.pinBeacon(10'489'750'000.0, 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(pinned(), 5000);

    // Neither a new radio nor a copy takes it over: both are another device.
    QVERIFY(add());
    const QString second = now(radio, "id").toString();
    QVERIFY(opensWith(false));
    QVERIFY(radio.selectRadio(first));
    QVERIFY(QSettings().contains(key));
    QVERIFY(radio.copyRadio());
    QVERIFY(!QSettings().contains(key));

    QVERIFY(radio.selectRadio(first));
    QVERIFY(opensWith(true));
    radio.unpinBeacon();
    QTRY_VERIFY_WITH_TIMEOUT(!pinned(), 5000);
    QVERIFY(radio.selectRadio(second));
    QVERIFY(radio.selectRadio(first));
    QVERIFY(opensWith(false));
    radio.close();
}

// Simplex and the PTT output belong to the radio and reach the rig when it opens.
void TstApp::radioSimplexAndPttOutput() {
    const auto clean = qScopeGuard(forgetRadios);
    forgetRadios();
    // The PTT output from the configuration file holds for the radios so far, not for new ones.
    wire::Value file = wire::Value::map();
    file.set("ptt_output", wire::Value::string("mio"));
    app::Radio radio(file, {true, false, true});
    const auto sent = [&](const char* key) {
        wire::Value config = file;
        radio.applyTransmitter(config);
        return core::Config::fromDict(config).values().get(key);
    };
    QCOMPARE(sent("ptt_output").asString(), std::string("mio")); // --uri: nothing of a radio
    radio.useActiveRadio();
    QVERIFY(radio.selectRadio(idAt(radio, 1)));
    QCOMPARE(radio.pttOutput(), QStringLiteral("mio"));
    QVERIFY(!radio.hearsNoOwnSignal());

    QVERIFY(radio.addRadio());
    const auto change = [&](const char* key, const QVariant& value) {
        return radio.updateRadio({{QLatin1String(key), value}});
    };
    QCOMPARE(radio.pttOutput(), QStringLiteral("power"));
    QVERIFY(change("ptt_output", QStringLiteral("mio"))); // an ADALM-Pluto has no such output
    QCOMPARE(radio.pttOutput(), QStringLiteral("power"));
    QVERIFY(!radio.pttCheckPossible());
    QVERIFY(change("model", QStringLiteral("Pluto Plus")));
    QCOMPARE(radio.pttOutput(), QStringLiteral("power")); // only once somebody says so
    QVERIFY(change("ptt_output", QStringLiteral("mio")));
    QVERIFY(radio.pttCheckPossible());
    QCOMPARE(sent("ptt_output").asString(), std::string("mio"));
    QVERIFY(!sent("simplex").asBool());
    radio.altModem()->setSelfTest(true);
    QVERIFY(change("simplex", true));
    QVERIFY(radio.hearsNoOwnSignal());
    QVERIFY(!radio.altModem()->selfTest()); // it could not hear itself
    QVERIFY(sent("simplex").asBool());

    // The check: half a second on the pin, in a thread of its own; no connection meanwhile.
    struct Pin final : device::PttSwitch {
        Pin(std::vector<bool>& l, bool b) : log(l), broken(b) {}
        void set(bool on) override {
            if (broken) {
                throw device::DeviceError("Anmeldung gescheitert");
            }
            log.push_back(on);
        }
        std::optional<bool> keyedAtDevice() override { return std::nullopt; }
        std::string describe() const override { return "Stift"; }
        std::vector<bool>& log;
        bool broken;
    };
    std::vector<bool> switched;
    bool broken = false;
    std::string host;
    radio.setPttPinFor([&](const core::Config& config) {
        host = config.mqttHost();
        return std::make_unique<Pin>(switched, broken);
    });
    QVERIFY(change("address", QStringLiteral("ip:192.0.2.9")));
    radio.checkPttOutput();
    QVERIFY(radio.pttChecking());
    radio.open();
    QVERIFY(!radio.busy() && !radio.connected());
    QVERIFY(!radio.addRadio());
    QTRY_VERIFY(!radio.pttChecking());
    QVERIFY(radio.pttCheckGood());
    QCOMPARE(host, std::string("192.0.2.9"));
    QCOMPARE(switched, (std::vector<bool>{true, false}));
    broken = true;
    radio.checkPttOutput();
    QTRY_VERIFY(!radio.pttChecking());
    QVERIFY(!radio.pttCheckGood());
    QCOMPARE(radio.pttCheckText(), QStringLiteral("Anmeldung gescheitert"));

    // The next start, a copy and a receiver.
    {
        app::Radio again(wire::Value::map(), {true, false, true});
        again.useActiveRadio();
        QVERIFY(again.hearsNoOwnSignal());
        QCOMPARE(again.pttOutput(), QStringLiteral("mio"));
        QVERIFY(again.copyRadio());
        QVERIFY(again.hearsNoOwnSignal());
        QVERIFY(again.removeRadio());
    }
    QVERIFY(change("receiver", true));
    QCOMPARE(sent("ptt_output").asString(), std::string("power")); // nothing to key
    QVERIFY(!sent("simplex").asBool());
    QVERIFY(!radio.pttCheckPossible());
    QVERIFY(change("receiver", false));
    QCOMPARE(radio.pttOutput(), QStringLiteral("mio"));
    QVERIFY(change("model", QStringLiteral("LibreSDR"))); // the pin is something else there
    QCOMPARE(radio.pttOutput(), QStringLiteral("power"));
    QVERIFY(radio.hearsNoOwnSignal());
}

// The page: New shows the fields, a typed value is taken over, Delete goes back.
void TstApp::mainWindowRadioSelector() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    const auto clean = qScopeGuard(forgetRadios);
    QQuickWindow* window = mainWindow_->window;
    auto& settings = mainWindow_->settings;
    auto* radio = window->property("radio").value<app::Radio*>();
    QVERIFY(radio != nullptr);
    const bool wasConnected = radio->connected();
    QMetaObject::invokeMethod(findIn<QObject>(window, QStringLiteral("connectionButton")), "clicked");
    QTRY_VERIFY(settings->property("visible").toBool());
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const int before = int(radio->radios().size());
    QMetaObject::invokeMethod(item("radioNew"), "clicked");
    QCOMPARE(radio->radios().size(), before + 1);
    QVERIFY(!radio->connected());
    QTRY_VERIFY(item("radioDetails")->isVisible());
    QCOMPARE(item("radioChoice")->property("currentIndex").toInt(), before);
    QVERIFY(!item("token")->isVisible());
    QCOMPARE(item("powerMaxField") != nullptr, true);

    item("radioName")->setProperty("text", QStringLiteral("Garten"));
    QMetaObject::invokeMethod(item("radioName"), "editingFinished");
    QCOMPARE(radio->activeRadio().value(QStringLiteral("name")).toString(), QStringLiteral("Garten"));
    QCOMPARE(item("radioChoice")->property("displayText").toString(), QStringLiteral("Garten"));
    item("radioLow")->setProperty("text", QStringLiteral("325,5"));
    QMetaObject::invokeMethod(item("radioLow"), "editingFinished");
    QCOMPARE(radio->activeRadio().value(QStringLiteral("low_mhz")).toDouble(), 325.5);
    QVERIFY(radio->updateRadio({{QStringLiteral("link"), QStringLiteral("bridge")}}));
    QTRY_VERIFY(item("token")->isVisible());
    for (const char* name : {"radioName", "radioModel", "radioKind", "radioLink", "address", "token", "deviceUri"}) {
        QTRY_COMPARE(item(name)->width(), 267.0); // up to the left column's 380: label 108, gap 5
    }
    if (!mainWindow_->shots.isEmpty()) {
        QTest::qWait(300);
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                 QStringLiteral("/settings_radio.png"));
    }
    // Duplex or simplex, and the PTT output: a choice only with the Pluto Plus.
    QVERIFY(item("radioTransmit")->isVisible());
    QCOMPARE(item("radioDuplex")->width(), 267.0);
    QVERIFY(!item("radioPttOutput")->isEnabled());
    QVERIFY(!item("radioPttCheck")->isVisible());
    QVERIFY(radio->updateRadio({{QStringLiteral("link"), QStringLiteral("ethernet")},
                                {QStringLiteral("model"), QStringLiteral("Pluto Plus")}}));
    QTRY_VERIFY(item("radioPttOutput")->isEnabled());
    QMetaObject::invokeMethod(item("radioPttOutput"), "activated", Q_ARG(int, 1));
    QCOMPARE(radio->pttOutput(), QStringLiteral("mio"));
    QTRY_VERIFY(item("radioPttCheck")->isVisible());
    QMetaObject::invokeMethod(item("radioDuplex"), "activated", Q_ARG(int, 1));
    QVERIFY(radio->hearsNoOwnSignal());
    QTRY_COMPARE(item("radioDuplex")->property("currentIndex").toInt(), 1);
    if (!mainWindow_->shots.isEmpty()) {
        QTest::qWait(300);
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                 QStringLiteral("/settings_radio_plus.png"));
    }
    // An RTL-SDR stick: always a receiver, on USB or at a bridge; the Pluto's own is gone.
    QVERIFY(radio->updateRadio({{QStringLiteral("model"), QStringLiteral("RTL-SDR")}}));
    QTRY_VERIFY(!item("token")->isVisible());
    QVERIFY(!item("radioKind")->isEnabled());
    QCOMPARE(item("radioKind")->property("currentIndex").toInt(), 1);
    QVERIFY(item("radioLink")->isEnabled());
    QCOMPARE(item("radioLink")->property("count").toInt(), 2);
    QCOMPARE(item("address")->property("text").toString(), QStringLiteral("rtl:0"));
    item("radioLink")->setProperty("currentIndex", 1);
    QMetaObject::invokeMethod(item("radioLink"), "activated", Q_ARG(int, 1));
    QTRY_VERIFY(item("token")->isVisible());
    QTRY_COMPARE(item("deviceUri")->property("text").toString(), QStringLiteral("rtl:0"));
    QCOMPARE(item("radioLink")->property("currentText").toString(), QStringLiteral("StyXmtr-Bridge"));
    if (!mainWindow_->shots.isEmpty()) {
        QTest::qWait(300);
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                 QStringLiteral("/settings_radio_rtl_bridge.png"));
    }
    QVERIFY(radio->updateRadio({{QStringLiteral("link"), QStringLiteral("usb")}}));
    QTRY_VERIFY(!item("token")->isVisible());
    for (const char* name : {"mode2r2tRow", "xoApply", "powerMaxField", "radioTransmit"}) {
        QTRY_VERIFY2(!item(name)->isVisible(), name);
    }
    QVERIFY(item("xoPpmField")->isVisible());
    QCOMPARE(item("plutoGroupHeading")->property("text").toString(), QStringLiteral("RTL-SDR"));
    QCOMPARE(item("sampleRateChoice")->property("count").toInt(), 4); // three and "as in the configuration"
    if (!mainWindow_->shots.isEmpty()) {
        QTest::qWait(300);
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                 QStringLiteral("/settings_radio_rtl.png"));
    }
    // An Airspy, and its name far left in the footer. A long one is shortened there.
    QVERIFY(radio->updateRadio({{QStringLiteral("name"), QString()},
                                {QStringLiteral("model"), QStringLiteral("Airspy HF+ Discovery")}}));
    QTRY_COMPARE(item("address")->property("text").toString(), QStringLiteral("airspyhf:0"));
    QVERIFY(!item("radioLink")->isEnabled());
    QCOMPARE(item("plutoGroupHeading")->property("text").toString(), QStringLiteral("Airspy HF+"));
    QCOMPARE(item("radioLow")->property("text").toString(), QStringLiteral("0,0005"));
    QVERIFY(item("radioLow")->property("acceptableInput").toBool());
    QCOMPARE(item("statusRadio")->property("text").toString(), QStringLiteral("Airspy HF+ Discovery USB"));
    if (!mainWindow_->shots.isEmpty()) {
        QTest::qWait(300);
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                 QStringLiteral("/settings_radio_airspy.png"));
        window->grabWindow().save(mainWindow_->shots + QStringLiteral("/main_radio_airspy.png"));
    }
    // A Web-SDR: an address and a password, nothing to set at the device.
    {
        fake_web::FakeKiwi kiwi;
        // What needs I/Q is hidden, and nothing stored changes by that.
        const auto stored = [] {
            QMap<QString, QVariant> out;
            QSettings settings;
            for (const QString& key : settings.allKeys()) {
                if (key.startsWith(QLatin1String("memory_rx")) || key.startsWith(QLatin1String("ui/"))) {
                    out.insert(key, settings.value(key));
                }
            }
            return out;
        };
        const QMap<QString, QVariant> storedBefore = stored();
        QQuickItem* content = window->contentItem();
        const QStringList iqSettings = {QStringLiteral("memoryRxHeading"), QStringLiteral("memoryRxTciHint"),
                                        QStringLiteral("memoryRxRefSlider"), QStringLiteral("iqBitsBox"),
                                        QStringLiteral("freedvHeading"), QStringLiteral("radeWholeNbRow")};
        const auto panelHidden = [&](const char* key) {
            QVariant out;
            QMetaObject::invokeMethod(window, "panelHidden", Q_RETURN_ARG(QVariant, out), Q_ARG(QVariant, key));
            return out.toBool();
        };
        QVERIFY(!panelHidden("tune"));
        const QStringList devices = {QStringLiteral("autoNotchButton"), QStringLiteral("agcChoice"),
                                     QStringLiteral("rxAgcChoice"),     QStringLiteral("dspAgcChoice"),
                                     QStringLiteral("dspGain"),         QStringLiteral("autoVfoButton"),
                                     QStringLiteral("autoRitBox"),      QStringLiteral("fpgaMeter"),
                                     QStringLiteral("rfTempMeter"),     QStringLiteral("beaconRow")};
        // What of them stands in the window; rxAgcChoice and the DSP AGC only with their tab open.
        const auto devicesShown = [&] {
            QStringList out;
            for (const QString& name : devices) {
                QQuickItem* found = findItem(content, name);
                if (found != nullptr && found->isVisible()) {
                    out << name;
                }
            }
            return out;
        };
        const QStringList devicesBefore = devicesShown();
        QVERIFY2(devicesBefore.size() >= 7, qPrintable(devicesBefore.join(QLatin1Char(' '))));
        const auto tiles = [&] {
            QVariant rows;
            QMetaObject::invokeMethod(window, "statusRows", Q_RETURN_ARG(QVariant, rows));
            const QVariant list = rows.canConvert<QJSValue>() ? rows.value<QJSValue>().toVariant() : rows;
            const QString all = QString::fromUtf8(QJsonDocument::fromVariant(list).toJson(QJsonDocument::Compact));
            QStringList out;
            for (const char* key : {"rit", "nr", "notch", "agc", "autovfo", "autorit", "iqrecord", "qtoc"}) {
                if (all.contains(QStringLiteral("\"key\":\"%1\"").arg(QLatin1String(key)))) {
                    out << QLatin1String(key);
                }
            }
            return out;
        };
        const QStringList tilesBefore = tiles();
        QVERIFY2(tilesBefore.size() == 8, qPrintable(tilesBefore.join(QLatin1Char(' '))));
        // A page of the settings is only laid out while it is shown.
        const auto onAnyPage = [&](const QString& name) {
            QQuickItem* tabs = item("settingsTabs");
            const int shown = tabs->property("currentIndex").toInt();
            bool seen = false;
            for (int page = 0; page < 5 && !seen; ++page) {
                tabs->setProperty("currentIndex", page);
                QTest::qWait(50);
                QQuickItem* found = item(name.toLatin1().constData());
                seen = found != nullptr && found->isVisible();
            }
            tabs->setProperty("currentIndex", shown);
            QTest::qWait(50);
            return seen;
        };
        QVERIFY(radio->updateRadio({{QStringLiteral("model"), QStringLiteral("Web-SDR")}}));
        QVERIFY(radio->updateRadio({{QStringLiteral("address"), kiwi.address()}}));
        QTRY_COMPARE(item("address")->property("text").toString(), kiwi.address());
        QVERIFY(item("token")->isVisible());
        QCOMPARE(item("radioLink")->property("currentText").toString(), QStringLiteral("Internet"));
        QVERIFY(!item("radioLink")->isEnabled());
        QVERIFY(!item("radioKind")->isEnabled());
        for (const char* name : {"radioLow", "deviceUri", "plutoGroupHeading", "xoRow", "sampleRateChoice",
                                 "calibrationRow", "mode2r2tRow", "band", "rxOffsetOn", "beaconCorrectionRow"}) {
            QTRY_VERIFY2(!item(name)->isVisible(), name);
        }
        QVERIFY(item("levelOffsetField")->isVisible());
        radio->open();
        QTRY_VERIFY_WITH_TIMEOUT(radio->connected(), 10000);
        QTest::qWait(1'500);
        QCOMPARE(radio->errorText(), QString());
        QVERIFY(panelHidden("tune"));
        QCOMPARE(devicesShown(), QStringList());
        QCOMPARE(tiles(), (QStringList{QStringLiteral("rit"), QStringLiteral("nr")}));
        // The button of the left column only goes with its last group.
        QCOMPARE(findItem(content, QStringLiteral("memoryRxToggle"))->isVisible(),
                 !findItem(content, QStringLiteral("leftColumn"))->property("order").toStringList().isEmpty());
        for (const char* name : {"memoryRxColumn", "sidebarGroup_memoryRx", "iqRecordButton",
                                 "beaconText", "area2_tune", "tab1_tune"}) {
            QQuickItem* found = findItem(content, QLatin1String(name));
            QVERIFY2(found == nullptr || !found->isVisible(), name);
        }
        bool tabsSeen = false;
        for (QObject* object : window->findChildren<QObject*>()) {
            const QVariant tabs = object->property("tabs");
            for (const QVariant& tab : tabs.toList()) {
                const QString key = tab.toMap().value(QStringLiteral("key")).toString();
                tabsSeen |= key == QLatin1String("band");
                QVERIFY2(key != QLatin1String("beacon") && key != QLatin1String("mmbeacon") &&
                             key != QLatin1String("freedv"),
                         qPrintable(key));
            }
        }
        QVERIFY(tabsSeen);
        for (const QString& name : iqSettings) {
            QVERIFY2(!onAnyPage(name), qPrintable(name));
        }
        QCOMPARE(stored(), storedBefore);
        if (!mainWindow_->shots.isEmpty()) {
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(mainWindow_->shots +
                                                                     QStringLiteral("/settings_radio_web.png"));
            window->grabWindow().save(mainWindow_->shots + QStringLiteral("/main_radio_web.png"));
        }
        radio->close();
        QVERIFY(radio->updateRadio({{QStringLiteral("model"), QStringLiteral("ADALM-Pluto")}}));
        QVERIFY(!panelHidden("tune")); // and back again
        QTRY_COMPARE(devicesShown(), devicesBefore);
        QCOMPARE(tiles(), tilesBefore);
        for (const QString& name : iqSettings) {
            QVERIFY2(onAnyPage(name), qPrintable(name));
        }
        QVERIFY(radio->updateRadio({{QStringLiteral("model"), QStringLiteral("Web-SDR")}}));
    }
    QVERIFY(radio->updateRadio({{QStringLiteral("name"), QString(60, QLatin1Char('W'))}}));
    QTRY_COMPARE(item("statusRadio")->width(), 200.0);
    QMetaObject::invokeMethod(item("radioDelete"), "clicked");
    QCOMPARE(radio->radios().size(), before);
    QVERIFY(radio->selectRadio(QStringLiteral("synth")));
    // Nothing of this is a change the window has to ask about.
    QVERIFY(qobject_cast<QQuickWindow*>(settings)->close());
    QTRY_VERIFY(!settings->property("visible").toBool());
    if (wasConnected) {
        radio->open();
        QTRY_VERIFY_WITH_TIMEOUT(radio->connected(), 10000);
    }
}

// With a receiver whatever only serves transmitting is gone from the window and from the
// settings; the choice of the operator stays stored and returns with a transceiver.
void TstApp::mainWindowReceiver() {
    const auto clean = qScopeGuard([] {
        forgetRadios();
        resetUiSettings();
    });
    forgetRadios();
    resetUiSettings();
    app::Radio radio(wire::Value::map(), {true, false, true});
    radio.useActiveRadio();
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio({{QStringLiteral("address"), QStringLiteral("fake:")}}));
    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this, [&warnings](const QList<QQmlError>& errors) {
        for (const QQmlError& error : errors) {
            warnings << error.toString();
        }
    });
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    store->setProperty("statusLine", QStringLiteral("tiles"));
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    window->resize(1600, 1000);
    // Everything open, so that hidden means hidden and not folded.
    const auto openAll = [&] {
        for (QObject* object : window->findChildren<QObject*>()) {
            const QString category = object->property("category").toString();
            if (category != QLatin1String("ui/sidebarGroups") && category != QLatin1String("ui/sections")) {
                continue;
            }
            const QMetaObject* meta = object->metaObject();
            for (int i = 0; i < meta->propertyCount(); ++i) {
                if (meta->property(i).typeId() == QMetaType::Bool && meta->property(i).isWritable()) {
                    meta->property(i).write(object, true);
                }
            }
        }
    };
    openAll();
    // Any item of this name, in this window or in the settings.
    const std::function<bool(QQuickItem*, const QString&)> seen = [&](QQuickItem* from, const QString& name) {
        if (from->objectName() == name && from->isVisible()) {
            return true;
        }
        const QList<QQuickItem*> children = from->childItems();
        return std::any_of(children.begin(), children.end(), [&](QQuickItem* child) { return seen(child, name); });
    };
    const auto shown = [&](const QStringList& names, QQuickItem* root) {
        QStringList out;
        for (const QString& name : names) {
            if (seen(root, name)) {
                out << name;
            }
        }
        return out;
    };
    const auto setReceiver = [&](bool on) {
        radio.close();
        QVERIFY(radio.updateRadio({{QStringLiteral("receiver"), on}}));
        radio.open();
        QTRY_VERIFY2_WITH_TIMEOUT(radio.connected(), qPrintable(radio.errorText()), 10000);
    };
    const auto names = [](const char* list) { return QString::fromLatin1(list).split(QLatin1Char(' ')); };
    const QStringList transmitting = names(
        "sidebarGroup_transmit voxButton txGroup micMeter poMeter splitButton xitBox micGain micMuteButton playButton "
        "fileButton tuneSignalsHeading status_ptt status_vox status_split status_xit hamdrmMode hamdrmRequest "
        "hamdrmAutoRequest hamdrmMessageSend altMessageSend");
    const QStringList receiving = names(
        "sidebarGroup_receive rxGroup ritBox vfoA vfoB autoVfoButton recordButton status_rit hamdrmMessageList bandChoice");
    const QStringList layout2Only = names("area2_audioPanel area2_txPanel area2_voiceKeyer");
    QQuickItem* content = window->contentItem();

    for (const int layout : {1, 2}) {
        store->setProperty("layout", layout);
        setReceiver(false);
        const QStringList gone = layout == 2 ? transmitting + layout2Only : transmitting + names("audioSection tab1_txPanel");
        QTRY_COMPARE(shown(gone, content), gone);
        QTRY_COMPARE(shown(receiving, content), receiving);
        setReceiver(true);
        QTRY_COMPARE(shown(gone, content), QStringList());
        QTRY_COMPARE(shown(receiving, content), receiving);
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT_DIR")) {
            QTest::qWait(400);
            window->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT_DIR") +
                                      QStringLiteral("/receiver_layout%1.png").arg(layout));
        }
    }

    // The settings: a page is only laid out while it is shown, so take what the item itself says.
    auto* settings = window->findChild<QObject*>(QStringLiteral("settingsDialog"));
    QVERIFY(settings != nullptr);
    QVERIFY(QMetaObject::invokeMethod(settings, "open"));
    QTRY_VERIFY(settings->property("visible").toBool());
    auto* dialog = qobject_cast<QQuickWindow*>(settings);
    QVERIFY(dialog != nullptr);
    QQuickItem* tabs = findItem(dialog->contentItem(), QStringLiteral("settingsTabs"));
    QVERIFY(tabs != nullptr);
    const auto pages = [&](bool receiver) { // by the numbers of the page
        const std::vector<std::pair<int, QStringList>> parts = {
            {2, names("powerMaxField txBufferField txConverterField pttMaxRow")},
            {1, names("afSetInput1 dataInputBox cwDataInputBox")},
            {3, names("footSwitchEnabled")},
            {4, radio.rigMirror()->available() ? names("rigMirrorPower") : QStringList()},
        };
        for (const auto& [tab, fields] : parts) {
            tabs->setProperty("currentIndex", tab);
            QTRY_COMPARE(shown(fields, dialog->contentItem()), receiver ? QStringList() : fields);
            if (receiver && qEnvironmentVariableIsSet("STYXMTR_SHOT_DIR")) {
                QTest::qWait(300);
                dialog->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT_DIR") + QStringLiteral("/receiver_settings%1.png").arg(tab));
            }
        }
        QCOMPARE(seen(dialog->contentItem(), QStringLiteral("cwTab")), !receiver);
    };
    pages(true);
    if (QTest::currentTestFailed()) {
        return;
    }
    setReceiver(false);
    pages(false);
    // "No cable" in all four boxes of the data paths; the level next to it is then without effect.
    tabs->setProperty("currentIndex", 1);
    for (const QString& prop : names("dataOutput dataInput cwDataOutput cwDataInput")) {
        const QByteArray device = (prop + QStringLiteral("Device")).toLatin1();
        QQuickItem* box = findItem(dialog->contentItem(), prop + QStringLiteral("Box"));
        QQuickItem* level = findItem(dialog->contentItem(), prop + QStringLiteral("Db"));
        QVERIFY(box != nullptr && level != nullptr);
        QCOMPARE(box->property("currentIndex").toInt(), 0);
        QVERIFY(level->isEnabled());
        box->setProperty("currentIndex", 1);
        QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 1)));
        QCOMPARE(radio.property(device).toString(), radio.noDevice());
        QCOMPARE(box->property("currentText").toString(), QStringLiteral("kein Kabel"));
        QVERIFY(!level->isEnabled());
        // A chosen cable that is not plugged in stays visible.
        radio.setProperty(device, QStringLiteral("CABLE-A"));
        QTRY_COMPARE(box->property("currentText").toString(), QStringLiteral("CABLE-A"));
        QVERIFY(level->isEnabled());
        radio.setProperty(device, radio.noDevice());
        QTRY_COMPARE(box->property("currentIndex").toInt(), 1);
    }
    if (qEnvironmentVariableIsSet("STYXMTR_SHOT_DIR")) {
        QTest::qWait(300);
        dialog->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT_DIR") + QStringLiteral("/data_no_cable.png"));
    }
    QSettings().remove(QStringLiteral("audio"));
    dialog->close();
    radio.close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
}
