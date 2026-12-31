// RigMirror in the program: the values of a real Radio, and Settings > Schnittstellen.
// The sender itself is tested in tst_rigmirror.
#include "app/rig_mirror.h"
#include "tst_app.h"

namespace mirror = app::mirror;

// The names the snapshot looks for are the ones the rig really delivers.
void TstApp::rigMirrorReadsTheRadio() {
    app::Radio::Options options;
    options.noAudio = true;
    options.allowTx = true;
    app::Radio radio(synthConfig(), options);
    const auto shot = [&radio](const mirror::Shares& shares = {}) {
        return mirror::snapshotOf(radio.mirrorInputs(), shares);
    };
    QCOMPARE(shot().hidden, QStringLiteral("disconnected"));
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.beacon().isEmpty() && !radio.sMeter().isEmpty(), 10000);
    // Never as a real station, whatever else is switched on.
    QCOMPARE(shot().hidden, QStringLiteral("simulated"));

    radio.describe_ = QStringLiteral("ADALM-Pluto usb:, 768 kHz");
    mirror::Shares all;
    all.power = all.temperatures = all.otherVfo = true;
    const mirror::Snapshot open = shot(all);
    QCOMPARE(open.hidden, QString());
    QCOMPARE(open.state.value(QStringLiteral("frequencyHz")).toInteger(), qint64(std::llround(radio.frequencyHz())));
    QCOMPARE(open.state.value(QStringLiteral("txFrequencyHz")).toInteger(),
             qint64(std::llround(radio.txFrequencyHz())));
    QCOMPARE(open.state.value(QStringLiteral("band")).toString(), QStringLiteral("qo100"));
    QCOMPARE(open.state.value(QStringLiteral("mode")).toString(), radio.mode());
    QTRY_VERIFY_WITH_TIMEOUT(shot(all).state.contains(QStringLiteral("powerDbm")), 5000);
    for (const char* name : {"vfo", "split", "filterWidthHz", "agc", "autoNotch", "beacon", "otherVfoHz"}) {
        QVERIFY2(shot(all).state.contains(QLatin1String(name)), name);
    }
    QTRY_VERIFY_WITH_TIMEOUT(shot().meters.contains(QStringLiteral("snrDb")), 5000);

    radio.setMode(QStringLiteral("WFM"));
    QTRY_COMPARE(shot().hidden, QStringLiteral("band"));
    radio.setMode(QStringLiteral("USB"));
    radio.close();
    QCOMPARE(shot().hidden, QStringLiteral("disconnected"));
}

