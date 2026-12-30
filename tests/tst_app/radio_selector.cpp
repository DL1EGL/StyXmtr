// The radios of Settings > TRX control: migration, their own values, and that a
// receiver never transmits.
#include "tst_app.h"

#include "app/radio_profiles.h"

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
