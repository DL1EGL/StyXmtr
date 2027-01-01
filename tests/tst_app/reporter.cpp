// StyXmtr-Reporter in the program: the values of a real Radio, and its settings page.
// When it reports is tested in tst_reporter.
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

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

// The window with the list: sorting, the time span, and a double-click that tunes.
void TstApp::reporterWindowList() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false});
    app::Reporter& reporter = *radio.reporter();
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* main = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QObject* settings = findIn<QObject>(main, QStringLiteral("settingsDialog"));
    auto* dialog = qobject_cast<QQuickWindow*>(settings);
    auto* window = main->findChild<QQuickWindow*>(QStringLiteral("reporterWindow"));
    QVERIFY(dialog != nullptr && window != nullptr);
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const auto restore = qScopeGuard([&] {
        window->close();
        reporter.setMinutes(15);
        radio.setStationCallsign(QString());
    });
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QCOMPARE(radio.setStationCallsign(QStringLiteral("DL0TEST")), QString());

    // The settings are modal: the button closes them, then the window is there.
    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(dialog->isVisible());
    findItem(dialog->contentItem(), QStringLiteral("settingsTabs"))->setProperty("currentIndex", 14);
    QQuickItem* button = findItem(dialog->contentItem(), QStringLiteral("reporterShowList"));
    QVERIFY(button != nullptr);
    QTRY_VERIFY(button->isVisible());
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        QTest::qWait(300);
        dialog->grabWindow().save(shots + QStringLiteral("/settings_reporter_list.png"));
    }
    QVERIFY(!window->isVisible());
    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    QTRY_VERIFY(!dialog->isVisible());
    QTRY_VERIFY(window->isVisible());
    // No server in the tests. Qt on the Mac does not notice a refused connection, there
    // the limit of 10 s for a request ends it.
    QTRY_COMPARE_WITH_TIMEOUT(reporter.listState(), QStringLiteral("offline"), 20000);

    reporter.takeList(QJsonDocument::fromJson(R"({"v":1,"now":"2027-01-01T08:33:10Z","poll_s":600,"stations":[
        {"call":"DL0TEST","hz":10489870100,"mode":"USB","utc":"2027-01-01T08:32:10Z"},
        {"call":"DB0AAA","hz":10489540000,"mode":"CW","utc":"2027-01-01T08:30:00Z"},
        {"call":"DL0OLD","hz":10489700000,"mode":"USB","utc":"2027-01-01T08:03:30Z"},
        {"call":"OE1ZZZ","hz":10489605000,"mode":"LSB","utc":"2027-01-01T08:31:00Z"}]})")
                          .object());
    QQuickItem* list = item("reporterList");
    QVERIFY(list != nullptr);
    QTRY_COMPARE(list->property("count").toInt(), 3);
    const auto calls = [window] {
        QStringList out;
        for (const QVariant& row : window->property("rows").toList()) {
            out << row.toMap().value(QStringLiteral("call")).toString();
        }
        return out.join(QLatin1Char(' '));
    };
    QCOMPARE(calls(), QStringLiteral("DL0TEST OE1ZZZ DB0AAA")); // newest first
    QCOMPARE(item("reporterListState")->property("text").toString(), QStringLiteral("Stand 08:33 UTC, 3 Stationen"));
    const auto click = [&](const char* name, bool twice = false) {
        QQuickItem* target = item(name);
        QVERIFY2(target != nullptr, name);
        const QPoint at = target->mapToScene(QPointF(20, target->height() / 2)).toPoint();
        if (twice) {
            QTest::mouseDClick(window, Qt::LeftButton, {}, at);
        } else {
            QTest::mouseClick(window, Qt::LeftButton, {}, at);
        }
    };
    click("reporterHead_hz");
    QTRY_COMPARE(calls(), QStringLiteral("DB0AAA OE1ZZZ DL0TEST"));
    click("reporterHead_call");
    QTRY_COMPARE(calls(), QStringLiteral("DB0AAA DL0TEST OE1ZZZ"));
    QTest::qWait(600); // not a double-click
    click("reporterHead_call");
    QTRY_COMPARE(calls(), QStringLiteral("OE1ZZZ DL0TEST DB0AAA"));
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/reporter_window.png"));
    }
    reporter.setMinutes(30);
    QTRY_COMPARE(list->property("count").toInt(), 4);

    // A single click does nothing, a double-click takes frequency and mode.
    QTRY_VERIFY(item("reporterRow_OE1ZZZ") != nullptr);
    const double hz = radio.frequencyHz();
    click("reporterRow_OE1ZZZ");
    QTest::qWait(600);
    QCOMPARE(radio.frequencyHz(), hz);
    click("reporterRow_OE1ZZZ", true);
    QTRY_COMPARE(std::llround(radio.frequencyHz()), 10'489'605'000LL);
    QTRY_COMPARE(radio.mode(), QStringLiteral("LSB"));
    QVERIFY(window->property("canTune").toBool());

    window->close();
    QTRY_VERIFY(!window->isVisible());
    QVERIFY(!reporter.watching_);
}

