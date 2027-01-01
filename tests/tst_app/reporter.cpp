// StyXmtr-Reporter in the program: the values of a real Radio, and its settings page.
// When it reports is tested in tst_reporter.
#include "app/reporter.h"
#include "tst_app.h"

// The names the snapshot looks for are the ones the rig really delivers.
void TstApp::reporterReadsTheRadio() {
    app::Radio::Options options;
    options.noAudio = true;
    app::Radio radio(synthConfig(), options);
    QCOMPARE(radio.setStationCallsign(QStringLiteral("DL0TEST")), QString());
    const auto restore = qScopeGuard([&radio] { radio.setStationCallsign(QString()); });
    const auto shot = [&radio] { return app::report::snapshotOf(radio.reportInputs()); };
    QCOMPARE(shot().hidden, QStringLiteral("disconnected"));
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    // Never as a real station.
    QTRY_COMPARE(shot().hidden, QStringLiteral("simulated"));

    radio.describe_ = QStringLiteral("ADALM-Pluto usb:, 768 kHz");
    QCOMPARE(shot().hidden, QString());
    QCOMPARE(shot().callsign, QStringLiteral("DL0TEST"));
    QCOMPARE(shot().hz, qint64(std::llround(radio.frequencyHz())));
    QCOMPARE(shot().mode, radio.mode());
    radio.close();
    QCOMPARE(shot().hidden, QStringLiteral("disconnected"));
}

void TstApp::mainWindowReporter() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    app::Radio& radio = *mainWindow_->radio;
    app::Reporter& reporter = *radio.reporter();
    auto* settings = findIn<QObject>(mainWindow_->window, QStringLiteral("settingsDialog"));
    auto* window = qobject_cast<QQuickWindow*>(settings);
    auto* note = settings->findChild<QObject*>(QStringLiteral("reporterNote"));
    QVERIFY(window != nullptr && note != nullptr);
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const auto shoot = [&](const char* name) {
        if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
            QTest::qWait(300);
            window->grabWindow().save(shots + QLatin1Char('/') + QLatin1String(name));
        }
    };
    const QString before = radio.stationCallsign();
    const auto restore = qScopeGuard([&] {
        reporter.setEnabled(false);
        reporter.setNoticed(false);
        radio.setStationCallsign(before);
    });
    radio.setStationCallsign(QString());

    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(window->isVisible());
    item("settingsTabs")->setProperty("currentIndex", 14);
    QQuickItem* box = item("reporterEnabled");
    QVERIFY(box != nullptr);
    QTRY_VERIFY(box->isVisible());
    const auto tap = [box] { return QMetaObject::invokeMethod(box, "click"); };
    QVERIFY(!reporter.enabled());
    if (radio.txCallsign().isEmpty()) {
        QVERIFY(!box->isEnabled()); // nothing to report without a callsign
        shoot("settings_reporter_nocall.png");
    }
    QCOMPARE(radio.setStationCallsign(QStringLiteral("DL0TEST")), QString());
    QTRY_VERIFY(box->isEnabled());

    // The first time it asks; Cancel leaves it off and the box empty.
    QVERIFY(tap());
    QTRY_VERIFY(note->property("opened").toBool());
    QVERIFY(!reporter.enabled());
    QVERIFY(!box->property("checked").toBool());
    shoot("settings_reporter_note.png");
    QVERIFY(QMetaObject::invokeMethod(note, "close"));
    QTRY_VERIFY(!note->property("visible").toBool());
    QVERIFY(!reporter.enabled() && !reporter.noticed());

    QVERIFY(tap());
    QTRY_VERIFY(note->property("opened").toBool());
    auto* accept = note->property("contentItem").value<QQuickItem*>();
    accept = findItem(accept, QStringLiteral("reporterNoteAccept"));
    QVERIFY(accept != nullptr);
    QVERIFY(QMetaObject::invokeMethod(accept, "clicked"));
    QVERIFY(reporter.enabled() && reporter.noticed());
    QTRY_VERIFY(box->property("checked").toBool());
    QTRY_VERIFY(!note->property("visible").toBool());
    // The rig here is simulated: nothing goes out.
    QTRY_COMPARE(reporter.state(), QStringLiteral("simulated"));
    shoot("settings_reporter_on.png");

    // Off and on again without asking; also off when the callsign is gone.
    QVERIFY(tap());
    QVERIFY(!reporter.enabled());
    QVERIFY(tap());
    QVERIFY(reporter.enabled());
    QVERIFY(!note->property("visible").toBool());
    radio.setStationCallsign(QString());
    QVERIFY(box->isEnabled());
    QVERIFY(tap());
    QVERIFY(!reporter.enabled());

    QMetaObject::invokeMethod(settings, "trackControls"); // nothing to ask about on closing
    QMetaObject::invokeMethod(settings, "close");
    QTRY_VERIFY(!window->isVisible());
}