void TstApp::mainWindowRigMirror() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto* settings = findIn<QObject>(mainWindow_->window, QStringLiteral("settingsDialog"));
    auto* settingsWindow = qobject_cast<QQuickWindow*>(settings);
    QVERIFY(settingsWindow != nullptr);
    app::RigMirror& sender = *mainWindow_->radio->rigMirror();
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    const auto item = [&](const char* name) {
        return findItem(settingsWindow->contentItem(), QString::fromLatin1(name));
    };
    const auto shoot = [&](const char* name) {
        if (shots.isEmpty()) {
            return;
        }
        // Scroll the page to the end, where the rows are.
        if (auto* bar = item("interfacesPage")->property("contentItem").value<QQuickItem*>()) {
            bar->setProperty("contentY", std::max(0.0, bar->property("contentHeight").toDouble() -
                                                           bar->property("height").toDouble()));
        }
        QTest::qWait(300);
        settingsWindow->grabWindow().save(shots + QLatin1Char('/') + QLatin1String(name));
    };
    // Accepts every pairing; the rig here is simulated, so no state ever comes.
    QTcpServer site;
    QVERIFY(site.listen(QHostAddress::LocalHost));
    QByteArray heard;
    connect(&site, &QTcpServer::newConnection, &site, [&site, &heard] {
        QTcpSocket* socket = site.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [socket, &heard] {
            heard += socket->readAll();
            if (heard.endsWith('}')) {
                socket->write("HTTP/1.1 200 OK\r\nContent-Length: 41\r\n\r\n"
                              R"({"callsign":"DL0TEST","device":"StyXmtr"})");
            }
        });
    });
    QVERIFY(sender.setBaseUrl(QUrl(QStringLiteral("http://127.0.0.1:%1").arg(site.serverPort()))));

    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(settingsWindow->isVisible());
    item("settingsTabs")->setProperty("currentIndex", 4);
    QQuickItem* box = item("rigMirrorEnabled");
    QQuickItem* code = item("rigMirrorCode");
    QQuickItem* pair = item("rigMirrorPair");
    QQuickItem* unpair = item("rigMirrorUnpair");
    QVERIFY(box != nullptr && code != nullptr && pair != nullptr && unpair != nullptr);
    if (!sender.available()) { // a public build: nothing to see, and nothing goes out
        QTRY_VERIFY(item("interfacesPage")->isVisible());
        for (const char* name :
             {"rigMirrorRow", "rigMirrorShareRow", "rigMirrorEnabled", "rigMirrorCode", "rigMirrorPower"}) {
            QVERIFY2(!item(name)->isVisible(), name);
        }
        sender.pair(QStringLiteral("ab3k7q"));
        sender.setEnabled(true);
        QTest::qWait(300);
        QVERIFY(!sender.pairing() && !sender.paired() && !sender.enabled());
        QVERIFY(heard.isEmpty());
        QMetaObject::invokeMethod(settings, "close");
        QTRY_VERIFY(!settingsWindow->isVisible());
        return;
    }
    QTRY_VERIFY(code->isVisible());
    QVERIFY(!box->isEnabled()); // nothing to switch on yet
    QVERIFY(!unpair->isVisible());
    for (const char* name : {"rigMirrorPower", "rigMirrorTemperatures", "rigMirrorOtherVfo"}) {
        QCOMPARE(item(name)->property("checked").toBool(), false);
    }
    shoot("settings_rigmirror_unpaired.png");

    code->setProperty("text", QStringLiteral("abc"));
    QVERIFY(QMetaObject::invokeMethod(pair, "clicked"));
    QCOMPARE(sender.pairError(), QStringLiteral("code"));
    QVERIFY(heard.isEmpty());
    code->setProperty("text", QStringLiteral("ab3 k7q"));
    QVERIFY(QMetaObject::invokeMethod(pair, "clicked"));
    QTRY_VERIFY(sender.paired());
    QCOMPARE(item("rigMirrorCallsign")->property("text").toString(), QStringLiteral("DL0TEST"));
    QTRY_VERIFY(unpair->isVisible() && !code->isVisible());
    QCOMPARE(code->property("text").toString(), QString());
    QVERIFY(box->isEnabled() && !box->property("checked").toBool());

    box->setProperty("checked", true);
    QVERIFY(QMetaObject::invokeMethod(box, "toggled"));
    QVERIFY(sender.enabled());
    QTRY_COMPARE(sender.state(), QStringLiteral("simulated"));
    QVERIFY(!heard.contains("/api/v1/state"));
    QQuickItem* power = item("rigMirrorPower");
    power->setProperty("checked", true);
    QVERIFY(QMetaObject::invokeMethod(power, "toggled"));
    QVERIFY(sender.sharePower());
    shoot("settings_rigmirror_paired.png");

    QVERIFY(QMetaObject::invokeMethod(unpair, "clicked"));
    QVERIFY(!sender.paired() && !sender.enabled());
    QTRY_VERIFY(heard.contains("/api/v1/unpair"));
    QTest::qWait(100); // the answer
    sender.setSharePower(false);
    QSettings().remove(QStringLiteral("rigmirror"));
    QMetaObject::invokeMethod(settings, "trackControls"); // nothing to ask about on closing
    QMetaObject::invokeMethod(settings, "close");
    QTRY_VERIFY(!settingsWindow->isVisible());
}