// No double-click pulls the transmitter away, and without a rig there is nothing to tune.
void TstApp::reporterListLockedOnAir() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = engine.rootObjects().first()->findChild<QQuickWindow*>(QStringLiteral("reporterWindow"));
    QVERIFY(window != nullptr);
    QVERIFY(!window->property("canTune").toBool());
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY(window->property("canTune").toBool());
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->onAir(), 3000);
    QVERIFY(!window->property("canTune").toBool());
    radio.transmit()->setPtt(false);
    QTRY_VERIFY_WITH_TIMEOUT(window->property("canTune").toBool(), 5000);
    radio.close();
    QVERIFY(!window->property("canTune").toBool());
}

// The labels above the waterfall: merged, in the gaps of the others, readable with 30.
void TstApp::reporterLabels() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    app::Reporter& reporter = *radio.reporter();
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1400, 900);
    const auto restore = qScopeGuard([&] {
        reporter.setLabels(false);
        radio.setStationCallsign(QString());
    });
    QCOMPARE(radio.setStationCallsign(QStringLiteral("DL0TEST-1")), QString());
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
    QVERIFY(strip != nullptr);
    QTRY_VERIFY(strip->property("highHz").toDouble() > strip->property("lowHz").toDouble());
    const double low = strip->property("lowHz").toDouble();
    const double high = strip->property("highHz").toDouble();
    const auto labels = [strip](const char* name) {
        QList<QQuickItem*> out;
        for (QQuickItem* c : strip->childItems()) {
            if (c->objectName() == QLatin1String(name)) {
                out << c;
            }
        }
        return out;
    };
    const auto texts = [&] {
        QStringList out;
        for (QQuickItem* label : labels("stationLabel")) {
            out << label->property("text").toString();
        }
        out.sort();
        return out;
    };
    const auto line = [](const QString& call, double hz, const char* mode, int second) {
        return QJsonObject{
            {QStringLiteral("call"), call},
            {QStringLiteral("hz"), std::round(hz)},
            {QStringLiteral("mode"), QLatin1String(mode)},
            {QStringLiteral("utc"), QStringLiteral("2027-01-01T08:30:%1Z").arg(second, 2, 10, QLatin1Char('0'))}};
    };
    const auto give = [&](const QJsonArray& stations) {
        reporter.takeList({{QStringLiteral("v"), 1},
                           {QStringLiteral("now"), QStringLiteral("2027-01-01T08:33:10Z")},
                           {QStringLiteral("poll_s"), 600},
                           {QStringLiteral("stations"), stations}});
    };
    const double base = std::max(low, 10'489'700'000.0) + 5'000.0;
    QVERIFY(base + 20'000.0 < std::min(high, 10'490'000'000.0));
    const QJsonArray few{
        line(QStringLiteral("DL0TEST"), base + 9'000, "USB", 9), line(QStringLiteral("DB0AAA"), base, "USB", 1),
        line(QStringLiteral("OE1ZZZ"), base + 150, "LSB", 5), line(QStringLiteral("F5XYZ"), base + 60, "USB", 3)};
    give(few);
    QTest::qWait(200);
    QVERIFY(labels("stationLabel").isEmpty()); // off by default
    reporter.setLabels(true);
    // One label, named after the newest; the own callsign gets none.
    QTRY_COMPARE(texts(), QStringList{QStringLiteral("OE1ZZZ +2")});
    QVariant tip;
    const QVariant group = strip->property("stationEntries").toList().first().toMap().value(QStringLiteral("stations"));
    QVERIFY(QMetaObject::invokeMethod(window, "stationsTip", Q_RETURN_ARG(QVariant, tip), Q_ARG(QVariant, group)));
    const QStringList lines = tip.toString().split(QLatin1Char('\n'));
    QCOMPARE(lines.size(), qsizetype(3));
    QVERIFY2(lines.first().startsWith(QStringLiteral("OE1ZZZ hört auf 10")) &&
                 lines.first().endsWith(QStringLiteral("MHz, LSB, vor 3 min")),
             qPrintable(lines.first()));

    // A click takes frequency and mode, not while transmitting.
    const auto click = [&] {
        QQuickItem* label = labels("stationLabel").first();
        QTest::mouseClick(window, Qt::LeftButton, {},
                          label->mapToScene(QPointF(label->width() / 2, label->height() / 2)).toPoint());
    };
    const double hz = radio.frequencyHz();
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->onAir(), 3000);
    click();
    QTest::qWait(300);
    QCOMPARE(radio.frequencyHz(), hz);
    radio.transmit()->setPtt(false);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.transmit()->onAir(), 5000);
    click();
    QTRY_COMPARE(std::llround(radio.frequencyHz()), std::llround(base + 150));
    QTRY_COMPARE(radio.mode(), QStringLiteral("LSB"));

    // 30 stations within a few kilohertz and across the view.
    give({});
    QTRY_VERIFY(labels("stationLabel").isEmpty());
    const auto places = [&] {
        QMap<QString, QPointF> out;
        for (QQuickItem* mark : labels("markLabel")) {
            out.insert(mark->property("text").toString(), mark->position());
        }
        return out;
    };
    const double left = std::max(strip->property("lowHz").toDouble(), 10'489'500'000.0);
    const double right = std::min(strip->property("highHz").toDouble(), 10'490'000'000.0);
    const QMap<QString, QPointF> before = places();
    QJsonArray many;
    for (int i = 0; i < 30; ++i) {
        const double share = i < 15 ? 0.5 + 0.004 * i : 0.05 + 0.06 * (i - 15);
        many.append(line(QStringLiteral("DL%1ABC").arg(i), left + share * (right - left), "USB", i));
    }
    give(many);
    QTRY_VERIFY(labels("stationLabel").size() > 3);
    QCOMPARE(places(), before); // the others do not move
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        QTest::qWait(500);
        window->grabWindow().save(shots + QStringLiteral("/reporter_labels.png"));
    }
    QList<QRectF> boxes;
    for (const char* name : {"stationLabel", "markLabel", "memoryLabel", "spotLabel"}) {
        for (QQuickItem* label : labels(name)) {
            boxes << QRectF(label->x(), label->y(), label->width(), 14);
        }
    }
    for (int i = 0; i < boxes.size(); ++i) {
        for (int k = i + 1; k < boxes.size(); ++k) {
            QVERIFY2(!boxes[i].intersects(boxes[k]), qPrintable(QStringLiteral("%1 / %2").arg(i).arg(k)));
        }
    }
    int counted = 0;
    for (const QVariant& entry : strip->property("stationEntries").toList()) {
        counted += int(entry.toMap().value(QStringLiteral("stations")).toList().size());
    }
    qInfo() << "labels" << labels("stationLabel").size() << "stations" << counted << texts();
    QVERIFY2(counted >= 27, qPrintable(QString::number(counted)));
    reporter.setLabels(false);
    QTRY_VERIFY(labels("stationLabel").isEmpty());
}
