// tst_app: The main window: loads without warnings, and its controls work.
#include <QSignalSpy>
#include <QQuickItemGrabResult>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlProperty>
#include <QRegularExpression>
#include <QTimeZone>
#include "tst_app.h"
#include "app/console.h"
#include "app/foot_switch.h"
#include "dsp/onnx_runtime.h"

// The main window, loaded once and checked in many steps. The steps share
// the window, the radio and the QML engine (TstApp::MainWindow); they run in
// the order below and build on each other, as the single test did before.
// A failing step no longer stops the others. To run single steps, name
// mainWindowLoads first and mainWindowWithoutWarnings last.
void TstApp::mainWindowLoads() {
    mainWindow_ = std::make_unique<MainWindow>();
    mainWindow_->radio = std::make_unique<app::Radio>(synthConfig(), app::Radio::Options{true, false});
    mainWindow_->engine = std::make_unique<QQmlApplicationEngine>();
    auto& radio = *mainWindow_->radio;
    auto& engine = *mainWindow_->engine;
    QStringList* warnings = &mainWindow_->warnings;
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &engine, [warnings](const QList<QQmlError>& list) {
        for (const QQmlError& error : list) {
            *warnings << error.toString();
        }
    });
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    // Factory values of the user interface, in the layout "Test" (not a standard layout
    // with its fixed values); always with the start size 1280 x 800.
    resetUiSettings();
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    mainWindow_->window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QQuickWindow* window = mainWindow_->window;
    QVERIFY(window != nullptr);
    mainWindow_->waterfall = window->findChild<app::WaterfallItem*>(QStringLiteral("waterfall"));
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QVERIFY(waterfall != nullptr);
    QCOMPARE(waterfall->radio(), &radio);

    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(waterfall->rows() >= 3, 5000);
    QCOMPARE(waterfall->vfoHz(), radio.frequencyHz());
}

// One row per pixel of waterfall height: taller means more rows.
void TstApp::mainWindowWaterfallRowsFollowHeight() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        const auto expected = [waterfall, window] {
            const double split = std::round(waterfall->height() * waterfall->spectrumFraction());
            return int(std::lround((waterfall->height() - split) * window->effectiveDevicePixelRatio()));
        };
        QTRY_VERIFY_WITH_TIMEOUT(waterfall->shownRows() > 0, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(waterfall->shownRows(), expected(), 3000);
        const int before = waterfall->shownRows();
        const double oldHeight = waterfall->height();
        waterfall->setHeight(oldHeight + 200);
        waterfall->update();
        QTRY_COMPARE_WITH_TIMEOUT(waterfall->shownRows(), expected(), 3000);
        QVERIFY(waterfall->shownRows() > before);
        waterfall->setHeight(oldHeight);
    }
}

void TstApp::mainWindowMeterAndButtons() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& afMute = mainWindow_->afMute;
    auto* meter = findIn<QObject>(window, QStringLiteral("meterText"));
    QVERIFY(meter != nullptr);
    QCOMPARE(meter->property("unit").toString(), QStringLiteral("dBFS"));
    QTRY_VERIFY_WITH_TIMEOUT(meter->property("valueText").toString() != QStringLiteral("–"), 3000);
    // VFO row: VFO A applies, the band is QO-100, and RIT and VFO B arrive over the wire
    // protocol.
    // The RX/TX button: without --allow-tx it shows RX and is locked.
    auto* rxTx = findIn<QObject>(window, QStringLiteral("rxTxButton"));
    QVERIFY(rxTx != nullptr);
    QCOMPARE(rxTx->property("text").toString(), QStringLiteral("PTT"));
    QVERIFY(!rxTx->property("enabled").toBool());
    afMute = findIn<QObject>(window, QStringLiteral("afMuteButton"));
    QVERIFY(afMute != nullptr);
    QCOMPARE(afMute->property("text").toString(), QStringLiteral("AF Mute"));
}

// RIT and XIT fill from 0 Hz: at 0 no fill, negative to the left, positive to the right.
void TstApp::mainWindowRitXitFillFromZero() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* rit = findIn<QQuickItem>(window, QStringLiteral("ritSlider"));
        QVERIFY(rit != nullptr);
        auto* groove = rit->property("background").value<QQuickItem*>();
        QVERIFY(groove != nullptr);
        const auto fill = [groove] {
            return std::make_pair(groove->property("offset").toDouble(), groove->property("progress").toDouble());
        };
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        radio.setVfo(QStringLiteral("rit_offset"), 0);
        QTRY_COMPARE(rit->property("value").toDouble(), 0.0);
        QCOMPARE(fill().first, fill().second); // no fill
        radio.setVfo(QStringLiteral("rit_offset"), -1000);
        QTRY_COMPARE_WITH_TIMEOUT(rit->property("value").toDouble(), -1000.0, 3000);
        if (const QString dir = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !dir.isEmpty()) {
            QTest::qWait(200);
            window->grabWindow().save(dir + QStringLiteral("/rit_minus.png"));
        }
        QVERIFY(qAbs(fill().first - 0.3) < 0.01 && qAbs(fill().second - 0.5) < 0.01);
        radio.setVfo(QStringLiteral("rit_offset"), 1000);
        QTRY_COMPARE_WITH_TIMEOUT(rit->property("value").toDouble(), 1000.0, 3000);
        if (const QString dir = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !dir.isEmpty()) {
            QTest::qWait(200);
            window->grabWindow().save(dir + QStringLiteral("/rit_plus.png"));
        }
        QVERIFY(qAbs(fill().first - 0.5) < 0.01 && qAbs(fill().second - 0.7) < 0.01);
        radio.setVfo(QStringLiteral("rit_offset"), 0);
    }
}

// Squelch as a selection: SQL off, SQL level, SQL voice.
// Too few samples: above the smallest rate the warning advises a smaller one; at
// 0.768 MS/s it says the computer or the link does not keep up, with the load.
void TstApp::mainWindowLinkWarningAtTheSmallestRate() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    QVERIFY(app::Radio::smallestRate(768'000.0));
    QVERIFY(!app::Radio::smallestRate(1'344'000.0));
    QVERIFY(!app::Radio::smallestRate(0.0));
    const auto call = [window](const char* function, const QVariantMap& link, bool tx) {
        QVariant text;
        const bool called = QMetaObject::invokeMethod(window, function, Q_RETURN_ARG(QVariant, text),
                                                      Q_ARG(QVariant, link), Q_ARG(QVariant, tx));
        return called ? text.toString() : QStringLiteral("(not called)");
    };
    QVariantMap link{{QStringLiteral("slow"), true},
                     {QStringLiteral("measured_hz"), 1'200'000.0},
                     {QStringLiteral("wanted_hz"), 1'344'000.0},
                     {QStringLiteral("lowest_rate"), false},
                     {QStringLiteral("tx_measured_hz"), 700'000.0},
                     {QStringLiteral("tx_wanted_hz"), 768'000.0},
                     {QStringLiteral("tx_lowest_rate"), true}};
    QString text = call("linkText", link, false);
    QVERIFY2(text.contains(QStringLiteral("kleinere Abtastrate")), qPrintable(text));
    QVERIFY2(call("linkHint", link, false).contains(QStringLiteral("Radio senken")), qPrintable(text));
    // Transmit stream at the smallest rate, load not known yet.
    text = call("linkText", link, true);
    QVERIFY2(text.startsWith(QStringLiteral("Senden: Pluto bekommt nur 0,700 von 0,768 MS/s")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Rechner oder Verbindung kommt nicht nach")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("kleinere Abtastrate")), qPrintable(text));
    // With the load: own share in the line, both in the hint.
    link.insert(QStringLiteral("cpu_own"), 0.25);
    link.insert(QStringLiteral("cpu_all"), 0.6);
    text = call("linkText", link, true);
    QVERIFY2(text.contains(QStringLiteral("StyXmtr 25 % des Rechners")), qPrintable(text));
    const QString hint = call("linkHint", link, true);
    QVERIFY2(hint.contains(QStringLiteral("Kleinste Abtastrate")) && hint.contains(QStringLiteral("25 %")) &&
                 hint.contains(QStringLiteral("60 %")) && !hint.contains(QStringLiteral("senken")),
             qPrintable(hint));
    // The radio reports the fields; the sampler runs only in the real program.
    const QVariantMap real = mainWindow_->radio->link();
    QVERIFY(real.contains(QStringLiteral("lowest_rate")));
    QVERIFY(real.contains(QStringLiteral("tx_lowest_rate")));
}

void TstApp::mainWindowSquelchChoice() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* sql = findIn<QObject>(window, QStringLiteral("squelchChoice"));
        QVERIFY(sql != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(sql->property("enabled").toBool(), 5000);
        QMetaObject::invokeMethod(sql, "activated", Q_ARG(int, 2));
        QTRY_VERIFY_WITH_TIMEOUT(radio.rx().value(QStringLiteral("squelch_on")).toBool(), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("squelch_mode")).toString(), QStringLiteral("voice"),
                                  3000);
        QTRY_COMPARE(sql->property("currentIndex").toInt(), 2);
        // Narrow like RIT and XIT: "SQL-Level" and "SQL-Level&Voice" still fit completely.
        if (auto* text = sql->property("contentItem").value<QQuickItem*>()) {
            qInfo() << "Squelch-Feld Text" << text->property("contentWidth").toDouble() << "Platz" << text->width();
            QVERIFY(text->property("contentWidth").toDouble() <= text->width() + 0.5);
        }
        QMetaObject::invokeMethod(sql, "activated", Q_ARG(int, 1));
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("squelch_mode")).toString(), QStringLiteral("level"),
                                  3000);
        QTRY_COMPARE(sql->property("currentIndex").toInt(), 1);
        if (auto* text = sql->property("contentItem").value<QQuickItem*>()) {
            qInfo() << "Squelch-Feld Text" << text->property("contentWidth").toDouble() << "Platz" << text->width();
            QVERIFY(text->property("contentWidth").toDouble() <= text->width() + 0.5);
        }
        // Dropped down it shows "SQL-Level&Voice", not "SQL-Level_Voice" (& as shortcut key).
        if (auto* popup = sql->property("popup").value<QObject*>()) {
            QMetaObject::invokeMethod(popup, "open");
            QTRY_VERIFY(popup->property("opened").toBool());
            bool found = false;
            QStringList texts;
            auto* list = popup->property("contentItem").value<QQuickItem*>();
            QVERIFY(list != nullptr);
            QTest::qWait(200);
            // The rows hang on the list only in the visible tree.
            std::vector<QQuickItem*> stack{list};
            while (!stack.empty()) {
                QQuickItem* item = stack.back();
                stack.pop_back();
                for (QQuickItem* child : item->childItems()) {
                    stack.push_back(child);
                }
                if (!item->inherits("QQuickMenuItem")) {
                    continue;
                }
                const QString text = item->property("text").toString();
                texts << text;
                if (text == QStringLiteral("SQL-Level&&Voice")) {
                    found = true;
                }
            }
            qInfo() << "Squelch-Liste" << texts;
            QVERIFY2(found, "keine Zeile 'SQL-Level&&Voice' in der Liste");
            QMetaObject::invokeMethod(popup, "close");
        }
        QMetaObject::invokeMethod(sql, "activated", Q_ARG(int, 0));
        QTRY_VERIFY_WITH_TIMEOUT(!radio.rx().value(QStringLiteral("squelch_on")).toBool(), 3000);
        QTRY_COMPARE(sql->property("currentIndex").toInt(), 0);
    }
}

void TstApp::mainWindowColumnsFitAtStartSize() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& micMute = mainWindow_->micMute;
    micMute = findIn<QObject>(window, QStringLiteral("micMuteButton"));
    // Receive in four, Transmit in four columns without wrapping: both rows fit into the
    // left column of the start size (1146 px with a 1280 px window).
    for (const char* name : {"rxColumns", "txColumns"}) {
        QQuickItem* row = findItem(window->contentItem(), QString::fromLatin1(name));
        QVERIFY2(row != nullptr, name);
        // 1146 px are available with a 1280 px window; on the Pi (DejaVu Sans) it is 1108.
        qInfo() << name << "Breite" << row->implicitWidth();
        QVERIFY2(row->implicitWidth() > 600 && row->implicitWidth() <= 1146, name);
        // Boxes left-aligned with the sliders of the column: box at label + 6 px, label not
        // clipped.
        std::vector<QQuickItem*> stack{row};
        int boxes = 0;
        while (!stack.empty()) {
            QQuickItem* item = stack.back();
            stack.pop_back();
            for (QQuickItem* child : item->childItems()) {
                stack.push_back(child);
            }
            if (item->objectName() == QStringLiteral("checkBox")) {
                ++boxes;
                QQuickItem* check = item->parentItem();
                QCOMPARE(item->x(), check->property("labelWidth").toReal() + 6.0);
                const int compact =
                    findItem(window->contentItem(), QStringLiteral("rigControls"))->property("compactLabel").toInt();
                QVERIFY(compact >= 104);
                QCOMPARE(check->property("labelWidth").toInt(), compact);
                const auto* indicator = item->property("indicator").value<QQuickItem*>();
                QVERIFY(indicator != nullptr);
                QCOMPARE(indicator->x(), 0.0);
            }
            if (item->objectName() == QStringLiteral("checkLabel")) {
                QVERIFY2(!item->property("truncated").toBool(), qPrintable(item->property("text").toString()));
            }
        }
        // Transmit: RX mute is under Audio. Receive: squelch and auto notch only in the side
        // bar.
        QCOMPARE(boxes, QString::fromLatin1(name) == QStringLiteral("rxColumns") ? 0 : 2);
        // Same rows on one line: in every column the n-th entry stands at the same height, and
        // every row is equally tall.
        QQuickItem* controls = findItem(window->contentItem(), QStringLiteral("rigControls"));
        QVERIFY(controls != nullptr);
        QQuickItem* section = findItem(window->contentItem(), QStringLiteral("rigControlsSection"));
        QVERIFY(section != nullptr);
        const QVariant wasOpen = section->property("open");
        section->setProperty("open", true);
        const QVariant before = controls->property("current");
        controls->setProperty("current", QString::fromLatin1(name) == QStringLiteral("rxColumns") ? "rx" : "tx");
        QTRY_VERIFY_WITH_TIMEOUT(row->isVisible(), 2000);
        QCoreApplication::processEvents();
        // Receive: all columns equally wide.
        if (QString::fromLatin1(name) == QStringLiteral("rxColumns")) {
            // The antenna selection is in the side bar above Band.
            QList<QQuickItem*> parts;
            for (QQuickItem* child : row->childItems()) {
                if (child->isVisible()) {
                    parts.append(child);
                }
            }
            QCOMPARE(parts.size(), 3);
            for (QQuickItem* column : parts) {
                QVERIFY2(qAbs(column->width() - parts.first()->width()) < 0.5,
                         qPrintable(QStringLiteral("%1 statt %2").arg(column->width()).arg(parts.first()->width())));
            }
        }
        std::vector<std::vector<QQuickItem*>> columns;
        for (QQuickItem* column : row->childItems()) {
            std::vector<QQuickItem*> entries;
            for (QQuickItem* entry : column->childItems()) {
                if (entry->isVisible()) {
                    entries.push_back(entry);
                }
            }
            if (!entries.empty()) {
                columns.push_back(entries);
            }
        }
        controls->setProperty("current", before);
        section->setProperty("open", wasOpen);
        // Receive four columns, Transmit three (RX mute and roger peep are under Audio).
        QVERIFY2(columns.size() >= 3u, name);
        double tallestPart = 0.0;
        for (const auto& entries : columns) {
            for (std::size_t i = 0; i < entries.size(); ++i) {
                QVERIFY2(entries[i]->height() == columns[0][0]->height(),
                         qPrintable(QStringLiteral("%1 Eintrag %2: %3 statt %4")
                                        .arg(QString::fromLatin1(entries[i]->metaObject()->className()))
                                        .arg(i)
                                        .arg(entries[i]->height())
                                        .arg(columns[0][0]->height())));
                QCOMPARE(entries[i]->y(),
                         columns[0][0]->y() +
                             double(i) * (columns[0][0]->height() + 6.0)); // spacing 6 like the buttons on the right
                for (QQuickItem* part : entries[i]->childItems()) {
                    tallestPart = std::max(tallestPart, part->implicitHeight());
                }
            }
        }
        qInfo() << name << "Zeilenhoehe" << columns[0][0]->height() << "hoechstes Teil" << tallestPart;
        QVERIFY2(tallestPart <= columns[0][0]->height(), name);
    }
}

// Beacon sync: label in the beacon waterfall, period close to its label, status column
// with fixed width.
void TstApp::mainWindowBeaconSyncTab() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        QQuickItem* controls = findItem(window->contentItem(), QStringLiteral("rigControls"));
        QQuickItem* section = findItem(window->contentItem(), QStringLiteral("rigControlsSection"));
        QVERIFY(controls && section);
        const QVariant wasOpen = section->property("open");
        const QVariant before = controls->property("current");
        section->setProperty("open", true);
        controls->setProperty("current", QStringLiteral("beacon"));
        QQuickItem* trace = findItem(window->contentItem(), QStringLiteral("beaconTrace"));
        QQuickItem* edges = findItem(window->contentItem(), QStringLiteral("beaconEdges"));
        QQuickItem* hint = findItem(window->contentItem(), QStringLiteral("beaconHint"));
        QQuickItem* minutes = findItem(window->contentItem(), QStringLiteral("offsetMinutes"));
        QQuickItem* stateValue = findItem(window->contentItem(), QStringLiteral("beaconStateValue"));
        QVERIFY(trace && edges && hint && minutes && stateValue);
        // Centre frequency as a red line like the VFO line.
        QCOMPARE(trace->property("centerColor").value<QColor>(), QColor(QStringLiteral("#ff503c")));
        // The tab appears as soon as the beacon is searched; with a screenshot also locked.
        (void)QTest::qWaitFor([controls] { return controls->property("shown").toString() == QStringLiteral("beacon"); },
                              5000);
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            (void)QTest::qWaitFor([&radio] { return radio.beacon().value(QStringLiteral("locked")).toBool(); }, 20000);
            QTest::qWait(1500);
        }
        if (controls->property("shown").toString() == QStringLiteral("beacon")) {
            QTRY_VERIFY_WITH_TIMEOUT(trace->isVisible() && trace->width() > 0, 2000);
            QCOMPARE(trace->property("split").toDouble(), 0.5);
            const QRectF t = trace->mapRectToScene(QRectF(0, 0, trace->width(), trace->height()));
            const QRectF e = edges->mapRectToScene(QRectF(0, 0, edges->width(), edges->height()));
            // The labels sit in a band directly below the waterfall, like the time axis
            // of the offset plot, and both displays end at the same height.
            QCOMPARE(e.top(), t.bottom());
            QCOMPARE(e.left(), t.left());
            QCOMPARE(e.width(), t.width());
            QCOMPARE(edges->height(), 18.0);
            QQuickItem* offset = findItem(window->contentItem(), QStringLiteral("offsetPlot"));
            QVERIFY(offset);
            // Drawn like the S-Plot in the band scope's colour scheme (17 Dec 2026).
            QVERIFY(offset->property("spectrumStyle").toBool());
            const QRectF o = offset->mapRectToScene(QRectF(0, 0, offset->width(), offset->height()));
            QCOMPARE(t.top(), o.top());
            QCOMPARE(e.bottom(), o.bottom());
            const QRectF h = hint->mapRectToScene(QRectF(0, 0, hint->width(), hint->height()));
            QVERIFY(!t.intersects(h));
            QVERIFY(e.contains(h.center()));
            QVERIFY(stateValue->width() >= stateValue->implicitWidth());
            if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
                QQuickItem* row = trace->parentItem()->parentItem()->parentItem();
                const QSharedPointer<QQuickItemGrabResult> grab = row->grabToImage();
                QVERIFY(grab);
                QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
                QVERIFY(ready.wait(3000));
                grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/beacon.png"));
            }
        } else {
            qInfo() << "Baken-Sync. hier ausgeblendet (keine Bake) - nur der Aufbau geprueft";
        }
        QCOMPARE(trace->property("split").toDouble(), 0.5);
        // Period: selection directly after the label (spacing 6 px).
        QCOMPARE(minutes->property("labelWidth").toInt(), -1);
        controls->setProperty("current", before);
        section->setProperty("open", wasOpen);
    }
}

// Voice keyer: repeat and pause in the rows of M1 and M2, the field with +/- as tall as
// a memory button, everything centred.
void TstApp::mainWindowVoiceKeyerRows() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    {
        QQuickItem* repeat = findItem(window->contentItem(), QStringLiteral("keyerRepeat"));
        QQuickItem* pauseRow = findItem(window->contentItem(), QStringLiteral("keyerPauseRow"));
        QQuickItem* pause = findItem(window->contentItem(), QStringLiteral("keyerPause"));
        QQuickItem* keyer = findItem(window->contentItem(), QStringLiteral("voiceKeyer"));
        QVERIFY(repeat && pauseRow && pause && keyer);
        // The memory buttons: the first child of the grid, containing the rows M1 and M2.
        QQuickItem* grid = keyer->childItems().first();
        std::vector<QQuickItem*> rows;
        for (QQuickItem* r : grid->childItems()) {
            if (r->isVisible() && r->height() > 0) {
                rows.push_back(r);
            }
        }
        if (rows.size() >= 2) {
            const auto centre = [](QQuickItem* item) { return item->mapToScene(QPointF(0, item->height() / 2)).y(); };
            const double m1 = std::min(centre(rows[0]), centre(rows[1]));
            const double m2 = std::max(centre(rows[0]), centre(rows[1]));
            qInfo() << "Voice-Keyer: M1" << m1 << "M2" << m2 << "Wiederholen" << centre(repeat) << "Pause"
                    << centre(pauseRow) << centre(pause) << "sichtbar" << keyer->isVisible() << rows.size();
            QVERIFY2(std::abs(centre(repeat) - m1) <= 1.0, "Wiederholen nicht in der Zeile von M1");
            QVERIFY2(std::abs(centre(pauseRow) - m2) <= 1.0, "Pause nicht in der Zeile von M2");
            QVERIFY2(std::abs(centre(pause) - m2) <= 1.0, "Feld mit +/- nicht in der Zeile von M2");
            QCOMPARE(pause->height(), rows[0]->height());
        }
    }
}

// S-meter plot: period left of the plot, the unit below it, on the right the maximum,
// mean and minimum of the period.
void TstApp::mainWindowSMeterPlot() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    {
        QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("smeterPanel"));
        QVERIFY(panel != nullptr);
        QQuickItem* section = panel->parentItem();
        while (section != nullptr && !section->property("open").isValid()) {
            section = section->parentItem();
        }
        QVERIFY(section != nullptr);
        const QVariant wasOpen = section->property("open");
        section->setProperty("open", true);
        QQuickItem* minutes = findItem(window->contentItem(), QStringLiteral("smeterMinutes"));
        QQuickItem* unit = findItem(window->contentItem(), QStringLiteral("smeterUnit"));
        QQuickItem* plot = findItem(window->contentItem(), QStringLiteral("smeterPlot"));
        QQuickItem* stats = findItem(window->contentItem(), QStringLiteral("smeterStats"));
        QVERIFY(minutes && unit && plot && stats);
        // The panel records a real sample every second; one of them between two steps
        // changed the values of the test (seen on the Pi, 29 Dec 2026). It stands still
        // meanwhile. If the test breaks off, the window is still left as it was found:
        // otherwise its layout differs for the tests after this one.
        QObject* recorder = nullptr;
        for (QObject* child : panel->findChildren<QObject*>()) {
            if (qstrcmp(child->metaObject()->className(), "QQmlTimer") == 0) {
                QVERIFY(recorder == nullptr);
                recorder = child;
            }
        }
        QVERIFY(recorder != nullptr);
        const QVariant interval = recorder->property("interval");
        recorder->setProperty("interval", 3'600'000);
        const auto leaveAsFound = qScopeGuard([&] {
            recorder->setProperty("interval", interval);
            QMetaObject::invokeMethod(unit, "chosen", Q_ARG(QVariant, QVariant(QStringLiteral("s"))));
            panel->setProperty("samples", QVariantList());
            section->setProperty("open", wasOpen);
        });
        QTRY_VERIFY(plot->isVisible() && plot->width() > 100);
        const auto rect = [](QQuickItem* item) {
            return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
        };
        QVERIFY(rect(minutes).right() <= rect(plot).left());
        QVERIFY(rect(unit).top() >= rect(minutes).bottom());
        QCOMPARE(rect(unit).left(), rect(minutes).left());
        QVERIFY(rect(stats).left() >= rect(plot).right());
        // The current value at the top in the same column as the maximum.
        QQuickItem* nowItem = findItem(window->contentItem(), QStringLiteral("smeterNow"));
        QQuickItem* max = findItem(window->contentItem(), QStringLiteral("smeterMax"));
        QVERIFY(nowItem && max);
        QCOMPARE(rect(nowItem).left(), rect(max).left());
        QVERIFY(rect(nowItem).bottom() <= rect(max).top());
        // The heading at the left edge of the plot, directly above it.
        QQuickItem* title = findItem(window->contentItem(), QStringLiteral("smeterTitle"));
        QVERIFY(title != nullptr);
        QCOMPARE(rect(title).left(), rect(plot).left());
        QVERIFY(rect(title).bottom() <= rect(plot).top());
        QVERIFY(std::abs(rect(minutes).top() - rect(plot).top()) <= 4.0);
        // Values above S9 in dB: +12, -24, 0 -> highest S9+12, mean -4 (S8), lowest S5.
        const double now = double(QDateTime::currentMSecsSinceEpoch());
        QVariantList samples;
        for (const double v : {12.0, -24.0, 0.0}) {
            samples << QVariantMap{{QStringLiteral("t"), now}, {QStringLiteral("level"), v}};
        }
        panel->setProperty("samples", samples);
        const auto text = [&](const char* name) {
            return findItem(window->contentItem(), QString::fromLatin1(name))->property("text").toString();
        };
        QCOMPARE(text("smeterMax"), QStringLiteral("S9+12"));
        QCOMPARE(text("smeterMean"), QStringLiteral("S8"));
        QCOMPARE(text("smeterMin"), QStringLiteral("S5"));
        QMetaObject::invokeMethod(unit, "chosen", Q_ARG(QVariant, QVariant(QStringLiteral("dbm"))));
        QTRY_COMPARE(text("smeterMax"), QStringLiteral("-81 dBm"));
        QCOMPARE(text("smeterMin"), QStringLiteral("-117 dBm"));
        // The area under the trace follows the band scope's colour scheme (17 Dec 2026):
        // Def#1 line only, Def#2 solid, Def#3 gradient. A flat trace in the middle, one
        // pixel 5 px above the bottom of the plot area, 20 px from the right edge (the latest values).
        {
            QVariantList flat;
            for (const double ago : {50'000.0, 25'000.0, 0.0}) {
                flat << QVariantMap{{QStringLiteral("t"), now - ago}, {QStringLiteral("level"), 0.0}};
            }
            panel->setProperty("samples", flat);
            auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
            QVERIFY(theme != nullptr);
            QObject* store = theme->property("store").value<QObject*>();
            const QString schemeBefore = store->property("scopeColors").toString();
            const auto pixelWith = [&](const char* id) {
                store->setProperty("scopeColors", QString::fromLatin1(id));
                QTest::qWait(300);
                const QSharedPointer<QQuickItemGrabResult> grab = plot->grabToImage();
                if (!grab) {
                    return QColor();
                }
                QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
                ready.wait(2000);
                const QImage image = grab->image();
                if (qEnvironmentVariableIsSet("STYXMTR_SPLOT_DUMP")) {
                    image.save(qEnvironmentVariable("STYXMTR_SPLOT_DUMP") + QLatin1Char('/') + QLatin1String(id) +
                               QStringLiteral(".png"));
                }
                const double sx = image.width() / plot->width();
                const double sy = image.height() / plot->height();
                return QColor(image.pixel(int((plot->width() - 20) * sx), int((plot->height() - 18 - 5) * sy)));
            };
            const QColor line = pixelWith("def1");
            const QColor solid = pixelWith("def2");
            const QColor gradient = pixelWith("def3");
            store->setProperty("scopeColors", schemeBefore);
            qInfo() << "S-Plot unter der Kurve: line" << line << "solid" << solid << "gradient" << gradient;
            QVERIFY2(line.red() < 20 && line.blue() < 40, "Def#1 füllt");
            QVERIFY2(gradient.red() > line.red() + 20, "Def#3 ohne Verlauf");
            QVERIFY2(solid.red() > gradient.red() + 20, "Def#2 nicht gleichmäßig");
        }
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            QTest::qWait(300);
            const QSharedPointer<QQuickItemGrabResult> grab = panel->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/smeter.png"));
        }
        // Unit Beacon S/N: values in dB; without a beacon S/N in the samples no value.
        QVERIFY(unit->property("options").toList().size() == 5);
        QMetaObject::invokeMethod(unit, "chosen", Q_ARG(QVariant, QVariant(QStringLiteral("beacon_snr"))));
        QTRY_COMPARE(text("smeterMax"), QStringLiteral("–"));
        QVERIFY2(title->property("text").toString().contains(QStringLiteral("S/N")),
                 qPrintable(title->property("text").toString()));
        // Each sample holds all three values (since 19 Dec 2026): switching the unit
        // keeps the history.
        samples.clear();
        const double levels[] = {6.0, -12.0, 0.0};
        const double vfoSnrs[] = {25.0, 10.0, 20.0};
        const double beaconSnrs[] = {18.4, 12.0, 15.0};
        for (int i = 0; i < 3; ++i) {
            samples << QVariantMap{{QStringLiteral("t"), now},
                                   {QStringLiteral("level"), levels[i]},
                                   {QStringLiteral("snr"), vfoSnrs[i]},
                                   {QStringLiteral("beacon"), beaconSnrs[i]}};
        }
        panel->setProperty("samples", samples);
        QVERIFY2(text("smeterMax").startsWith(QStringLiteral("18")) &&
                     text("smeterMax").endsWith(QStringLiteral(" dB")),
                 qPrintable(text("smeterMax")));
        QVERIFY2(text("smeterMin").startsWith(QStringLiteral("12")), qPrintable(text("smeterMin")));
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            QTest::qWait(300);
            const QSharedPointer<QQuickItemGrabResult> grab = panel->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/smeter_beacon_snr.png"));
        }
        // A JS array read back from QML.
        const auto listOf = [](const QVariant& value) {
            return value.canConvert<QJSValue>() && !value.canConvert<QVariantList>()
                       ? value.value<QJSValue>().toVariant().toList()
                       : value.toList();
        };
        // Unit S/N: the S/N at the VFO, as the S/N meter, in dB with the finer scale.
        QMetaObject::invokeMethod(unit, "chosen", Q_ARG(QVariant, QVariant(QStringLiteral("snr"))));
        QTRY_VERIFY2(text("smeterMax").startsWith(QStringLiteral("25")), qPrintable(text("smeterMax")));
        QVERIFY2(text("smeterMin").startsWith(QStringLiteral("10")), qPrintable(text("smeterMin")));
        QCOMPARE(listOf(panel->property("samples")).size(), 3); // nothing lost
        QVERIFY2(title->property("text").toString().startsWith(QStringLiteral("S/N")),
                 qPrintable(title->property("text").toString()));
        QCOMPARE(plot->property("snapDb").toDouble(), 3.0);
        QMetaObject::invokeMethod(unit, "chosen", Q_ARG(QVariant, QVariant(QStringLiteral("s"))));
        QTRY_COMPARE(text("smeterMax"), QStringLiteral("S9+6"));
        QCOMPARE(plot->property("snapDb").toDouble(), 6.0);
        // „Glätten“: below the unit; a trailing moving average over 10 s at 5 min,
        // the values on the right unsmoothed.
        {
            QQuickItem* smooth = findItem(window->contentItem(), QStringLiteral("smeterSmooth"));
            QVERIFY(smooth);
            QVERIFY(rect(smooth).top() >= rect(unit).bottom());
            QCOMPARE(rect(smooth).left(), rect(unit).left());
            QVERIFY(!smooth->property("checked").toBool());
            QMetaObject::invokeMethod(minutes, "chosen", Q_ARG(QVariant, QVariant(5)));
            QTRY_COMPARE(panel->property("smoothSeconds").toInt(), 10);
            // One value per second alternating 0 and 12, then a second without value.
            QVariantList zigzag;
            for (int i = 0; i < 30; ++i) {
                zigzag << QVariantMap{{QStringLiteral("t"), now - (30 - i) * 1000.0},
                                      {QStringLiteral("level"), i % 2 == 0 ? 0.0 : 12.0}};
            }
            zigzag << QVariantMap{{QStringLiteral("t"), now}, {QStringLiteral("level"), qQNaN()}};
            panel->setProperty("samples", zigzag);
            const auto shownAt = [&](int i) {
                return listOf(plot->property("samples")).value(i).toMap().value(QStringLiteral("v")).toDouble();
            };
            QCOMPARE(shownAt(29), 12.0); // unsmoothed
            QVERIFY(QMetaObject::invokeMethod(smooth, "toggled", Q_ARG(bool, true)));
            QTRY_VERIFY(smooth->property("checked").toBool());
            // The last ten seconds: five times 0, five times 12.
            QTRY_COMPARE(shownAt(29), 6.0);
            QCOMPARE(shownAt(0), 0.0);  // only itself in the window
            QCOMPARE(shownAt(1), 6.0);  // 0 and 12
            // The gap left out: the nine values before it, five times 12.
            QVERIFY2(std::abs(shownAt(30) - 60.0 / 9.0) < 1e-9, qPrintable(QString::number(shownAt(30))));
            QCOMPARE(text("smeterMax"), QStringLiteral("S9+12"));
            // A window without any value stays a gap.
            QVariantList gap{QVariantMap{{QStringLiteral("t"), now}, {QStringLiteral("level"), qQNaN()}}};
            panel->setProperty("samples", gap);
            QTRY_VERIFY(std::isnan(shownAt(0)));
            QVERIFY(QMetaObject::invokeMethod(smooth, "toggled", Q_ARG(bool, false)));
            QTRY_VERIFY(!smooth->property("checked").toBool());
        }
    }
}

// Band and Mode side by side, equally wide.
void TstApp::mainWindowBandAndModeSideBySide() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    auto& engine = *mainWindow_->engine;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* band = findIn<QQuickItem>(window, QStringLiteral("bandChoice"));
        auto* mode = findIn<QQuickItem>(window, QStringLiteral("modeChoice"));
        QVERIFY(band && mode);
        QCOMPARE(band->y(), mode->y());
        QVERIFY(band->x() + band->width() <= mode->x());
        QVERIFY(std::abs(band->width() - mode->width()) <= 1.0);
        // Below them Filter and NR, connected to the same values as under Receive.
        auto* filter = findIn<QQuickItem>(window, QStringLiteral("filterChoice"));
        auto* nr = findIn<QQuickItem>(window, QStringLiteral("nrChoice"));
        QVERIFY(filter && nr);
        QCOMPARE(filter->x(), band->x());
        QCOMPARE(nr->x(), mode->x());
        // Filter to AGC are a grid of their own (groups in the right column): in scene coordinates.
        QVERIFY(filter->mapToScene(QPointF()).y() > band->mapToScene(QPointF()).y());
        QCOMPARE(filter->y(), nr->y());
        radio.setRx(QStringLiteral("filter"), QStringLiteral("fil1"));
        QTRY_COMPARE_WITH_TIMEOUT(filter->property("currentIndex").toInt(), 1, 2000);
        QVERIFY(QMetaObject::invokeMethod(filter, "activated", Q_ARG(int, 2)));
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil2"), 2000);
        QVERIFY(QMetaObject::invokeMethod(nr, "activated", Q_ARG(int, 1)));
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("omlsa"),
                                  2000);
        QVERIFY(QMetaObject::invokeMethod(nr, "activated", Q_ARG(int, 0)));
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("off"), 2000);
        // The AGC of StyXmtr in the Receive section: HW AGC, RF gain, its choice, its gain.
        {
            auto* hardware = findIn<QQuickItem>(window, QStringLiteral("rxAgcChoice"));
            auto* choice = findIn<QQuickItem>(window, QStringLiteral("dspAgcChoice"));
            auto* gain = findIn<QQuickItem>(window, QStringLiteral("dspGain"));
            auto* controls = findIn<QQuickItem>(window, QStringLiteral("rigControls"));
            auto* section = findIn<QQuickItem>(window, QStringLiteral("rigControlsSection"));
            QVERIFY(hardware && choice && gain && controls && section);
            auto* box = choice->findChild<QQuickItem*>(QStringLiteral("choiceBox"));
            QVERIFY(box != nullptr);
            const QVariant wasOpen = section->property("open");
            const QVariant before = controls->property("current");
            section->setProperty("open", true);
            controls->setProperty("current", QStringLiteral("rx"));
            QTRY_VERIFY(choice->isVisible());
            QCOMPARE(choice->parentItem(), hardware->parentItem());
            QTRY_COMPARE(choice->y() - hardware->y(), 60.0); // two rows of 24 with spacing 6
            QCOMPARE(gain->y() - choice->y(), 30.0);
            QCOMPARE(choice->x(), hardware->x());
            QCOMPARE(box->width(), hardware->findChild<QQuickItem*>(QStringLiteral("choiceBox"))->width());
            QCOMPARE(box->property("count").toInt(), 2);
            controls->setProperty("current", before);
            section->setProperty("open", wasOpen);
            radio.setMode(QStringLiteral("USB"));
            radio.setRx(QStringLiteral("dsp_agc"), QStringLiteral("auto"));
            QTRY_COMPARE(box->property("displayText").toString(), QStringLiteral("DSP AGC Auto"));
            QVERIFY(!gain->property("available").toBool());
            QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 1)));
            QTRY_COMPARE(box->property("displayText").toString(), QStringLiteral("DSP AGC Off"));
            QVERIFY(gain->property("available").toBool());
            QVERIFY(QMetaObject::invokeMethod(gain, "moved", Q_ARG(double, 41.0)));
            QTRY_COMPARE(radio.rx().value(QStringLiteral("dsp_gain")).toInt(), 41);
            QTRY_COMPARE(gain->property("value").toDouble(), 41.0);
            QCOMPARE(QSettings().value(QStringLiteral("rx_settings/dsp_agc")).toString(), QStringLiteral("off"));
            QCOMPARE(QSettings().value(QStringLiteral("rx_settings/dsp_gain")).toInt(), 41);
            QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 0)));
            QTRY_COMPARE(radio.rx().value(QStringLiteral("dsp_agc")).toString(), QStringLiteral("auto"));
        }
        // Modes deselected under Display are missing from the Mode menu, the current one stays
        // (requested by a user).
        auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
        QVERIFY(theme != nullptr);
        const QString hiddenBefore = theme->property("store").value<QObject*>()->property("hiddenModes1").toString();
        const auto offered = [&] { return mode->property("modes").toStringList(); };
        QVERIFY(offered().contains(QStringLiteral("CW-D")));
        QVERIFY(offered().contains(QStringLiteral("CW-R-D")));
        radio.setMode(QStringLiteral("USB"));
        for (const char* gone : {"AM", "WFM", "USB"}) {
            QVERIFY(QMetaObject::invokeMethod(theme, "setModeShown",
                                              Q_ARG(QVariant, QVariant(QString::fromLatin1(gone))),
                                              Q_ARG(QVariant, QVariant(false))));
        }
        QVERIFY(!offered().contains(QStringLiteral("AM")));
        QVERIFY(!offered().contains(QStringLiteral("WFM")));
        QVERIFY(offered().contains(QStringLiteral("USB"))); // current mode
        QCOMPARE(mode->property("currentIndex").toInt(), offered().indexOf(QStringLiteral("USB")));
        QVERIFY(QMetaObject::invokeMethod(theme, "setModeShown", Q_ARG(QVariant, QVariant(QStringLiteral("AM"))),
                                          Q_ARG(QVariant, QVariant(true))));
        QVERIFY(offered().contains(QStringLiteral("AM")));
        // Without RADE and RADE V2 in the menu there is no FreeDV area either.
        const auto freedvShown = [&] {
            QVariant shown;
            const bool called = QMetaObject::invokeMethod(window, "tabAvailable", Q_RETURN_ARG(QVariant, shown),
                                                          Q_ARG(QVariant, QVariant(QStringLiteral("freedv"))));
            return called && shown.toBool();
        };
        if (radio.modes().contains(QStringLiteral("RADE"))) {
            QVERIFY(freedvShown());
            // The catching aid below "RADE V2": on as delivered, follows the setting, only in V2.
            QQuickItem* aid = findItem(window->contentItem(), QStringLiteral("radeCatch"));
            QVERIFY(aid != nullptr);
            QVERIFY(radio.radeCatch());
            QVERIFY(aid->property("checked").toBool());
            QVERIFY(!aid->property("enabled").toBool()); // USB
            QVERIFY(QMetaObject::invokeMethod(aid, "clicked"));
            QVERIFY(!radio.radeCatch());
            QVERIFY(!aid->property("checked").toBool());
            QVERIFY(QMetaObject::invokeMethod(aid, "clicked"));
            QVERIFY(radio.radeCatch());
            QVERIFY(aid->property("checked").toBool());
            QVERIFY(QMetaObject::invokeMethod(theme, "setModeShown", Q_ARG(QVariant, QVariant(QStringLiteral("RADE"))),
                                              Q_ARG(QVariant, QVariant(false))));
            QVERIFY(freedvShown()); // RADE V2 is still there
            QVERIFY(QMetaObject::invokeMethod(theme, "setModeShown", Q_ARG(QVariant, QVariant(QStringLiteral("RADE2"))),
                                              Q_ARG(QVariant, QVariant(false))));
            QVERIFY(!freedvShown());
        }
        theme->property("store").value<QObject*>()->setProperty("hiddenModes1", hiddenBefore);
    }
}

// Area buttons in two panel rows under their headings (row 1 the displays, row 2
// the controls), each alphabetical, from left to right and then downwards.
// The area "User-Btn" (requested by the author, 18 Dec 2026): one to five columns
// (three by default: Empfang, Transmit, Audio) side by side, each one group of the columns as chosen under
// Settings > User or a single memory receiver; the same group in several columns,
// not the group of the memory receivers; loaded only while open.
void TstApp::mainWindowUserArea() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    QCOMPARE(theme->property("layout").toInt(), 1);
    QCOMPARE(store->property("userColumns1").toString(), QString());
    QCOMPARE(theme->property("userColumnCount").toInt(), 3);
    QCOMPARE(store->property("userColumnCount2").toInt(), 3);
    const QStringList defaults{QStringLiteral("receive"), QStringLiteral("transmit"), QStringLiteral("audio"),
                               QString(), QString()};
    // Each column three places (since 21 Dec 2026); the factory fills the first.
    const auto userColumnsNow = [&]() {
        QList<QStringList> out;
        for (const QVariant& column : theme->property("userColumns").toList()) {
            out << column.toStringList();
        }
        return out;
    };
    {
        const QList<QStringList> now = userColumnsNow();
        QCOMPARE(now.size(), 5);
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(now[i], (QStringList{defaults[i], QString(), QString()}));
        }
    }
    QCOMPARE(theme->property("userFixedWidth").toBool(), false);
    QVERIFY(!theme->property("userChoices").toStringList().contains(QStringLiteral("memoryRx")));
    // Single receivers instead, as many as Darstellung shows.
    QCOMPARE(store->property("memoryReceivers").toInt(), 8);
    QVERIFY(theme->property("userChoices").toStringList().contains(QStringLiteral("memoryRx8")));
    QVERIFY(store->setProperty("memoryReceivers", 4));
    QVERIFY(theme->property("userChoices").toStringList().contains(QStringLiteral("memoryRx4")));
    QVERIFY(!theme->property("userChoices").toStringList().contains(QStringLiteral("memoryRx5")));
    QVERIFY(theme->property("userChoices").toStringList().contains(QStringLiteral("panelRow2")));
    QQuickItem* userButton = nullptr;
    if (QQuickItem* grid = findItem(window->contentItem(), QStringLiteral("panelRow2"))) {
        for (QQuickItem* child : grid->childItems()) {
            if (child->property("text").toString() == QLatin1String("User-Btn")) {
                userButton = child;
            }
        }
    }
    QVERIFY(userButton);
    QVERIFY(
        QQmlProperty(userButton, QStringLiteral("icon.source")).read().toString().endsWith(QLatin1String("user.png")));
    // Closed: no copies of the groups.
    QVERIFY(!findItem(window->contentItem(), QStringLiteral("userColumns")));
    QVERIFY(QMetaObject::invokeMethod(userButton, "clicked"));
    QTRY_VERIFY(userButton->property("checked").toBool());
    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("userSection"));
    QVERIFY(section && section->isVisible());
    QQuickItem* columns = nullptr;
    QTRY_VERIFY((columns = findItemIn(section, QStringLiteral("userColumns"))) != nullptr);
    const auto column = [&](int i) { return findItemIn(columns, QStringLiteral("userColumn_%1").arg(i + 1)); };
    // The group in place p of column i (only the places used have a Loader).
    const auto groupAt = [&](int i, int p) -> QQuickItem* {
        QQuickItem* loader = findItemIn(columns, QStringLiteral("userPlace_%1_%2").arg(i + 1).arg(p + 1));
        return loader ? loader->property("item").value<QQuickItem*>() : nullptr;
    };
    const auto group = [&](int i) { return groupAt(i, 0); };
    // Three from the factory, the fourth not there.
    for (int i = 0; i < 3; ++i) {
        QTRY_VERIFY(group(i) != nullptr);
        QCOMPARE(group(i)->objectName(), QStringLiteral("sidebarGroup_") + defaults[i]);
    }
    QVERIFY(column(3) == nullptr);
    // The rest with five.
    QVERIFY(store->setProperty("userColumnCount1", 5));
    for (int i = 0; i < 5; ++i) {
        if (defaults[i].isEmpty()) {
            QTRY_VERIFY(column(i) != nullptr);
            QVERIFY(group(i) == nullptr);
            continue;
        }
        QTRY_VERIFY(group(i) != nullptr);
        QCOMPARE(group(i)->objectName(), QStringLiteral("sidebarGroup_") + defaults[i]);
    }
    // Five of equal width side by side, left to right. The two new columns get
    // their share a little later (on the Pi 5 measurably).
    QTRY_VERIFY(column(0)->width() > 50.0);
    for (int i = 1; i < 5; ++i) {
        QTRY_VERIFY(std::abs(column(i)->width() - column(0)->width()) <= 1.0);
        QVERIFY(column(i)->mapToScene(QPointF(0, 0)).x() > column(i - 1)->mapToScene(QPointF(0, 0)).x());
    }
    // A wider window widens the columns, a narrower one narrows them again (reported by
    // the author, 22 Dec 2026: they grew but never shrank).
    {
        const QSize sizeBefore = window->size();
        const auto restoreSize = qScopeGuard([&] { window->resize(sizeBefore); });
        QTRY_VERIFY(column(4)->width() > 50.0);
        const double narrow = column(0)->width();
        window->resize(sizeBefore.width() + 500, sizeBefore.height());
        QTRY_VERIFY2(column(0)->width() > narrow + 50.0, qPrintable(QString::number(column(0)->width())));
        window->resize(sizeBefore);
        QTRY_VERIFY2(std::abs(column(0)->width() - narrow) <= 1.0,
                     qPrintable(QStringLiteral("%1 instead of %2").arg(column(0)->width()).arg(narrow)));
        for (int i = 1; i < 5; ++i) {
            QTRY_VERIFY(std::abs(column(i)->width() - column(0)->width()) <= 1.0);
        }
    }
    const auto put = [&](int i, const char* key) {
        QVERIFY(QMetaObject::invokeMethod(theme, "setUserColumn", Q_ARG(QVariant, i),
                                          Q_ARG(QVariant, QString::fromLatin1(key))));
    };
    // The same group twice; an empty column; the memory receivers are refused.
    put(1, "vfo");
    put(2, "vfo");
    put(3, "");
    put(0, "memoryRx");
    QCOMPARE(store->property("userColumns1").toString(), QStringLiteral("receive,vfo,vfo,,"));
    QTRY_VERIFY(group(2) && group(2)->objectName() == QLatin1String("sidebarGroup_vfo"));
    QCOMPARE(group(1)->objectName(), QStringLiteral("sidebarGroup_vfo"));
    QTRY_VERIFY(group(3) == nullptr);
    QTRY_VERIFY(column(3) && column(3)->width() > 50.0); // the empty column keeps its share
    // Settings > User: five boxes, the stored choice shown.
    {
        auto* dialog = qobject_cast<QQuickWindow*>(findIn<QObject>(window, QStringLiteral("settingsDialog")));
        QVERIFY(dialog);
        QQuickItem* box = findItem(dialog->contentItem(), QStringLiteral("userColumnBox_3"));
        QVERIFY(box);
        QTRY_COMPARE(box->property("currentValue").toString(), QStringLiteral("vfo"));
        QCOMPARE(findItem(dialog->contentItem(), QStringLiteral("userColumnBox_4"))->property("currentText").toString(),
                 QStringLiteral("–"));
        // The receivers by name, as many as shown (4 here).
        const QVariantList choices = box->property("model").toList();
        QStringList names;
        for (const QVariant& choice : choices) {
            names << choice.toMap().value(QStringLiteral("text")).toString();
        }
        QVERIFY2(names.contains(QStringLiteral("Memory-Receiver MR4")), qPrintable(names.join(QLatin1Char('|'))));
        QVERIFY(!names.contains(QStringLiteral("Memory-Receiver MR5")));
        // Anzahl der Spalten: 1 to 5, the boxes and the area follow.
        QQuickItem* count = findItem(dialog->contentItem(), QStringLiteral("userColumnCountBox"));
        QVERIFY(count);
        QCOMPARE(count->property("currentText").toString(), QStringLiteral("5"));
        QVERIFY(findItem(dialog->contentItem(), QStringLiteral("userColumnBox_5")) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(count, "activated", Q_ARG(int, 3)));
        QTRY_COMPARE(store->property("userColumnCount1").toInt(), 4);
        QTRY_VERIFY(!findItem(dialog->contentItem(), QStringLiteral("userColumnBox_5")));
        QTRY_VERIFY(column(4) == nullptr);
        QVERIFY(QMetaObject::invokeMethod(count, "activated", Q_ARG(int, 4)));
        QTRY_COMPARE(store->property("userColumnCount1").toInt(), 5);
        QTRY_VERIFY(findItem(dialog->contentItem(), QStringLiteral("userColumnBox_5")) != nullptr);
        QTRY_VERIFY(column(4) != nullptr);
        QTRY_VERIFY(std::abs(column(4)->width() - column(0)->width()) <= 1.0);
        QVERIFY(QMetaObject::invokeMethod(count, "activated", Q_ARG(int, 1)));
        QTRY_COMPARE(theme->property("userColumnCount").toInt(), 2);
        QTRY_VERIFY(!findItem(dialog->contentItem(), QStringLiteral("userColumnBox_3")));
        QTRY_VERIFY(column(2) == nullptr);
        QTRY_VERIFY(column(1) && std::abs(column(1)->width() - column(0)->width()) <= 1.0);
        QVERIFY(column(0)->width() > columns->width() / 2 - 20);
        // A column keeps its group while hidden.
        QCOMPARE(userColumnsNow().value(2).value(0), QStringLiteral("vfo"));
    }
    // A single receiver: its window of the one MemoryRxColumn, MR2, which then fetches
    // its views even with its own group folded away.
    {
        QObject* rxColumn = findIn<QObject>(window, QStringLiteral("memoryRxColumn"));
        QVERIFY(rxColumn);
        QCOMPARE(rxColumn->property("extraViews").toInt(), 0);
        put(1, "memoryRx2");
        QTRY_VERIFY(group(1) && group(1)->objectName() == QLatin1String("userGroup_memoryRx2"));
        QCOMPARE(group(1)->property("index").toInt(), 1);
        QQuickItem* mr = findItemIn(group(1), QStringLiteral("memoryRxButton"));
        QVERIFY(mr);
        QCOMPARE(mr->property("text").toString(), QStringLiteral("MR2"));
        QCOMPARE(rxColumn->property("extraViews").toInt(), 1);
        QVERIFY(rxColumn->property("viewsWanted").toBool());
        put(1, "vfo");
        QTRY_COMPARE(rxColumn->property("extraViews").toInt(), 0);
        // Fewer receivers shown: a column holding MR4 empties.
        put(1, "memoryRx4");
        QTRY_VERIFY(group(1) && group(1)->objectName() == QLatin1String("userGroup_memoryRx4"));
        QVERIFY(store->setProperty("memoryReceivers", 3));
        QTRY_VERIFY(group(1) == nullptr);
        QTRY_COMPARE(rxColumn->property("extraViews").toInt(), 0);
    }
    QVERIFY(store->setProperty("memoryReceivers", 8));
    // Up to three groups per column, one below the other (requested by the author,
    // 21 Dec 2026): empty places are skipped, 6 px between two groups, a group once
    // per column (choosing it again swaps), in several columns allowed.
    {
        QVERIFY(store->setProperty("userColumnCount1", 3));
        store->setProperty("userColumns1", QString());
        const auto putAt = [&](int i, const char* key, int p) {
            QVERIFY(QMetaObject::invokeMethod(theme, "setUserPlace", Q_ARG(QVariant, i), Q_ARG(QVariant, p),
                                              Q_ARG(QVariant, QString::fromLatin1(key))));
        };
        putAt(0, "vfo", 2);
        QCOMPARE(store->property("userColumns1").toString(), QStringLiteral("receive++vfo,transmit,audio,,"));
        QTRY_VERIFY(groupAt(0, 1) && groupAt(0, 1)->objectName() == QLatin1String("sidebarGroup_vfo"));
        QCOMPARE(group(0)->objectName(), QStringLiteral("sidebarGroup_receive"));
        QQuickItem* upper = findItemIn(columns, QStringLiteral("userPlace_1_1"));
        QQuickItem* lower = findItemIn(columns, QStringLiteral("userPlace_1_2"));
        QVERIFY(upper && lower);
        QTRY_COMPARE(lower->y(), upper->y() + upper->height() + 6.0);
        // Again in the same column: swaps with the place it held.
        putAt(0, "receive", 2);
        QCOMPARE(userColumnsNow().value(0), (QStringList{QStringLiteral("vfo"), QString(), QStringLiteral("receive")}));
        putAt(0, "audio", 1);
        QCOMPARE(store->property("userColumns1").toString(), QStringLiteral("vfo+audio+receive,transmit,audio,,"));
        QTRY_VERIFY(groupAt(0, 2) && groupAt(0, 2)->objectName() == QLatin1String("sidebarGroup_receive"));
        QCOMPARE(groupAt(0, 1)->objectName(), QStringLiteral("sidebarGroup_audio"));
        // Settings > User-Btn: three boxes per column, the stored choice shown.
        auto* dialog = qobject_cast<QQuickWindow*>(findIn<QObject>(window, QStringLiteral("settingsDialog")));
        QVERIFY(dialog);
        QQuickItem* third = nullptr;
        QTRY_VERIFY((third = findItem(dialog->contentItem(), QStringLiteral("userColumnBox_1_3"))) != nullptr);
        QTRY_COMPARE(third->property("currentValue").toString(), QStringLiteral("receive"));
        QCOMPARE(
            findItem(dialog->contentItem(), QStringLiteral("userColumnBox_2_2"))->property("currentText").toString(),
            QStringLiteral("–"));
        QVERIFY(!findItem(dialog->contentItem(), QStringLiteral("userColumnBox_1_4")));
        // Standard width: 250 like the Bedienspalte, 280 with a memory receiver, the
        // columns in the middle, as far from the left edge as from the right
        // (requested by the author, 22 Dec 2026); off again, an equal share.
        QQuickItem* fixed = findItem(dialog->contentItem(), QStringLiteral("userFixedWidthBox"));
        QVERIFY(fixed);
        QVERIFY(!fixed->property("checked").toBool());
        QVERIFY(QMetaObject::invokeMethod(theme, "setUserFixedWidth", Q_ARG(QVariant, true)));
        QCOMPARE(store->property("userFixedWidth1").toBool(), true);
        QTRY_VERIFY(fixed->property("checked").toBool());
        putAt(1, "memoryRx2", 1);
        QTRY_COMPARE(column(0)->width(), 250.0);
        QTRY_COMPARE(column(1)->width(), 280.0);
        QTRY_COMPARE(column(2)->width(), 250.0);
        const double left = column(0)->mapToItem(columns, QPointF(0, 0)).x();
        QCOMPARE(column(1)->mapToItem(columns, QPointF(0, 0)).x(), left + 262.0);
        QCOMPARE(column(2)->mapToItem(columns, QPointF(0, 0)).x(), left + 554.0);
        // Room left: equally on both sides. None (a narrow window): from the left, as before.
        const double right = columns->width() - (left + 554.0 + 250.0);
        if (right >= 0) {
            QVERIFY2(std::abs(left - right) <= 1.0, qPrintable(QStringLiteral("%1 %2").arg(left).arg(right)));
        } else {
            QCOMPARE(left, 0.0);
        }
        // One column leaves room in any window of this test: it goes to both sides equally.
        QVERIFY(store->setProperty("userColumnCount1", 1));
        QTRY_VERIFY(column(1) == nullptr || !column(1)->isVisible());
        QVERIFY2(columns->width() > 300.0, qPrintable(QString::number(columns->width())));
        const auto sides = [&] {
            const double l = column(0)->mapToItem(columns, QPointF(0, 0)).x();
            return QPointF(l, columns->width() - (l + column(0)->width()));
        };
        QTRY_VERIFY2(sides().x() > 20.0 && std::abs(sides().x() - sides().y()) <= 1.0,
                     qPrintable(QStringLiteral("%1 %2").arg(sides().x()).arg(sides().y())));
        QCOMPARE(column(0)->width(), 250.0);
        QVERIFY(store->setProperty("userColumnCount1", 3));
        QTRY_COMPARE(column(2)->width(), 250.0);
        if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
            // The area itself: it may stand below the visible part of the page.
            const QSharedPointer<QQuickItemGrabResult> grab = columns->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(shots + QStringLiteral("/user_fixed.png"));
        }
        QVERIFY(QMetaObject::invokeMethod(fixed, "toggle"));
        QVERIFY(QMetaObject::invokeMethod(fixed, "toggled"));
        QTRY_COMPARE(store->property("userFixedWidth1").toBool(), false);
        QTRY_VERIFY(std::abs(column(1)->width() - column(0)->width()) <= 1.0);
        QTRY_VERIFY(std::abs(column(2)->width() - column(0)->width()) <= 1.0);
    }
    QVERIFY(store->setProperty("userColumnCount1", 3));
    store->setProperty("userColumns1", QString());
    QVERIFY(QMetaObject::invokeMethod(userButton, "clicked"));
    QTRY_VERIFY(!findItem(window->contentItem(), QStringLiteral("userColumns")));
}

// Named layouts (requested by the author, 18 Dec 2026): since 19 Dec 2026 three
// standard layouts "Layout StyXmtr Def#1" to "Def#3" with fixed values, the same on
// every installation; "Speichern" keeps what is set under a new name, an own layout
// keeps every change at once, a standard layout locks the page Darstellung.
void TstApp::mainWindowNamedLayouts() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    auto* dialog = qobject_cast<QQuickWindow*>(findIn<QObject>(window, QStringLiteral("settingsDialog")));
    QVERIFY(dialog);
    const auto item = [&](const char* name) { return findItem(dialog->contentItem(), QString::fromLatin1(name)); };
    const auto ownValue = [&](const QString& name, const char* key) {
        const QJsonArray own = QJsonDocument::fromJson(store->property("ownLayouts").toString().toUtf8()).array();
        for (const QJsonValue& entry : own) {
            if (entry.toObject().value(QStringLiteral("name")).toString() == name) {
                return entry.toObject()
                    .value(QStringLiteral("values"))
                    .toObject()
                    .value(QLatin1String(key))
                    .toVariant();
            }
        }
        return QVariant();
    };
    const QString def1 = QStringLiteral("Layout StyXmtr Def#1");
    const QString def2 = QStringLiteral("Layout StyXmtr Def#2");
    const QString def3 = QStringLiteral("Layout StyXmtr Def#3");
    const QStringList bases{def1, def2, def3};
    const QString test = QStringLiteral("Test"); // the tests' own layout (main.cpp)
    const QStringList names = bases + QStringList{test};
    const QString ownBefore = store->property("ownLayouts").toString();
    // Every value of a layout as found, to leave it so (the standard layouts change them).
    QStringList layoutKeys{QStringLiteral("layout")};
    for (const QVariant& key : theme->property("layoutKeysCommon").toList()) {
        layoutKeys << key.toString();
    }
    for (const QVariant& key : theme->property("layoutKeysPerForm").toList()) {
        layoutKeys << key.toString() + QLatin1Char('1') << key.toString() + QLatin1Char('2');
    }
    QVariantMap valuesBefore;
    for (const QString& key : layoutKeys) {
        valuesBefore.insert(key, store->property(key.toUtf8().constData()));
    }
    QCOMPARE(theme->property("layoutNames").toStringList(), names);
    QCOMPARE(theme->property("currentLayoutName").toString(), test);
    QVERIFY(!theme->property("layoutLocked").toBool());
    QQuickItem* box = item("layoutBox");
    QVERIFY(box);
    // Def#1: layout 1 with its fixed values, locked.
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 0)));
    QCOMPARE(theme->property("currentLayoutName").toString(), def1);
    QCOMPARE(store->property("layoutName").toString(), def1);
    QVERIFY(theme->property("layoutLocked").toBool());
    // Its fixed values, whatever the store held before.
    QCOMPARE(store->property("memoryReceivers").toInt(), 2);
    QCOMPARE(store->property("meterInertia").toString(), QStringLiteral("strong"));
    QCOMPARE(store->property("sidebarLeft1").toString(), QStringLiteral("callsign,memoryRx,panelRow1,panelRow2,,,"));
    QCOMPARE(store->property("userColumns1").toString(), QStringLiteral("receive,transmit,audio,,"));
    const int baseSpotRows = store->property("spotRows").toInt();
    QQuickItem* field = item("layoutNameField");
    QQuickItem* save = item("layoutSave");
    QQuickItem* remove = item("layoutDelete");
    QVERIFY(box && field && save && remove);
    QCOMPARE(box->property("model").toStringList(), names);
    for (const char* name : {"spotRowsBox", "scopeHeightSlider", "meterStyleBox", "fullScreenBox", "sidebarLeft_1",
                             "sidebarOrder_1", "memoryReceiversBox", "userColumnBox_1"}) {
        QVERIFY2(item(name) && !item(name)->isEnabled(), name);
    }
    QVERIFY(item("languageBox")->isEnabled() && item("themeBox")->isEnabled()); // global, never locked
    QVERIFY(!remove->isEnabled());
    QVERIFY(!save->isEnabled()); // no name yet
    // The standard layouts cannot be overwritten, whatever the case.
    field->setProperty("text", QStringLiteral("layout styxmtr def#2"));
    QVERIFY(!save->isEnabled());
    QVariant done;
    QVERIFY(QMetaObject::invokeMethod(theme, "saveLayoutAs", Q_RETURN_ARG(QVariant, done),
                                      Q_ARG(QVariant, QStringLiteral(" Layout StyXmtr Def#3 "))));
    QVERIFY(!done.toBool());
    // Def#3: layout 2 with its own values, locked as well.
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 2)));
    QCOMPARE(theme->property("currentLayoutName").toString(), def3);
    QCOMPARE(theme->property("layout").toInt(), 2);
    QCOMPARE(store->property("pointerStep").toInt(), 100);
    QCOMPARE(store->property("sidebarRight2").toString(),
             QStringLiteral("clockUtc,instrumentsTx,vfo,audio,transmit,,"));
    QVERIFY(theme->property("layoutLocked").toBool());
    // Back to Def#1.
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 0)));
    QCOMPARE(theme->property("currentLayoutName").toString(), def1);
    QCOMPARE(theme->property("layout").toInt(), 1);
    QCOMPARE(store->property("pointerStep").toInt(), 1);
    // A click on a locked control opens a note that a copy is needed first; its
    // button leads to the name field. On the page User-Btn as well.
    {
        QObject* note = dialog->findChild<QObject*>(QStringLiteral("layoutLockNote"));
        QQuickItem* tabs = item("settingsTabs");
        QVERIFY(note && tabs);
        QMetaObject::invokeMethod(dialog, "open");
        QTRY_VERIFY(dialog->isVisible());
        const auto clickOn = [&](QQuickItem* target) {
            QVERIFY(target != nullptr);
            // Visible and laid out inside the window (a page just switched to still moves).
            QTRY_VERIFY(target->isVisible() && target->mapToScene(QPointF(0, target->height())).y() < dialog->height());
            QTest::mouseClick(dialog, Qt::LeftButton, {},
                              target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
        };
        tabs->setProperty("currentIndex", 0);
        QTRY_VERIFY_WITH_TIMEOUT(item("appearancePage")->height() > 100, 5000);
        clickOn(item("spotRowsBox"));
        QTRY_VERIFY(note->property("visible").toBool());
        QVERIFY(item("layoutLockText")->property("text").toString().contains(def1));
        QCOMPARE(store->property("spotRows").toInt(), baseSpotRows);
        clickOn(item("layoutLockCancel"));
        QTRY_VERIFY(!note->property("visible").toBool());
        tabs->setProperty("currentIndex", 12);
        clickOn(item("userColumnBox_1"));
        QTRY_VERIFY(note->property("visible").toBool());
        clickOn(item("layoutLockCopy"));
        QTRY_VERIFY(!note->property("visible").toBool());
        QCOMPARE(tabs->property("currentIndex").toInt(), 0);
        QTRY_VERIFY(field->hasActiveFocus());
        // "Speichern" without a name is not a locked control.
        tabs->setProperty("currentIndex", 0);
        clickOn(save);
        QTest::qWait(100);
        QVERIFY(!note->property("visible").toBool());
        // Back to the top of the page, where later tests expect it.
        auto* flick = item("appearancePage")->property("contentItem").value<QObject*>();
        QVERIFY(flick && flick->property("contentY").toDouble() > 0);
        flick->setProperty("contentY", 0.0);
        QMetaObject::invokeMethod(dialog, "close");
        QTRY_VERIFY(!dialog->isVisible());
    }
    // A copy under a new name: in effect at once, the page unlocked.
    field->setProperty("text", QStringLiteral("Contest"));
    QVERIFY(save->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(save, "clicked"));
    QCOMPARE(theme->property("currentLayoutName").toString(), QStringLiteral("Contest"));
    QCOMPARE(store->property("layoutName").toString(), QStringLiteral("Contest"));
    QVERIFY(!theme->property("layoutLocked").toBool());
    QTRY_COMPARE(box->property("currentText").toString(), QStringLiteral("Contest"));
    // Stored, so that the next start begins with it.
    QTRY_COMPARE_WITH_TIMEOUT(QSettings().value(QStringLiteral("ui/layoutName")).toString(), QStringLiteral("Contest"),
                              3000);
    QVERIFY(item("spotRowsBox")->isEnabled() && item("userColumnBox_1")->isEnabled() && remove->isEnabled());
    // An own layout keeps every change at once, per-form values too.
    const int otherRows = baseSpotRows == 4 ? 3 : 4;
    store->setProperty("spotRows", otherRows);
    QTRY_COMPARE(ownValue(QStringLiteral("Contest"), "spotRows").toInt(), otherRows);
    QVERIFY(
        QMetaObject::invokeMethod(theme, "setUserColumn", Q_ARG(QVariant, 0), Q_ARG(QVariant, QStringLiteral("vfo"))));
    QTRY_COMPARE(ownValue(QStringLiteral("Contest"), "userColumns").toString(), QStringLiteral("vfo,transmit,audio,,"));
    // Back to the standard layout: its values again, locked again.
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 0)));
    QCOMPARE(theme->property("currentLayoutName").toString(), def1);
    QCOMPARE(store->property("spotRows").toInt(), baseSpotRows);
    QCOMPARE(store->property("userColumns1").toString(), QStringLiteral("receive,transmit,audio,,"));
    QVERIFY(theme->property("layoutLocked").toBool());
    QTRY_VERIFY(!item("spotRowsBox")->isEnabled());
    // And the own one once more.
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 4)));
    QCOMPARE(store->property("spotRows").toInt(), otherRows);
    QCOMPARE(field->property("text").toString(), QStringLiteral("Contest"));
    // A copy keeps the form it was made from.
    QCOMPARE(ownValue(QStringLiteral("Contest"), "layout").toInt(), 1);
    // Deleting an own layout: the standard layout of its form takes over.
    QVERIFY(QMetaObject::invokeMethod(remove, "clicked"));
    QCOMPARE(theme->property("currentLayoutName").toString(), def1);
    QCOMPARE(theme->property("layoutNames").toStringList(), names);
    QCOMPARE(store->property("spotRows").toInt(), baseSpotRows);
    // Started with an own layout that is gone, or with "" (Layout 1/2 before 19 Dec
    // 2026): the standard layout of the form.
    store->setProperty("layoutName", QStringLiteral("Gone"));
    QVERIFY(QMetaObject::invokeMethod(theme, "setUpLayouts"));
    QCOMPARE(store->property("layoutName").toString(), def1);
    // At the start the other form holds the values of its standard layout (Def#2).
    QCOMPARE(store->property("sidebarLeft2").toString(), QStringLiteral("clockLocal,memoryRx,,,,,"));
    store->setProperty("layoutName", QString());
    QVERIFY(QMetaObject::invokeMethod(theme, "setUpLayouts"));
    QCOMPARE(store->property("layoutName").toString(), def1);
    // Own layouts named like a standard one (the author's three before they became
    // standard) are dropped at the start; the standard one with its fixed values applies.
    {
        QJsonObject values;
        values.insert(QStringLiteral("layout"), 2);
        values.insert(QStringLiteral("pointerStep"), 5);
        QJsonObject entry;
        entry.insert(QStringLiteral("name"), def3);
        entry.insert(QStringLiteral("values"), values);
        QJsonObject keep;
        keep.insert(QStringLiteral("name"), QStringLiteral("Mine"));
        keep.insert(QStringLiteral("values"), values);
        QJsonArray own = QJsonDocument::fromJson(ownBefore.toUtf8()).array();
        own.append(entry);
        own.append(keep);
        store->setProperty("ownLayouts", QString::fromUtf8(QJsonDocument(own).toJson(QJsonDocument::Compact)));
        store->setProperty("layoutName", def3);
        QVERIFY(QMetaObject::invokeMethod(theme, "setUpLayouts"));
        QCOMPARE(theme->property("layoutNames").toStringList(), names + QStringList{QStringLiteral("Mine")});
        QCOMPARE(store->property("pointerStep").toInt(), 100);
        QVERIFY(theme->property("layoutLocked").toBool());
    }
    // Leave it as found: back to "Test" with the values from before.
    store->setProperty("ownLayouts", ownBefore);
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 3)));
    QCOMPARE(theme->property("currentLayoutName").toString(), test);
    for (auto it = valuesBefore.cbegin(); it != valuesBefore.cend(); ++it) {
        store->setProperty(it.key().toUtf8().constData(), it.value());
    }
    QCOMPARE(theme->property("layoutNames").toStringList(), names);
    QCOMPARE(theme->property("layout").toInt(), 1);
}

void TstApp::mainWindowAreaButtonsAlphabetical() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    const auto buttonsOf = [&](const char* row) {
        QList<QQuickItem*> buttons;
        QQuickItem* grid = findItem(window->contentItem(), QString::fromLatin1(row));
        if (grid) {
            for (QQuickItem* child : grid->childItems()) {
                if (child->objectName() == QLatin1String("sectionButton")) {
                    buttons << child;
                }
            }
        }
        return buttons;
    };
    const auto texts = [](const QList<QQuickItem*>& buttons) {
        QStringList out;
        for (QQuickItem* b : buttons) {
            out << b->property("text").toString();
        }
        return out;
    };
    // Row 1 holds only displays, row 2 never one; together they hold every button.
    const QStringList row1 = texts(buttonsOf("panelRow1"));
    const QStringList row2 = texts(buttonsOf("panelRow2"));
    QVERIFY2(row1.contains(QStringLiteral("Detail")) && row1.contains(QStringLiteral("S-Plot")),
             qPrintable(row1.join(QLatin1Char(','))));
    for (const QString& text : row1) {
        QVERIFY2(QStringList({"Beacon sync", "Detail", "MM beacon", "S-Plot"}).contains(text), qPrintable(text));
    }
    for (const char* text : {"Audio", "Memory", "Recording", "Tune", "User-Btn", "Voice-Keyer"}) {
        QVERIFY2(row2.contains(QString::fromLatin1(text)), text);
    }
    // The names of the rows are not shown (requested by the author, 12 Dec 2026).
    for (const char* heading : {"panelRow1Heading", "panelRow2Heading"}) {
        QVERIFY2(findItem(window->contentItem(), QString::fromLatin1(heading)) == nullptr, heading);
    }
    for (const char* row : {"panelRow1", "panelRow2"}) {
        QList<QQuickItem*> buttons = buttonsOf(row);
        QVERIFY2(!buttons.isEmpty(), row);
        std::sort(buttons.begin(), buttons.end(),
                  [](QQuickItem* a, QQuickItem* b) { return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x(); });
        QStringList labels;
        for (QQuickItem* button : buttons) {
            labels << button->property("text").toString();
        }
        QStringList sorted = labels;
        std::sort(sorted.begin(), sorted.end(),
                  [](const QString& a, const QString& b) { return QString::localeAwareCompare(a, b) < 0; });
        QCOMPARE(labels, sorted);
    }
    // Settings > Darstellung, "Nur ein Panel zugleich": off (default) any number of
    // row 2 panels stay open; on, opening one closes the other, and switching it on
    // with two open keeps the topmost. Row 1 has its own tick.
    {
        auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
        QVERIFY(theme);
        auto* store = theme->property("store").value<QObject*>();
        QVERIFY(store);
        QCOMPARE(store->property("panelRow2Exclusive1").toBool(), false);
        const auto button = [&](const char* text) -> QQuickItem* {
            for (const char* row : {"panelRow1", "panelRow2"}) {
                for (QQuickItem* b : buttonsOf(row)) {
                    if (b->property("text").toString() == QLatin1String(text)) {
                        return b;
                    }
                }
            }
            return nullptr;
        };
        const auto on = [&](const char* text) { return button(text)->property("checked").toBool(); };
        const auto click = [&](const char* text) { QVERIFY(QMetaObject::invokeMethod(button(text), "clicked")); };
        QVERIFY(button("Audio") && button("Memory") && button("Tune") && button("Detail"));
        const bool audioWas = on("Audio"), memoryWas = on("Memory"), tuneWas = on("Tune"), detailWas = on("Detail");
        // Start with all closed.
        for (const char* text : {"Audio", "Memory", "Tune", "Detail"}) {
            if (on(text)) {
                click(text);
            }
        }
        click("Audio");
        click("Memory");
        QTRY_VERIFY(on("Audio") && on("Memory"));
        QVERIFY(store->setProperty("panelRow2Exclusive1", true));
        QTRY_VERIFY(on("Audio") && !on("Memory")); // Audio stands above Memory
        click("Detail");
        click("Tune");
        QTRY_VERIFY(on("Tune") && !on("Audio") && !on("Memory"));
        QVERIFY(on("Detail")); // row 1 is not affected
        click("Tune");
        QTRY_VERIFY(!on("Tune")); // a second click still closes it
        QVERIFY(store->setProperty("panelRow2Exclusive1", false));
        click("Audio");
        click("Memory");
        QTRY_VERIFY(on("Audio") && on("Memory"));
        // Panel-Reihe 1 the same (18 Dec 2026): off (default in layout 1, on in layout 2)
        // Detail and S-Plot together; on, the topmost stays and one closes the other.
        QCOMPARE(store->property("panelRow1Exclusive1").toBool(), false);
        QCOMPARE(store->property("panelRow1Exclusive2").toBool(), true);
        QVERIFY(button("S-Plot"));
        const bool sPlotWas = on("S-Plot");
        if (!on("Detail")) {
            click("Detail");
        }
        if (!on("S-Plot")) {
            click("S-Plot");
        }
        QTRY_VERIFY(on("Detail") && on("S-Plot"));
        QVERIFY(store->setProperty("panelRow1Exclusive1", true));
        QTRY_VERIFY(on("Detail") && !on("S-Plot")); // Detail stands above S-Plot
        click("S-Plot");
        QTRY_VERIFY(on("S-Plot") && !on("Detail"));
        QVERIFY(on("Audio") && on("Memory")); // row 2 is not affected
        QVERIFY(store->setProperty("panelRow1Exclusive1", false));
        click("Detail");
        QTRY_VERIFY(on("Detail") && on("S-Plot"));
        if (on("S-Plot") != sPlotWas) {
            click("S-Plot");
        }
        // As before.
        for (const auto& [text, was] : {std::pair{"Audio", audioWas}, std::pair{"Memory", memoryWas},
                                        std::pair{"Tune", tuneWas}, std::pair{"Detail", detailWas}}) {
            if (on(text) != was) {
                click(text);
            }
        }
    }
}

// Side by side in one row, each as wide as VFO A and A = B.
void TstApp::mainWindowAfMicRowAndMicMute() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    auto& afMute = mainWindow_->afMute;
    auto& micMute = mainWindow_->micMute;
    // Found again: changing the layout (mainWindowNamedLayouts) builds the areas anew.
    afMute = findIn<QObject>(window, QStringLiteral("afMuteButton"));
    micMute = findIn<QObject>(window, QStringLiteral("micMuteButton"));
    {
        auto* af = qobject_cast<QQuickItem*>(afMute);
        auto* mic = qobject_cast<QQuickItem*>(micMute);
        auto* vfoA = findIn<QQuickItem>(window, QStringLiteral("vfoA"));
        QVERIFY(af && mic && vfoA);
        QTRY_VERIFY_WITH_TIMEOUT(af->width() > 0, 3000);
        // After a change of layout the new areas settle first.
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(af->width() - vfoA->width()) <= 1.0, 3000);
        const QRectF a = af->mapRectToScene(QRectF(0, 0, af->width(), af->height()));
        const QRectF m = mic->mapRectToScene(QRectF(0, 0, mic->width(), mic->height()));
        QCOMPARE(a.top(), m.top());
        QVERIFY(a.right() <= m.left());
        QVERIFY(std::abs(a.width() - vfoA->width()) <= 1.0);
    }
    QVERIFY(micMute != nullptr);
    QVERIFY(!radio.transmit()->micMuted());
    QVERIFY(QMetaObject::invokeMethod(micMute, "clicked"));
    QVERIFY(radio.transmit()->micMuted());
    QVERIFY(QMetaObject::invokeMethod(micMute, "clicked"));
    QVERIFY(!radio.transmit()->micMuted());
}

// Mode/edges left and ref. level/range right of the large frequency display, without
// covering it.
void TstApp::mainWindowScaleBesideFrequency() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* freq = findIn<QQuickItem>(window, QStringLiteral("frequency"));
        auto* left = findIn<QQuickItem>(window, QStringLiteral("scopeLeft"));
        auto* right = findIn<QQuickItem>(window, QStringLiteral("scopeRight"));
        QVERIFY(freq && left && right);
        QTRY_VERIFY_WITH_TIMEOUT(freq->width() > 0, 3000);
        const QRectF f = freq->mapRectToScene(QRectF(0, 0, freq->width(), freq->height()));
        const QRectF l = left->mapRectToScene(QRectF(0, 0, left->width(), left->height()));
        const QRectF r = right->mapRectToScene(QRectF(0, 0, right->width(), right->height()));
        QVERIFY2(!l.intersects(f) && !r.intersects(f) && l.right() <= r.left(),
                 "Wasserfall-Einstellungen ueberdecken die Frequenzanzeige");
        // When space gets tight (1280 px), the frequency stands centred above the setters.
        if (findIn<QQuickItem>(window, QStringLiteral("frequencyRow"))->property("narrow").toBool()) {
            QVERIFY(f.bottom() <= l.top() && f.bottom() <= r.top());
            QVERIFY(std::abs(f.center().x() - (l.left() + r.right()) / 2) <= 2.0);
        } else {
            QVERIFY(l.right() <= f.left() && f.right() <= r.left());
        }
        // One below the other, left block flush left, right block flush right with the row
        // (requested by the author, 22 Dec 2026).
        const auto rect = [&](const char* name) {
            auto* item = findIn<QQuickItem>(window, QString::fromLatin1(name));
            return item ? item->mapRectToScene(QRectF(0, 0, item->width(), item->height())) : QRectF();
        };
        // The list shows the mode in effect, also after the zoom steps arrived.
        auto* modeChoice = findIn<QQuickItem>(window, QStringLiteral("scopeModeChoice"));
        auto* modeBox = findIn<QQuickItem>(modeChoice, QStringLiteral("choiceBox"));
        QVERIFY(modeBox != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(modeBox->property("count").toInt() > 2, 3000);
        QCOMPARE(modeChoice->property("value").toString(), QStringLiteral("fixed"));
        QTRY_COMPARE(modeBox->property("currentIndex").toInt(), 1);
        // In a wide window all stands beside the frequency.
        const QSize sizeBefore = window->size();
        window->resize(1600 + window->property("memoryColumnWidth").toInt(), sizeBefore.height());
        auto* frequencyRow = findIn<QQuickItem>(window, QStringLiteral("frequencyRow"));
        QTRY_VERIFY_WITH_TIMEOUT(!frequencyRow->property("narrow").toBool(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(rect("scopeLeft").right() <= rect("frequency").left() &&
                                     rect("frequency").right() <= rect("scopeRight").left(),
                                 3000);
        QVERIFY(std::abs(rect("scopeLeft").center().y() - rect("frequency").center().y()) <= 1.0);
        QVERIFY(std::abs(rect("scopeRight").center().y() - rect("frequency").center().y()) <= 1.0);
        qInfo() << "frequency row needs" << left->implicitWidth() + freq->implicitWidth() + right->implicitWidth() + 32
                << "room" << frequencyRow->property("room").toDouble() << "at window width" << window->width();
        if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
            QTest::qWait(300);
            window->grabWindow().save(shots + QStringLiteral("/frequency_row.png"));
        }
        const QRectF row = rect("frequencyRow");
        const QRectF mode = rect("scopeModeChoice");
        const QRectF second = rect(
            radio.scope().value(QStringLiteral("scope_mode")).toString() == QStringLiteral("center") ? "spanBox"
                                                                                                     : "edgeBox");
        const QRectF ref = rect("scopeRefSlider");
        const QRectF range = rect("scopeRangeSlider");
        QVERIFY(mode.bottom() <= second.top() && ref.bottom() <= range.top());
        QCOMPARE(mode.left(), row.left());
        QCOMPARE(second.left(), row.left());
        QCOMPARE(second.width(), mode.width());
        QCOMPARE(ref.right(), row.right());
        QCOMPARE(range.right(), row.right());
        window->resize(sizeBefore);
        QTRY_COMPARE(window->size(), sizeBefore);
        QTest::qWait(100);
        // On Air is shown only in the status line (to save space).
        QVERIFY(findIn<QQuickItem>(window, QStringLiteral("onAirLeft")) == nullptr);
        QVERIFY(findIn<QQuickItem>(window, QStringLiteral("onAirRight")) == nullptr);
        QVERIFY(findIn<QQuickItem>(window, QStringLiteral("onAirMeter")) == nullptr);
        QVERIFY(findIn<QQuickItem>(window, QStringLiteral("onAir")) != nullptr);
        // Clicking a digit makes its position the tuning step.
        QList<QQuickItem*> digits;
        for (QQuickItem* child : freq->childItems()) {
            // Only the digits: the labels VFO A/B and RX stand beside them (18 Dec 2026).
            if (child->property("power").isValid() && child->width() > 0 && child->height() > 0) {
                digits << child;
            }
        }
        QVERIFY(digits.size() >= 4);
        // Upper half tunes one step up, lower half one step down.
        auto clickDigit = [&](QQuickItem* digit, double fraction) {
            const QPointF at = digit->mapToScene(QPointF(digit->width() / 4, digit->height() * fraction));
            QTest::mouseClick(window, Qt::LeftButton, {}, at.toPoint());
        };
        const double start = radio.frequencyHz();
        clickDigit(digits.last(), 0.25); // ones, top
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 1, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), start + 1.0, 3000);
        clickDigit(digits.at(digits.size() - 4), 0.75); // thousands, bottom
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 1000, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), start + 1.0 - 1000.0, 3000);
        clickDigit(digits.at(digits.size() - 2), 0.2); // tens, top
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 10, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), start + 1.0 - 1000.0 + 10.0, 3000);
        radio.setFrequency(start);
    }
}

// Memory markers: dashed from the label to the top edge of the band map, at half
// brightness.
void TstApp::mainWindowMemoryMarkers() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        QQuickItem* keys = findItem(window->contentItem(), QStringLiteral("memoryKeys"));
        QVERIFY(keys != nullptr);
        const double hz = std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0);
        QVariantMap slot;
        slot.insert(QStringLiteral("hz"), hz);
        slot.insert(QStringLiteral("mode"), QStringLiteral("USB"));
        QVERIFY(QMetaObject::invokeMethod(keys, "save", Q_ARG(QVariant, QVariant(QVariantList{slot}))));
        QQuickItem* line = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((line = findItem(window->contentItem(), QStringLiteral("memoryLine"))) != nullptr,
                                 3000);
        auto* lines = findIn<QQuickItem>(window, QStringLiteral("memoryLines"));
        auto* plan = findIn<QQuickItem>(window, QStringLiteral("bandplanStrip"));
        QVERIFY(lines && plan);
        QVERIFY(std::abs(line->x() - waterfall->xOf(hz)) <= 1.0);
        // Bottom row of the spot strip: the label ends at the top edge of the waterfall.
        QVERIFY2(line->y() <= 0, "die Linie beginnt nicht an der Beschriftung");
        const double bottom = line->y() + line->height();
        const double planTop = plan->isVisible() ? lines->height() - plan->height() : lines->height();
        QCOMPARE(bottom, planTop);
        // The special frequencies BC and EM as tags, on QO-100 while they lie in the view;
        // the old tag EC is gone (23 Dec 2026).
        if (waterfall->lowHz() < 10'489'855'000.0 && waterfall->highHz() > 10'489'860'000.0) {
            auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
            QVERIFY(strip != nullptr);
            QMap<QString, QQuickItem*> tags;
            QTRY_VERIFY_WITH_TIMEOUT(
                [&] {
                    tags.clear();
                    for (QQuickItem* c : strip->childItems()) {
                        if (c->objectName() == QLatin1String("markLabel")) {
                            tags.insert(c->property("text").toString(), c);
                        }
                    }
                    return tags.contains(QStringLiteral("BC")) && tags.contains(QStringLiteral("EM"));
                }(),
                3000);
            QVERIFY(tags.value(QStringLiteral("BC"))->x() < tags.value(QStringLiteral("EM"))->x());
            QVERIFY(!tags.contains(QStringLiteral("EC")));
        }
        QVERIFY(findItem(window->contentItem(), QStringLiteral("bandplanMark")) == nullptr);
        const QColor accent = lines->property("lineColor").value<QColor>();
        QVERIFY(accent.valueF() > 0.0 && accent.valueF() <= 0.51);
        // Three markers 40 px apart each: enough room, so all in one row, and half a font
        // height of clearance to the waterfall. To the left of the fixed tag BC, whatever the
        // width of the band scope: next to a tag a marker rightly moves up a row.
        const double tagHz = 10'489'855'000.0;
        const double firstX = waterfall->lowHz() < tagHz && waterfall->highHz() > tagHz ? waterfall->xOf(tagHz) - 160.0
                                                                                        : 400.0;
        QVariantList three;
        for (int i = 0; i < 3; ++i) {
            QVariantMap s;
            s.insert(QStringLiteral("hz"), std::round(waterfall->hzAt(firstX + 40.0 * i)));
            s.insert(QStringLiteral("mode"), QStringLiteral("USB"));
            three << s;
        }
        QVERIFY(QMetaObject::invokeMethod(keys, "save", Q_ARG(QVariant, QVariant(three))));
        QList<QQuickItem*> labels;
        auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
        QVERIFY(strip != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(
            [&] {
                labels.clear();
                for (QQuickItem* c : strip->childItems()) {
                    if (c->objectName() == QLatin1String("memoryLabel")) {
                        labels << c;
                    }
                }
                return labels.size() == 3;
            }(),
            3000);
        QCOMPARE(labels.at(0)->y(), labels.at(1)->y());
        QCOMPARE(labels.at(1)->y(), labels.at(2)->y());
        for (QQuickItem* label : labels) {
            QVERIFY(strip->height() - (label->y() + label->height()) >= 5.0); // clearance to the waterfall
        }
        QVERIFY(QMetaObject::invokeMethod(keys, "save", Q_ARG(QVariant, QVariant(QVariantList{}))));
        QTRY_VERIFY_WITH_TIMEOUT(findItem(window->contentItem(), QStringLiteral("memoryLine")) == nullptr, 3000);
    }
}

// The memory receivers MR1 … MR8 in the column at the left edge: always all eight,
// with their own storage. A long press on the button "MR1" stores the VFO and switches
// it on, a click switches it on and off; each listens through an auxiliary receiver
// of the rig (synth:).
void TstApp::mainWindowMemoryRxWindows() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QQuickItem* column = findItem(window->contentItem(), QStringLiteral("memoryRxColumn"));
    QVERIFY(column);
    QVERIFY(column->isVisible());
    QCOMPARE(column->mapToScene(QPointF(0, 0)).x(), 8.0);
    QCOMPARE(column->width(), 280.0);
    QQuickItem* line = findItem(window->contentItem(), QStringLiteral("memoryRxLine"));
    QVERIFY(line && line->isVisible());
    QCOMPARE(line->mapToScene(QPointF(0, 0)).x(), 8.0 + 280.0 + 8.0);
    // No memory keys and no hint in the column any more.
    QVERIFY(!findItem(column, QStringLiteral("memoryKeysColumn")));
    QVERIFY(!findItem(column, QStringLiteral("memoryKeysHeader")));
    QList<QQuickItem*> windows;
    QQuickItem* box = findItem(column, QStringLiteral("memoryRxWindows"));
    QVERIFY(box);
    for (QQuickItem* c : box->childItems()) {
        if (c->objectName() == QLatin1String("memoryRxWindow")) {
            windows << c;
        }
    }
    QCOMPARE(windows.size(), 8);
    const auto button = [&](int i) { return findItem(windows.at(i), QStringLiteral("memoryRxButton")); };
    const auto trace = [&](int i) { return findItem(windows.at(i), QStringLiteral("memoryRxTrace")); };
    // Empty: the button "MR1" stands without a frequency, no band scope. A click on
    // it does nothing, no button "VFO > MR" and no line above it any more.
    for (int i = 0; i < 8; ++i) {
        QVERIFY(button(i) && button(i)->isVisible());
        QCOMPARE(button(i)->property("text").toString(), QStringLiteral("MR%1").arg(i + 1));
        QVERIFY(button(i)->isEnabled());
        QVERIFY(!trace(i)->isVisible());
        QVERIFY(!findItem(windows.at(i), QStringLiteral("memoryRxStore")));
        QVERIFY(!findItem(windows.at(i), QStringLiteral("memoryRxInfo")));
    }
    const auto press = [&](QQuickItem* item) {
        QVERIFY(item && item->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, {},
                          item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    };
    const auto hold = [&](QQuickItem* item) {
        const QPoint at = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, at);
        QTest::qWait(1200);
        QTest::mouseRelease(window, Qt::LeftButton, {}, at);
        QTest::qWait(50);
    };
    const auto shownHz = [](double hz) { return QLocale().toString(hz / 1e6, 'f', 3); };
    press(button(0));
    QTest::qWait(50);
    QVERIFY(!button(0)->property("checked").toBool());
    const auto slot = [&](int i) { return radio.auxSlots().value(i).toMap(); };
    const double center = std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0;
    // Long press on MR1: the VFO goes into it, it switches on and shows the IF; the
    // button shows the frequency.
    radio.setFrequency(center + 5000.0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), center + 5000.0, 3000);
    radio.setMode(QStringLiteral("USB")); // a data mode stores no filter, NR and squelch
    radio.setRx(QStringLiteral("squelch"), 40);
    radio.setRx(QStringLiteral("squelch_on"), true);
    QTRY_VERIFY(radio.rx().value(QStringLiteral("squelch_on")).toBool());
    hold(button(0));
    {
        const QVariantMap held = column->property("receivers").value<QJSValue>().toVariant().toList().value(0).toMap();
        QVERIFY(held.value(QStringLiteral("squelch_on")).toBool());
        QCOMPARE(held.value(QStringLiteral("squelch")).toInt(), 40);
        QCOMPARE(held.value(QStringLiteral("squelch_mode")).toString(), QStringLiteral("level"));
    }
    radio.setRx(QStringLiteral("squelch_on"), false);
    QTRY_VERIFY(!radio.rx().value(QStringLiteral("squelch_on")).toBool());
    QCOMPARE(button(0)->property("text").toString(), QStringLiteral("MR1  ") + shownHz(center + 5000.0));
    QVERIFY(button(0)->property("checked").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(slot(0).value(QStringLiteral("state")).toString(), QStringLiteral("receiving"), 5000);
    QCOMPARE(slot(0).value(QStringLiteral("freq_hz")).toDouble(), center + 5000.0);
    QTRY_VERIFY_WITH_TIMEOUT(trace(0)->isVisible(), 3000);
    QVERIFY(button(0)->property("checked").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(
        !slot(0).value(QStringLiteral("view")).toMap().value(QStringLiteral("if_points")).toByteArray().isEmpty(),
        5000);
    // MR1 at the left, the speaker in the middle, MR > VFO at the right.
    {
        const auto left = [&](const char* name) {
            return findItem(windows.at(0), QString::fromLatin1(name))->mapToItem(windows.at(0), QPointF(0, 0)).x();
        };
        QVERIFY(left("memoryRxButton") < left("memoryRxAf"));
        QVERIFY(left("memoryRxAf") < left("memoryRxRecall"));
    }
    // MR2 outside the window of the Pluto: the band scope says so.
    QVariantMap far;
    far.insert(QStringLiteral("hz"), center + 2e6);
    far.insert(QStringLiteral("mode"), QStringLiteral("USB"));
    far.insert(QStringLiteral("on"), true);
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant(far))));
    QTRY_COMPARE_WITH_TIMEOUT(slot(1).value(QStringLiteral("state")).toString(), QStringLiteral("out_of_range"), 5000);
    QQuickItem* note = findItem(windows.at(1), QStringLiteral("memoryRxNote"));
    QTRY_VERIFY_WITH_TIMEOUT(note && note->isVisible(), 3000);
    QVERIFY(note->property("text").toString().contains(QStringLiteral("VFO-Offset")));
    // MR > VFO takes MR1 into the VFO.
    radio.setFrequency(center + 9000.0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), center + 9000.0, 3000);
    press(findItem(windows.at(0), QStringLiteral("memoryRxRecall")));
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), center + 5000.0, 3000);
    QTRY_VERIFY(radio.rx().value(QStringLiteral("squelch_on")).toBool()); // its squelch comes along
    QCOMPARE(radio.rx().value(QStringLiteral("squelch")).toInt(), 40);
    radio.setRx(QStringLiteral("squelch"), 0);
    radio.setRx(QStringLiteral("squelch_on"), false);
    // The memory keys do not touch the receivers.
    QQuickItem* keys = findItem(window->contentItem(), QStringLiteral("memoryKeys"));
    QVERIFY(keys);
    QVERIFY(QMetaObject::invokeMethod(keys, "save", Q_ARG(QVariant, QVariant(QVariantList{}))));
    QTest::qWait(200);
    QCOMPARE(slot(0).value(QStringLiteral("state")).toString(), QStringLiteral("receiving"));
    // A click on "MR1": off, the band scope goes, the rig closes the slot; again: on.
    press(button(0));
    QTRY_VERIFY_WITH_TIMEOUT(!slot(0).value(QStringLiteral("open")).toBool(), 3000);
    QVERIFY(!trace(0)->isVisible());
    QVERIFY(button(0)->isEnabled());
    QCOMPARE(button(0)->property("text").toString(), QStringLiteral("MR1  ") + shownHz(center + 5000.0)); // kept
    press(button(0));
    QTRY_COMPARE_WITH_TIMEOUT(slot(0).value(QStringLiteral("state")).toString(), QStringLiteral("receiving"), 5000);
    // A long press on a receiver that is on: the new frequency, still on.
    radio.setFrequency(center + 7000.0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), center + 7000.0, 3000);
    hold(button(1));
    QCOMPARE(button(1)->property("text").toString(), QStringLiteral("MR2  ") + shownHz(center + 7000.0));
    QVERIFY(button(1)->property("checked").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(slot(1).value(QStringLiteral("freq_hz")).toDouble(), center + 7000.0, 5000);
    QTRY_COMPARE_WITH_TIMEOUT(slot(1).value(QStringLiteral("state")).toString(), QStringLiteral("receiving"), 5000);
    // All eight on: the list scrolls.
    for (int i = 0; i < 8; ++i) {
        QVariantMap m;
        m.insert(QStringLiteral("hz"), center + 5000.0 * (i + 1));
        m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
        m.insert(QStringLiteral("on"), true);
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, i), Q_ARG(QVariant, QVariant(m))));
    }
    // All eight on: the column has no scroll bar of its own, it scrolls with the page.
    {
        QQuickItem* bar = findItem(window->contentItem(), QStringLiteral("verticalBar"));
        QVERIFY(bar);
        QTRY_VERIFY_WITH_TIMEOUT(bar->property("size").toDouble() < 1.0, 3000);
        bool ownBar = false;
        std::function<void(QQuickItem*)> look = [&](QQuickItem* it) {
            if (QString::fromLatin1(it->metaObject()->className()).startsWith(QLatin1String("QQuickScrollBar"))) {
                ownBar = true;
            }
            for (QQuickItem* c : it->childItems()) {
                look(c);
            }
        };
        look(column);
        QVERIFY(!ownBar);
    }
    // Their band scopes keep ref. level 0 and range 60 dB, whatever the large one is
    // set to (range in 144 of 160 levels, as in the detail view).
    {
        QTRY_VERIFY_WITH_TIMEOUT(trace(0)->isVisible(), 3000);
        radio.setScope(QStringLiteral("scope_range"), 80);
        radio.setScope(QStringLiteral("scope_ref"), 5);
        QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_range")).toDouble(), 80.0, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_ref")).toDouble(), 5.0, 3000);
        QTest::qWait(200);
        QCOMPARE(trace(0)->property("rangeDb").toDouble(), 60.0 * 160.0 / 144.0);
        // Each against its own noise floor: it is measured live and differs per receiver.
        const auto lowEdgeFixed = [&](int i) {
            const QVariant floorDb = trace(i)->property("floorDb");
            const double floor = floorDb.isValid() && !floorDb.isNull() ? floorDb.toDouble() : -120.0;
            return std::abs(trace(i)->property("bottomDb").toDouble() - (floor - 60.0 * 16.0 / 144.0)) < 0.01;
        };
        QTRY_VERIFY_WITH_TIMEOUT(lowEdgeFixed(0) && lowEdgeFixed(7), 3000);
        radio.setScope(QStringLiteral("scope_range"), 60);
        radio.setScope(QStringLiteral("scope_ref"), 0);
        QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_range")).toDouble(), 60.0, 3000);
    }
    // A fixed height of 85 px (requested by the author, 18 Dec 2026), whatever the
    // height of the window.
    {
        for (int i = 0; i < 8; ++i) {
            QTRY_VERIFY_WITH_TIMEOUT(trace(i)->isVisible() && trace(i)->height() > 0.0, 3000);
            QCOMPARE(trace(i)->height(), 85.0);
        }
        const int heightBefore = window->height();
        window->setHeight(heightBefore + 900);
        QTest::qWait(100);
        QCOMPARE(trace(0)->height(), 85.0);
        QCOMPARE(trace(7)->height(), 85.0);
        window->setHeight(heightBefore);
    }
    // Emptied again for the next tests.
    for (int i = 0; i < 8; ++i) {
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, i), Q_ARG(QVariant, QVariant())));
    }
    QTRY_VERIFY_WITH_TIMEOUT(
        [&] {
            for (const QVariant& v : radio.auxSlots()) {
                if (v.toMap().value(QStringLiteral("open")).toBool()) {
                    return false;
                }
            }
            return true;
        }(),
        3000);
}

// Audio of a memory receiver: the pointer over it plays it instead of the main
// receiver, AF holds it, a second press lets go. The speaker always stands on AF,
// in good while the receiver is heard.
void TstApp::mainWindowMemoryRxListens() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QQuickItem* column = findItem(window->contentItem(), QStringLiteral("memoryRxColumn"));
    QVERIFY(column);
    QVariantMap m;
    m.insert(QStringLiteral("hz"), std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0);
    m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
    m.insert(QStringLiteral("on"), true);
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant(m))));
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxSlots().value(0).toMap().value(QStringLiteral("state")).toString(),
                              QStringLiteral("receiving"), 5000);
    QQuickItem* win = findItem(column, QStringLiteral("memoryRxWindow"));
    QVERIFY(win);
    QQuickItem* trace = findItem(win, QStringLiteral("memoryRxTrace"));
    QQuickItem* af = findItem(win, QStringLiteral("memoryRxAf"));
    QVERIFY(trace && af);
    // The note in the spectrum: only while AF holds the receiver (17 Dec 2026).
    QQuickItem* note = findItem(window->contentItem(), QStringLiteral("memoryRxHeldNote"));
    QVERIFY(note);
    // Twice the height of the clock (font.heldNotePx 48, requested by the author, 19 Dec 2026).
    QCOMPARE(note->property("font").value<QFont>().pixelSize(), 48);
    // Only the speaker, no text (display IconOnly).
    QCOMPARE(af->property("display").toInt(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(trace->isVisible(), 3000);
    const QPoint inside = trace->mapToScene(QPointF(trace->width() / 2, trace->height() / 2)).toPoint();
    const QPoint outside = waterfall->mapToScene(QPointF(waterfall->width() / 2, waterfall->height() / 2)).toPoint();
    QTest::mouseMove(window, outside); // the pointer may still rest where the last step left it
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
    QVERIFY(!af->property("heard").toBool());
    // Pointer over it: its audio; away again: the main receiver.
    QTest::mouseMove(window, inside);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
    QTRY_VERIFY_WITH_TIMEOUT(af->property("heard").toBool(), 2000);
    QVERIFY(!note->isVisible()); // the pointer alone shows no note
    QTest::mouseMove(window, outside);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
    // AF holds it after the pointer leaves, a second press lets go; a click on the
    // spectrum does nothing.
    const QPoint afAt = af->mapToScene(QPointF(af->width() / 2, af->height() / 2)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, {}, inside);
    QTest::mouseMove(window, outside);
    QTest::qWait(200);
    QCOMPARE(radio.auxListening(), -1);
    QTest::mouseClick(window, Qt::LeftButton, {}, afAt);
    QTest::mouseMove(window, outside);
    QTest::qWait(200);
    QCOMPARE(radio.auxListening(), 0);
    QVERIFY(af->property("checked").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(note->isVisible(), 2000);
    QCOMPARE(note->property("text").toString(), QStringLiteral("Memory-Receiver MR1 aktiv!"));
    QCOMPARE(note->opacity(), 0.25);
    // In the middle of the spectrum, the part above the waterfall.
    const QPointF noteMid = note->mapToItem(waterfall, QPointF(note->width() / 2, note->height() / 2));
    QVERIFY2(std::abs(noteMid.x() - waterfall->width() / 2) < 1.5, qPrintable(QString::number(noteMid.x())));
    QVERIFY2(noteMid.y() < waterfall->height() * waterfall->property("spectrumFraction").toDouble(),
             qPrintable(QString::number(noteMid.y())));
    QTest::mouseClick(window, Qt::LeftButton, {}, afAt);
    QTest::mouseMove(window, outside);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
    QVERIFY(!af->property("checked").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!note->isVisible(), 2000);
    // Held, then switched off: back to the main receiver.
    QTest::mouseClick(window, Qt::LeftButton, {}, afAt);
    QTest::mouseMove(window, outside);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
    // In a data mode the sound card belongs to the data program: never the receiver.
    const QString mode = radio.mode();
    radio.setMode(QStringLiteral("USB-D"));
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 3000);
    radio.setMode(mode);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 3000);
    // MR > VFO gives the speaker back to the main receiver, held or not, though the
    // pointer still rests on the receiver; leaving and coming back plays it again.
    {
        QQuickItem* recall = findItem(win, QStringLiteral("memoryRxRecall"));
        QVERIFY(recall && af->property("checked").toBool());
        QTest::mouseClick(window, Qt::LeftButton, {},
                          recall->mapToScene(QPointF(recall->width() / 2, recall->height() / 2)).toPoint());
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
        QVERIFY(!af->property("checked").toBool());
        QTest::qWait(200);
        QCOMPARE(radio.auxListening(), -1);
        QTest::mouseMove(window, outside);
        QTest::mouseMove(window, inside);
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
        QTest::mouseMove(window, outside);
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
        // Held again for the next step.
        QTest::mouseClick(window, Qt::LeftButton, {}, afAt);
        QTest::mouseMove(window, outside);
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
    }
    // MR1 as a single window in the area User-Btn, the left column folded: the note
    // shows all the same (reported by the author, 18 Dec 2026; it asked for the
    // column to be unfolded).
    {
        auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
        QVERIFY(theme);
        auto* store = theme->property("store").value<QObject*>();
        QVERIFY(store);
        const QString columnsWas = store->property("userColumns1").toString();
        QVERIFY(QMetaObject::invokeMethod(theme, "setUserColumn", Q_ARG(QVariant, 0),
                                          Q_ARG(QVariant, QStringLiteral("memoryRx1"))));
        QVERIFY(QMetaObject::invokeMethod(window, "setPanelShown", Q_ARG(QVariant, QStringLiteral("userPanel")),
                                          Q_ARG(QVariant, true)));
        QTRY_VERIFY(findItem(window->contentItem(), QStringLiteral("userGroup_memoryRx1")) != nullptr);
        QTRY_VERIFY(column->property("extraViews").toInt() > 0);
        QQuickItem* toggle = findItem(window->contentItem(), QStringLiteral("memoryRxToggle"));
        QVERIFY(toggle);
        QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
        QTRY_VERIFY(!column->property("shown").toBool());
        QCOMPARE(radio.auxListening(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(note->isVisible(), 2000);
        QCOMPARE(note->property("text").toString(), QStringLiteral("Memory-Receiver MR1 aktiv!"));
        QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
        QTRY_VERIFY(column->property("shown").toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "setPanelShown", Q_ARG(QVariant, QStringLiteral("userPanel")),
                                          Q_ARG(QVariant, false)));
        QVERIFY(store->setProperty("userColumns1", columnsWas));
        QTRY_COMPARE(column->property("extraViews").toInt(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
    }
    // The same from a MIDI button: audio off and on, the receiver off and on; one that is
    // off has no audio and stays off.
    {
        app::Midi* midi = radio.midi();
        const auto bindingsWas = midi->engine().bindings();
        const app::midi::Element key{app::midi::Kind::Note, 1, 90};
        const auto press = [&](const char* function, int holdMs = 20) {
            midi->engine().bind({function, key, app::midi::Mode::Button});
            midi->inject(0x90, 90, 127);
            QTest::qWait(holdMs);
            midi->inject(0x80, 90, 0);
        };
        press("mr_audio:1");
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
        press("mr_audio:1");
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 2000);
        QVERIFY(radio.memoryReceivers().value(0).toMap().value(QStringLiteral("held")).toBool());
        press("mr:1");
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000);
        QVERIFY(!radio.memoryReceivers().value(0).toMap().value(QStringLiteral("on")).toBool());
        press("mr_audio:1");
        QVERIFY(!radio.memoryReceivers().value(0).toMap().value(QStringLiteral("on")).toBool());
        QVERIFY(!radio.memoryReceivers().value(0).toMap().value(QStringLiteral("held")).toBool());
        press("mr:1");
        QVERIFY(radio.memoryReceivers().value(0).toMap().value(QStringLiteral("on")).toBool());
        press("mr_audio:1");
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 5000);
        // An empty receiver has nothing to switch; MR3 held stores the VFO, then MR3 > VFO.
        press("mr:3");
        QVERIFY(radio.memoryReceivers().value(2).toMap().isEmpty());
        const double hz = radio.frequencyHz();
        press("mr:3", 700);
        QTRY_COMPARE(radio.memoryReceivers().value(2).toMap().value(QStringLiteral("hz")).toDouble(), hz);
        radio.setFrequency(hz + 3000.0);
        QTRY_COMPARE(radio.frequencyHz(), hz + 3000.0);
        press("mr_recall:3");
        QTRY_COMPARE(radio.frequencyHz(), hz);
        QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 2000); // the speaker is back at the main receiver
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 2), Q_ARG(QVariant, QVariant())));
        midi->engine().setBindings(bindingsWas);
    }
    // Switched off: back to the main receiver.
    QVERIFY(QMetaObject::invokeMethod(column, "switchOn", Q_ARG(QVariant, 0), Q_ARG(QVariant, false)));
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), -1, 3000);
    QVERIFY(!af->property("checked").toBool());
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant())));
    QTRY_VERIFY_WITH_TIMEOUT(radio.memoryReceivers().value(0).toMap().isEmpty(), 3000);
}

// A memory receiver on a virtual audio cable of its own: it plays there while it is on,
// whether the speaker is muted or not and whether its speaker button is pressed or not.
void TstApp::mainWindowMemoryRxCables() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QQuickItem* column = findItem(mainWindow_->window->contentItem(), QStringLiteral("memoryRxColumn"));
    QVERIFY(column);
    const bool mutedBefore = radio.muted();
    const auto cleanup = qScopeGuard([&] {
        radio.setMuted(mutedBefore);
        radio.setRx(QStringLiteral("af_mute"), false);
        for (int slot = 0; slot < 2; ++slot) {
            radio.setMemoryRxOutput(slot, QString());
            QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, slot), Q_ARG(QVariant, QVariant()));
        }
    });
    QVariantMap m;
    m.insert(QStringLiteral("hz"), std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0);
    m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
    m.insert(QStringLiteral("on"), true);
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant(m))));
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant(m))));
    QVERIFY(radio.memoryRxAudio(0) == nullptr); // no cable chosen
    radio.setMuted(true);
    radio.setRx(QStringLiteral("af_mute"), true);
    radio.setMemoryRxOutput(0, QStringLiteral("Cable A"));
    QCOMPARE(radio.memoryRxOutputs(), (QStringList{QStringLiteral("Cable A"), {}, {}, {}, {}, {}, {}, {}}));
    const app::AudioOut* cable = radio.memoryRxAudio(0);
    QVERIFY(cable != nullptr);
    QVERIFY(radio.memoryRxAudio(1) == nullptr);
    QVERIFY(!cable->muted() && !cable->afMuted());
    QCOMPARE(cable->volume(), 1.0);
    QCOMPARE(radio.auxListening(), -1); // the speaker button is not pressed
    QTRY_VERIFY_WITH_TIMEOUT(cable->stats().played > 24'000, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(cable->levelDbfs() > -100.0, 5000);
    // Heard at the speaker as well: the cable keeps getting everything.
    radio.setAuxListen(0);
    const auto playedBefore = cable->stats().played;
    QTRY_VERIFY_WITH_TIMEOUT(cable->stats().played > playedBefore + 24'000, 10000);
    radio.setAuxListen(-1);
    // A second cable leaves the first one running; off and on again.
    radio.setMemoryRxOutput(1, QStringLiteral("Cable B"));
    QVERIFY(radio.memoryRxAudio(1) != nullptr);
    QCOMPARE(radio.memoryRxAudio(0), cable);
    QVERIFY(QMetaObject::invokeMethod(column, "switchOn", Q_ARG(QVariant, 0), Q_ARG(QVariant, false)));
    QVERIFY(radio.memoryRxAudio(0) == nullptr);
    QVERIFY(radio.memoryRxAudio(1) != nullptr);
    QVERIFY(QMetaObject::invokeMethod(column, "switchOn", Q_ARG(QVariant, 0), Q_ARG(QVariant, true)));
    QVERIFY(radio.memoryRxAudio(0) != nullptr);
    radio.setMemoryRxOutput(0, QString());
    QVERIFY(radio.memoryRxAudio(0) == nullptr);
}

// The fold button of the memory column: the mirror image of the one of the right
// column, at the left above the band scope, always there. Folded, the receivers keep
// running without their views, the main receiver is heard. The header folds the
// receivers.
// A sound card plugged out and in again: the status bar names it.
void TstApp::mainWindowShowsDeviceNotice() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    auto* label = findIn<QQuickItem>(mainWindow_->window, QStringLiteral("errorText"));
    QVERIFY(label != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.audioDevice().isEmpty(), 5000);
    const QString speaker = radio.audioDevice();
    app::AudioDevices all;
    all.playback = {speaker.toStdString()};
    all.capture = {radio.transmit()->micDevice().toStdString()};
    app::AudioDevices without = all;
    without.playback.clear();
    radio.onAudioDevices(all);
    radio.onAudioDevices(without);
    QTRY_VERIFY_WITH_TIMEOUT(label->property("text").toString().contains(speaker), 2000);
    QVERIFY(label->property("text").toString().contains(QStringLiteral("abgezogen")));
    radio.onAudioDevices(all);
    QTRY_VERIFY_WITH_TIMEOUT(label->property("text").toString().contains(QStringLiteral("angesteckt")), 2000);
}

void TstApp::mainWindowMemoryRxToggle() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QQuickItem* column = findItem(window->contentItem(), QStringLiteral("memoryRxColumn"));
    QQuickItem* toggle = findItem(window->contentItem(), QStringLiteral("memoryRxToggle"));
    QQuickItem* line = findItem(window->contentItem(), QStringLiteral("memoryRxLine"));
    QQuickItem* sidebarToggle = findItem(window->contentItem(), QStringLiteral("sidebarToggle"));
    QVERIFY(column && toggle && line && sidebarToggle);
    QVERIFY(toggle->isVisible()); // also with every receiver empty
    QVariantMap m;
    m.insert(QStringLiteral("hz"), std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0);
    m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
    m.insert(QStringLiteral("on"), true);
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant(m))));
    QTRY_VERIFY_WITH_TIMEOUT(!radio.auxSlots().value(0).toMap().value(QStringLiteral("view")).toMap().isEmpty(), 5000);
    // Mirror image of the right one: same size, 8 above the band scope, its left edge on
    // the left edge of the band scope.
    QCOMPARE(toggle->width(), 31.0);
    QCOMPARE(toggle->height(), sidebarToggle->height());
    QCOMPARE(toggle->mapToScene(QPointF(0, 0)).y(), sidebarToggle->mapToScene(QPointF(0, 0)).y());
    QCOMPARE(toggle->mapToScene(QPointF(0, 0)).x(), waterfall->mapToScene(QPointF(0, 0)).x());
    QCOMPARE(toggle->property("text").toString(), QStringLiteral("<"));
    column->setProperty("held", 0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.auxListening(), 0, 3000);
    // Folded: column and line gone, the receiver keeps running without its view.
    // The button moves with the band scope, like the one of the right column.
    const auto click = [&] {
        QTest::mouseClick(window, Qt::LeftButton, {},
                          toggle->mapToScene(QPointF(toggle->width() / 2, toggle->height() / 2)).toPoint());
    };
    click();
    QTRY_VERIFY_WITH_TIMEOUT(!column->isVisible(), 2000);
    QVERIFY(!line->isVisible());
    QTRY_COMPARE_WITH_TIMEOUT(toggle->mapToScene(QPointF(0, 0)).x(), waterfall->mapToScene(QPointF(0, 0)).x(), 2000);
    QCOMPARE(toggle->property("text").toString(), QStringLiteral(">"));
    QCOMPARE(radio.auxListening(), -1);
    QTRY_VERIFY_WITH_TIMEOUT(radio.auxSlots().value(0).toMap().value(QStringLiteral("view")).toMap().isEmpty(), 3000);
    QCOMPARE(radio.auxSlots().value(0).toMap().value(QStringLiteral("state")).toString(), QStringLiteral("receiving"));
    // Out again.
    click();
    QTRY_VERIFY_WITH_TIMEOUT(column->isVisible(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.auxSlots().value(0).toMap().value(QStringLiteral("view")).toMap().isEmpty(), 5000);
    // Folded, storing a receiver unfolds the column.
    click();
    QTRY_VERIFY_WITH_TIMEOUT(!column->isVisible(), 2000);
    QVariantMap second = m;
    second.insert(QStringLiteral("hz"), m.value(QStringLiteral("hz")).toDouble() + 5000.0);
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant(second))));
    QTRY_VERIFY_WITH_TIMEOUT(column->isVisible(), 2000);
    // The header "Memory-Receiver" folds the receivers: their views stop.
    QQuickItem* receivers = findItem(column, QStringLiteral("memoryRxHeader"));
    QVERIFY(receivers);
    QQuickItem* list = findItem(column, QStringLiteral("memoryRxWindows"));
    QVERIFY(list);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.auxSlots().value(1).toMap().value(QStringLiteral("view")).toMap().isEmpty(), 5000);
    const auto clickOn = [&](QQuickItem* item) {
        QTest::mouseClick(window, Qt::LeftButton, {},
                          item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    };
    QVERIFY(receivers->property("text").toString().startsWith(QStringLiteral("▾")));
    clickOn(receivers);
    QTRY_VERIFY_WITH_TIMEOUT(!list->isVisible(), 2000);
    QVERIFY(receivers->property("text").toString().startsWith(QStringLiteral("▸")));
    QTRY_VERIFY_WITH_TIMEOUT(radio.auxSlots().value(1).toMap().value(QStringLiteral("view")).toMap().isEmpty(), 3000);
    clickOn(receivers);
    QTRY_VERIFY_WITH_TIMEOUT(list->isVisible(), 2000);
    // Settings > Darstellung > Memory-Receiver: only MR1 shown, MR2 rests on the rig and
    // keeps its frequency; back to eight, it receives again.
    {
        QObject* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
        auto* store = theme->property("store").value<QObject*>();
        const auto shownWindows = [&] {
            int n = 0;
            for (QQuickItem* c : list->childItems()) {
                n += c->objectName() == QLatin1String("memoryRxWindow") && c->isVisible() ? 1 : 0;
            }
            return n;
        };
        QCOMPARE(store->property("memoryReceivers").toInt(), 8);
        QCOMPARE(shownWindows(), 8);
        store->setProperty("memoryReceivers", 1);
        QTRY_COMPARE_WITH_TIMEOUT(shownWindows(), 1, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(!radio.auxSlots().value(1).toMap().value(QStringLiteral("open")).toBool(), 3000);
        QVERIFY(radio.auxSlots().value(0).toMap().value(QStringLiteral("open")).toBool());
        QCOMPARE(column->property("receivers").toList().value(1).toMap().value(QStringLiteral("hz")).toDouble(),
                 second.value(QStringLiteral("hz")).toDouble());
        store->setProperty("memoryReceivers", 8);
        QTRY_COMPARE_WITH_TIMEOUT(shownWindows(), 8, 2000);
        // One below the other again, not on top of each other (until 18 Dec 2026 the
        // windows were built anew and the layout kept the old height).
        QTRY_VERIFY_WITH_TIMEOUT(
            [&] {
                qreal last = -1.0;
                for (QQuickItem* c : list->childItems()) {
                    if (c->objectName() != QLatin1String("memoryRxWindow")) {
                        continue;
                    }
                    const qreal y = c->mapToScene(QPointF(0, 0)).y();
                    if (y <= last) {
                        return false;
                    }
                    last = y;
                }
                return true;
            }(),
            2000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.auxSlots().value(1).toMap().value(QStringLiteral("open")).toBool(), 3000);
        // One row of buttons (since 18 Dec 2026 the only layout): MR1 first in the row,
        // then the speaker and MR > VFO. MR1 is as wide as the former MR1 and VFO > MR
        // together (22 Dec 2026): 7 shares and a gap, 2, 4, rounded to whole pixels.
        QQuickItem* first = nullptr;
        for (QQuickItem* c : list->childItems()) {
            if (c->objectName() == QLatin1String("memoryRxWindow")) {
                first = c;
                break;
            }
        }
        QVERIFY(first);
        QQuickItem* inRow = findItem(first, QStringLiteral("memoryRxButton"));
        QVERIFY(inRow);
        QTRY_VERIFY_WITH_TIMEOUT(inRow->isVisible(), 2000);
        QVERIFY(inRow->property("text").toString().startsWith(QStringLiteral("MR1  ")));
        QVERIFY(inRow->property("checked").toBool());
        QQuickItem* af = findItem(first, QStringLiteral("memoryRxAf"));
        QQuickItem* recall = findItem(first, QStringLiteral("memoryRxRecall"));
        const auto x = [](QQuickItem* it) { return it->mapToScene(QPointF(0, 0)).x(); };
        QTRY_VERIFY_WITH_TIMEOUT(x(inRow) < x(af), 2000);
        QVERIFY(x(af) < x(recall));
        QCOMPARE(inRow->mapToScene(QPointF(0, 0)).y(), recall->mapToScene(QPointF(0, 0)).y());
        const QByteArray widths =
            QStringLiteral("MR %1 af %2 recall %3").arg(inRow->width()).arg(af->width()).arg(recall->width()).toUtf8();
        QVERIFY2(std::abs(af->width() * 2 - recall->width()) <= 3, widths.constData());
        QVERIFY2(std::abs((inRow->width() - 6) * 4 - recall->width() * 7) <= 12, widths.constData());
        // The frequency fits on the button.
        QVERIFY2(inRow->implicitWidth() <= inRow->width(), widths.constData());
        QCOMPARE(x(recall) + recall->width() - x(inRow), first->width());
    }
    // All emptied: the button stays.
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant())));
    QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant())));
    QTRY_VERIFY_WITH_TIMEOUT(!radio.auxSlots().value(1).toMap().value(QStringLiteral("open")).toBool(), 3000);
    QVERIFY(toggle->isVisible());
}

// Settings > Radio > Preset (requested by the author, 21 Dec 2026): the
// least load for a weak computer. Every memory receiver off but kept, lowest rate,
// largest TX buffer, scope resolution coarse, QTOC decode off; one reconnect.
void TstApp::mainWindowLowLoadPreset() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& radio = *mainWindow_->radio;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    auto* dialog = qobject_cast<QQuickWindow*>(findIn<QObject>(window, QStringLiteral("settingsDialog")));
    QVERIFY(dialog);
    QQuickItem* button = findItem(dialog->contentItem(), QStringLiteral("lowLoadPreset"));
    QVERIFY(button);
    QCOMPARE(button->property("text").toString(), QStringLiteral("Preset"));
    QQuickItem* column = findItem(window->contentItem(), QStringLiteral("memoryRxColumn"));
    QVERIFY(column);
    // Receivers switched on, read from the list (a QML property named on… reads as a handler).
    const auto switchedOn = [&] {
        int n = 0;
        for (const QVariant& r : column->property("receivers").value<QJSValue>().toVariant().toList()) {
            n += r.toMap().value(QStringLiteral("on")).toBool() ? 1 : 0;
        }
        return n;
    };
    for (int i = 0; i < 2; ++i) {
        QVariantMap m;
        m.insert(QStringLiteral("hz"),
                 std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 1000.0) * 1000.0 + 5000.0 * i);
        m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
        m.insert(QStringLiteral("on"), true);
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, i), Q_ARG(QVariant, QVariant(m))));
    }
    QTRY_COMPARE(switchedOn(), 2);
    // Back as before also when a check fails, so that the tests after it find the
    // rate and buffer of the configuration.
    const bool micNrBefore = radio.transmit()->micNr();
    const auto restore = qScopeGuard([&] {
        QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant()));
        QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant()));
        radio.setQtocDecode(false);
        radio.cwReader()->stop();
        radio.altModem()->setReceive(true);
        radio.hamdrm()->setReceive(true);
        radio.transmit()->setMicNr(micNrBefore);
        radio.setScope(QStringLiteral("scope_resolution"), QStringLiteral("mid"));
        QSignalSpy back(&radio, &app::Radio::connectedChanged);
        radio.setTxBufferMs(QVariant());
        radio.setSampleRateHz(QVariant());
        QTRY_VERIFY_WITH_TIMEOUT(back.count() >= 2 && radio.connected(), 15000);
    });
    radio.setScope(QStringLiteral("scope_resolution"), QStringLiteral("vfine"));
    radio.setQtocDecode(true);
    QVERIFY(radio.qtocDecode());
    radio.hamdrm()->start();
    QVERIFY(radio.hamdrm()->running());
    radio.altModem()->start();
    if (dsp::ort::runtime().error.empty()) { // without ONNX Runtime it does not start
        radio.cwReader()->start();
        QVERIFY(radio.cwReader()->running());
    }
    radio.transmit()->setMicNr(true);
    QVERIFY(radio.transmit()->micNr());

    QSignalSpy connects(&radio, &app::Radio::connectedChanged);
    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    QTRY_COMPARE(switchedOn(), 0);
    const QVariantList kept = column->property("receivers").value<QJSValue>().toVariant().toList();
    QVERIFY(kept.value(0).toMap().contains(QStringLiteral("hz"))); // off, not emptied
    QVERIFY(kept.value(1).toMap().contains(QStringLiteral("hz")));
    QVERIFY(!radio.qtocDecode());
    QVERIFY(!radio.transcriber()->running());
    QVERIFY(!radio.cwReader()->running());
    QVERIFY(!radio.hamdrm()->running() && !radio.altModem()->running());
    QVERIFY(!radio.hamdrm()->receivesFromStart() && !radio.altModem()->receivesFromStart()); // nor after the next start
    QVERIFY(!radio.transmit()->micNr());
    QVERIFY(!QSettings().value(QStringLiteral("mic/nr")).toBool());
    QCOMPARE(radio.sampleRateHz().toDouble(), 768'000.0);
    QCOMPARE(radio.txBufferMs().toDouble(), app::Radio::kTxBufferHighMs);
    QCOMPARE(QSettings().value(QStringLiteral("scope/scope_resolution")).toString(), QStringLiteral("coarse"));
    // Rate and buffer each ask for a reconnect; the rig closes and opens once.
    QTRY_VERIFY_WITH_TIMEOUT(connects.count() >= 2 && radio.connected(), 15000);
    QTest::qWait(1500);
    QCOMPARE(connects.count(), 2);
    QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_resolution")).toString(),
                              QStringLiteral("coarse"), 5000);
    // The two modems stop receiving only: they can still send.
    for (app::FileModem* modem :
         {static_cast<app::FileModem*>(radio.hamdrm()), static_cast<app::FileModem*>(radio.altModem())}) {
        modem->stationChanged();
        QTRY_VERIFY(modem->sendInfo().value(QStringLiteral("station")).toString() != QLatin1String("disconnected"));
    }
}

// FreeDV marker above the waterfall, one of the special frequencies; a click tunes to
// the calling frequency and sets RADE V2 if RADE is available.
void TstApp::mainWindowFreedvMarker() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
        QVERIFY(strip != nullptr);
        const double start = radio.frequencyHz();
        radio.setFrequency(radio.radeCallingHz() - 5000.0);
        // The FreeDV tag; the other special frequencies are mark tags as well.
        auto markLabel = [&]() -> QQuickItem* {
            for (QQuickItem* c : strip->childItems()) {
                if (c->objectName() == QLatin1String("markLabel") &&
                    c->property("text").toString() == QLatin1String("FreeDV")) {
                    return c;
                }
            }
            return nullptr;
        };
        // Without the RADE library the marker only tunes, the mode stays.
        const QString modeBefore = radio.mode();
        {
            QTRY_VERIFY_WITH_TIMEOUT(markLabel() != nullptr, 3000);
            QQuickItem* label = markLabel();
            QCOMPARE(label->property("text").toString(), QStringLiteral("FreeDV"));
            // Vertical line as for the memories, in good with halved channels.
            {
                // The line under the FreeDV tag (the other special frequencies have mark lines as well).
                QQuickItem* line = nullptr;
                const auto freedvLine = [&]() -> QQuickItem* {
                    auto* lines = findIn<QQuickItem>(window, QStringLiteral("memoryLines"));
                    for (QQuickItem* c : lines ? lines->childItems() : QList<QQuickItem*>()) {
                        if (c->objectName() == QLatin1String("markLine") &&
                            std::abs(c->x() - waterfall->xOf(radio.radeCallingHz())) <= 1.0) {
                            return c;
                        }
                    }
                    return nullptr;
                };
                QTRY_VERIFY_WITH_TIMEOUT((line = freedvLine()) != nullptr, 3000);
                QVERIFY(line->height() > 0);
                const QColor c = line->property("lineColor").value<QColor>();
                QVERIFY(c.greenF() > c.redF() && c.valueF() <= 0.51);
            }
            const QPointF at = label->mapToScene(QPointF(label->width() / 2, label->height() / 2));
            QTest::mouseClick(window, Qt::LeftButton, {}, at.toPoint());
            QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), radio.radeCallingHz(), 3000);
            const bool rade = radio.modes().contains(QStringLiteral("RADE2"));
            if (rade) {
                QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("RADE2"), 3000);
            } else {
                QCOMPARE(radio.mode(), modeBefore);
            }
            QVERIFY(markLabel() != nullptr);
            if (rade) {
                radio.setMode(QStringLiteral("USB"));
            }
            radio.setFrequency(start);
        }
    }
}

// The special frequencies (settings page 13): five rows with the values the author set.
// Each tick shows or hides its own tag, every value can be overridden, own rows can be
// added and removed, and the defaults come back without touching the own rows.
void TstApp::mainWindowSpecialFrequencies() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    auto* settings = findIn<QObject>(window, QStringLiteral("settingsDialog"));
    auto* settingsWindow = qobject_cast<QQuickWindow*>(settings);
    auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(settingsWindow && strip && theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    struct Row {
        qint64 khz;
        QString flag;
        QString description;
    };
    const QList<Row> rows = {
        {10489540, QStringLiteral("WSJT-X"), QStringLiteral("QO100 FT8, FT4")},
        {10489640, QStringLiteral("FreeDV"), QStringLiteral("QO100 RADE1, RADE2")},
        {10489630, QStringLiteral("HamDRM"), QStringLiteral("QO100 HamDRM")},
        {10489855, QStringLiteral("BC"), QStringLiteral("QO100 Broadcast")},
        {10489860, QStringLiteral("EM"), QStringLiteral("QO100 Emergency")},
    };
    const QVariant stored = store->property("specialFrequencies");
    const auto restore = qScopeGuard([&] { store->setProperty("specialFrequencies", stored); });
    store->setProperty("specialFrequencies", QString());
    const auto hzOf = [&](const QString& flag) {
        for (const QVariant& mark : strip->property("marks").toList()) {
            const QVariantMap map = mark.toMap();
            if (map.value(QStringLiteral("text")).toString() == flag) {
                return map.value(QStringLiteral("hz")).toDouble();
            }
        }
        return 0.0;
    };
    QQuickItem* tabs = findItem(window->contentItem(), QStringLiteral("settingsTabs"));
    QVERIFY(tabs != nullptr);
    const int tabBefore = tabs->property("currentIndex").toInt();
    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(settingsWindow->isVisible());
    tabs->setProperty("currentIndex", 13);
    const auto item = [&](const char* name, int row) {
        return findItem(window->contentItem(), QString::fromLatin1(name) + QString::number(row));
    };
    const auto text = [&](const char* name, int row) {
        QQuickItem* field = item(name, row);
        return field ? field->property("text").toString() : QString();
    };
    const auto click = [&](QQuickItem* target) {
        QTest::mouseClick(settingsWindow, Qt::LeftButton, {},
                          target->mapToScene(QPointF(target->width() / 2, target->height() / 2)).toPoint());
    };
    const auto button = [&](const char* name) {
        QQuickItem* target = findItem(window->contentItem(), QString::fromLatin1(name));
        QVERIFY2(target != nullptr, name);
        click(target);
    };
    // Typed like the operator does: select all, type, Enter.
    const auto type = [&](const char* name, int row, const char* value) {
        QQuickItem* field = item(name, row);
        QVERIFY2(field != nullptr, name);
        field->forceActiveFocus();
        QVERIFY(QMetaObject::invokeMethod(field, "selectAll"));
        for (const char* c = value; *c != 0; ++c) {
            QTest::keyClick(settingsWindow, *c);
        }
        QTest::keyClick(settingsWindow, Qt::Key_Return);
    };
    QTRY_VERIFY(item("specialShown_", 0) != nullptr && item("specialShown_", 0)->isVisible());
    QTRY_VERIFY(item("specialShown_", 0)->width() > 0);
    QTest::qWait(300);
    // The defaults, and each tick for its own tag.
    for (int i = 0; i < rows.size(); ++i) {
        const Row& row = rows.at(i);
        QCOMPARE(text("specialKhz_", i), QString::number(row.khz));
        QCOMPARE(text("specialFlag_", i), row.flag);
        QCOMPARE(text("specialDescription_", i), row.description);
        QTRY_COMPARE(hzOf(row.flag), static_cast<double>(row.khz) * 1000.0);
        click(item("specialShown_", i));
        QTRY_COMPARE(hzOf(row.flag), 0.0);
        for (const Row& other : rows) {
            QVERIFY(other.flag == row.flag || hzOf(other.flag) > 0.0);
        }
        click(item("specialShown_", i));
        QTRY_COMPARE(hzOf(row.flag), static_cast<double>(row.khz) * 1000.0);
    }
    QVERIFY(item("specialShown_", 5) == nullptr);
    QCOMPARE(hzOf(QStringLiteral("EC")), 0.0);
    // Mode, filter and NR as delivered (values of the author). What a list sets is
    // stored in its own row, and a click on the tag applies it.
    const auto choose = [&](const char* name, int row, int index) {
        QQuickItem* box = item(name, row);
        QVERIFY2(box != nullptr && box->isEnabled(), name);
        box->setProperty("currentIndex", index);
        QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, index)));
    };
    const auto shown = [&](const char* name, int row) {
        QQuickItem* box = item(name, row);
        return box ? box->property("displayText").toString() : QString();
    };
    const auto modeIndex = [&](const QString& mode) {
        return static_cast<int>(item("specialMode_", 0)->property("keys").toStringList().indexOf(mode));
    };
    QVERIFY(modeIndex(QStringLiteral("RADE")) > 0);
    QCOMPARE(modeIndex(QStringLiteral("RADE2")), modeIndex(QStringLiteral("RADE")) + 1);
    for (int i = 0; i < rows.size(); ++i) {
        const bool voice = i >= 3; // BC and EM; the others are data modes
        QCOMPARE(shown("specialMode_", i), i == 1  ? QStringLiteral("RADE2")
                                           : voice ? QStringLiteral("USB")
                                                   : QStringLiteral("USB-D"));
        QCOMPARE(shown("specialFilter_", i), voice ? QStringLiteral("FIL 1") : QStringLiteral("–"));
        QCOMPARE(shown("specialNr_", i), voice ? QStringLiteral("OM-LSA") : QStringLiteral("–"));
        QCOMPARE(item("specialFilter_", i)->isEnabled(), voice);
        QCOMPARE(item("specialNr_", i)->isEnabled(), voice);
    }
    const auto recall = [&](const char* flag) {
        for (const QVariant& mark : strip->property("marks").toList()) {
            const QVariantMap map = mark.toMap();
            if (map.value(QStringLiteral("text")).toString() == QLatin1String(flag)) {
                QVERIFY(QMetaObject::invokeMethod(strip, "markChosen",
                                                  Q_ARG(QString, map.value(QStringLiteral("key")).toString()),
                                                  Q_ARG(double, map.value(QStringLiteral("hz")).toDouble())));
                return;
            }
        }
        QFAIL(flag);
    };
    const auto rx = [&](const char* key) { return radio.rx().value(QString::fromLatin1(key)).toString(); };
    const double hzBefore = radio.frequencyHz();
    const QString modeBefore = radio.mode();
    radio.setMode(QStringLiteral("USB"));
    const QString filterBefore = rx("filter");
    const QString nrBefore = rx("nr_mode");
    radio.setRx(QStringLiteral("filter"), QStringLiteral("fil2"));
    radio.setRx(QStringLiteral("nr_mode"), QStringLiteral("off"));
    recall("EM");
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
    QTRY_COMPARE(rx("filter"), QStringLiteral("fil1"));
    QTRY_COMPARE(rx("nr_mode"), QStringLiteral("omlsa"));
    choose("specialMode_", 4, 0);
    choose("specialFilter_", 4, 0);
    choose("specialNr_", 4, 0);
    choose("specialMode_", 3, modeIndex(QStringLiteral("LSB")));
    choose("specialFilter_", 3, 4);
    choose("specialNr_", 3, 2);
    QTRY_COMPARE(shown("specialMode_", 3), QStringLiteral("LSB"));
    QCOMPARE(shown("specialMode_", 4), QStringLiteral("–"));
    recall("BC");
    QTRY_COMPARE(radio.frequencyHz(), 10'489'855'000.0);
    QTRY_COMPARE(radio.mode(), QStringLiteral("LSB"));
    QTRY_COMPARE(rx("filter"), QStringLiteral("fil3"));
    QTRY_COMPARE(rx("nr_mode"), QStringLiteral("omlsa"));
    // "–" everywhere: the click only tunes.
    recall("EM");
    QTRY_COMPARE(radio.frequencyHz(), 10'489'860'000.0);
    QCOMPARE(radio.mode(), QStringLiteral("LSB"));
    QCOMPARE(rx("filter"), QStringLiteral("fil3"));
    QCOMPARE(rx("nr_mode"), QStringLiteral("omlsa"));
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_flags.png"));
    }
    // A data mode in the row: filter and NR are grey, the rig manages both itself.
    choose("specialMode_", 3, modeIndex(QStringLiteral("USB-D")));
    QTRY_VERIFY(!item("specialFilter_", 3)->isEnabled() && !item("specialNr_", 3)->isEnabled());
    recall("BC");
    QTRY_COMPARE(radio.mode(), QStringLiteral("USB-D"));
    QVERIFY(rx("nr_mode") != QLatin1String("omlsa"));
    radio.setMode(QStringLiteral("USB"));
    radio.setRx(QStringLiteral("filter"), filterBefore);
    radio.setRx(QStringLiteral("nr_mode"), nrBefore);
    radio.setMode(modeBefore);
    radio.setFrequency(hzBefore);
    choose("specialMode_", 3, 0);
    // Override a default; a comma is a decimal sign, an impossible number does not stay.
    type("specialKhz_", 0, "10489541,5");
    type("specialFlag_", 0, "FT8");
    QTRY_COMPARE(hzOf(QStringLiteral("FT8")), 10'489'541'500.0);
    QCOMPARE(hzOf(QStringLiteral("WSJT-X")), 0.0);
    const QString khz = text("specialKhz_", 0);
    type("specialKhz_", 0, "14");
    item("specialFlag_", 0)->forceActiveFocus();
    QTRY_COMPARE(text("specialKhz_", 0), khz);
    // An own row starts with the frequency of the VFO; it gets a tag once it has a name.
    const auto vfo = static_cast<double>(std::llround(radio.frequencyHz()));
    button("specialAdd");
    QTRY_VERIFY(item("specialFlag_", 5) != nullptr);
    QTRY_VERIFY(item("specialFlag_", 5)->hasActiveFocus());
    type("specialFlag_", 5, "OV");
    QTRY_COMPARE(hzOf(QStringLiteral("OV")), vfo);
    type("specialDescription_", 5, "Runde");
    // Removing a row moves the others up, with an open input kept in its own row.
    item("specialFlag_", 4)->forceActiveFocus();
    QVERIFY(QMetaObject::invokeMethod(item("specialFlag_", 4), "selectAll"));
    QTest::keyClick(settingsWindow, 'X');
    click(item("specialRemove_", 1));
    QTRY_VERIFY(item("specialShown_", 5) == nullptr);
    QTRY_COMPARE(text("specialFlag_", 3), QStringLiteral("X"));
    QCOMPARE(text("specialFlag_", 4), QStringLiteral("OV"));
    QCOMPARE(text("specialDescription_", 4), QStringLiteral("Runde"));
    QCOMPARE(hzOf(QStringLiteral("FreeDV")), 0.0);
    // The defaults come back, the own row stays.
    button("specialReset");
    QTRY_COMPARE(hzOf(QStringLiteral("FreeDV")), radio.radeCallingHz());
    for (int i = 0; i < rows.size(); ++i) {
        QTRY_COMPARE(text("specialKhz_", i), QString::number(rows.at(i).khz));
        QCOMPARE(text("specialFlag_", i), rows.at(i).flag);
    }
    QTRY_COMPARE(shown("specialMode_", 3), QStringLiteral("USB")); // overridden above
    QCOMPARE(shown("specialFilter_", 4), QStringLiteral("FIL 1"));
    QCOMPARE(shown("specialMode_", 5), QStringLiteral("–")); // the own row
    QCOMPARE(text("specialFlag_", 5), QStringLiteral("OV"));
    QCOMPARE(hzOf(QStringLiteral("OV")), vfo);
    // Nothing is left open: the window closes without a question.
    click(item("specialRemove_", 5));
    QTRY_COMPARE(store->property("specialFrequencies").toString().contains(QStringLiteral("OV")), false);
    tabs->setProperty("currentIndex", tabBefore);
    QVERIFY(!settings->property("hasPendingEdit").toBool());
    settingsWindow->close();
    QTRY_VERIFY(!settingsWindow->isVisible());
}

// DX spots also get a line, in scaleText with halved channels.
void TstApp::mainWindowDxSpotLines() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        auto* strip = findIn<QQuickItem>(window, QStringLiteral("spotStrip"));
        QVERIFY(strip != nullptr);
        const double hz = std::round((waterfall->lowHz() + waterfall->highHz()) / 2.0 / 100.0) * 100.0;
        QVariantMap spot;
        spot.insert(QStringLiteral("dx"), QStringLiteral("DL0TEST"));
        spot.insert(QStringLiteral("freq_khz"), hz / 1000.0);
        strip->setProperty("spots", QVariantList{spot});
        QQuickItem* line = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((line = findItem(window->contentItem(), QStringLiteral("spotLine"))) != nullptr, 3000);
        QVERIFY(std::abs(line->x() - waterfall->xOf(hz)) <= 1.0);
        const QColor c = line->property("lineColor").value<QColor>();
        QVERIFY(c.valueF() > 0.3 && c.valueF() <= 0.51); // visible in the light as well as the dark design
        strip->setProperty("spots", QVariantList{});
        QTRY_VERIFY_WITH_TIMEOUT(findItem(window->contentItem(), QStringLiteral("spotLine")) == nullptr, 3000);
    }
}

// Right column without headings: the values carry the name, the same in all languages.
void TstApp::mainWindowSideBarValues() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    {
        const QList<QPair<const char*, const char*>> boxes{
            {"bandChoice", "Band "}, {"modeChoice", "Mode "}, {"filterChoice", "Filter "}, {"nrChoice", "NR "}};
        for (const auto& [name, prefix] : boxes) {
            auto* box = findIn<QQuickItem>(window, QString::fromLatin1(name));
            QVERIFY2(box != nullptr, name);
            QTRY_VERIFY2(box->property("displayText").toString().startsWith(QLatin1String(prefix)),
                         qPrintable(box->property("displayText").toString()));
        }
        auto* row = findIn<QQuickItem>(window, QStringLiteral("bandModeRow"));
        QVERIFY(row != nullptr);
        for (QQuickItem* c : row->childItems()) {
            const QString t = c->property("text").toString();
            QVERIFY2(t != QLatin1String("Band") && t != QLatin1String("NR"), "Ueberschrift noch da");
        }
        // Same spacing Band to the header "Empfang", the header to Filter and Filter to
        // Auto notch (groups only since 18 Dec 2026).
        auto* band = findIn<QQuickItem>(window, QStringLiteral("bandChoice"));
        auto* header = findIn<QQuickItem>(window, QStringLiteral("groupReceive"));
        auto* filter = findIn<QQuickItem>(window, QStringLiteral("filterChoice"));
        auto* notch = findIn<QQuickItem>(window, QStringLiteral("autoNotchButton"));
        QVERIFY(band && header && filter && notch);
        // Band, header and Filter lie in different items: in scene coordinates.
        const auto top = [](QQuickItem* i) { return i->mapToScene(QPointF()).y(); };
        QCOMPARE(top(header) - (top(band) + band->height()), 6.0);
        const double gap1 = top(filter) - (top(header) + header->height());
        const double gap2 = notch->y() - (filter->y() + filter->height());
        QCOMPARE(gap1, gap2);
        QCOMPARE(gap1, 6.0);
        // Likewise from Auto notch to the squelch selection (row of its own).
        auto* sql = findIn<QQuickItem>(window, QStringLiteral("squelchChoice"));
        QVERIFY(sql != nullptr);
        const double gap3 = sql->mapToScene(QPointF(0, 0)).y() - notch->mapToScene(QPointF(0, notch->height())).y();
        QCOMPARE(gap3, 6.0);
        // Antenna selection: ANT RX above Band, ANT TX above Mode, no longer in the Receive and
        // Transmit areas. The stub has neither RX2 nor TX2: both are missing, and Band is at the
        // top. When shown they stand flush above, at the same spacing as the rows below.
        {
            auto* rxAnt = findIn<QQuickItem>(window, QStringLiteral("rxAntennaChoice"));
            auto* txAnt = findIn<QQuickItem>(window, QStringLiteral("txAntennaChoice"));
            auto* mode = findIn<QQuickItem>(window, QStringLiteral("modeChoice"));
            QVERIFY(rxAnt && txAnt && mode);
            QCOMPARE(rxAnt->parentItem(), row);
            QCOMPARE(txAnt->parentItem(), row);
            QVERIFY(!rxAnt->isVisible() && !txAnt->isVisible());
            QCOMPARE(band->y(), 0.0);
            QCOMPARE(rxAnt->property("model").toStringList(), QStringList({"ANT RX1", "ANT RX2"}));
            QCOMPARE(txAnt->property("model").toStringList(), QStringList({"ANT TX1", "ANT TX2"}));
            rxAnt->setProperty("visible", true);
            txAnt->setProperty("visible", true);
            QTRY_VERIFY_WITH_TIMEOUT(band->y() > 0.0, 2000);
            QCOMPARE(rxAnt->x(), band->x());
            QCOMPARE(txAnt->x(), mode->x());
            QCOMPARE(rxAnt->width(), band->width());
            QCOMPARE(band->y() - (rxAnt->y() + rxAnt->height()), 6.0);
            QCOMPARE(txAnt->y(), rxAnt->y());
            rxAnt->setProperty("visible", false);
            txAnt->setProperty("visible", false);
            QTRY_COMPARE_WITH_TIMEOUT(band->y(), 0.0, 2000);
            QVERIFY(findIn<QQuickItem>(window, QStringLiteral("rxColumns"))
                        ->findChild<QQuickItem*>(QStringLiteral("rxAntennaChoice")) == nullptr);
        }
        // Receive, Transmit, Waterfall: prefix instead of a label on the left.
        const QList<QPair<const char*, const char*>> choices{
            {"rxAgcChoice", "HW AGC "},      {"rxFilterChoice", "Filter "},    {"rxNrChoice", "NR "},
            {"tbwChoice", "TBW "},           {"highpassChoice", "High-pass "}, {"maxHoldChoice", "Max hold "},
            {"scopeColorsChoice", "Colors "}};
        for (const auto& [name, prefix] : choices) {
            auto* choice = findIn<QQuickItem>(window, QString::fromLatin1(name));
            QVERIFY2(choice != nullptr, name);
            auto* box = choice->findChild<QQuickItem*>(QStringLiteral("choiceBox"));
            QVERIFY(box != nullptr);
            QTRY_VERIFY2(box->property("displayText").toString().startsWith(QLatin1String(prefix)),
                         qPrintable(box->property("displayText").toString()));
            QCOMPARE(choice->property("label").toString(), QString());
        }
        // Colors: after Def#1 to Def#3 and Spectravue the own schemes by name; the choice
        // reaches the waterfall. If the scheme is deleted, the box shows Def#1.
        {
            auto* colors = findIn<QQuickItem>(window, QStringLiteral("scopeColorsChoice"));
            auto* box = colors->findChild<QQuickItem*>(QStringLiteral("choiceBox"));
            auto* store = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme")
                              ->property("store")
                              .value<QObject*>();
            auto* waterfall = mainWindow_->waterfall;
            const QString before = store->property("scopeColors").toString();
            auto* schemes = app::ScopeSchemes::instance();
            const auto values = [&] {
                QStringList out;
                for (const QVariant& option : colors->property("options").toList()) {
                    out << option.toList().value(0).toString();
                }
                return out;
            };
            QCOMPARE(values(), (QStringList{QStringLiteral("def1"), QStringLiteral("def2"), QStringLiteral("def3"),
                                            QStringLiteral("spectravue")}));
            QCOMPARE(colors->property("options").toList().value(0).toList().value(1).toString(),
                     QStringLiteral("StyXmtr Def#1"));
            QCOMPARE(colors->property("options").toList().value(2).toList().value(1).toString(),
                     QStringLiteral("StyXmtr Def#3"));
            // Def#1 on a first start (requested by the author, 12 Dec 2026).
            QCOMPARE(before, QStringLiteral("def1"));
            const QVariantMap night{
                {QStringLiteral("name"), QStringLiteral("Nacht")},
                {QStringLiteral("map"),
                 QStringList{QStringLiteral("#000000"), QStringLiteral("#0000ff"), QStringLiteral("#ffffff")}}};
            QCOMPARE(schemes->save(night), QString());
            QVariantMap amber = night;
            amber.insert(QStringLiteral("name"), QStringLiteral("Bernstein"));
            QCOMPARE(schemes->save(amber), QString());
            QTRY_COMPARE_WITH_TIMEOUT(values(),
                                      (QStringList{QStringLiteral("def1"), QStringLiteral("def2"),
                                                   QStringLiteral("def3"), QStringLiteral("spectravue"),
                                                   QStringLiteral("user:Bernstein"), QStringLiteral("user:Nacht")}),
                                      2000);
            QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 5)));
            QTRY_COMPARE_WITH_TIMEOUT(store->property("scopeColors").toString(), QStringLiteral("user:Nacht"), 2000);
            QTRY_COMPARE_WITH_TIMEOUT(waterfall->colors(), QStringLiteral("user:Nacht"), 2000);
            QTRY_COMPARE_WITH_TIMEOUT(box->property("displayText").toString(), QStringLiteral("Colors Nacht"), 2000);
            QCOMPARE(schemes->remove(QStringLiteral("Nacht")), QString());
            QTRY_COMPARE_WITH_TIMEOUT(box->property("displayText").toString(), QStringLiteral("Colors StyXmtr Def#1"),
                                      2000);
            QCOMPARE(colors->property("value").toString(), QStringLiteral("def1"));
            QCOMPARE(schemes->remove(QStringLiteral("Bernstein")), QString());
            QTRY_COMPARE_WITH_TIMEOUT(values().size(), 4, 2000);
            store->setProperty("scopeColors", before);
        }
        // Window not wider than Resolution and Speed: long names shortened.
        auto boxOf = [&](const char* name) {
            auto* c = findIn<QQuickItem>(window, QString::fromLatin1(name));
            return c ? c->findChild<QQuickItem*>(QStringLiteral("choiceBox")) : nullptr;
        };
        QQuickItem* windowBox = boxOf("scopeWindowChoice");
        QQuickItem* resolutionBox = boxOf("scopeResolutionChoice");
        QVERIFY(windowBox && resolutionBox);
        qInfo() << "Window-Breite" << windowBox->implicitWidth() << "Resolution" << resolutionBox->implicitWidth();
        QVERIFY(windowBox->implicitWidth() <= resolutionBox->implicitWidth());
        // Slider rows 24 high and 6 apart, like the buttons on the right.
        auto* resolution = findIn<QQuickItem>(window, QStringLiteral("scopeResolutionChoice"));
        QVERIFY(resolution != nullptr);
        QQuickItem* column = resolution->parentItem();
        QVERIFY(column != nullptr);
        QCOMPARE(column->property("spacing").toDouble(), 6.0);
        QCOMPARE(resolution->height(), 24.0);
    }
}

// CENT shows span instead of edges, FIX edges instead of span (as in PlutoTRX).
void TstApp::mainWindowCentAndFix() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        auto* span = findIn<QQuickItem>(window, QStringLiteral("spanBox"));
        auto* edge = findIn<QQuickItem>(window, QStringLiteral("edgeBox"));
        QVERIFY(span && edge);
        // The width stays the same (the waterfall used to jump).
        auto* leftBlock = findIn<QQuickItem>(window, QStringLiteral("scopeLeft"));
        QVERIFY(leftBlock != nullptr);
        const double leftFixed = leftBlock->implicitWidth();
        const double waterfallFixed = waterfall->width();
        const double fixedLow = waterfall->lowHz();
        const double fixedHigh = waterfall->highHz();
        radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("center"));
        QTRY_VERIFY_WITH_TIMEOUT(span->isVisible() && !edge->isVisible(), 3000);
        // In CENT the band scope shows the receive filter like the Detail view.
        if (const QVariantMap rx = radio.rx();
            rx.contains(QStringLiteral("filter_low")) && radio.mode() != QStringLiteral("WFM")) {
            QTRY_COMPARE(waterfall->property("passLowHz").toDouble(),
                         rx.value(QStringLiteral("filter_low")).toDouble());
            QCOMPARE(waterfall->property("passHighHz").toDouble(), rx.value(QStringLiteral("filter_high")).toDouble());
            if (const QString shot = qEnvironmentVariable("CENT_SHOT"); !shot.isEmpty()) {
                QTest::qWait(300);
                window->grabWindow().save(shot);
            }
        }
        // ±2.5 to ±500 kHz: at 1.344 MS/s ±750 kHz no longer fits into the window.
        QCOMPARE(span->property("options").toList().size(), 8);
        QCOMPARE(span->property("options").toList().back().toList().first().toString(), QStringLiteral("s500"));
        QTRY_COMPARE_WITH_TIMEOUT(leftBlock->implicitWidth(), leftFixed, 2000);
        QCOMPARE(waterfall->width(), waterfallFixed);
        radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("fixed"));
        QTRY_VERIFY_WITH_TIMEOUT(!span->isVisible() && edge->isVisible(), 3000);
        // Back at FIX 1x: only the VFO line.
        QTRY_COMPARE(waterfall->property("passLowHz").toDouble(), waterfall->property("passHighHz").toDouble());
        // The next tests start from the fixed edges again.
        QTRY_COMPARE_WITH_TIMEOUT(waterfall->lowHz(), fixedLow, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(waterfall->highHz(), fixedHigh, 5000);
    }
}

// Zoom: selection under Bandscope, only in FIX; from 2x the bar above the band scope,
// the side bar stays flush.
void TstApp::mainWindowZoom() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        auto* bar = findIn<QQuickItem>(window, QStringLiteral("zoomBar"));
        auto* sidebar = findIn<QQuickItem>(window, QStringLiteral("sidebar"));
        QVERIFY(bar && sidebar);
        // The Zoom choice is gone: the Mode list sets the zoom.
        QVERIFY(findIn<QQuickItem>(window, QStringLiteral("scopeZoomChoice")) == nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(radio.scope().contains(QStringLiteral("scope_zooms")), 3000);
        QVERIFY(!bar->isVisible());
        // At 1x only the VFO line, no filter (the Detail view shows it).
        QCOMPARE(waterfall->property("passLowHz").toDouble(), waterfall->property("passHighHz").toDouble());
        const auto sceneY = [](QQuickItem* item) { return item->mapToScene(QPointF(0, 0)).y(); };
        const double aligned = sceneY(sidebar) - sceneY(waterfall);
        const double fullHz = waterfall->highHz() - waterfall->lowHz();
        radio.setScope(QStringLiteral("scope_zoom"), QStringLiteral("8x"));
        QTRY_VERIFY_WITH_TIMEOUT(bar->isVisible(), 3000);
        QCOMPARE(bar->height(), 20.0);
        QCOMPARE(bar->property("size").toDouble(), 0.125);
        QTRY_COMPARE_WITH_TIMEOUT(sceneY(sidebar) - sceneY(waterfall), aligned, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs((waterfall->highHz() - waterfall->lowHz()) - fullHz / 8.0) < 1.0, 5000);
        // In zoom the band scope shows the receive filter like the Detail view.
        {
            const QVariantMap rx = radio.rx();
            if (rx.contains(QStringLiteral("filter_low")) && radio.mode() != QStringLiteral("WFM")) {
                QTRY_COMPARE(waterfall->property("passLowHz").toDouble(),
                             rx.value(QStringLiteral("filter_low")).toDouble());
                QCOMPARE(waterfall->property("passHighHz").toDouble(),
                         rx.value(QStringLiteral("filter_high")).toDouble());
                QVERIFY(waterfall->property("passHighHz").toDouble() > waterfall->property("passLowHz").toDouble());
                if (const QString shot = qEnvironmentVariable("ZOOM_SHOT"); !shot.isEmpty()) {
                    QTest::qWait(300);
                    window->grabWindow().save(shot);
                }
            }
        }
        // At the bottom of the band scope, directly above the band plan strip.
        auto* plan = findIn<QQuickItem>(window, QStringLiteral("bandplanStrip"));
        QVERIFY(plan != nullptr);
        QCOMPARE(bar->parentItem(), static_cast<QQuickItem*>(waterfall));
        QCOMPARE(bar->width(), waterfall->width());
        QCOMPARE(sceneY(bar) + bar->height(),
                 plan->isVisible() ? sceneY(plan) : sceneY(waterfall) + waterfall->height());
        const double atVfo = radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble();
        // The bar pushes the span to the left edge. Meanwhile the waterfall is empty and takes
        // no rows; after a quiet moment it starts anew, the spectrum keeps running.
        QTRY_VERIFY_WITH_TIMEOUT(waterfall->rows() > 0, 5000);
        bar->setProperty("position", 0.0);
        QVERIFY(waterfall->paused());
        for (int column = 0; column < 50; ++column) {
            QVERIFY(waterfall->historyLevel(0, column) <= 0);
            QVERIFY(waterfall->historyLevel(5, column) <= 0);
        }
        QTRY_VERIFY_WITH_TIMEOUT(
            std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - 0.0625) < 1e-9, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(bar->property("wanted").toDouble() - 0.0625) < 1e-9, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!waterfall->paused(), 3000);
        {
            const int rows = waterfall->rows();
            QTRY_VERIFY_WITH_TIMEOUT(waterfall->rows() > rows, 3000);
            // Paused, no rows come in.
            waterfall->setPaused(true);
            const int held = waterfall->rows();
            QTest::qWait(400);
            QCOMPARE(waterfall->rows(), held);
            waterfall->setPaused(false);
            QTRY_VERIFY_WITH_TIMEOUT(waterfall->rows() > held, 3000);
        }
        // Double click on the handle: back to the VFO.
        const QPointF handle = bar->mapToScene(QPointF(bar->width() * 0.0625, bar->height() / 2));
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, handle.toPoint());
        QTRY_VERIFY_WITH_TIMEOUT(
            std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - atVfo) < 0.002, 3000);
        // Double click next to the handle: the two clicks page first, but at the end the VFO is
        // in the centre all the same, bar and image the same.
        const auto vfoCentered = [&] {
            const double vfo = radio.frequencyHz();
            const double middle = (waterfall->lowHz() + waterfall->highHz()) / 2.0;
            return std::abs(middle - vfo) < (waterfall->highHz() - waterfall->lowHz()) * 0.01;
        };
        QTRY_VERIFY_WITH_TIMEOUT(vfoCentered(), 5000);
        bar->setProperty("position", 0.0);
        QTRY_VERIFY_WITH_TIMEOUT(
            std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - 0.0625) < 1e-9, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!vfoCentered(), 5000);
        const QPointF track = bar->mapToScene(QPointF(bar->width() * 0.8, bar->height() / 2));
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, track.toPoint());
        QTRY_VERIFY_WITH_TIMEOUT(
            std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - atVfo) < 0.002, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(vfoCentered(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(bar->property("position").toDouble() + 0.0625 - atVfo) < 0.002, 3000);
        QTest::qWait(500); // no delayed position of the bar of its own
        QVERIFY(std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - atVfo) < 0.002);
        // Memory recall (jump): the section follows the VFO and is remembered,
        // plain tuning leaves it where it is.
        bar->setProperty("position", 0.0);
        QTRY_VERIFY_WITH_TIMEOUT(
            std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - 0.0625) < 1e-9, 3000);
        const double recallHz = radio.frequencyHz();
        radio.setFrequency(recallHz + 1000.0);
        QVERIFY(std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - 0.0625) < 1e-9);
        radio.setFrequency(recallHz, true);
        QVERIFY(std::abs(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() - atVfo) < 0.002);
        QVERIFY(std::abs(QSettings().value(QStringLiteral("scope/scope_zoom_pos")).toDouble() - atVfo) < 0.002);
        QTRY_VERIFY_WITH_TIMEOUT(vfoCentered(), 5000);
        // Own background with frame, visible even in front of a black waterfall.
        auto* barGround = bar->findChild<QQuickItem*>(QStringLiteral("zoomBarBackground"));
        QVERIFY(barGround != nullptr);
        QCOMPARE(barGround->property("border").value<QObject*>()->property("width").toInt(), 1);
        if (const QString dir = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !dir.isEmpty()) {
            QTest::qWait(1500); // a few rows of waterfall in the new span
            window->grabWindow().save(dir + QStringLiteral("/zoom_8x.png"));
        }
        // In CENT: bar gone, the value stays.
        radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("center"));
        QTRY_VERIFY_WITH_TIMEOUT(!bar->isVisible(), 3000);
        QCOMPARE(radio.scope().value(QStringLiteral("scope_zoom")).toString(), QStringLiteral("8x"));
        radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("fixed"));
        radio.setScope(QStringLiteral("scope_zoom"), QStringLiteral("1x"));
        QTRY_VERIFY_WITH_TIMEOUT(!bar->isVisible(), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(sceneY(sidebar) - sceneY(waterfall), aligned, 3000);
        // The Mode list carries the zoom steps too: FIX x2 to FIX x16, as far as the
        // service offers them; choosing one sets FIX and the zoom at once.
        {
            auto* mode = findIn<QQuickItem>(window, QStringLiteral("scopeModeChoice"));
            QVERIFY(mode != nullptr);
            QStringList texts;
            for (const QVariant& option : mode->property("options").toList()) {
                texts << option.toList().value(1).toString();
            }
            QStringList expected{QStringLiteral("CENT (centre)"), QStringLiteral("FIX (fixed edges)")};
            for (const QVariant& z : radio.scope().value(QStringLiteral("scope_zooms")).toList()) {
                if (z.toString() != QLatin1String("1x")) {
                    expected << QStringLiteral("FIX x") + z.toString().chopped(1);
                }
            }
            QCOMPARE(texts, expected);
            QVERIFY(texts.contains(QStringLiteral("FIX x4")));
            QCOMPARE(mode->property("value").toString(), QStringLiteral("fixed"));
            const auto choose = [&](const char* value) {
                QMetaObject::invokeMethod(mode, "chosen", Q_ARG(QVariant, QVariant(QString::fromLatin1(value))));
            };
            choose("fixed:4x");
            QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_zoom")).toString(),
                                      QStringLiteral("4x"), 3000);
            QTRY_VERIFY_WITH_TIMEOUT(bar->isVisible(), 3000);
            QTRY_COMPARE_WITH_TIMEOUT(mode->property("value").toString(), QStringLiteral("fixed:4x"), 3000);
            choose("center");
            QTRY_COMPARE_WITH_TIMEOUT(mode->property("value").toString(), QStringLiteral("center"), 3000);
            QCOMPARE(radio.scope().value(QStringLiteral("scope_zoom")).toString(), QStringLiteral("4x")); // kept
            choose("fixed");
            QTRY_COMPARE_WITH_TIMEOUT(mode->property("value").toString(), QStringLiteral("fixed"), 3000);
            QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_zoom")).toString(),
                                      QStringLiteral("1x"), 3000);
            QTRY_VERIFY_WITH_TIMEOUT(!bar->isVisible(), 3000);
        }
    }
}

// Vertical scroll bar twice as wide as the style's default.
void TstApp::mainWindowScrollBars() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* bar = findIn<QQuickItem>(window, QStringLiteral("verticalBar"));
        QVERIFY(bar != nullptr);
        QVERIFY(bar->implicitWidth() >= 16.0);
        // AF set 1 and 2 under AF, exactly one selected.
        auto* lm1 = findItem(window->contentItem(), QStringLiteral("afSet1Button"));
        auto* lm2 = findItem(window->contentItem(), QStringLiteral("afSet2Button"));
        QVERIFY(lm1 != nullptr && lm2 != nullptr);
        QVERIFY(lm1->isVisible() && lm2->isVisible());
        QVERIFY(lm1->property("checked").toBool() != lm2->property("checked").toBool());
        QCOMPARE(lm1->width(), lm2->width());
        // The Audio area names the active AF set in its title.
        auto* audio = findItem(window->contentItem(), QStringLiteral("audioSection"));
        QVERIFY(audio != nullptr);
        QVERIFY2(audio->property("title").toString().startsWith(QStringLiteral("Audio (AF-Set ")),
                 qPrintable(audio->property("title").toString()));
        // MIC directly under AF, equally wide, at the microphone gain.
        auto* af = findItem(window->contentItem(), QStringLiteral("afGain"));
        auto* mic = findItem(window->contentItem(), QStringLiteral("micGain"));
        QVERIFY(af != nullptr && mic != nullptr);
        QVERIFY(mic->isVisible());
        QVERIFY(mic->y() > af->y());
        // The AF set buttons are above AF.
        QVERIFY(lm1->mapToItem(window->contentItem(), QPointF()).y() <
                af->mapToItem(window->contentItem(), QPointF()).y());
        QCOMPARE(mic->width(), af->width());
        radio.transmit()->setMicGainDb(7.0);
        QTRY_COMPARE(mic->property("value").toDouble(), 7.0);
        radio.transmit()->setMicGainDb(0.0);
        // If the page does not fit into the window, the bar is visible without the mouse.
        if (bar->property("size").toDouble() < 1.0) {
            QCOMPARE(bar->property("policy").toInt(), 2); // ScrollBar.AlwaysOn
            QTRY_VERIFY(bar->opacity() > 0.99);
        }
        // The bar covers nothing: the side bar ends with a gap to its left. At a width in which
        // the content fits (from ~1490 px beside the memory column, which takes 297 px).
        auto* memoryColumn = findIn<QQuickItem>(window, QStringLiteral("memoryRxColumn"));
        QVERIFY(memoryColumn != nullptr);
        const int columnWidth = memoryColumn->isVisible() ? 297 : 0;
        window->resize(1600 + columnWidth, 900);
        auto* sidebar = findIn<QQuickItem>(window, QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(bar->x() > 1500, 3000);
        QTest::qWait(50); // let the layout catch up
        // Size remembered for the next start.
        QTRY_COMPARE_WITH_TIMEOUT(QSettings().value(QStringLiteral("ui/window/width")).toInt(), 1600 + columnWidth,
                                  3000);
        const QRectF s = sidebar->mapRectToScene(QRectF(0, 0, sidebar->width(), sidebar->height()));
        const QRectF b = bar->mapRectToScene(QRectF(0, 0, bar->width(), bar->height()));
        if (!(s.right() + 8 <= b.left())) {
            auto* pageItem = sidebar->parentItem();
            qInfo() << "Fenster" << window->width() << "Seitenleiste" << s << "Leiste" << b << "Seite"
                    << pageItem->mapRectToScene(QRectF(0, 0, pageItem->width(), pageItem->height())) << "implicit"
                    << pageItem->implicitWidth();
            for (QQuickItem* c : pageItem->childItems()) {
                qInfo() << " Seite:" << c->metaObject()->className() << c->objectName() << c->width()
                        << c->implicitWidth();
            }
            if (auto* row = findIn<QQuickItem>(window, QStringLiteral("frequency"))) {
                for (QQuickItem* c : row->parentItem()->childItems()) {
                    qInfo() << " Frequenzzeile:" << c->metaObject()->className() << c->objectName() << c->width();
                }
            }
        }
        QVERIFY2(s.right() + 8 <= b.left(), "die Bildlaufleiste verdeckt die Seitenleiste");
        // At 1600 px for the page the frequency stands in one row with the setters.
        auto* frequencyRow = findIn<QQuickItem>(window, QStringLiteral("frequencyRow"));
        QVERIFY(frequencyRow != nullptr);
        QVERIFY(!frequencyRow->property("narrow").toBool());
        window->resize(1280 + columnWidth, 800); // back: the further checks assume the start size
        QTRY_VERIFY_WITH_TIMEOUT(bar->x() < 1300 + columnWidth, 3000); // the page holds the memory column
        QTest::qWait(50);
        // Even at the start size of 1280 px the side bar stays fully inside the window (on the
        // Mac it was cut off on the right, the SF font is wider).
        const QRectF s2 = sidebar->mapRectToScene(QRectF(0, 0, sidebar->width(), sidebar->height()));
        if (const QString shot = qEnvironmentVariable("STYXMTR_LAYOUTSHOT"); !shot.isEmpty()) {
            window->grabWindow().save(shot); // cross-check by eye
        }
        const QRectF b2 = bar->mapRectToScene(QRectF(0, 0, bar->width(), bar->height()));
        if (!(s2.right() + 8 <= b2.left()) || qEnvironmentVariableIsSet("STYXMTR_LAYOUTLOG")) {
            // What makes the left column wider than its space: the widest elements.
            auto* column = sidebar->parentItem()->childItems().front();
            qInfo() << "1280: Seitenleiste" << s2 << "Leiste" << b2 << "linke Spalte" << column->width()
                    << column->implicitWidth();
            std::vector<std::pair<QQuickItem*, int>> stack{{column, 0}};
            while (!stack.empty()) {
                auto [item, depth] = stack.back();
                stack.pop_back();
                if (item->isVisible() && item->implicitWidth() > 900) {
                    qInfo().noquote() << QString(depth * 2, QLatin1Char(' ')) << item->metaObject()->className()
                                      << item->objectName() << "implicit" << item->implicitWidth() << "breit"
                                      << item->width();
                    for (QQuickItem* c : item->childItems()) {
                        stack.push_back({c, depth + 1});
                    }
                }
            }
            if (auto* freq = findIn<QQuickItem>(window, QStringLiteral("frequency"))) {
                for (QQuickItem* c : freq->parentItem()->childItems()) {
                    qInfo() << " Frequenzzeile:" << c->metaObject()->className() << c->objectName() << "implicit"
                            << c->implicitWidth() << "breit" << c->width();
                    if (c->objectName().startsWith(QStringLiteral("scope"))) {
                        for (QQuickItem* g : c->childItems()) {
                            qInfo() << "   " << g->metaObject()->className() << g->isVisible() << g->implicitWidth();
                        }
                    }
                }
            }
        }
        QVERIFY2(s2.right() + 8 <= b2.left(), "die Seitenleiste ragt bei 1280 px aus dem Fenster");
        // Also with the Device area open (Receive and Transmit in four columns each).
        if (auto* rigSection = findIn<QQuickItem>(window, QStringLiteral("rigControlsSection"))) {
            const bool wasOpen = rigSection->property("open").toBool();
            rigSection->setProperty("open", true);
            QTest::qWait(100);
            const QRectF s3 = sidebar->mapRectToScene(QRectF(0, 0, sidebar->width(), sidebar->height()));
            qInfo() << "1280 mit Geraet bedienen: Seitenleiste" << s3 << "Leiste" << b2.left();
            QVERIFY2(s3.right() + 8 <= b2.left(), "mit Geraet bedienen ragt die Seitenleiste aus dem Fenster");
            rigSection->setProperty("open", wasOpen);
        }
        // The hint in the voice keyer gets room (on the Mac it stood one word per line).
        if (auto* note = findIn<QQuickItem>(window, QStringLiteral("keyerNote")); note && note->isVisible()) {
            QVERIFY2(note->width() >= 190, qPrintable(QString::number(note->width())));
        }
        // Ref. level and range not shortened.
        if (auto* right = findIn<QQuickItem>(window, QStringLiteral("scopeRight"))) {
            QVERIFY(right->width() >= right->implicitWidth());
        }
    }
}

// A click into the IF of the detail view tunes (like PlutoTRX tuneAt).
void TstApp::mainWindowDetailClickTunes() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* section = findIn<QQuickItem>(window, QStringLiteral("detailSection"));
        QVERIFY(section != nullptr);
        section->setProperty("open", true);
        radio.setViewsWanted(true, false); // otherwise only uiState.detail requests the view
        QQuickItem* ifTrace = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (ifTrace = findItem(window->contentItem(), QStringLiteral("detailIfTrace"))) != nullptr, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(ifTrace->isVisible() && ifTrace->width() > 50, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.detailView().contains(QStringLiteral("if_span_hz")), 5000);
        // Data of the fine tuning view (narrower) may still be there: wait for the detail view's own.
        QTRY_VERIFY_WITH_TIMEOUT(radio.detailView().value(QStringLiteral("if_span_hz")).toDouble() >= 6000.0, 5000);
        // The data may already be there (fine tuning view): wait for the layout of the halves.
        QTRY_VERIFY_WITH_TIMEOUT(findItem(window->contentItem(), QStringLiteral("detailView"))->width() > 300, 3000);
        const double before = radio.frequencyHz();
        // Shown is the span of the span slider (at most what is delivered).
        QQuickItem* spanSlider = findItem(window->contentItem(), QStringLiteral("detailIfSpan"));
        QVERIFY(spanSlider != nullptr);
        QCOMPARE(spanSlider->property("value").toDouble(), 6.0);
        const double span = std::min(radio.detailView().value(QStringLiteral("if_span_hz")).toDouble(),
                                     spanSlider->property("value").toDouble() * 1000.0);
        QCOMPARE(span, 6000.0);
        // Setters per half in one row; if the half is too narrow, with shortened labels instead
        // of overlapping.
        for (const char* rowName : {"detailIfControls", "detailAudioControls"}) {
            QQuickItem* row = findItem(window->contentItem(), QString::fromLatin1(rowName));
            QVERIFY(row != nullptr);
            for (QQuickItem* c : row->childItems()) {
                if (!c->isVisible()) {
                    continue;
                }
                QVERIFY2(c->y() + c->height() <= row->height() + 0.5, rowName);
                QVERIFY2(c->x() + c->width() <= row->width() + 0.5, rowName);
            }
            QVERIFY(row->height() < 40);
        }
        { // The halves do not overlap.
            QQuickItem* a = findItem(window->contentItem(), QStringLiteral("detailIfControls"));
            QQuickItem* b = findItem(window->contentItem(), QStringLiteral("detailAudioControls"));
            QVERIFY(a->mapToScene(QPointF(a->width(), 0)).x() < b->mapToScene(QPointF(0, 0)).x());
        }
        QQuickItem* audioSpan = findItem(window->contentItem(), QStringLiteral("detailAudioSpan"));
        QVERIFY(audioSpan != nullptr);
        QCOMPARE(audioSpan->property("value").toDouble(), 3.25);
        QCOMPARE(ifTrace->property("viewFrom").toDouble(),
                 0.5 - 6000.0 / (2 * radio.detailView().value(QStringLiteral("if_span_hz")).toDouble()));
        // Three quarters of the width: +span/2 above the VFO, at the bottom in the waterfall.
        const QPointF local(ifTrace->width() * 0.75, ifTrace->height() * 0.9);
        const QPoint at = ifTrace->mapToScene(local).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(radio.frequencyHz() - (before + span / 2)) < 20.0, 3000);
        // Mouse wheel: 10 Hz per notch like PlutoTRX (DETAIL_WHEEL_STEP_HZ).
        const double clicked = radio.frequencyHz();
        QWheelEvent wheel(QPointF(at), QPointF(window->mapToGlobal(at)), QPoint(), QPoint(0, 120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &wheel);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), std::round(clicked / 10.0) * 10.0 + 10.0, 3000);
        radio.setFrequency(before);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), before, 3000);

        // The VFO line in the middle can be dragged: the image stays, the line moves
        // with the pointer; released, the VFO is in the middle again.
        auto* grab = findIn<QObject>(window, QStringLiteral("detailVfoGrab"));
        QVERIFY(grab);
        const int stepBefore = radio.stepHz();
        radio.setStepHz(10);
        QTest::qWait(600); // not a double click
        const double middle = std::round(ifTrace->width() / 2);
        const double by = std::round(ifTrace->width() / 8);
        const auto on = [&](double px) { return ifTrace->mapToScene(QPointF(px, ifTrace->height() * 0.9)).toPoint(); };
        QTest::mouseMove(window, on(middle));
        QTest::mousePress(window, Qt::LeftButton, {}, on(middle));
        for (int i = 1; i <= 4; ++i) {
            QTest::mouseMove(window, on(middle + by * i / 4.0));
            QTest::qWait(30);
        }
        QVERIFY(grab->property("active").toBool());
        const double target = before + by / ifTrace->width() * 2 * span;
        const double tolerance = 10 + 2 * 2 * span / ifTrace->width();
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(radio.frequencyHz() - target) <= tolerance, 3000);
        QCOMPARE(ifTrace->property("anchorHz").toDouble(), before);
        const double from = ifTrace->property("viewFrom").toDouble();
        const double to = ifTrace->property("viewTo").toDouble();
        const double lineAt = (ifTrace->property("marker").toDouble() - from) / (to - from) * ifTrace->width();
        QVERIFY2(std::abs(lineAt - (middle + by)) <= 4.0, qPrintable(QString::number(lineAt)));
        QTest::mouseRelease(window, Qt::LeftButton, {}, on(middle + by));
        QVERIFY(!grab->property("active").toBool());
        QCOMPARE(ifTrace->property("marker").toDouble(), 0.5);
        QCOMPARE(ifTrace->property("anchorHz").toDouble(), 0.0);
        QVERIFY(std::abs(radio.frequencyHz() - target) <= tolerance);
        QCOMPARE(std::fmod(radio.frequencyHz(), 10.0), 0.0);
        radio.setStepHz(stepBefore);
        radio.setFrequency(before);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), before, 3000);
    }
}

// The guide lines in the fine tuning view: only those of what is in use, in RADE and
// RADE2 of that mode, in USB-D and LSB-D (mirrored) of HamDRM and ALT-Modem while their
// panel is open. The detail view has none.
void TstApp::mainWindowFineTuneGuides() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    QQuickItem* view = findItem(window->contentItem(), QStringLiteral("fineTuneView"));
    QQuickItem* trace = findItem(window->contentItem(), QStringLiteral("fineTuneTrace"));
    QVERIFY(view && trace);
    const auto shown = [&](const char* key) {
        QVariant on;
        QMetaObject::invokeMethod(window, "panelShown", Q_RETURN_ARG(QVariant, on),
                                  Q_ARG(QVariant, QString::fromLatin1(key)));
        return on.toBool();
    };
    const auto show = [&](bool hamdrm, bool alt) {
        for (const auto& [key, on] : {std::pair{"hamdrmPanel", hamdrm}, std::pair{"altPanel", alt}}) {
            QMetaObject::invokeMethod(window, "setPanelShown", Q_ARG(QVariant, QString::fromLatin1(key)),
                                      Q_ARG(QVariant, on));
        }
    };
    const QString modeBefore = radio.mode();
    const bool aidBefore = radio.radeCatch();
    const bool hamdrmBefore = shown("hamdrmPanel");
    const bool altBefore = shown("altPanel");
    const auto restore = qScopeGuard([&] {
        radio.setRadeCatch(aidBefore);
        radio.setMode(modeBefore);
        show(hamdrmBefore, altBefore);
        view->setProperty("active", false);
    });
    const auto guides = [&] { return trace->property("guides").toList(); };
    const QString shots = qEnvironmentVariable("STYXMTR_GUIDE_SHOTS");

    struct Case {
        const char* mode;
        bool hamdrm;
        bool alt;
        QStringList keys;
    };
    const QString hamdrm = QStringLiteral("hamdrm");
    const QString alt = QStringLiteral("alt");
    // Opening a panel leaves the mode alone.
    show(false, false);
    radio.hamdrm()->start();
    radio.setMode(QStringLiteral("USB"));
    show(true, false);
    QTest::qWait(300);
    QCOMPARE(radio.mode(), QStringLiteral("USB"));
    for (const Case& c :
         {Case{"USB", true, true, {}}, Case{"USB-D", false, false, {}}, Case{"USB-D", true, false, {hamdrm}},
          Case{"USB-D", false, true, {alt}}, Case{"USB-D", true, true, {hamdrm, alt}},
          Case{"LSB-D", false, true, {alt}}, Case{"RADE", true, true, {QStringLiteral("rade1")}},
          Case{"RADE2", true, true, {QStringLiteral("rade2")}}}) {
        const QString mode = QString::fromLatin1(c.mode);
        if (!radio.modes().contains(mode)) {
            qInfo() << "ohne" << mode;
            continue;
        }
        show(c.hamdrm, c.alt);
        QCOMPARE(shown("hamdrmPanel"), c.hamdrm);
        QCOMPARE(shown("altPanel"), c.alt);
        QTest::qWait(50);
        if (radio.mode() != mode) {
            radio.setMode(mode);
            QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), mode, 3000);
        }
        radio.noteTuningStep(10);
        QTRY_VERIFY(view->isVisible());
        QTRY_COMPARE(view->property("guideKeys").toStringList(), c.keys);
        QTRY_COMPARE(guides().size(), c.keys.size());
        const double sign = mode == QLatin1String("LSB-D") ? -1.0 : 1.0;
        QVariantList want;
        for (const QVariant& g : radio.digitalGuides()) {
            if (c.keys.contains(g.toMap().value(QStringLiteral("key")).toString())) {
                want.append(g);
            }
        }
        QCOMPARE(want.size(), c.keys.size());
        for (int i = 0; i < want.size(); ++i) {
            const QVariantMap hz = want[i].toMap();
            for (const auto& [edge, edgeHz] : {std::pair{"low", "lowHz"}, std::pair{"high", "highHz"}}) {
                const double value = sign * hz.value(QString::fromLatin1(edgeHz)).toDouble();
                const auto fraction = [&, i, edge = edge] {
                    return guides().value(i).toMap().value(QString::fromLatin1(edge)).toDouble();
                };
                // On its frequency, and inside the section the filter of the mode leaves.
                QTRY_VERIFY(std::abs((fraction() - 0.5) * 2 * view->property("dataSpan").toDouble() - value) < 0.1);
                QTRY_VERIFY2_WITH_TIMEOUT(fraction() > trace->property("viewFrom").toDouble() &&
                                              fraction() < trace->property("viewTo").toDouble(),
                                          c.mode, 5000);
            }
            QVERIFY(std::abs(guides().value(i).toMap().value(QStringLiteral("reach")).toDouble() * 2 *
                                 view->property("dataSpan").toDouble() -
                             hz.value(QStringLiteral("reachHz")).toDouble()) < 0.1);
        }
        if (!shots.isEmpty() && !c.keys.isEmpty()) {
            QTest::qWait(2500);
            window->grabWindow().save(shots + QLatin1Char('/') + mode + QLatin1Char('_') +
                                      c.keys.join(QLatin1Char('_')) + QStringLiteral(".png"));
        }
    }
    for (const char* name : {"detailIfTrace", "detailAudioTrace"}) {
        if (QQuickItem* other = findItem(window->contentItem(), QString::fromLatin1(name))) {
            QVERIFY(other->property("guides").toList().isEmpty());
        }
    }

    // The catching aid of RADE V2 widens its strips.
    const auto reach2 = [&] { return radio.digitalGuides()[1].toMap().value(QStringLiteral("reachHz")).toDouble(); };
    radio.setRadeCatch(false);
    const double narrow = reach2();
    radio.setRadeCatch(true);
    QVERIFY(reach2() > narrow);
}

// Tuned with a step of 100 Hz or less, the fine tuning view opens in the
// top left corner, level with and as large as the instruments box at the right
// (also while that is hidden); the section is the filter from the VFO on. It goes away by
// itself after the last step (10 s, shortened here), and with it the polling.
void TstApp::mainWindowFineTuneView() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto* section = findIn<QQuickItem>(window, QStringLiteral("detailSection"));
    QVERIFY(section != nullptr);
    section->setProperty("open", false);
    radio.setViewsWanted(false, false);
    QQuickItem* view = findItem(window->contentItem(), QStringLiteral("fineTuneView"));
    QQuickItem* trace = findItem(window->contentItem(), QStringLiteral("fineTuneTrace"));
    QVERIFY(view && trace);
    QCOMPARE(view->parentItem(), static_cast<QQuickItem*>(waterfall));
    // Earlier tests tuned in fine steps too (frequency display, arrow keys).
    view->setProperty("active", false);
    QVERIFY(!view->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(radio.detailView().isEmpty(), 2000);
    const int stepBefore = radio.stepHz();
    const double before = radio.frequencyHz();
    const QPointF local(waterfall->width() * 0.75, waterfall->height() * 0.2);
    auto wheelUp = [&] {
        const QPointF at = waterfall->mapToScene(local);
        QWheelEvent up(at, window->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &up);
    };
    // A step above 100 Hz: no view.
    QSignalSpy fine(&radio, &app::Radio::fineTuning);
    radio.setStepHz(1000);
    wheelUp();
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), std::floor(before / 1000) * 1000 + 1000, 3000);
    QTest::qWait(200);
    QVERIFY(!view->isVisible());
    QCOMPARE(fine.count(), 0);
    // Whatever tunes reports its step; above 100 Hz nothing, up to 100 Hz the view.
    radio.noteTuningStep(101);
    QCOMPARE(fine.count(), 0);
    // 100 Hz on the band scope: the view opens and the detail data arrives without
    // the detail view.
    radio.setStepHz(100);
    const double coarse = radio.frequencyHz();
    wheelUp();
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), coarse + 100, 3000);
    QCOMPARE(fine.count(), 1);
    QTRY_VERIFY(view->isVisible());
    // Switched off under Settings > Darstellung (requested by the author, 19 Dec 2026):
    // the view goes away at once and stays away while tuning; on by default.
    {
        auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
        QVERIFY(theme);
        auto* store = theme->property("store").value<QObject*>();
        QVERIFY(store);
        QVERIFY(store->property("fineTuneShown").toBool());
        auto* dialog = qobject_cast<QQuickWindow*>(findIn<QObject>(window, QStringLiteral("settingsDialog")));
        QVERIFY(dialog);
        QQuickItem* boxItem = findItem(dialog->contentItem(), QStringLiteral("fineTuneShownBox"));
        QVERIFY(boxItem != nullptr);
        QVERIFY(boxItem->property("checked").toBool());
        // Not part of a layout: free in a standard layout too (requested by the author, 19 Dec 2026).
        QVERIFY(
            QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Layout StyXmtr Def#1"))));
        QVERIFY(theme->property("layoutLocked").toBool());
        QVERIFY(boxItem->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Test"))));
        QVERIFY(!theme->property("layoutLocked").toBool());
        store->setProperty("fineTuneShown", false);
        QTRY_VERIFY(!view->isVisible());
        QVERIFY(!boxItem->property("checked").toBool());
        radio.noteTuningStep(10);
        QTest::qWait(100);
        QVERIFY(!view->isVisible());
        store->setProperty("fineTuneShown", true);
        radio.noteTuningStep(10);
        QTRY_VERIFY(view->isVisible());
        // Under a heading of its own, below the tick ref. level, range and split
        // (requested by the author, 20 Dec 2026), never locked.
        const auto yOf = [&](const char* name) {
            QQuickItem* it = findItem(dialog->contentItem(), QString::fromLatin1(name));
            return it ? it->mapToScene(QPointF(0, 0)).y() : -1.0;
        };
        QVERIFY(yOf("bandscopeHeading") < yOf("fineTuneHeading"));
        QVERIFY(yOf("fineTuneHeading") < yOf("fineTuneShownBox"));
        QVERIFY(yOf("fineTuneShownBox") < yOf("fineTuneRefSlider"));
        QVERIFY(yOf("fineTuneRefSlider") < yOf("fineTuneRangeSlider"));
        QVERIFY(yOf("fineTuneRangeSlider") < yOf("fineTuneSplitSlider"));
        QVERIFY(yOf("fineTuneSplitSlider") < yOf("mainWindowHeading"));
        QCOMPARE(store->property("fineTuneRef").toDouble(), 0.0);
        QCOMPARE(store->property("fineTuneRange").toDouble(), 60.0);
        QCOMPARE(store->property("fineTuneSplit").toDouble(), 0.5);
        QQuickItem* ref = findItem(dialog->contentItem(), QStringLiteral("fineTuneRefSlider"));
        QQuickItem* range = findItem(dialog->contentItem(), QStringLiteral("fineTuneRangeSlider"));
        QQuickItem* split = findItem(dialog->contentItem(), QStringLiteral("fineTuneSplitSlider"));
        QVERIFY(ref && range && split);
        QCOMPARE(split->property("value").toDouble(), 50.0);
        QVERIFY(QMetaObject::invokeMethod(ref, "moved", Q_ARG(double, 10.0)));
        QVERIFY(QMetaObject::invokeMethod(range, "moved", Q_ARG(double, 40.0)));
        QVERIFY(QMetaObject::invokeMethod(split, "moved", Q_ARG(double, 30.0)));
        QCOMPARE(store->property("fineTuneRef").toDouble(), 10.0);
        QCOMPARE(trace->property("split").toDouble(), 0.3);
        QCOMPARE(trace->property("rangeDb").toDouble(), 40.0 * 160.0 / 144.0);
        // Moving a slider shows the view on the band scope to check the change, also
        // with the tick off, and it goes away by itself like after tuning.
        for (QQuickItem* slider : {ref, range, split}) {
            view->setProperty("active", false);
            store->setProperty("fineTuneShown", false);
            QTRY_VERIFY(!view->isVisible());
            QVERIFY(QMetaObject::invokeMethod(slider, "moved", Q_ARG(double, slider->property("value").toDouble())));
            QTRY_VERIFY(view->isVisible());
            QVERIFY(view->property("previewing").toBool());
            view->setProperty("active", false);
            QTRY_VERIFY(!view->isVisible());
            QVERIFY(!view->property("previewing").toBool());
            radio.noteTuningStep(10);
            QTest::qWait(100);
            QVERIFY(!view->isVisible());
            store->setProperty("fineTuneShown", true);
        }
        QVERIFY(
            QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Layout StyXmtr Def#1"))));
        QVERIFY(ref->isEnabled() && range->isEnabled() && split->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Test"))));
        store->setProperty("fineTuneRef", 0.0);
        store->setProperty("fineTuneRange", 60.0);
        store->setProperty("fineTuneSplit", 0.5);
    }
    QTRY_VERIFY_WITH_TIMEOUT(radio.detailView().contains(QStringLiteral("if_span_hz")), 5000);
    QQuickItem* box = findItem(window->contentItem(), QStringLiteral("scopeInstrumentsBox"));
    QVERIFY(box != nullptr);
    QVERIFY(box->height() > 40);
    QCOMPARE(qRound(view->x()), 34);
    QCOMPARE(qRound(view->width()), qRound(box->width()));
    QCOMPARE(qRound(view->y()), qRound(box->y()));
    QCOMPARE(qRound(view->height()), qRound(box->height()));
    // Spectrum and waterfall half and half by default, whatever the band scope's split.
    QCOMPARE(trace->property("split").toDouble(), 0.5);
    // Ref. level 0 and range 60 dB by default, not those of the detail view (range in
    // 144 of 160 levels, the noise floor at level 16).
    QCOMPARE(trace->property("rangeDb").toDouble(), 60.0 * 160.0 / 144.0);
    {
        const QVariant floorDb = trace->property("floorDb");
        const double floor = floorDb.isValid() && !floorDb.isNull() ? floorDb.toDouble() : -120.0;
        QVERIFY(std::abs(trace->property("bottomDb").toDouble() - (floor - 60.0 * 16.0 / 144.0)) < 0.01);
    }
    QVERIFY(waterfall->spectrumFraction() != 0.5);
    // Section in Hz from the carrier: from the VFO over the filter FIL0 … FIL3, to its
    // far edge, a filter on both sides from edge to edge (requested by the author,
    // 18 Dec 2026). Without a filter from the rig by mode as before: USB -250 … +1750,
    // LSB the mirror image, CW ±250, AM and FM ±3250, otherwise ±1500.
    const QString mode = radio.mode();
    const auto sectionOf = [&](const QString& m) -> std::pair<double, double> {
        const QVariantMap rx = radio.rx();
        const QVariant filterLow = rx.value(QStringLiteral("filter_low"));
        const QVariant filterHigh = rx.value(QStringLiteral("filter_high"));
        if (filterLow.isValid() && filterHigh.isValid() && filterHigh.toDouble() > filterLow.toDouble()) {
            return {std::min(0.0, filterLow.toDouble()), std::max(0.0, filterHigh.toDouble())};
        }
        if (m == QLatin1String("USB") || m == QLatin1String("USB-D")) {
            return {-250.0, 1750.0};
        }
        if (m == QLatin1String("LSB") || m == QLatin1String("LSB-D")) {
            return {-1750.0, 250.0};
        }
        if (m.startsWith(QLatin1String("CW"))) {
            return {-250.0, 250.0};
        }
        if (m == QLatin1String("AM") || m == QLatin1String("FM")) {
            return {-3250.0, 3250.0};
        }
        return {-1500.0, 1500.0};
    };
    QQuickItem* spanText = findItem(view, QStringLiteral("fineTuneSpan"));
    QVERIFY(spanText);
    const auto checkSection = [&](const QString& m) {
        const auto [low, high] = sectionOf(m);
        QTRY_COMPARE_WITH_TIMEOUT(view->property("wantedHz").toDouble(), std::max(-low, high), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(
            radio.detailView().value(QStringLiteral("if_span_hz")).toDouble() >= std::max(-low, high) - 1, 5000);
        const double dataSpan = radio.detailView().value(QStringLiteral("if_span_hz")).toDouble();
        QTRY_COMPARE(view->property("lowHz").toDouble(), std::max(low, -dataSpan));
        QCOMPARE(view->property("highHz").toDouble(), std::min(high, dataSpan));
        QCOMPARE(trace->property("viewFrom").toDouble(), 0.5 + std::max(low, -dataSpan) / (2 * dataSpan));
        QCOMPARE(trace->property("viewTo").toDouble(), 0.5 + std::min(high, dataSpan) / (2 * dataSpan));
        // The carrier stays the marker in the middle of the data.
        QCOMPARE(trace->property("marker").toDouble(), 0.5);
        const QString text = spanText->property("text").toString();
        QVERIFY2(low == -high ? text.startsWith(QStringLiteral("±")) : text.contains(QStringLiteral("…")),
                 qPrintable(m + QStringLiteral(": ") + text));
    };
    checkSection(mode);
    // The mirror image in LSB, centred in CW; back to the mode before.
    for (const QString& m : {QStringLiteral("USB"), QStringLiteral("LSB"), QStringLiteral("CW")}) {
        if (radio.modes().contains(m)) {
            radio.setMode(m);
            QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), m, 3000);
            QTest::qWait(300); // the filter edges of the new mode
            checkSection(m);
            const QVariantMap rx = radio.rx();
            if (m == QLatin1String("USB") && rx.value(QStringLiteral("filter_high")).isValid()) {
                // In USB from the VFO up to the upper filter edge.
                QCOMPARE(view->property("lowHz").toDouble(), 0.0);
                QCOMPARE(view->property("highHz").toDouble(), rx.value(QStringLiteral("filter_high")).toDouble());
                QVERIFY2(spanText->property("text").toString().startsWith(QStringLiteral("0 \u2026 +")),
                         qPrintable(spanText->property("text").toString()));
            }
        }
    }
    // Another filter, another section.
    if (radio.modes().contains(QStringLiteral("USB"))) {
        radio.setMode(QStringLiteral("USB"));
        QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB"), 3000);
        const QString filterBefore = radio.rx().value(QStringLiteral("filter")).toString();
        const double highBefore = view->property("highHz").toDouble();
        const QString other = filterBefore == QLatin1String("fil0") ? QStringLiteral("fil3") : QStringLiteral("fil0");
        radio.setRx(QStringLiteral("filter"), other);
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("filter")).toString(), other, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(view->property("highHz").toDouble() != highBefore, 3000);
        checkSection(QStringLiteral("USB"));
        radio.setRx(QStringLiteral("filter"), filterBefore);
        QTRY_COMPARE_WITH_TIMEOUT(radio.rx().value(QStringLiteral("filter")).toString(), filterBefore, 3000);
    }
    if (radio.mode() != mode) {
        radio.setMode(mode);
        QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), mode, 3000);
    }
    checkSection(mode);
    // A click at three quarters of the width tunes to that point of the section, to 10 Hz.
    const double low = view->property("lowHz").toDouble();
    const double high = view->property("highHz").toDouble();
    const double here = radio.frequencyHz();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      trace->mapToScene(QPointF(trace->width() * 0.75, trace->height() * 0.3)).toPoint());
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(radio.frequencyHz() - (here + low + 0.75 * (high - low))) < 20.0, 3000);
    QCOMPARE(std::fmod(radio.frequencyHz(), 10.0), 0.0);
    // Gone after the last step, and the data with it.
    QTest::mouseMove(window, QPoint(2, 2));
    view->setProperty("hideMs", 300);
    QMetaObject::invokeMethod(view, "touch");
    QTRY_VERIFY_WITH_TIMEOUT(!view->isVisible(), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.detailView().isEmpty(), 3000);
    // The large frequency display: the wheel over the 10 Hz digit opens it too.
    {
        QQuickItem* display = findItem(window->contentItem(), QStringLiteral("frequency"));
        QVERIFY(display != nullptr);
        QList<QQuickItem*> digits;
        std::function<void(QQuickItem*)> collect = [&](QQuickItem* i) {
            digits << i;
            for (QQuickItem* c : i->childItems()) {
                collect(c);
            }
        };
        collect(display);
        QQuickItem* tens = nullptr;
        for (QQuickItem* d : digits) {
            if (d->property("power").isValid() && d->property("power").toInt() == 1 && d->isVisible()) {
                tens = d;
                break;
            }
        }
        QVERIFY(tens != nullptr);
        const double was = radio.frequencyHz();
        const QPointF at = tens->mapToScene(QPointF(tens->width() / 2, tens->height() / 2));
        QWheelEvent up(at, window->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &up);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), was + 10, 3000);
        QTRY_VERIFY(view->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(!view->isVisible(), 3000);
        // A digit of 1 kHz does not.
        QQuickItem* kilo = nullptr;
        for (QQuickItem* d : digits) {
            if (d->property("power").isValid() && d->property("power").toInt() == 3 && d->isVisible()) {
                kilo = d;
                break;
            }
        }
        QVERIFY(kilo != nullptr);
        const int before1k = fine.count();
        const QPointF atK = kilo->mapToScene(QPointF(kilo->width() / 2, kilo->height() / 2));
        QWheelEvent upK(atK, window->mapToGlobal(atK), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                        Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &upK);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), was + 1010, 3000);
        QCOMPARE(fine.count(), before1k);
    }
    // MIDI and the console report their turns as a step (tunedByStep).
    radio.noteTuningStep(50);
    QTRY_VERIFY(view->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!view->isVisible(), 3000);
    view->setProperty("hideMs", 10000);
    radio.setStepHz(stepBefore);
    radio.setFrequency(before);
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), before, 3000);
}

// Frequency entry with unit: kHz selected, 10489800 entered.
// Over the large band scope the pointer shows the frequency a click tunes to;
// Settings > Darstellung switches it off.
void TstApp::mainWindowPointerFrequency() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto* tip = findIn<QObject>(window, QStringLiteral("pointerFrequency"));
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(tip);
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    store->setProperty("pointerStep", 1);
    const QPointF local(waterfall->width() * 0.3, waterfall->height() * 0.5);
    QTest::mouseMove(window, waterfall->mapToScene(local).toPoint());
    QTRY_VERIFY_WITH_TIMEOUT(tip->property("visible").toBool(), 2000);
    // The frequency under the pointer in whole Hz (the pointer sits on a whole pixel).
    const double hz = tip->property("hz").toDouble();
    const double perPixel = std::abs(waterfall->hzAt(1) - waterfall->hzAt(0));
    QVERIFY(std::abs(hz - waterfall->hzAt(local.x())) <= 2 * perPixel + 1);
    QCOMPARE(hz, std::round(hz));
    QCOMPARE(tip->property("text").toString(), QLocale().toString(hz / 1000, 'f', 3) + QStringLiteral(" kHz"));
    // 1 kHz: the pointer shows the nearest whole kHz, and a click tunes there.
    store->setProperty("pointerStep", 1000);
    QTRY_COMPARE(std::fmod(tip->property("hz").toDouble(), 1000.0), 0.0);
    const double snapped = tip->property("hz").toDouble();
    QVERIFY(std::abs(snapped - waterfall->hzAt(local.x())) <= 500 + 2 * perPixel + 1);
    QTest::mouseClick(window, Qt::LeftButton, {}, waterfall->mapToScene(local).toPoint());
    QTRY_COMPARE_WITH_TIMEOUT(mainWindow_->radio->frequencyHz(), snapped, 3000);
    store->setProperty("pointerStep", 0);
    QTRY_VERIFY(!tip->property("visible").toBool());
    store->setProperty("pointerStep", 1);
    QTest::mouseMove(window, QPoint(2, 2)); // away again
    QTRY_VERIFY(!tip->property("visible").toBool());
}

void TstApp::mainWindowFrequencyEntryUnit() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* entry = findIn<QQuickItem>(window, QStringLiteral("frequencyEntry"));
        auto* unit = findIn<QQuickItem>(window, QStringLiteral("frequencyUnit"));
        QVERIFY(entry && unit);
        const double before = radio.frequencyHz();
        QVERIFY(QMetaObject::invokeMethod(unit, "activated", Q_ARG(int, 1)));
        QCOMPARE(unit->property("currentIndex").toInt(), 1);
        entry->setProperty("text", QStringLiteral("10489800"));
        QVERIFY(QMetaObject::invokeMethod(entry, "accepted"));
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'800'000.0, 3000);
        QVERIFY(QMetaObject::invokeMethod(unit, "activated", Q_ARG(int, 2))); // back to MHz
        radio.setFrequency(before);
    }
}

// Frequency entry (only MHz used to work): thousands with a dot as in the large
// display, mixed separators, appended unit.
void TstApp::mainWindowFrequencyEntryFormats() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        auto* vfo = findIn<QQuickItem>(window, QStringLiteral("vfoBlock"));
        QVERIFY(vfo != nullptr);
        const auto parse = [vfo](const char* text, const char* unit) {
            QVariant out;
            QMetaObject::invokeMethod(vfo, "entryHz", Q_RETURN_ARG(QVariant, out),
                                      Q_ARG(QVariant, QString::fromUtf8(text)),
                                      Q_ARG(QVariant, QString::fromLatin1(unit)));
            return out.toDouble();
        };
        QCOMPARE(parse("10489,750", "mhz"), 10'489'750'000.0);
        QCOMPARE(parse("10489.750", "mhz"), 10'489'750'000.0);
        QCOMPARE(parse("10.489.750", "khz"), 10'489'750'000.0);
        QCOMPARE(parse("10 489 750", "khz"), 10'489'750'000.0); // grouped like the large display
        QCOMPARE(parse("10489750", "khz"), 10'489'750'000.0);
        QCOMPARE(parse("10489,75", "khz"), 10'489'750'000.0); // the Pluto does not receive 10489,75 kHz: MHz
        QCOMPARE(parse("10.489.750.000", "hz"), 10'489'750'000.0);
        QCOMPARE(parse("145.500", "hz"), 145'500'000.0); // 145500 Hz does not work, 145.5 MHz does
        QCOMPARE(parse("10.489.750,5", "khz"), 10'489'750'500.0);
        QCOMPARE(parse("1,234.5", "khz"), 1'234'500'000.0);
        QCOMPARE(parse("145500 kHz", "mhz"), 145'500'000.0); // the unit in the field applies
        QCOMPARE(parse("145.5M", "hz"), 145'500'000.0);
        QCOMPARE(parse("10,48975 g", "khz"), 10'489'750'000.0);
        QCOMPARE(parse("1,234.5 khz", "mhz"), 1'234'500.0); // a typed unit applies, even if unreachable
        // Without dot and comma ("144" in kHz used to become 0.144 MHz).
        QCOMPARE(parse("144", "khz"), 144'000'000.0);
        QCOMPARE(parse("144300", "mhz"), 144'300'000.0);
        QCOMPARE(parse("10489750", "mhz"), 10'489'750'000.0);
        QCOMPARE(parse("432100", "hz"), 432'100'000.0);
        QCOMPARE(parse("1296", "khz"), 1'296'000'000.0);
        QCOMPARE(parse("1", "mhz"), 1'000'000.0); // reachable nowhere: the selected unit
        QVERIFY(std::isnan(parse("", "mhz")));
        QVERIFY(std::isnan(parse("abc", "mhz")));
        // Really typed: kHz selected, with thousands dots, Enter.
        auto* entry = findIn<QQuickItem>(window, QStringLiteral("frequencyEntry"));
        auto* unit = findIn<QQuickItem>(window, QStringLiteral("frequencyUnit"));
        QVERIFY(entry && unit);
        const double before = radio.frequencyHz();
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(QMetaObject::invokeMethod(unit, "activated", Q_ARG(int, 1)));
        entry->forceActiveFocus();
        for (const char ch : std::string("10.489.810")) {
            QTest::keyClick(window, ch);
        }
        QCOMPARE(entry->property("text").toString(), QStringLiteral("10.489.810"));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'810'000.0, 3000);
        QVERIFY(QMetaObject::invokeMethod(unit, "activated", Q_ARG(int, 2))); // back to MHz

        // Arrow keys: left/right move the underscore, up/down tune.
        // In the input field they belong to the field; Escape (like Enter) releases them again.
        window->requestActivate(); // shortcuts only work in the active window
        QVERIFY(QTest::qWaitForWindowActive(window));
        entry->forceActiveFocus();
        const double typed = radio.frequencyHz();
        QTest::keyClick(window, Qt::Key_Up);
        QTest::qWait(300);
        QCOMPARE(radio.frequencyHz(), typed);
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(!entry->hasActiveFocus());
        QVERIFY2(window->property("arrowsTune").toBool(),
                 qPrintable(QString::fromLatin1(
                     window->activeFocusItem() ? window->activeFocusItem()->metaObject()->className() : "kein")));
        radio.setStepHz(10);
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 100, 2000);
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 1, 2000);
        QTest::keyClick(window, Qt::Key_Right); // stays at 1 Hz
        QCOMPARE(radio.stepHz(), 1);
        radio.setStepHz(25); // not a power-of-ten step: to the next power of ten
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 100, 2000);
        radio.setStepHz(25);
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE_WITH_TIMEOUT(radio.stepHz(), 10, 2000);
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), typed + 10.0, 3000);
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), typed - 10.0, 3000);
        // Bug report: after a selection with the mouse the selection kept the focus, and the
        // next arrow key switched ANT RX1 to RX2 instead of tuning. When the list closes, the
        // selection gives up the focus: the first CtlChoice that lies fully inside the window,
        // and the selections of the side bar, the console and the unit at the frequency field.
        const QRectF inside(QPointF(0, 0), QSizeF(window->size()));
        auto fits = [&](QQuickItem* box) {
            return box && box->isVisible() && box->isEnabled() && box->width() > 0 &&
                   inside.contains(box->mapRectToScene(QRectF(0, 0, box->width(), box->height())));
        };
        QList<QQuickItem*> boxes;
        for (QQuickItem* box : window->findChildren<QQuickItem*>(QStringLiteral("choiceBox"))) {
            if (fits(box)) {
                boxes.append(box);
                break;
            }
        }
        QCOMPARE(boxes.size(), 1);
        for (const char* name : {"bandChoice", "modeChoice", "filterChoice", "nrChoice", "agcChoice", "squelchChoice",
                                 "eqPresetBox", "frequencyUnit"}) {
            auto* box = findIn<QQuickItem>(window, QString::fromLatin1(name));
            QVERIFY2(box != nullptr, name);
            if (fits(box)) {
                boxes.append(box);
            }
        }
        qInfo() << "Fokus nach der Wahl geprueft an" << boxes.size() << "Auswahlen";
        QVERIFY(boxes.size() >= 5);
        double expected = typed - 10.0;
        for (QQuickItem* box : boxes) {
            const QByteArray name = box->objectName().toUtf8();
            auto* popup = box->property("popup").value<QObject*>();
            QTest::mouseClick(window, Qt::LeftButton, {},
                              box->mapToScene(QPointF(box->width() / 2, box->height() / 2)).toPoint());
            QTRY_VERIFY2_WITH_TIMEOUT(popup->property("opened").toBool(), name.constData(), 2000);
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY2_WITH_TIMEOUT(!popup->property("visible").toBool(), name.constData(), 2000);
            QVERIFY2(!box->hasActiveFocus(), name.constData());
            QVERIFY2(window->property("arrowsTune").toBool(), name.constData());
            const int chosenBefore = box->property("currentIndex").toInt();
            QTest::keyClick(window, Qt::Key_Up);
            expected += 10.0;
            QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), expected, 3000);
            QVERIFY2(box->property("currentIndex").toInt() == chosenBefore, name.constData());
        }
        radio.setFrequency(before);
    }
}

// VU meters MIC and AF in the instruments; AF gets a value while audio is running.
void TstApp::mainWindowInstruments() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    QVERIFY(findIn<QObject>(window, QStringLiteral("micMeter")) != nullptr);
    QVERIFY(findIn<QObject>(window, QStringLiteral("afMeter")) != nullptr);
    // PO in dBm: set power + 20*log10(peak); without transmitting "–".
    {
        auto* po = findIn<QObject>(window, QStringLiteral("poMeter"));
        QVERIFY(po != nullptr);
        QVERIFY(!po->property("known").toBool());
        QCOMPARE(po->property("valueText").toString(), QStringLiteral("–"));
        // Here without TX enable, so with an injected measurement: power -18.5 dBm (50 %
        // between -37 and 0 dBm), peak 0.5 (-6.02 dB).
        QVariantMap sent;
        sent.insert(QStringLiteral("peak"), 0.5);
        sent.insert(QStringLiteral("power_dbm"), -18.5);
        sent.insert(QStringLiteral("power_min_dbm"), -37.0);
        sent.insert(QStringLiteral("power_max_dbm"), 0.0);
        QVERIFY(po->setProperty("m", sent));
        // Numbers in the selected language, no longer fixed with a dot.
        QCOMPARE(po->property("valueText").toString(), QLocale().toString(-24.5, 'f', 1));
        QCOMPARE(po->property("unit").toString(), QStringLiteral("dBm"));
        QVERIFY(std::abs(po->property("fraction").toDouble() - 12.48 / 37.0) < 0.001);
        // As in LogRunner/OBS: twelve boxes, the fourth reached; when the reading drops, the
        // mark stays until the hold time is over.
        // "Segmente" (default): about twice as many boxes as scale steps, all
        // equally wide.
        QCOMPARE(po->property("segments").toInt(), 12);
        auto* poBar = po->findChild<QQuickItem*>(QStringLiteral("meterBar"));
        QVERIFY(poBar != nullptr);
        const int boxes = po->property("boxes").toInt();
        const int pitch = poBar->property("pitch").toInt();
        // The same division in every bar: 4 px box, 1 px gap.
        QCOMPARE(pitch, 5);
        QCOMPARE(boxes, int((poBar->width() + 1) / 5));
        QVERIFY(boxes * pitch <= poBar->width() + 1 && (boxes + 1) * pitch > poBar->width() + 1);
        // Every box equally wide (the 2 px peak mark is no box).
        int equal = 0;
        for (QQuickItem* child : poBar->childItems()) {
            if (QString::fromLatin1(child->metaObject()->className()).startsWith(QStringLiteral("QQuickRectangle")) &&
                child->objectName().isEmpty() && child->height() == poBar->height() &&
                qRound(child->width()) == pitch - 1 && qRound(child->x()) % pitch == 0) {
                ++equal;
            }
        }
        QCOMPARE(equal, boxes);
        const int lit = int(std::floor(12.48 / 37.0 * boxes + 1e-9));
        QCOMPARE(po->property("litCount").toInt(), lit);
        auto* peak = po->findChild<QObject*>(QStringLiteral("peakHold"));
        QVERIFY(peak != nullptr);
        QCOMPARE(peak->property("held").toInt(), lit);
        sent.insert(QStringLiteral("peak"), 0.9);
        QVERIFY(po->setProperty("m", sent));
        const int top = po->property("litCount").toInt();
        QVERIFY(top > lit);
        sent.insert(QStringLiteral("peak"), 0.5);
        QVERIFY(po->setProperty("m", sent));
        QCOMPARE(po->property("litCount").toInt(), lit);
        QCOMPARE(peak->property("held").toInt(), top);
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            auto* column = findItem(window->contentItem(), QStringLiteral("instruments"));
            QVERIFY(column != nullptr);
            // The binding m: parent.m fetches the real (empty) transmit state back after a short
            // time; therefore feed again directly before the image.
            QVERIFY(po->setProperty("m", sent));
            const QSharedPointer<QQuickItemGrabResult> grab = column->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/instruments.png"));
        }
        QVERIFY(peak->setProperty("holdMs", 50));
        sent.insert(QStringLiteral("peak"), 0.9);
        QVERIFY(po->setProperty("m", sent)); // a new peak starts the (short) hold time
        sent.insert(QStringLiteral("peak"), 0.5);
        QVERIFY(po->setProperty("m", sent));
        // After the hold time the mark is back at the current level (the binding m: parent.m
        // may have reset it to empty in the meantime).
        QTRY_VERIFY_WITH_TIMEOUT(peak->property("held").toInt() < top &&
                                     peak->property("held").toInt() == po->property("litCount").toInt(),
                                 2000);
        QVERIFY(peak->setProperty("holdMs", 20000));
        sent.remove(QStringLiteral("peak"));
        QVERIFY(po->setProperty("m", sent));
    }
}

// Instruments in the groups RX, TX and Status; group names, RX/TX alternating, boxes or
// continuous, inertia (Settings > Darstellung); the heading on the level of the memory markers.
void TstApp::mainWindowInstrumentGroups() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    QCOMPARE(store->property("instrumentNames").toBool(), false);
    QCOMPARE(store->property("instrumentSwitch").toBool(), false);
    QCOMPARE(store->property("meterStyle").toString(), QStringLiteral("fine"));
    QCOMPARE(store->property("meterInertia").toString(), QStringLiteral("off"));
    const auto sceneY = [](QQuickItem* item) { return item->mapToScene(QPointF(0, 0)).y(); };
    auto* rx = findItem(window->contentItem(), QStringLiteral("rxGroup"));
    auto* tx = findItem(window->contentItem(), QStringLiteral("txGroup"));
    auto* both = findItem(window->contentItem(), QStringLiteral("rxTxGroups"));
    auto* beacon = findItem(window->contentItem(), QStringLiteral("beaconRow"));
    QVERIFY(rx && tx && both && beacon);
    // Order: RX (AF, Pegel, S, S/N), then TX (ALC, MIC, PO, PTT), then Status (Bake, FPGA, RF).
    const auto y = [&](const char* name) {
        auto* item = findItem(window->contentItem(), QString::fromLatin1(name));
        return item ? sceneY(item) : -1.0;
    };
    QTRY_VERIFY(y("afMeter") < y("meterText") && y("meterText") < y("sMeter"));
    QVERIFY(y("sMeter") < y("micMeter") && y("micMeter") < y("poMeter"));
    QVERIFY(y("poMeter") < sceneY(beacon));
    QVERIFY(sceneY(rx) < sceneY(tx));
    const auto nameShown = [&](const char* name) {
        auto* item = findItem(window->contentItem(), QString::fromLatin1(name));
        return item && item->isVisible();
    };
    QVERIFY(!nameShown("groupNameRx") && !nameShown("groupNameTx") && !nameShown("groupNameStatus"));
    // Switching: RX and TX share one place as high as the taller group; receiving shows RX.
    store->setProperty("instrumentSwitch", true);
    QTRY_COMPARE(sceneY(tx), sceneY(rx));
    QTRY_COMPARE(both->height(), std::max(rx->implicitHeight(), tx->implicitHeight()));
    QCOMPARE(rx->opacity(), 1.0);
    QCOMPARE(tx->opacity(), 0.0);
    QVERIFY(!nameShown("groupNameRx"));
    // The hidden TX group lies over RX: the pointer on AF hovers AF, not the MIC under it,
    // so the tip is the one of the meter shown.
    {
        const auto hover = [&](const char* name) -> QObject* {
            auto* meter = findItem(window->contentItem(), QString::fromLatin1(name));
            for (QObject* child : meter ? meter->children() : QObjectList{}) {
                if (QByteArray(child->metaObject()->className()).startsWith("QQuickHoverHandler")) {
                    return child;
                }
            }
            return nullptr;
        };
        auto* af = findItem(window->contentItem(), QStringLiteral("afMeter"));
        QObject* afHover = hover("afMeter");
        QObject* micHover = hover("micMeter");
        QVERIFY(af && afHover && micHover);
        QTest::mouseMove(window, af->mapToScene(QPointF(af->width() / 2, af->height() / 2)).toPoint());
        QTRY_VERIFY(afHover->property("hovered").toBool());
        QVERIFY(!micHover->property("hovered").toBool());
        QVERIFY(!micHover->property("enabled").toBool());
    }
    // Names and switching together (since 12 Dec 2026): the shown group keeps its name,
    // Status too; before, switching hid the names.
    store->setProperty("instrumentNames", true);
    QTRY_VERIFY(nameShown("groupNameRx") && nameShown("groupNameStatus"));
    QCOMPARE(sceneY(tx), sceneY(rx));
    QTRY_COMPARE(both->height(), std::max(rx->implicitHeight(), tx->implicitHeight()));
    // Names alone: RX above TX, both named.
    store->setProperty("instrumentSwitch", false);
    QTRY_VERIFY(sceneY(tx) > sceneY(rx) + rx->implicitHeight() - 1);
    QCOMPARE(tx->opacity(), 1.0);
    QVERIFY(nameShown("groupNameRx") && nameShown("groupNameTx"));
    store->setProperty("instrumentNames", false);
    QTRY_VERIFY(!nameShown("groupNameRx") && !nameShown("groupNameStatus"));

    // Continuous: counted in pixels of the bar.
    auto* po = findIn<QObject>(window, QStringLiteral("poMeter"));
    auto* bar = po ? po->findChild<QQuickItem*>(QStringLiteral("meterBar")) : nullptr;
    QVERIFY(po && bar);
    QVariantMap sent;
    sent.insert(QStringLiteral("peak"), 0.5);
    sent.insert(QStringLiteral("power_dbm"), -18.5);
    sent.insert(QStringLiteral("power_min_dbm"), -37.0);
    sent.insert(QStringLiteral("power_max_dbm"), 0.0);
    QVERIFY(po->setProperty("m", sent));
    store->setProperty("meterStyle", QStringLiteral("continuous"));
    QTRY_COMPARE(po->property("boxes").toInt(), qRound(bar->width()));
    const double share = po->property("fraction").toDouble();
    QVERIFY(std::abs(po->property("litCount").toInt() - share * bar->width()) <= 1.0);
    // No division: no boxes, no scale marks; a single 2 px line at the reading.
    auto* line = bar->findChild<QQuickItem*>(QStringLiteral("meterLine"));
    QVERIFY(line != nullptr);
    QTRY_VERIFY(line->isVisible());
    QCOMPARE(line->width(), 2.0);
    QVERIFY(std::abs(line->x() + 2 - po->property("litCount").toInt()) <= 1.0);
    int narrow = 0;
    for (QQuickItem* child : bar->childItems()) {
        if (child->isVisible() && child != line && child->width() < 2.5 && child->height() == bar->height() &&
            child->objectName() != QStringLiteral("meterPeakLine")) {
            ++narrow;
        }
    }
    QCOMPARE(narrow, 0);
    if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
        auto* column = findItem(window->contentItem(), QStringLiteral("instruments"));
        QVERIFY(column != nullptr);
        QVERIFY(po->setProperty("m", sent));
        const QSharedPointer<QQuickItemGrabResult> grab = column->grabToImage();
        QVERIFY(grab);
        QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
        QVERIFY(ready.wait(3000));
        grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/instruments_continuous.png"));
    }
    // Band (requested by the author, 13 Dec 2026): the same undivided background,
    // bright from 0 up to the reading without gaps, no single line.
    store->setProperty("meterStyle", QStringLiteral("band"));
    QTRY_VERIFY(!line->isVisible());
    QCOMPARE(po->property("boxes").toInt(), qRound(bar->width()));
    {
        const int lit = po->property("litCount").toInt();
        QVERIFY(lit > 2);
        QList<QQuickItem*> fills;
        for (QQuickItem* child : bar->childItems()) {
            if (child->objectName() == QStringLiteral("meterFill") && child->isVisible()) {
                fills.append(child);
            }
        }
        QVERIFY(!fills.isEmpty());
        std::sort(fills.begin(), fills.end(), [](QQuickItem* a, QQuickItem* b) { return a->x() < b->x(); });
        QCOMPARE(fills.first()->x(), 0.0);
        for (int i = 1; i < fills.size(); ++i) {
            QCOMPARE(fills[i]->x(), fills[i - 1]->x() + fills[i - 1]->width()); // no gap
        }
        QCOMPARE(qRound(fills.last()->x() + fills.last()->width()), lit);
        QCOMPARE(fills.first()->opacity(), 1.0);
    }
    // Inertia: strong falls slowly, the raw reading drops at once.
    store->setProperty("meterInertia", QStringLiteral("strong"));
    sent.insert(QStringLiteral("peak"), 0.9);
    QVERIFY(po->setProperty("m", sent));
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(bar->property("shown").toDouble() - po->property("fraction").toDouble()) < 0.01,
                             2000);
    const double high = bar->property("shown").toDouble();
    sent.insert(QStringLiteral("peak"), 0.5);
    QVERIFY(po->setProperty("m", sent));
    QVERIFY(bar->property("shown").toDouble() > high - 0.01); // not yet fallen
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(bar->property("shown").toDouble() - po->property("fraction").toDouble()) < 0.01,
                             4000);
    store->setProperty("meterInertia", QStringLiteral("off"));
    store->setProperty("meterStyle", QStringLiteral("fine"));
    sent.remove(QStringLiteral("peak"));
    QVERIFY(po->setProperty("m", sent));

    // The header "Instrumente" above, the instruments at the top of the spectrum.
    auto* heading = findItem(window->contentItem(), QStringLiteral("groupInstruments"));
    auto* column = findItem(window->contentItem(), QStringLiteral("instruments"));
    QVERIFY(heading && column);
    const double top = sceneY(mainWindow_->waterfall);
    QTRY_VERIFY2(std::abs(sceneY(column) - top) <= 2.0,
                 qPrintable(QStringLiteral("%1 %2").arg(sceneY(column)).arg(top)));
    QVERIFY2(sceneY(heading) + heading->height() <= top + 1.0, qPrintable(QString::number(sceneY(heading) - top)));
}

// Full screen: F11 switches, Exit appears in the header and, like Ctrl+Q, asks first.
void TstApp::mainWindowQuitAndFullScreen() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    auto* exit = findItem(window->contentItem(), QStringLiteral("exitButton"));
    auto* popup = findIn<QObject>(window, QStringLiteral("quitPopup"));
    QVERIFY(exit && popup);
    QVERIFY(!theme->property("fullScreen").toBool());
    QVERIFY(!exit->isVisible());
    window->requestActivate();
    const QSize windowed = window->size();
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(theme->property("fullScreen").toBool());
    QTRY_VERIFY(exit->isVisible());
    // F11 switches the session only; the start setting stays off.
    QVERIFY(!theme->property("startFullScreen").toBool());
    QVERIFY(!store->property("fullScreen1").toBool() && !store->property("fullScreen2").toBool());
    // Exit must lie inside the window, not below its lower edge.
    const auto sceneRect = [](QQuickItem* i) { return i->mapRectToScene(QRectF(0, 0, i->width(), i->height())); };
    QTRY_VERIFY2(
        sceneRect(exit).bottom() <= window->height() + 0.5,
        qPrintable(QStringLiteral("Exit bottom %1, window %2").arg(sceneRect(exit).bottom()).arg(window->height())));
    QVERIFY(QMetaObject::invokeMethod(exit, "clicked"));
    QTRY_VERIFY(popup->property("opened").toBool());
    auto* cancel = findIn<QObject>(window, QStringLiteral("quitCancel"));
    QVERIFY(cancel);
    QVERIFY(QMetaObject::invokeMethod(cancel, "clicked"));
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(window->isVisible()); // nothing ended
    QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
    QTRY_VERIFY(popup->property("opened").toBool());
    QVERIFY(QMetaObject::invokeMethod(cancel, "clicked"));
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(!theme->property("fullScreen").toBool());
    QTRY_VERIFY(!exit->isVisible());
    QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
    // Back in the window size of before, not the screen's.
    QTRY_COMPARE(window->size(), windowed);
    // Esc leaves full screen too.
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(theme->property("fullScreen").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!theme->property("fullScreen").toBool());
    QTRY_VERIFY(window->visibility() != QWindow::FullScreen);
}

// Maximized with the button in the title bar, then F11: full screen, and F11
// again to the normal window in the size it had before it was maximized.
// Every change of the window state is logged.
void TstApp::mainWindowFullScreenFromMaximized() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    QVERIFY(!theme->property("fullScreen").toBool());
    const QSize windowed = window->size();
    QStringList states;
    QElapsedTimer clock;
    clock.start();
    const auto conn = connect(window, &QWindow::visibilityChanged, this, [&](QWindow::Visibility v) {
        states << QStringLiteral("%1 ms: %2 %3x%4")
                      .arg(clock.elapsed())
                      .arg(int(v))
                      .arg(window->width())
                      .arg(window->height());
    });
    const auto restore = qScopeGuard([&] {
        disconnect(conn);
        theme->metaObject()->invokeMethod(theme, "setFullScreen", Q_ARG(QVariant, false));
        window->showNormal();
        window->resize(windowed);
        (void)QTest::qWaitFor([&] { return window->visibility() == QWindow::Windowed; }, 3000);
        QTest::qWait(700);
    });
    window->showMaximized();
    QTRY_COMPARE(window->visibility(), QWindow::Maximized);
    QTest::qWait(700); // the settle time of the full screen switch
    states.clear();
    clock.restart();
    window->requestActivate();
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(theme->property("fullScreen").toBool());
    QTest::qWait(1500);
    qInfo().noquote() << "maximized -> F11:" << states.join(QStringLiteral(" | "));
    QCOMPARE(window->visibility(), QWindow::FullScreen);
    states.clear();
    clock.restart();
    QTest::keyClick(window, Qt::Key_F11);
    QTRY_VERIFY(!theme->property("fullScreen").toBool());
    QTest::qWait(1500);
    qInfo().noquote() << "full screen -> F11:" << states.join(QStringLiteral(" | "));
    QCOMPARE(window->visibility(), QWindow::Windowed);
    QTRY_COMPARE(window->size(), windowed);
    // Not maximized either at the next start.
    QTRY_VERIFY(!QSettings().value(QStringLiteral("ui/window/maximized"), true).toBool());
}

// A long error in the status bar is shortened with "…" and leaves the buttons in view.
// A refused transmission is shown there as well.
void TstApp::mainWindowFooterError() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* error = findItem(window->contentItem(), QStringLiteral("errorText"));
    auto* settings = findItem(window->contentItem(), QStringLiteral("settingsButton"));
    QVERIFY(error && settings);
    // Why a transmission was refused shows here too, unless a connection error
    // stands there (before the text is overwritten below).
    {
        app::Transmit* transmit = mainWindow_->radio->transmit();
        transmit->keyerPlay(99); // no such memory, or transmitting is locked
        QTRY_VERIFY(!transmit->note().isEmpty());
        const QString expected = mainWindow_->radio->errorText().isEmpty() ? transmit->note()
                                                                           : mainWindow_->radio->errorText();
        QTRY_COMPARE(error->property("text").toString(), expected);
    }
    const QString before = error->property("text").toString();
    // At the smallest window width, where the status bar is fullest. Whatever
    // happens below, the window gets its size and texts back: otherwise the
    // following tests ran at the smallest width.
    const QSize size = window->size();
    QStringList fieldTexts;
    QList<QPair<QString, QString>> fields;
    const auto restore = qScopeGuard([&] {
        error->setProperty("text", before);
        for (int i = 0; i < fieldTexts.size(); ++i) {
            findItem(window->contentItem(), fields[i].first)->setProperty("text", fieldTexts[i]);
        }
        window->resize(size);
        (void)QTest::qWaitFor([&] { return window->size() == size; }, 5000);
    });
    window->resize(window->minimumWidth(), size.height());
    QTRY_COMPARE(window->width(), window->minimumWidth());
    QTRY_COMPARE(window->contentItem()->width(), qreal(window->minimumWidth()));
    // The other fields as they stand at the device.
    fields = {{QStringLiteral("connectionButton"), QStringLiteral("ip:192.168.2.1  ·  offen  ·  Dienst 0.8.0b35")},
              {QStringLiteral("streamText"), QStringLiteral("1,344 MS/s  ·  verloren: DSP 0, Ton 0, Aussetzer 0")},
              {QStringLiteral("beaconText"), QStringLiteral("Bake eingerastet  ·  Korrektur +312 Hz")}};
    for (const auto& [name, text] : fields) {
        auto* field = findItem(window->contentItem(), name);
        QVERIFY(field);
        fieldTexts << field->property("text").toString();
        QVERIFY(field->setProperty("text", text));
    }
    QVERIFY(error->setProperty("text", QStringLiteral("Pluto antwortet nicht: ").repeated(20)));
    // Shortened with "…", or - when the other readings already fill the row (Linux
    // fonts at the smallest width) - no room left at all; never wider than the room.
    QTRY_VERIFY2(error->property("truncated").toBool() || error->width() < 1.0,
                 qPrintable(QStringLiteral("visible %1 width %2 implicit %3 window %4")
                                .arg(error->isVisible())
                                .arg(error->width())
                                .arg(error->implicitWidth())
                                .arg(window->contentItem()->width())));
    const QRectF e = error->mapRectToScene(QRectF(0, 0, error->width(), error->height()));
    const QRectF s = settings->mapRectToScene(QRectF(0, 0, settings->width(), settings->height()));
    QVERIFY2(s.right() <= window->width(), qPrintable(QStringLiteral("%1 %2").arg(s.right()).arg(window->width())));
    auto* readings = findItem(window->contentItem(), QStringLiteral("statusReadings"));
    QVERIFY(readings);
    const QRectF r = readings->mapRectToScene(QRectF(0, 0, readings->width(), readings->height()));
    QVERIFY(readings->clip());
    // The radio in use far left, then Connect/Disconnect and Settings, the readings after them.
    auto* connect = findItem(window->contentItem(), QStringLiteral("connectToggle"));
    QVERIFY(connect);
    const QRectF c = connect->mapRectToScene(QRectF(0, 0, connect->width(), connect->height()));
    auto* active = findItem(window->contentItem(), QStringLiteral("statusRadio"));
    QVERIFY(active);
    const QRectF a = active->mapRectToScene(QRectF(0, 0, active->width(), active->height()));
    QCOMPARE(a.left(), 10.0);
    QVERIFY(a.width() > 20.0 && a.right() <= c.left());
    QVERIFY2(c.right() <= s.left(), qPrintable(QStringLiteral("%1 %2 %3").arg(c.left()).arg(c.right()).arg(s.left())));
    QVERIFY2(s.right() <= r.left(), qPrintable(QStringLiteral("%1 %2").arg(s.right()).arg(r.left())));
    QVERIFY(e.width() <= r.width());
}

// Right column: "Klassisch" as before, "Gruppen" with headers that fold.
void TstApp::mainWindowSidebarGroups() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const auto sceneRect = [](QQuickItem* i) { return i->mapRectToScene(QRectF(0, 0, i->width(), i->height())); };
    // Panel-Reihe 1 and 2 fold like the others (requested by the author, 12 Dec 2026).
    const QList<const char*> toggles{"groupInstruments", "groupBandMode", "groupReceive",   "groupVfo",
                                     "groupAudio",       "groupTransmit", "groupPanelRow1", "groupPanelRow2"};
    const QList<const char*> parts{"instruments", "bandModeRow", "receiveRow", "squelchRow", "vfoBlock",
                                   "afSetRow",    "afGain",      "micGain",    "muteRow",    "voxRow",
                                   "rxTxButton",  "panelRow1",   "panelRow2"};
    for (const char* name : toggles) {
        QVERIFY2(item(name), name);
    }
    for (const char* name : parts) {
        QVERIFY2(item(name), name);
    }
    // Groups only (since 18 Dec 2026, "Klassisch" is gone): every header and every
    // part visible.
    for (const char* name : toggles) {
        QTRY_VERIFY2(item(name)->isVisible(), name);
    }
    for (const char* name : parts) {
        QVERIFY2(item(name)->isVisible(), name);
    }
    QVERIFY(!item("instrumentsHeading"));
    QVERIFY(findItem(window->contentItem(), QStringLiteral("powerMaxNote")) == nullptr);
    // The instruments at the top edge of the spectrum, the header above them.
    QTRY_VERIFY(
        std::abs(sceneRect(item("instruments")).top() - mainWindow_->waterfall->mapToScene(QPointF(0, 0)).y()) <= 2.0);
    // PWR is the first of the group Transmit, 6 px below its header.
    QTRY_COMPARE(qRound(sceneRect(item("rfPowerSlider")).top() - sceneRect(item("groupTransmit")).bottom()), 6);
    QCOMPARE(qRound(sceneRect(item("voxRow")).top() - sceneRect(item("rfPowerSlider")).bottom()), 6);
    QCOMPARE(item("groupVfo")->property("text").toString(), QStringLiteral("▾  VFO"));
    // Header and its group 6 px apart.
    QTRY_COMPARE(qRound(sceneRect(item("vfoBlock")).top() - sceneRect(item("groupVfo")).bottom()), 6);
    // Folding: the header stays, the group goes, and comes back.
    const QList<QPair<const char*, QStringList>> groups{{"groupInstruments", {"instruments"}},
                                                        {"groupBandMode", {"bandModeRow"}},
                                                        {"groupReceive", {"receiveRow", "squelchRow"}},
                                                        {"groupVfo", {"vfoBlock"}},
                                                        {"groupAudio", {"afSetRow", "afGain", "micGain", "muteRow"}},
                                                        {"groupTransmit", {"rfPowerSlider", "voxRow", "rxTxButton"}},
                                                        {"groupPanelRow1", {"panelRow1"}},
                                                        {"groupPanelRow2", {"panelRow2"}}};
    for (const auto& [toggle, members] : groups) {
        QVERIFY(QMetaObject::invokeMethod(item(toggle), "clicked"));
        for (const QString& m : members) {
            QTRY_VERIFY2(!findItem(window->contentItem(), m)->isVisible(), qPrintable(m));
        }
        QVERIFY(item(toggle)->isVisible());
        QVERIFY(item(toggle)->property("text").toString().startsWith(QStringLiteral("▸")));
    }
    // All closed: the headers stand evenly spaced (b36 had uneven gaps).
    {
        QString gapText;
        const auto even = [&] {
            QList<qreal> gaps;
            // Panel-Reihe 2 stands in the left column by default since 17 Dec 2026 (seven
            // places): the right column's headers are the first seven.
            for (int i = 1; i < toggles.size() - 1; ++i) {
                gaps << sceneRect(item(toggles[i])).top() - sceneRect(item(toggles[i - 1])).bottom();
            }
            gapText.clear();
            bool ok = true;
            for (const qreal gap : gaps) {
                gapText += QString::number(gap) + QLatin1Char(' ');
                ok = ok && std::abs(gap - 6) < 0.5; // the gap between two button rows
            }
            return ok;
        };
        QTRY_VERIFY2(even(), qPrintable(gapText));
    }
    for (const auto& [toggle, members] : groups) {
        QTRY_VERIFY(item(toggle)->isVisible());
        QVERIFY(QMetaObject::invokeMethod(item(toggle), "clicked"));
        for (const QString& m : members) {
            QTRY_VERIFY2(findItem(window->contentItem(), m)->isVisible(), qPrintable(m));
        }
    }
    // Every header as high as a button, Instrumente too (since 11 Dec 2026).
    for (const char* name : toggles) {
        QVERIFY2(qRound(item(name)->height()) == qRound(item("rxTxButton")->implicitHeight()), name);
    }
    // Open: 6 px from the area before to the next header as well.
    QTRY_COMPARE(qRound(sceneRect(item("groupTransmit")).top() - sceneRect(item("muteRow")).bottom()), 6);
    QCOMPARE(qRound(sceneRect(item("groupPanelRow1")).top() - sceneRect(item("rxTxButton")).bottom()), 6);
    QCOMPARE(qRound(sceneRect(item("panelRow1")).top() - sceneRect(item("groupPanelRow1")).bottom()), 6);
    // Panel-Reihe 2 by default in the left column (seven places, 17 Dec 2026), right
    // below the memory receivers.
    QVERIFY(sceneRect(item("groupPanelRow2")).right() < sceneRect(item("sidebar")).left());
    QVERIFY(sceneRect(item("groupPanelRow2")).top() >= sceneRect(item("memoryRxColumn")).bottom() + 5.5);
    QCOMPARE(item("groupPanelRow1")->property("text").toString(), QStringLiteral("▾  Panel-Reihe 1"));
    if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
        QVERIFY(QMetaObject::invokeMethod(item("groupVfo"), "clicked"));
        QTest::qWait(200);
        const QRectF r = sceneRect(item("sidebar"));
        window->grabWindow()
            .copy(r.toAlignedRect().adjusted(-4, -24, 4, 4))
            .save(QDir(qEnvironmentVariable("STYXMTR_SHOT")).filePath(QStringLiteral("sidebar_groups.png")));
        QVERIFY(QMetaObject::invokeMethod(item("groupVfo"), "clicked"));
    }
}

// Order of the groups (Settings > Darstellung > Reihenfolge rechte Spalte, requested by
// the author, 12 Dec 2026; seven places per column since 17 Dec 2026): the default
// looks as before, another order moves the blocks (groups only since 18 Dec 2026);
// within a column each group once, a taken one swaps; across the columns twice.
void TstApp::mainWindowSidebarOrder() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    const auto item = [&](const QString& name) { return findItem(window->contentItem(), name); };
    // In the right column only: a group may stand in both columns.
    const auto right = [&](const QString& name) { return findItemIn(item(QStringLiteral("sidebar")), name); };
    const auto top = [&](const QString& name) {
        QQuickItem* i = right(name);
        return i ? i->mapToScene(QPointF(0, 0)).y() : -1.0;
    };
    const auto bottom = [&](const QString& name) {
        QQuickItem* i = right(name);
        return i ? i->mapToScene(QPointF(0, i->height())).y() : -1.0;
    };
    const auto order = [&] { return theme->property("sidebarOrder").toStringList(); };
    const auto leftOrder = [&] { return theme->property("sidebarLeftOrder").toStringList(); };
    const auto place = [&](const char* side, int position, const char* key) {
        QVERIFY(QMetaObject::invokeMethod(theme, "setSidebarPlace", Q_ARG(QVariant, QString::fromLatin1(side)),
                                          Q_ARG(QVariant, position), Q_ARG(QVariant, QString::fromLatin1(key))));
    };
    const auto setPosition = [&](const char* key, int position) { place("right", position, key); };
    // Layout 1: seven places, the six groups and Panel-Reihe 1; Panel-Reihe 2 below the
    // memory receivers in the left column.
    const QStringList keys{QStringLiteral("instruments"), QStringLiteral("bandMode"), QStringLiteral("receive"),
                           QStringLiteral("vfo"),         QStringLiteral("audio"),    QStringLiteral("transmit"),
                           QStringLiteral("panelRow1")};
    const auto block = [](const QString& key) {
        return key.startsWith(QLatin1String("panelRow")) ? key : QStringLiteral("sidebarGroup_") + key;
    };
    // Blocks top to bottom in the given order, each below the one before.
    const auto stacked = [&](const QStringList& wanted, QString& why) {
        for (int i = 1; i < wanted.size(); ++i) {
            const QString a = block(wanted[i - 1]);
            const QString b = block(wanted[i]);
            if (!(top(b) >= bottom(a) - 0.5)) {
                why = QStringLiteral("%1 %2 below %3 %4").arg(b).arg(top(b)).arg(a).arg(bottom(a));
                return false;
            }
        }
        return true;
    };
    QCOMPARE(theme->property("layout").toInt(), 1);
    QCOMPARE(store->property("sidebarRight1").toString(), QString());
    QCOMPARE(store->property("sidebarLeft1").toString(), QString());
    QCOMPARE(theme->property("sidebarPlaceCount").toInt(), 7);
    QCOMPARE(order(), keys);
    QCOMPARE(leftOrder(), (QStringList{QStringLiteral("memoryRx"), QStringLiteral("panelRow2")}));
    QString why;
    QTRY_VERIFY2(stacked(keys, why), qPrintable(why));
    // Every header 6 px below the group before, every group 6 px below its header.
    const int groupGap = 6;
    QTRY_COMPARE(qRound(top(QStringLiteral("groupReceive")) - bottom(QStringLiteral("bandModeRow"))), groupGap);
    QCOMPARE(qRound(top(QStringLiteral("receiveRow")) - bottom(QStringLiteral("groupReceive"))), 6);
    QCOMPARE(qRound(top(QStringLiteral("groupVfo")) - bottom(QStringLiteral("squelchRow"))), groupGap);
    QCOMPARE(qRound(top(QStringLiteral("groupTransmit")) - bottom(QStringLiteral("muteRow"))), groupGap);
    QCOMPARE(qRound(top(QStringLiteral("rfPowerSlider")) - bottom(QStringLiteral("groupTransmit"))), 6);
    QCOMPARE(qRound(top(QStringLiteral("groupPanelRow1")) - bottom(QStringLiteral("rxTxButton"))), groupGap);
    const qreal instrumentsTop = top(QStringLiteral("instruments"));
    const qreal headerTop = top(QStringLiteral("groupInstruments"));
    // From the end of the instruments: a meter row is a few px lower while it has no
    // value yet ("–"), and the groups are built anew for every change of the places.
    const qreal pttBottom = bottom(QStringLiteral("rxTxButton")) - bottom(QStringLiteral("sidebarGroup_instruments"));
    // The left column: the header "Memory-Receiver" level with the header
    // "Instrumente" (but 8 px from the window edge), Panel-Reihe 2 a group gap below.
    {
        QQuickItem* header = item(QStringLiteral("memoryRxHeader"));
        QVERIFY(header);
        // At least 8 px below the window edge (DESIGN.md K24).
        QTRY_VERIFY2(std::abs(header->mapToScene(QPointF(0, 0)).y() - std::max(8.0, headerTop)) <= 1.0,
                     qPrintable(QStringLiteral("%1 %2").arg(header->mapToScene(QPointF(0, 0)).y()).arg(headerTop)));
        QQuickItem* column = item(QStringLiteral("memoryRxColumn"));
        QQuickItem* row2 = findItemIn(item(QStringLiteral("leftColumn")), QStringLiteral("groupPanelRow2"));
        QVERIFY(column && row2 && row2->isVisible());
        QCOMPARE(qRound(row2->mapToScene(QPointF(0, 0)).y() - column->mapToScene(QPointF(0, column->height())).y()),
                 groupGap);
    }

    // Transmit gets 1: Instrumente takes its old 6. The first header where Instrumente
    // was, 6 px between all.
    setPosition("transmit", 0);
    const QStringList moved{QStringLiteral("transmit"), QStringLiteral("bandMode"), QStringLiteral("receive"),
                            QStringLiteral("vfo"),      QStringLiteral("audio"),    QStringLiteral("instruments"),
                            QStringLiteral("panelRow1")};
    QCOMPARE(order(), moved);
    QCOMPARE(store->property("sidebarRight1").toString(), moved.join(QLatin1Char(',')));
    QTRY_VERIFY2(stacked(moved, why), qPrintable(why));
    QTRY_VERIFY(std::abs(top(QStringLiteral("groupTransmit")) - headerTop) <= 1.0);
    QCOMPARE(qRound(top(QStringLiteral("groupBandMode")) - bottom(QStringLiteral("rxTxButton"))), 6);
    QCOMPARE(qRound(top(QStringLiteral("groupInstruments")) - bottom(QStringLiteral("muteRow"))), 6);
    QCOMPARE(qRound(top(QStringLiteral("instruments")) - bottom(QStringLiteral("groupInstruments"))), 6);
    if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
        QTest::qWait(200);
        QQuickItem* s = item(QStringLiteral("sidebar"));
        window->grabWindow()
            .copy(s->mapRectToScene(QRectF(0, 0, s->width(), s->height())).toAlignedRect().adjusted(-4, -24, 4, 4))
            .save(QDir(qEnvironmentVariable("STYXMTR_SHOT")).filePath(QStringLiteral("sidebar_order_groups.png")));
    }

    // Panel-Reihe 1 on top; Panel-Reihe 2, which stands left, comes in on place 4 and
    // then stands in both columns; VFO leaves the right column.
    setPosition("panelRow1", 0);
    setPosition("panelRow2", 3);
    const QStringList panels{QStringLiteral("panelRow1"), QStringLiteral("bandMode"), QStringLiteral("receive"),
                             QStringLiteral("panelRow2"), QStringLiteral("audio"),    QStringLiteral("instruments"),
                             QStringLiteral("transmit")};
    QCOMPARE(order(), panels);
    QCOMPARE(leftOrder(), (QStringList{QStringLiteral("memoryRx"), QStringLiteral("panelRow2")}));
    QTRY_VERIFY2(stacked(panels, why), qPrintable(why));
    QTRY_VERIFY(std::abs(top(QStringLiteral("groupPanelRow1")) - headerTop) <= 1.0);
    QCOMPARE(qRound(top(QStringLiteral("groupPanelRow2")) - bottom(QStringLiteral("squelchRow"))), groupGap);
    QCOMPARE(qRound(top(QStringLiteral("groupAudio")) - bottom(QStringLiteral("panelRow2"))), groupGap);
    QVERIFY(findItemIn(item(QStringLiteral("leftColumn")), QStringLiteral("panelRow2"))->isVisible());
    QVERIFY(right(QStringLiteral("vfoBlock")) == nullptr);
    // An empty place: the groups close up.
    place("right", 3, "");
    QCOMPARE(order().size(), 6);
    QTRY_COMPARE(qRound(top(QStringLiteral("groupAudio")) - bottom(QStringLiteral("squelchRow"))), groupGap);
    if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
        QTest::qWait(200);
        QQuickItem* s = item(QStringLiteral("sidebar"));
        window->grabWindow()
            .copy(s->mapRectToScene(QRectF(0, 0, s->width(), s->height())).toAlignedRect().adjusted(-4, -24, 4, 4))
            .save(QDir(qEnvironmentVariable("STYXMTR_SHOT")).filePath(QStringLiteral("sidebar_order_panels.png")));
    }

    // Each layout its own: layout 2 has six groups and an empty place, no panel rows;
    // layout 1 keeps its places. The same for full screen, Panel-Reihe 2 and the modes.
    const QString layout1Order = store->property("sidebarRight1").toString();
    QVERIFY(store->setProperty("layout", 2));
    QTRY_COMPARE(theme->property("layout").toInt(), 2);
    QCOMPARE(order(), keys.mid(0, 6));
    QVERIFY(!theme->property("sidebarChoices").toStringList().contains(QStringLiteral("panelRow1")));
    setPosition("audio", 0);
    QCOMPARE(store->property("sidebarRight2").toString(),
             QStringLiteral("audio,bandMode,receive,vfo,instruments,transmit,"));
    QCOMPARE(store->property("sidebarRight1").toString(), layout1Order);
    QTRY_VERIFY(top(QStringLiteral("sidebarGroup_audio")) < top(QStringLiteral("sidebarGroup_bandMode")));
    QTRY_VERIFY(item(QStringLiteral("panelRow1")) == nullptr || !item(QStringLiteral("panelRow1"))->isVisible());
    QVERIFY(store->setProperty("panelRow2Exclusive2", true));
    QVERIFY(theme->property("panelRow2Exclusive").toBool());
    QVERIFY(QMetaObject::invokeMethod(theme, "setModeShown", Q_ARG(QVariant, QVariant(QStringLiteral("AM"))),
                                      Q_ARG(QVariant, QVariant(false))));
    QCOMPARE(store->property("hiddenModes2").toString(), QStringLiteral("AM"));
    QCOMPARE(store->property("hiddenModes1").toString(), QString());
    // The tick only sets the start of the current layout: no full screen now.
    QVERIFY(store->setProperty("fullScreen2", true));
    QVERIFY(theme->property("startFullScreen").toBool());
    QVERIFY(!theme->property("fullScreen").toBool());
    QVERIFY(store->setProperty("fullScreen2", false));
    QVERIFY(store->setProperty("sidebarRight2", QString()));
    QVERIFY(store->setProperty("sidebarLeft2", QString()));
    QVERIFY(store->setProperty("panelRow2Exclusive2", false));
    QVERIFY(store->setProperty("hiddenModes2", QString()));
    QVERIFY(store->setProperty("layout", 1));
    QTRY_COMPARE(theme->property("layout").toInt(), 1);
    QCOMPARE(store->property("sidebarRight1").toString(), layout1Order);
    QVERIFY(!theme->property("panelRow2Exclusive").toBool());
    QTRY_VERIFY(right(QStringLiteral("panelRow1")) && right(QStringLiteral("panelRow1"))->isVisible());

    // Unknown and repeated keys become empty places.
    QVERIFY(store->setProperty("sidebarRight1", QStringLiteral("vfo,xyz,vfo,audio")));
    QCOMPARE(theme->property("sidebarRight").toStringList(),
             (QStringList{QStringLiteral("vfo"), QString(), QString(), QStringLiteral("audio"), QString(), QString(),
                          QString()}));
    QCOMPARE(order(), (QStringList{QStringLiteral("vfo"), QStringLiteral("audio")}));

    // The memory receivers only once: put right, they leave the left column and move
    // with their state; put left again, they leave the right one.
    QVERIFY(store->setProperty("sidebarRight1", QString()));
    place("right", 6, "memoryRx");
    QCOMPARE(order().last(), QStringLiteral("memoryRx"));
    QCOMPARE(leftOrder(), QStringList{QStringLiteral("panelRow2")});
    {
        QQuickItem* column = item(QStringLiteral("memoryRxColumn"));
        QQuickItem* sidebar = item(QStringLiteral("sidebar"));
        QTRY_VERIFY(column->isVisible() && findItemIn(sidebar, QStringLiteral("memoryRxColumn")) == column);
        QTRY_COMPARE(qRound(column->width()), qRound(sidebar->width()));
        QVERIFY(column->property("shown").toBool());
    }
    place("left", 0, "memoryRx");
    QVERIFY(!order().contains(QStringLiteral("memoryRx")));
    QCOMPARE(leftOrder().first(), QStringLiteral("memoryRx"));
    QTRY_VERIFY(findItemIn(item(QStringLiteral("leftColumn")), QStringLiteral("memoryRxColumn")) != nullptr);
    // A left column without a group: it, its line and its fold button go.
    QVERIFY(store->setProperty("sidebarLeft1", QStringLiteral(",,,,,,")));
    QTRY_VERIFY(!item(QStringLiteral("leftColumn"))->isVisible());
    QVERIFY(!item(QStringLiteral("memoryRxToggle"))->isVisible());
    QVERIFY(!item(QStringLiteral("memoryRxLine"))->isVisible());
    QTRY_VERIFY(item(QStringLiteral("memoryRxColumn")) != nullptr);
    QVERIFY(!item(QStringLiteral("memoryRxColumn"))->property("shown").toBool());
    QVERIFY(store->setProperty("sidebarLeft1", QString()));
    QTRY_VERIFY(item(QStringLiteral("leftColumn"))->isVisible());
    QVERIFY(item(QStringLiteral("memoryRxToggle"))->isVisible());

    // The instruments in parts and the callsign (requested by the author, 17 Dec 2026).
    place("left", 2, "instrumentsTx");
    place("left", 3, "instrumentsStatus");
    place("left", 4, "callsign");
    {
        QQuickItem* left = item(QStringLiteral("leftColumn"));
        QTRY_VERIFY(findItemIn(left, QStringLiteral("instrumentsTx_micMeter")) != nullptr);
        QTRY_VERIFY(findItemIn(left, QStringLiteral("instrumentsTx_micMeter"))->isVisible());
        QVERIFY(!findItemIn(left, QStringLiteral("instrumentsTx_afMeter"))->isVisible());
        QVERIFY(!findItemIn(left, QStringLiteral("instrumentsTx_beaconRow"))->isVisible());
        QVERIFY(findItemIn(left, QStringLiteral("instrumentsStatus_beaconRow"))->isVisible());
        QVERIFY(!findItemIn(left, QStringLiteral("instrumentsStatus_rxTxGroups"))->isVisible());
        QQuickItem* callsign = findItemIn(left, QStringLiteral("callsignDisplay"));
        QVERIFY(callsign && callsign->isVisible());
        const QString expected = mainWindow_->radio->property("txCallsign").toString();
        QCOMPARE(callsign->property("text").toString(), expected.isEmpty() ? QStringLiteral("–") : expected);
        QCOMPARE(callsign->property("font").value<QFont>().pixelSize(), 24);
        QCOMPARE(callsign->property("horizontalAlignment").toInt(), int(Qt::AlignHCenter));
        // A header for each.
        QTRY_VERIFY(findItemIn(left, QStringLiteral("groupCallsign"))->isVisible());
        QVERIFY(findItemIn(left, QStringLiteral("groupInstrumentsTx"))
                    ->property("text")
                    .toString()
                    .endsWith(QStringLiteral("Instrumente TX")));
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            // One receiver only, so the parts below fit into the window.
            QVERIFY(store->setProperty("memoryReceivers", 1));
            QTest::qWait(300);
            window->grabWindow()
                .copy(left->mapRectToScene(QRectF(0, 0, left->width(), left->height()))
                          .toAlignedRect()
                          .adjusted(-4, -24, 4, 4))
                .save(QDir(qEnvironmentVariable("STYXMTR_SHOT")).filePath(QStringLiteral("left_column_parts.png")));
            QVERIFY(store->setProperty("memoryReceivers", 8));
        }
    }

    // Back to the default: everything where it was.
    QVERIFY(store->setProperty("sidebarLeft1", QString()));
    QVERIFY(store->setProperty("sidebarRight1", QString()));
    QCOMPARE(order(), keys);
    QTRY_VERIFY2(stacked(keys, why), qPrintable(why));
    QTRY_VERIFY(std::abs(top(QStringLiteral("instruments")) - instrumentsTop) <= 0.5);
    QTRY_VERIFY2(
        std::abs(bottom(QStringLiteral("rxTxButton")) - bottom(QStringLiteral("sidebarGroup_instruments")) -
                 pttBottom) <= 0.5,
        qPrintable(QStringLiteral("%1 %2 | %3").arg(bottom(QStringLiteral("rxTxButton"))).arg(pttBottom).arg([&] {
            QString t;
            for (const QString& k : keys)
                t += k + QLatin1Char(' ') + QString::number(top(block(k))) + QLatin1Char('-') +
                     QString::number(bottom(block(k))) + QLatin1Char(' ');
            return t;
        }())));
}

// Date and time as the group "Clock" (requested by the author, 13 Dec 2026): not
// placed by default, a choice of the places like every group (since 17 Dec 2026);
// HH:MM. Since 18 Dec 2026 two groups, "Clock Local" and "Clock UTC", instead of
// one with a zone setting; both may stand at once.
void TstApp::mainWindowClock() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store);
    const auto item = [&](const QString& name) { return findItem(window->contentItem(), name); };
    const auto order = [&] { return theme->property("sidebarOrder").toStringList(); };
    const auto setPosition = [&](const char* key, int position) {
        QVERIFY(QMetaObject::invokeMethod(theme, "setSidebarPlace", Q_ARG(QVariant, QStringLiteral("right")),
                                          Q_ARG(QVariant, position), Q_ARG(QVariant, QString::fromLatin1(key))));
    };
    const auto top = [&](const QString& name) { return item(name)->mapToScene(QPointF(0, 0)).y(); };
    const auto bottom = [&](const QString& name) {
        QQuickItem* i = item(name);
        return i->mapToScene(QPointF(0, i->height())).y();
    };
    QCOMPARE(theme->property("layout").toInt(), 1);
    QCOMPARE(store->property("sidebarRight1").toString(), QString());
    QVERIFY(item(QStringLiteral("sidebarGroup_clockUtc")) == nullptr);
    QVERIFY(item(QStringLiteral("sidebarGroup_clockLocal")) == nullptr);
    const QStringList choices = theme->property("sidebarChoices").toStringList();
    QVERIFY(choices.contains(QStringLiteral("clockLocal")) && choices.contains(QStringLiteral("clockUtc")));
    QVERIFY(!choices.contains(QStringLiteral("clock")));

    // A stored "clock" (before 18 Dec 2026) becomes the clock of the zone set then.
    QVERIFY(store->setProperty("clockZone", QStringLiteral("local")));
    QVERIFY(store->setProperty("sidebarRight1", QStringLiteral("clock,bandMode")));
    QCOMPARE(order().first(), QStringLiteral("clockLocal"));
    QVERIFY(store->setProperty("clockZone", QStringLiteral("utc")));
    QCOMPARE(order().first(), QStringLiteral("clockUtc"));
    QVERIFY(store->setProperty("sidebarRight1", QString()));

    // On the last place, below Transmit, instead of Panel-Reihe 1.
    setPosition("clockUtc", 6);
    QCOMPARE(order().last(), QStringLiteral("clockUtc"));
    QTRY_VERIFY(item(QStringLiteral("sidebarGroup_clockUtc")) &&
                item(QStringLiteral("sidebarGroup_clockUtc"))->isVisible());
    QTRY_VERIFY(top(QStringLiteral("sidebarGroup_clockUtc")) >= bottom(QStringLiteral("rxTxButton")) - 0.5);

    // HH:MM, in UTC as ISO date.
    QQuickItem* display = item(QStringLiteral("clockDisplayUtc"));
    QVERIFY(display != nullptr);
    QTRY_VERIFY(display->isVisible());
    const QRegularExpression utc(QStringLiteral(R"(^\d{4}-\d{2}-\d{2}\n\d{2}:\d{2}  UTC$)"));
    QVERIFY2(utc.match(display->property("text").toString()).hasMatch(),
             qPrintable(display->property("text").toString()));
    // The font of the button labels in two lines, centred over the width of the
    // column: the date at the base size, half the height of the time at 24 px
    // (requested by the author, 13 Dec 2026).
    QQuickItem* clockDate = findItem(display, QStringLiteral("clockDate"));
    QQuickItem* clockTime = findItem(display, QStringLiteral("clockTime"));
    QVERIFY(clockDate && clockTime);
    const auto linesFit = [&](QQuickItem* shown) {
        for (const char* name : {"clockDate", "clockTime"}) {
            QQuickItem* line = findItem(shown, QString::fromLatin1(name));
            QVERIFY2(line->implicitWidth() <= line->width(),
                     qPrintable(QStringLiteral("%1 > %2").arg(line->implicitWidth()).arg(line->width())));
        }
    };
    {
        QQuickItem* button = item(QStringLiteral("vfoA"));
        QVERIFY(button != nullptr);
        const QFont buttonFont = button->property("font").value<QFont>();
        const QFont dateFont = clockDate->property("font").value<QFont>();
        const QFont timeFont = clockTime->property("font").value<QFont>();
        QCOMPARE(dateFont.family(), buttonFont.family());
        QCOMPARE(timeFont.family(), buttonFont.family());
        QCOMPARE(dateFont.pixelSize(), 12);
        QCOMPARE(timeFont.pixelSize(), 24);
        QCOMPARE(timeFont.bold(), buttonFont.bold());
        QVERIFY(clockDate->y() + clockDate->height() <= clockTime->y() + 0.5);
        QCOMPARE(qRound(display->width()), qRound(item(QStringLiteral("sidebarGroup_clockUtc"))->width()));
        for (QQuickItem* line : {clockDate, clockTime}) {
            QCOMPARE(line->property("horizontalAlignment").toInt(), int(Qt::AlignHCenter));
            QCOMPARE(qRound(line->width()), qRound(display->width()));
        }
        linesFit(display);
    }
    const QDateTime fixed(QDate(2026, 12, 13), QTime(21, 47, 5), QTimeZone::UTC);
    QVERIFY(display->setProperty("fixedTime", QVariant::fromValue(fixed)));
    QCOMPARE(display->property("text").toString(), QStringLiteral("2026-12-13\n21:47  UTC"));
    QVERIFY(display->setProperty("fixedTime", QVariant()));
    QTRY_VERIFY(utc.match(display->property("text").toString()).hasMatch());

    // Clock Local next to it, above: the local time with the offset to UTC.
    setPosition("clockLocal", 5);
    QQuickItem* localDisplay = nullptr;
    QTRY_VERIFY((localDisplay = item(QStringLiteral("clockDisplayLocal"))) != nullptr && localDisplay->isVisible());
    QTRY_VERIFY(item(QStringLiteral("clockDisplayUtc"))->isVisible()); // both at once
    QTRY_VERIFY2(top(QStringLiteral("clockDisplayLocal")) < top(QStringLiteral("clockDisplayUtc")),
                 qPrintable(QStringLiteral("%1 %2 %3")
                                .arg(top(QStringLiteral("clockDisplayLocal")))
                                .arg(top(QStringLiteral("clockDisplayUtc")))
                                .arg(order().join(QLatin1Char(',')))));
    QVERIFY(localDisplay->setProperty("fixedTime", QVariant::fromValue(fixed)));
    {
        const QDateTime local = fixed.toLocalTime();
        const QString text = localDisplay->property("text").toString();
        QVERIFY2(text.contains(local.toString(QStringLiteral("HH:mm"))), qPrintable(text));
        QVERIFY2(text.contains(QString::number(local.date().year())), qPrintable(text));
        const int offset = local.offsetFromUtc();
        QString zone = QStringLiteral("UTC");
        if (offset != 0) {
            const int abs = std::abs(offset) / 60;
            zone += (offset < 0 ? QStringLiteral("-") : QStringLiteral("+")) + QString::number(abs / 60);
            if (abs % 60)
                zone += QStringLiteral(":%1").arg(abs % 60, 2, 10, QLatin1Char('0'));
        }
        QVERIFY2(text.endsWith(QStringLiteral("  ") + zone), qPrintable(text));
        QVERIFY2(text.contains(QLatin1Char('\n')), qPrintable(text));
        linesFit(localDisplay);
    }
    QVERIFY(localDisplay->setProperty("fixedTime", QVariant()));
    setPosition("transmit", 5); // Clock Local off again, Transmit back on its place
    QTRY_VERIFY(item(QStringLiteral("sidebarGroup_clockLocal")) == nullptr);

    // Clock on place 1: its header stands where Instrumente's did, Instrumente takes place 7.
    const qreal instrumentsTop = top(QStringLiteral("groupInstruments"));
    setPosition("clockUtc", 0);
    QCOMPARE(order().first(), QStringLiteral("clockUtc"));
    QCOMPARE(order().last(), QStringLiteral("instruments"));
    QCOMPARE(store->property("sidebarRight1").toString(),
             QStringLiteral("clockUtc,bandMode,receive,vfo,audio,transmit,instruments"));
    QTRY_VERIFY(item(QStringLiteral("clockDisplayUtc")) != nullptr);
    QTRY_VERIFY2(std::abs(top(QStringLiteral("groupClockUtc")) - instrumentsTop) <= 1.0,
                 qPrintable(QStringLiteral("%1 %2").arg(top(QStringLiteral("groupClockUtc"))).arg(instrumentsTop)));
    // A header "Clock UTC" that folds the display.
    QQuickItem* toggle = item(QStringLiteral("groupClockUtc"));
    QTRY_VERIFY(toggle->isVisible());
    QVERIFY(toggle->property("text").toString().endsWith(QStringLiteral("Clock UTC")));
    QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
    QTRY_VERIFY(!item(QStringLiteral("clockDisplayUtc"))->isVisible());
    QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
    QTRY_VERIFY(item(QStringLiteral("clockDisplayUtc"))->isVisible());

    // Each layout its own: layout 2 shows no clock.
    QVERIFY(store->setProperty("layout", 2));
    QTRY_COMPARE(theme->property("layout").toInt(), 2);
    QVERIFY(!order().contains(QStringLiteral("clockUtc")));
    QTRY_VERIFY(item(QStringLiteral("sidebarGroup_clockUtc")) == nullptr);
    QVERIFY(store->setProperty("layout", 1));
    QTRY_COMPARE(theme->property("layout").toInt(), 1);
    QTRY_VERIFY(item(QStringLiteral("sidebarGroup_clockUtc")) != nullptr);

    // Back to the default.
    QVERIFY(store->setProperty("sidebarRight1", QString()));
    QTRY_VERIFY(item(QStringLiteral("sidebarGroup_clockUtc")) == nullptr);
    QCOMPARE(order().size(), 7);
}

// A button at the top right above the band scope folds the right column in and out
// (requested by the author, 13 Dec 2026): "<" while it is shown, ">" while folded.
void TstApp::mainWindowSidebarToggle() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    QQuickItem* toggle = item("sidebarToggle");
    QQuickItem* strip = item("spotStrip");
    QQuickItem* sidebar = item("sidebar");
    QQuickItem* line = item("sidebarLine");
    QVERIFY(toggle && strip && sidebar && line);
    QTRY_VERIFY(sidebar->isVisible());
    QVERIFY(line->isVisible());
    QCOMPARE(toggle->property("text").toString(), QStringLiteral("<"));
    QCOMPARE(qRound(toggle->mapToScene(QPointF(0, 0)).y()), 8);
    // A normal button like those of the column, 1/8 of its width (31 px), at most as
    // high as the strip (requested by the author, 13 Dec 2026).
    {
        QQuickItem* vfoA = item("vfoA");
        QVERIFY(vfoA != nullptr);
        QCOMPARE(qRound(toggle->width()), 31);
        QCOMPARE(qRound(toggle->height()), qRound(vfoA->height()));
        // Whole also with one row of spots: the strip grows to fit it.
        QObject* store =
            mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme")->property("store").value<QObject*>();
        QVERIFY(store != nullptr);
        const int rowsWas = store->property("spotRows").toInt();
        for (const int rows : {1, 2, 3}) {
            store->setProperty("spotRows", rows);
            // 8 px above the band scope, at least 8 below the window edge.
            QTRY_COMPARE(qRound(strip->mapToScene(QPointF(0, strip->height())).y() -
                                toggle->mapToScene(QPointF(0, toggle->height())).y()),
                         8);
            QVERIFY(qRound(toggle->mapToScene(QPointF(0, 0)).y() - strip->mapToScene(QPointF(0, 0)).y()) >= 8);
            QTRY_VERIFY2(strip->height() >= 8 + toggle->height() + 8,
                         qPrintable(QStringLiteral("%1 rows: strip %2, button %3")
                                        .arg(rows)
                                        .arg(strip->height())
                                        .arg(toggle->height())));
            QCOMPARE(qRound(toggle->height()), qRound(vfoA->height()));
        }
        store->setProperty("spotRows", rowsWas);
        const QFont toggleFont = toggle->property("font").value<QFont>();
        const QFont buttonFont = vfoA->property("font").value<QFont>();
        QCOMPARE(toggleFont.family(), buttonFont.family());
        QCOMPARE(toggleFont.pointSizeF(), buttonFont.pointSizeF());
        QCOMPARE(toggleFont.bold(), buttonFont.bold());
        QVERIFY(QByteArray(toggle->metaObject()->className()).contains("Button"));
        QVERIFY(!QByteArray(toggle->metaObject()->className()).contains("ToolButton"));
    }
    // Top right in the strip, above the spectrum, left of the column.
    const QPointF toggleTopRight = toggle->mapToScene(QPointF(toggle->width(), 0));
    const QPointF stripTopRight = strip->mapToScene(QPointF(strip->width(), 0));
    QCOMPARE(qRound(toggleTopRight.x()), qRound(stripTopRight.x()));
    QCOMPARE(qRound(toggleTopRight.y()), qRound(stripTopRight.y()) + 8); // 8 px below the window edge
    QCOMPARE(qRound(strip->mapToScene(QPointF(0, strip->height())).y() -
                    toggle->mapToScene(QPointF(0, toggle->height())).y()),
             8); // 8 px above the band scope
    QVERIFY(toggleTopRight.x() < sidebar->mapToScene(QPointF(0, 0)).x());
    const qreal wide = strip->width();

    // Folded: the column and its line are gone, the band scope takes the room.
    QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
    QTRY_VERIFY(!sidebar->isVisible());
    QVERIFY(!line->isVisible());
    QCOMPARE(toggle->property("text").toString(), QStringLiteral(">"));
    QTRY_VERIFY2(strip->width() >= wide + 250, qPrintable(QStringLiteral("%1 %2").arg(strip->width()).arg(wide)));
    // Folded: the instruments in the top right corner of the spectrum, below the
    // frequency numbers: RX
    // while receiving, TX while transmitting, no Status; the same readings as under
    // Instrumente and the style of Pegelanzeigen.
    {
        QQuickItem* waterfall = item("waterfall");
        QQuickItem* box = item("scopeInstrumentsBox");
        QQuickItem* inst = item("scope_instruments");
        QQuickItem* row = item("scope_sMeter");
        QQuickItem* sMeter = item("sMeter");
        QQuickItem* rx = item("scope_rxGroup");
        QQuickItem* tx = item("scope_txGroup");
        QVERIFY(waterfall && box && inst && row && sMeter && rx && tx);
        QTRY_VERIFY(box->isVisible());
        QCOMPARE(box->parentItem(), waterfall);
        // At the right, where the column has them: 8 from the right edge.
        QCOMPARE(qRound(box->x() + box->width()), qRound(waterfall->width()) - 8);
        QCOMPARE(qRound(box->y()), 18);
        QCOMPARE(qRound(box->width()), 240);
        // Background 25 % transparent, everything on it opaque. Dark in both themes like
        // the band scope: fill, border, bars and labels keep the dark roles, while the
        // instruments in the column follow the theme.
        {
            auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
            const QString before = theme->property("choice").toString();
            for (const char* choice : {"dunkel", "hell"}) {
                theme->setProperty("choice", QString::fromLatin1(choice));
                const QString where = QString::fromLatin1(choice);
                const QColor fill = box->property("color").value<QColor>();
                QCOMPARE(fill.rgb(), QColor(QStringLiteral("#24242c")).rgb());
                QVERIFY(std::abs(fill.alphaF() - 0.75) < 0.01);
                const QColor border = box->property("border").value<QObject*>()->property("color").value<QColor>();
                QCOMPARE(border.rgba(), QColor(QStringLiteral("#34343f")).rgba());
                QCOMPARE(box->opacity(), 1.0);
                QCOMPARE(inst->opacity(), 1.0);
                QVERIFY2(row->property("barColor").value<QColor>() == QColor(QStringLiteral("#5b8cff")),
                         qPrintable(where));
                const QVariantMap roles = row->property("roles").toMap();
                QVERIFY2(QColor(roles.value(QStringLiteral("dim")).toString()) == QColor(QStringLiteral("#9696a5")),
                         qPrintable(where));
                QVERIFY2(QColor(roles.value(QStringLiteral("text")).toString()) == QColor(QStringLiteral("#e8e8f0")),
                         qPrintable(where));
                QVERIFY2(sMeter->property("barColor").value<QColor>() == theme->property("meter").value<QColor>(),
                         qPrintable(where));
            }
            theme->setProperty("choice", before);
        }
        const qreal spectrumBottom = waterfall->height() * waterfall->property("spectrumFraction").toDouble();
        QVERIFY2(box->y() + box->height() <= spectrumBottom,
                 qPrintable(QStringLiteral("%1 %2").arg(box->y() + box->height()).arg(spectrumBottom)));
        QCOMPARE(row->property("fraction"), sMeter->property("fraction"));
        QCOMPARE(row->property("valueText"), sMeter->property("valueText"));
        QCOMPARE(row->property("segments").toInt(), 15);
        // Receiving: RX shown, TX hidden, whatever the switching setting says.
        QVERIFY(inst->property("switching").toBool());
        QCOMPARE(rx->opacity(), 1.0);
        QCOMPARE(tx->opacity(), 0.0);
        QCOMPARE(qRound(tx->y()), qRound(rx->y()));
        // No Status group.
        for (const char* name : {"scope_beaconRow", "scope_groupNameStatus"}) {
            QQuickItem* hidden = item(name);
            QVERIFY2(hidden && !hidden->isVisible(), name);
        }
        // Transmitting: TX shown instead.
        // Margins: the group name 6 px below the top edge, like the rows 6 px from the
        // left, right and bottom edges (before 10 px on top).
        {
            auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
            auto* store = theme->property("store").value<QObject*>();
            const bool names = store->property("instrumentNames").toBool();
            QVERIFY(store->setProperty("instrumentNames", true));
            QQuickItem* name = item("scope_groupNameRx");
            QTRY_VERIFY(name && name->isVisible());
            QCOMPARE(name->property("topPadding").toDouble(), 0.0);
            const QPointF nameTop = name->mapToItem(box, QPointF(0, 0));
            QCOMPARE(qRound(nameTop.y()), 6);
            QCOMPARE(qRound(nameTop.x()), 6);
            QTRY_COMPARE(qRound(box->height() - inst->mapToItem(box, QPointF(0, inst->height())).y()), 6);
            QVERIFY(item("groupNameRx")->property("topPadding").toDouble() == 4.0);
            QVERIFY(store->setProperty("instrumentNames", names));
        }
        QVERIFY(inst->setProperty("keyed", true));
        QTRY_COMPARE(tx->opacity(), 1.0);
        QCOMPARE(rx->opacity(), 0.0);
        QVERIFY(inst->setProperty("keyed", false));
        QTRY_COMPARE(rx->opacity(), 1.0);
        auto* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
        auto* store = theme->property("store").value<QObject*>();
        const QString style = store->property("meterStyle").toString();
        QQuickItem* bar = row->findChild<QQuickItem*>(QStringLiteral("meterBar"));
        QVERIFY(bar != nullptr);
        for (const char* each : {"fine", "continuous", "band"}) {
            QVERIFY(store->setProperty("meterStyle", QString::fromLatin1(each)));
            QTRY_COMPARE(bar->property("undivided").toBool(), QByteArray(each) != "fine");
        }
        QVERIFY(store->setProperty("meterStyle", style));
    }
    // Folded too: its right edge on the right edge of the band scope.
    {
        QQuickItem* waterfall = item("waterfall");
        QVERIFY(waterfall != nullptr);
        QTRY_COMPARE(qRound(toggle->mapToScene(QPointF(toggle->width(), 0)).x()),
                     qRound(waterfall->mapToScene(QPointF(waterfall->width(), 0)).x()));
        QCOMPARE(qRound(strip->mapToScene(QPointF(strip->width(), 0)).x()),
                 qRound(waterfall->mapToScene(QPointF(waterfall->width(), 0)).x()));
    }
    // 8 px below the top edge of the window, folded and shown (13 Dec 2026).
    QCOMPARE(qRound(toggle->mapToScene(QPointF(0, 0)).y()), 8);

    // And back: the instruments leave the spectrum.
    QVERIFY(QMetaObject::invokeMethod(toggle, "clicked"));
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_VERIFY(!item("scopeInstrumentsBox")->isVisible());
    QVERIFY(item("beaconRow")->isVisible()); // Status stays in the column
    QVERIFY(line->isVisible());
    QCOMPARE(toggle->property("text").toString(), QStringLiteral("<"));
    QTRY_COMPARE(strip->width(), wide);
    // Shown again: at the right end of the strip, as before.
    QTRY_COMPARE(qRound(toggle->mapToScene(QPointF(toggle->width(), 0)).x()),
                 qRound(strip->mapToScene(QPointF(strip->width(), 0)).x()));
}

// Threshold, delay and anti-VOX in the Audio area; VOX on/off and roger peep as buttons
// under AF Mute / Mic Mute. Locked without transmitting.
void TstApp::mainWindowAudioMixer() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    QVERIFY(findIn<QObject>(window, QStringLiteral("voxBox")) == nullptr);
    QVERIFY(findIn<QObject>(window, QStringLiteral("voxThreshold")) != nullptr);
    QVERIFY(findIn<QObject>(window, QStringLiteral("antiVoxBox")) != nullptr);
    // Audio as a mixing console: gain vertical next to the VU, the VOX sliders vertical,
    // Delete under Save.
    {
        auto* gain = findItem(window->contentItem(), QStringLiteral("micGainSlider"));
        auto* vuItem = findItem(window->contentItem(), QStringLiteral("micVu"));
        auto* thr = findItem(window->contentItem(), QStringLiteral("voxThreshold"));
        auto* save = findItem(window->contentItem(), QStringLiteral("eqPresetSave"));
        auto* del = findItem(window->contentItem(), QStringLiteral("eqPresetDelete"));
        QVERIFY(gain && vuItem && thr && save && del);
        QCOMPARE(gain->property("orientation").toInt(), int(Qt::Vertical));
        QCOMPARE(thr->property("orientation").toInt(), int(Qt::Vertical));
        const QRectF g = gain->mapRectToScene(QRectF(0, 0, gain->width(), gain->height()));
        const QRectF v = vuItem->mapRectToScene(QRectF(0, 0, vuItem->width(), vuItem->height()));
        QVERIFY(v.right() <= g.left());
        if (std::abs(g.top() - v.top()) > 2.0) {
            qInfo() << "Regler" << g << "VU" << v;
        }
        QVERIFY(std::abs(g.top() - v.top()) <= 2.0);
        // Line between Low Cut and the first band as in LogRunner.
        auto* low = findItem(window->contentItem(), QStringLiteral("eqLowCut"));
        auto* divider = findItem(window->contentItem(), QStringLiteral("eqLowCutDivider"));
        auto* band0 = findItem(window->contentItem(), QStringLiteral("eqBand0"));
        QVERIFY(low && divider && band0);
        QCOMPARE(divider->width(), 1.0);
        const QRectF lo = low->mapRectToScene(QRectF(0, 0, low->width(), low->height()));
        const QRectF dv = divider->mapRectToScene(QRectF(0, 0, divider->width(), divider->height()));
        const QRectF b0 = band0->mapRectToScene(QRectF(0, 0, band0->width(), band0->height()));
        QVERIFY(lo.right() < dv.left() && dv.right() < b0.left());
        QVERIFY(dv.height() >= lo.height());
        const QRectF s = save->mapRectToScene(QRectF(0, 0, save->width(), save->height()));
        const QRectF d = del->mapRectToScene(QRectF(0, 0, del->width(), del->height()));
        // Name, Save, Delete in one row; the presets to the right of EQ.
        auto* name = findItem(window->contentItem(), QStringLiteral("eqPresetName"));
        auto* box = findItem(window->contentItem(), QStringLiteral("eqPresetBox"));
        auto* eq = findItem(window->contentItem(), QStringLiteral("eqButton"));
        QVERIFY(name && box && eq);
        const QRectF n = name->mapRectToScene(QRectF(0, 0, name->width(), name->height()));
        QVERIFY(std::abs(n.center().y() - s.center().y()) <= 1.0);
        QVERIFY(std::abs(d.center().y() - s.center().y()) <= 1.0);
        QVERIFY(n.right() <= s.left() && s.right() <= d.left());
        const QRectF b = box->mapRectToScene(QRectF(0, 0, box->width(), box->height()));
        const QRectF e = eq->mapRectToScene(QRectF(0, 0, eq->width(), eq->height()));
        QVERIFY(std::abs(b.center().y() - e.center().y()) <= 1.0);
        QVERIFY(e.right() <= b.left());
        // Monitor to the right of the preset selection, in the same row.
        auto* monitorButton = findItem(window->contentItem(), QStringLiteral("micMonitorButton"));
        QVERIFY(monitorButton != nullptr);
        const QRectF mo = monitorButton->mapRectToScene(QRectF(0, 0, monitorButton->width(), monitorButton->height()));
        QVERIFY(std::abs(mo.center().y() - b.center().y()) <= 1.0);
        QVERIFY(b.right() <= mo.left() && mo.left() - b.right() <= 7.0);
        QCOMPARE(monitorButton->property("text").toString(), QStringLiteral("Monitor"));
        // Mic NR under VU meter and gain, left-aligned with +20 dB.
        auto* nrButton = findItem(window->contentItem(), QStringLiteral("micNrButton"));
        auto* boostButton = findItem(window->contentItem(), QStringLiteral("micBoostButton"));
        QVERIFY(nrButton && boostButton);
        const QRectF nr = nrButton->mapRectToScene(QRectF(0, 0, nrButton->width(), nrButton->height()));
        const QRectF bo = boostButton->mapRectToScene(QRectF(0, 0, boostButton->width(), boostButton->height()));
        QVERIFY(nr.top() >= g.bottom() && nr.top() >= v.bottom());
        QVERIFY(std::abs(nr.left() - bo.left()) <= 1.0);
        QCOMPARE(nrButton->property("text").toString(), QStringLiteral("Mic NR"));
        // For viewing: STYXMTR_SHOT=<folder> stores an image of the Audio area.
        if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
            auto* section = findIn<QQuickItem>(window, QStringLiteral("audioSection"));
            QVERIFY(section != nullptr);
            section->setProperty("open", true);
            window->resize(1600, 1400); // everything visible without scrolling
            QTest::qWait(300);
            auto* panel = gain->parentItem();
            while (panel &&
                   !QString::fromLatin1(panel->metaObject()->className()).startsWith(QStringLiteral("AudioPanel"))) {
                panel = panel->parentItem();
            }
            QVERIFY(panel != nullptr);
            const QRectF p = panel->mapRectToScene(QRectF(0, 0, panel->width(), panel->height()));
            window->grabWindow()
                .copy(p.toRect().adjusted(-8, -24, 8, 8))
                .save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/audio.png"));
            if (auto* mmPanel = findItem(window->contentItem(), QStringLiteral("mmBeaconPanel"))) {
                auto* rig = findIn<QQuickItem>(window, QStringLiteral("rigControlsSection"));
                if (rig != nullptr) {
                    rig->setProperty("open", true);
                }
                mmPanel->setVisible(true);
                QTest::qWait(300);
                const QSharedPointer<QQuickItemGrabResult> grab = mmPanel->grabToImage();
                QVERIFY(grab);
                QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
                QVERIFY(ready.wait(3000));
                grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/mmbeacon.png"));
            }
            if (auto* keyer = findIn<QQuickItem>(window, QStringLiteral("voiceKeyer"))) {
                keyer->setVisible(true);
                QTest::qWait(200);
                const QSharedPointer<QQuickItemGrabResult> grab = keyer->grabToImage();
                QVERIFY(grab);
                QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
                QVERIFY(ready.wait(3000));
                grab->image().save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/voicekeyer.png"));
            }
            const QRectF w = waterfall->mapRectToScene(QRectF(0, 0, waterfall->width(), waterfall->height()));
            window->grabWindow()
                .copy(w.toRect())
                .save(qEnvironmentVariable("STYXMTR_SHOT") + QStringLiteral("/waterfall.png"));
            window->resize(1280, 800);
            QTest::qWait(100);
        }
        // Value via slider: writes into Transmit.
        QVERIFY(QMetaObject::invokeMethod(gain, "increase"));
        QVERIFY(QMetaObject::invokeMethod(gain, "moved"));
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->micGainDb(), 1.0, 2000);
        radio.transmit()->setMicGainDb(0.0);
    }
    {
        auto* af = findIn<QQuickItem>(window, QStringLiteral("afMuteButton"));
        auto* mic = findIn<QQuickItem>(window, QStringLiteral("micMuteButton"));
        auto* vox = findIn<QQuickItem>(window, QStringLiteral("voxButton"));
        auto* roger = findIn<QQuickItem>(window, QStringLiteral("rogerButton"));
        QVERIFY(af && mic && vox && roger);
        QCOMPARE(vox->x(), af->x());
        QCOMPARE(roger->x(), mic->x());
        QVERIFY(vox->mapToScene(QPointF()).y() > af->mapToScene(QPointF()).y());
        QCOMPARE(vox->y(), roger->y());
        QVERIFY(!vox->isEnabled()); // this test runs without transmitting
        // The VOX button in the Audio area switches together with the one in the side bar.
        QQuickItem* panelVox = findItem(window->contentItem(), QStringLiteral("voxPanelButton"));
        QVERIFY(panelVox != nullptr);
        QVERIFY(!panelVox->isEnabled());
        radio.transmit()->setVox(true);
        QTRY_VERIFY_WITH_TIMEOUT(vox->property("on").toBool() && panelVox->property("checked").toBool(), 2000);
        radio.transmit()->setVox(false);
        QTRY_VERIFY_WITH_TIMEOUT(!vox->property("on").toBool() && !panelVox->property("checked").toBool(), 2000);
    }
}

// EQ bands with the mouse wheel: one notch = 0.5 dB.
void TstApp::mainWindowEqWheel() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    {
        QQuickItem* band = findItem(window->contentItem(), QStringLiteral("eqBand3"));
        QVERIFY(band != nullptr);
        radio.transmit()->setEqGain(3, 0.0);
        const QPointF centre(band->width() / 2, band->height() / 2);
        QWheelEvent up(centre, band->mapToGlobal(centre), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                       Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(band, &up);
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->eqGains().at(3).toDouble(), 0.5, 2000);
        radio.transmit()->setEqGain(3, 0.0);
    }
}

// Tune: one button per signal, no TX tune check box and no selection any more.
void TstApp::mainWindowTuneButtons() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    for (const char* name : {"tuneSineButton", "tuneTwoToneButton", "tunePulseButton", "tuneNoiseButton",
                             "tuneSpeechButton", "txCalibrateButton", "txCalibrateApplyButton"}) {
        QVERIFY2(findItem(window->contentItem(), QString::fromLatin1(name)) != nullptr, name);
    }
    // Four columns: sine, two-tone and pulse, noise, TX offset calibration, each
    // stacked vertically. The 50 and 25 % sines are gone. The calibration
    // shows on QO-100 only.
    QTRY_COMPARE_WITH_TIMEOUT(mainWindow_->radio->band().value(QStringLiteral("band")).toString(),
                              QStringLiteral("qo100"), 10000);
    QQuickItem* tuneSection = findItem(window->contentItem(), QStringLiteral("tuneSection"));
    QVERIFY(tuneSection);
    const QVariant tuneWasOpen = tuneSection->property("open");
    tuneSection->setProperty("open", true);
    QTRY_VERIFY(findItem(window->contentItem(), QStringLiteral("txCalibrationGroup"))->isVisible());
    {
        const auto at = [&](const char* name) {
            QQuickItem* item = findItem(window->contentItem(), QString::fromLatin1(name));
            return item ? item->mapToScene(QPointF(0, 0)) : QPointF(-1, -1);
        };
        QVERIFY(!findItem(window->contentItem(), QStringLiteral("tuneSine50Button")));
        QVERIFY(!findItem(window->contentItem(), QStringLiteral("tuneSine25Button")));
        QCOMPARE(at("txCalibrateApplyButton").x(), at("txCalibrateButton").x());
        QVERIFY(at("txCalibrateButton").y() < at("txCalibrateApplyButton").y());
        // QTOC-Decode sits under Apply offset, switches the rig and is remembered.
        QCOMPARE(at("qtocDecodeBox").x(), at("txCalibrateApplyButton").x());
        QVERIFY(at("txCalibrateApplyButton").y() < at("qtocDecodeBox").y());
        QQuickItem* decodeBox = findItem(window->contentItem(), QStringLiteral("qtocDecodeBox"));
        QVERIFY(!decodeBox->property("checked").toBool());
        decodeBox->setProperty("checked", true);
        QVERIFY(QMetaObject::invokeMethod(decodeBox, "toggled"));
        QVERIFY(mainWindow_->radio->qtocDecode());
        QVERIFY(QSettings().value(QStringLiteral("tune/qtoc_decode")).toBool());
        decodeBox->setProperty("checked", false);
        QVERIFY(QMetaObject::invokeMethod(decodeBox, "toggled"));
        QVERIFY(!mainWindow_->radio->qtocDecode());
        QVERIFY(mainWindow_->radio->qtocHeard().isEmpty());
        QTRY_VERIFY2(
            at("txCalibrateButton").x() > at("tuneNoiseButton").x(),
            qPrintable(QStringLiteral("%1 %2").arg(at("txCalibrateButton").x()).arg(at("tuneNoiseButton").x())));
        QCOMPARE(at("txCalibrateButton").y(), at("tuneSineButton").y());
        QCOMPARE(at("tunePulseButton").x(), at("tuneTwoToneButton").x());
        QVERIFY(at("tuneTwoToneButton").x() > at("tuneSineButton").x());
        QCOMPARE(at("tuneSpeechButton").x(), at("tuneNoiseButton").x());
        QVERIFY(at("tuneNoiseButton").x() > at("tuneTwoToneButton").x());
        QCOMPARE(at("tuneTwoToneButton").y(), at("tuneSineButton").y());
        // A heading above each group, left-aligned with it.
        for (const auto& [heading, below] :
             std::vector<std::pair<const char*, const char*>>{{"tunePowerHeading", "tunePowerSlider"},
                                                              {"tuneSignalsHeading", "tuneSineButton"},
                                                              {"txCalibrationHeading", "txCalibrateButton"}}) {
            QVERIFY2(at(heading).y() < at(below).y(), heading);
            QCOMPARE(at(heading).x(), at(below).x());
        }
        QCOMPARE(findItem(window->contentItem(), QStringLiteral("txCalibrateButton"))->property("text").toString(),
                 QStringLiteral("QTOC"));
    }
    tuneSection->setProperty("open", tuneWasOpen);
    // One fixed width for all signal buttons; it does not grow with the window.
    {
        QQuickItem* section = findItem(window->contentItem(), QStringLiteral("tuneSection"));
        QVERIFY(section != nullptr);
        const QVariant wasOpen = section->property("open");
        section->setProperty("open", true);
        QTRY_VERIFY(findItem(window->contentItem(), QStringLiteral("tuneSineButton"))->isVisible());
        const auto widthOf = [&](const char* name) {
            QQuickItem* item = findItem(window->contentItem(), QString::fromLatin1(name));
            return item ? item->width() : -1.0;
        };
        const qreal width = widthOf("tuneSineButton");
        QVERIFY(width >= 96);
        for (const char* name : {"tuneTwoToneButton", "tunePulseButton", "tuneNoiseButton", "tuneSpeechButton",
                                 "txCalibrateButton", "txCalibrateApplyButton"}) {
            QCOMPARE(widthOf(name), width);
        }
        // Widen the Tune row itself (in the offscreen test the window does not pass
        // a new width on to the main column).
        QQuickItem* row = findItem(window->contentItem(), QStringLiteral("tuneSineButton"))->parentItem()->parentItem();
        QVERIFY(row != nullptr);
        const qreal oldWidth = row->width();
        row->setWidth(oldWidth + 300);
        QTest::qWait(100); // let the layout follow
        QCOMPARE(widthOf("tuneSineButton"), width);
        QCOMPARE(widthOf("tuneSpeechButton"), width);
        row->setWidth(oldWidth);
        section->setProperty("open", wasOpen);
    }
    QVERIFY(findItem(window->contentItem(), QStringLiteral("tuneSweepButton")) == nullptr); // removed again
    // TX offset calibration: nothing to apply before a result; a start either
    // runs (then it is aborted) or comes back with a reason, and the row says so.
    {
        app::Radio& radio = *mainWindow_->radio;
        QQuickItem* section = findItem(window->contentItem(), QStringLiteral("tuneSection"));
        QVERIFY(section != nullptr);
        const QVariant wasOpen = section->property("open");
        section->setProperty("open", true);
        QQuickItem* apply = findItem(window->contentItem(), QStringLiteral("txCalibrateApplyButton"));
        QQuickItem* status = findItem(window->contentItem(), QStringLiteral("txCalibrationStatus"));
        QVERIFY(apply && status);
        QVERIFY(!apply->isEnabled());
        // Before a run the state line asks to turn Tune-PWR down.
        if (!radio.txCalibration().value(QStringLiteral("done")).toBool()) {
            QVERIFY2(status->property("text").toString().contains(QStringLiteral("Tune-PWR")),
                     qPrintable(status->property("text").toString()));
        }
        QQuickItem* calHeading = findItem(window->contentItem(), QStringLiteral("txCalibrationHeading"));
        QVERIFY(calHeading);
        const qreal calHeadingX = calHeading->mapToScene({0, 0}).x();
        // QTOC switches RIT off, XIT stays on (also across USB-D); the offset
        // compensation stays on.
        const bool offsetWas = radio.txOffsetOn();
        const int offsetHzWas = radio.txOffsetHz();
        radio.setTxOffsetHz(123);
        radio.setTxOffsetOn(true);
        const QString modeWas = radio.mode();
        radio.setMode(QStringLiteral("USB"));
        QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
        radio.setVfo(QStringLiteral("rit"), true);
        radio.setVfo(QStringLiteral("xit"), true);
        if (radio.rx().contains(QStringLiteral("nr_mode"))) {
            radio.setRx(QStringLiteral("nr_mode"), QStringLiteral("omlsa"));
            QTRY_COMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("omlsa"));
        }
        QTRY_VERIFY(radio.vfo().value(QStringLiteral("rit")).toBool());
        QTRY_VERIFY(radio.vfo().value(QStringLiteral("xit")).toBool());
        radio.startTxCalibration();
        // While the run is going (the switching is synchronous, setting back
        // waits for the end); a run refused at once sets back straight away.
        if (radio.txCalibration().value(QStringLiteral("running")).toBool()) {
            QVERIFY(!radio.vfo().value(QStringLiteral("rit")).toBool());
            QVERIFY(radio.vfo().value(QStringLiteral("xit")).toBool());
            QCOMPARE(radio.mode(), QStringLiteral("USB-D"));
            if (radio.rx().contains(QStringLiteral("nr_mode"))) {
                QCOMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("off"));
            }
        }
        QVERIFY(radio.txOffsetOn());
        QCOMPARE(radio.txOffsetHz(), 123);
        if (radio.txCalibration().value(QStringLiteral("running")).toBool()) {
            radio.abortTxCalibration();
            QTRY_VERIFY_WITH_TIMEOUT(!radio.txCalibration().value(QStringLiteral("running")).toBool(), 15000);
        }
        QVERIFY(!radio.txCalibration().value(QStringLiteral("ok")).toBool());
        QVERIFY(!radio.txCalibration().value(QStringLiteral("reason")).toString().isEmpty());
        // At the end everything QTOC switched is back as it was.
        QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
        QTRY_VERIFY(radio.vfo().value(QStringLiteral("rit")).toBool());
        QTRY_VERIFY(radio.vfo().value(QStringLiteral("xit")).toBool());
        if (radio.rx().contains(QStringLiteral("nr_mode"))) {
            QTRY_COMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("omlsa"));
            radio.setRx(QStringLiteral("nr_mode"), QStringLiteral("off"));
        }
        radio.setVfo(QStringLiteral("rit"), false);
        radio.setVfo(QStringLiteral("xit"), false);
        QTRY_VERIFY(status->isVisible());
        // The groups do not move when the state line fills.
        QCOMPARE(calHeading->mapToScene({0, 0}).x(), calHeadingX);
        QVERIFY(!apply->isEnabled());
        QVERIFY(!radio.transmit()->settings().value(QStringLiteral("tx_tune")).toBool());
        radio.setTxOffsetHz(offsetHzWas);
        radio.setTxOffsetOn(offsetWas);
        radio.setMode(modeWas);

        // The callsign: checked, stored, cleared again. Without one, QTOC asks
        // in the state line instead of starting.
        QVERIFY(!radio.setStationCallsign(QStringLiteral("D")).isEmpty());
        QVERIFY(!radio.setStationCallsign(QStringLiteral("DL1EGL_X")).isEmpty());
        QVERIFY(!radio.setStationCallsign(QStringLiteral("DL1EGL/P/MM")).isEmpty()); // eleven
        QVERIFY(radio.setStationCallsign(QStringLiteral(" dl1egl/p ")).isEmpty());
        QCOMPARE(radio.stationCallsign(), QStringLiteral("DL1EGL/P"));
        QCOMPARE(radio.txCallsign(), QStringLiteral("DL1EGL/P"));
        QVERIFY(radio.setStationCallsign(QString()).isEmpty());
        QVERIFY(radio.stationCallsign().isEmpty());
        if (radio.txCallsign().isEmpty()) {
            QQuickItem* qtoc = findItem(window->contentItem(), QStringLiteral("txCalibrateButton"));
            QQuickItem* ask = findItem(window->contentItem(), QStringLiteral("txCalibrationCallsignRow"));
            QVERIFY(qtoc && ask);
            QVERIFY(!ask->isVisible());
            if (qtoc->isEnabled()) {
                QMetaObject::invokeMethod(qtoc, "clicked");
                if (radio.beacon().value(QStringLiteral("locked")).toBool()) {
                    QTRY_VERIFY(ask->isVisible());
                    QVERIFY(!status->isVisible());
                } else {
                    // Without a locked beacon QTOC only says so.
                    QVERIFY(!ask->isVisible());
                    QTRY_VERIFY(status->property("text").toString().startsWith(QStringLiteral("QTOC startet erst")));
                }
                QVERIFY(!radio.txCalibration().value(QStringLiteral("running")).toBool());
            }
        }
        // The state line beside QTOC: two lines of about half the sentence each,
        // centred on the QTOC button rather than on the whole column.
        {
            QQuickItem* group = findItem(window->contentItem(), QStringLiteral("txCalibrationGroup"));
            QQuickItem* qtoc = findItem(window->contentItem(), QStringLiteral("txCalibrateButton"));
            QVERIFY(group && group->parentItem() && qtoc);
            QQuickItem* panel = group->parentItem();
            const bool correctionWas = radio.beaconCorrection();
            radio.setBeaconCorrection(false);
            panel->setProperty("beaconHint", true);
            if (group->isVisible()) {
                QTRY_VERIFY2(
                    status->property("text").toString().startsWith(QStringLiteral("QTOC braucht die Bakenkorrektur")),
                    qPrintable(status->property("text").toString()));
                const QStringList lines = status->property("text").toString().split(QLatin1Char('\n'));
                QCOMPARE(lines.size(), 2);
                QVERIFY2(std::abs(lines[0].size() - lines[1].size()) < lines[0].size() / 2,
                         qPrintable(lines.join(QStringLiteral(" | "))));
                QTRY_VERIFY(status->height() > 0);
                const qreal buttonMid = qtoc->mapToScene({0, qtoc->height() / 2}).y();
                const qreal statusMid = status->mapToScene({0, status->height() / 2}).y();
                // Two lines stand centred on the button; where the line is narrow and
                // wraps further (the Mac font in a 1280 px window), it may rise at most
                // 3 above the button and grows downwards.
                if (status->property("lineCount").toInt() <= 2) {
                    QVERIFY2(std::abs(buttonMid - statusMid) < 3.0, qPrintable(QString::number(statusMid - buttonMid)));
                } else {
                    const qreal rise = qtoc->mapToScene({0, 0}).y() - status->mapToScene({0, 0}).y();
                    QVERIFY2(rise >= 0.0 && rise <= 3.0, qPrintable(QString::number(rise)));
                }
                if (const QString shot = qEnvironmentVariable("QTOC_SHOT"); !shot.isEmpty()) {
                    window->grabWindow().save(shot);
                }
            }
            panel->setProperty("beaconHint", false);
            radio.setBeaconCorrection(correctionWas);
        }
        // Off QO-100 the calibration group is hidden, the others stay on the left.
        {
            QQuickItem* group = findItem(window->contentItem(), QStringLiteral("txCalibrationGroup"));
            QVERIFY(group);
            QVERIFY(group->isVisible());
            const double qoHz = radio.frequencyHz();
            radio.setFrequency(145'500'000.0);
            QTest::qWait(300);
            if (radio.band().value(QStringLiteral("band")).toString() != QLatin1String("qo100")) {
                QTRY_VERIFY(!group->isVisible());
                radio.setFrequency(qoHz);
                QTRY_COMPARE(radio.band().value(QStringLiteral("band")).toString(), QStringLiteral("qo100"));
                QTRY_VERIFY(group->isVisible());
            } else {
                qInfo("no 2 m band in this setup: hiding not checked");
            }
        }
        section->setProperty("open", wasOpen);
    }
    QVERIFY(findIn<QObject>(window, QStringLiteral("tuneBox")) == nullptr);
    // Tune PWR shows dBm instead of percent. Here without TX enable: the transmit branch
    // delivers no scale, so the display stays at percent. The scale (power_min_dbm) is
    // checked by powerMaxSetsTheTop with TX enable.
    {
        QQuickItem* tunePower = findItem(window->contentItem(), QStringLiteral("tunePowerSlider"));
        QVERIFY(tunePower != nullptr);
        const auto valueLabel = [tunePower] {
            for (QQuickItem* child : tunePower->childItems()) {
                const QString text = child->property("text").toString();
                if (text.endsWith(QStringLiteral(" dBm")) || text.endsWith(QStringLiteral("%"))) {
                    return text;
                }
            }
            return QString();
        };
        QVERIFY2(valueLabel().endsWith(QStringLiteral("%")), qPrintable(valueLabel()));
        // With a scale the display calculates like the rig, linear in dB:
        // 50 % between -37 and -20 dBm is -28.5 dBm.
        QVariantMap scale;
        scale.insert(QStringLiteral("power_min_dbm"), -37.0);
        scale.insert(QStringLiteral("power_max_dbm"), -20.0);
        QVERIFY(tunePower->setProperty("meter", scale));
        QJSValue toText = tunePower->property("valueText").value<QJSValue>();
        QVERIFY(toText.isCallable());
        const QString half = toText.call({QJSValue(50)}).toString();
        QVERIFY2(half.startsWith(QStringLiteral("-28")) || half.startsWith(QStringLiteral("−28")), qPrintable(half));
        QVERIFY2(half.endsWith(QStringLiteral("5 dBm")), qPrintable(half));
        QTRY_VERIFY2_WITH_TIMEOUT(valueLabel().endsWith(QStringLiteral(" dBm")), qPrintable(valueLabel()), 2000);
    }
}

// Power under Transmit likewise in dBm: 50 % between -37 and 0 dBm is -18.5 dBm;
// without a scale percent.
void TstApp::mainWindowPowerInDbm() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    {
        QQuickItem* rfPower = findItem(window->contentItem(), QStringLiteral("rfPowerSlider"));
        QVERIFY(rfPower != nullptr);
        QVERIFY(rfPower->property("valueText").isNull() ||
                !rfPower->property("valueText").value<QJSValue>().isCallable());
        QVariantMap scale;
        scale.insert(QStringLiteral("power_min_dbm"), -37.0);
        scale.insert(QStringLiteral("power_max_dbm"), 0.0);
        QVERIFY(rfPower->setProperty("meter", scale));
        QJSValue toText = rfPower->property("valueText").value<QJSValue>();
        QVERIFY(toText.isCallable());
        const QString half = toText.call({QJSValue(50)}).toString();
        QVERIFY2(half.contains(QStringLiteral("18")) && half.endsWith(QStringLiteral("5 dBm")), qPrintable(half));
        QVERIFY2(half.startsWith(QStringLiteral("-")) || half.startsWith(QStringLiteral("−")), qPrintable(half));
    }
}

void TstApp::mainWindowVfoRow() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto* vfoA = findIn<QObject>(window, QStringLiteral("vfoA"));
    QVERIFY(vfoA != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(vfoA->property("checked").toBool(), 3000);
    QCOMPARE(radio.band().value(QStringLiteral("band")).toString(), QStringLiteral("qo100"));
    QVERIFY(findIn<QObject>(window, QStringLiteral("autoVfoButton"))->property("enabled").toBool());
    radio.setVfo(QStringLiteral("rit"), true);
    QTRY_VERIFY_WITH_TIMEOUT(findIn<QObject>(window, QStringLiteral("ritBox"))->property("checked").toBool(), 3000);
    // RIT and XIT are fine tuning: always 10 Hz, even with a coarse tuning step.
    {
        auto* vfoBlock = findIn<QObject>(window, QStringLiteral("vfoBlock"));
        QVERIFY(vfoBlock != nullptr);
        const int stepBefore = radio.stepHz();
        radio.setStepHz(1000);
        QCOMPARE(vfoBlock->property("step").toInt(), 10);
        radio.setStepHz(stepBefore);
    }
    // A long click on RIT/XIT sets the offset to 0 Hz, the switch position stays.
    for (const auto& [box, key, on] :
         {std::tuple{"ritBox", "rit_offset", "rit"}, std::tuple{"xitBox", "xit_offset", "xit"}}) {
        radio.setVfo(QString::fromLatin1(on), true);
        radio.setVfo(QString::fromLatin1(key), 300);
        QTRY_COMPARE_WITH_TIMEOUT(radio.vfo().value(QString::fromLatin1(key)).toInt(), 300, 3000);
        auto* button = findIn<QQuickItem>(window, QString::fromLatin1(box));
        QVERIFY(button != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(button->property("checked").toBool(), 3000);
        const QPoint centre = button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, centre);
        QTest::qWait(1200);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, centre);
        QTRY_COMPARE_WITH_TIMEOUT(radio.vfo().value(QString::fromLatin1(key)).toInt(), 0, 3000);
        QTest::qWait(200);
        QVERIFY2(radio.vfo().value(QString::fromLatin1(on)).toBool(), on); // not switched off
        if (QString::fromLatin1(on) == QStringLiteral("xit")) {
            radio.setVfo(QStringLiteral("xit"), false);
        }
    }
    // The large frequency display names the VFO before the digits and, in split,
    // its role after them (requested by the author, 18 Dec 2026).
    auto* vfoLabel = findIn<QQuickItem>(window, QStringLiteral("frequencyVfoLabel"));
    auto* roleLabel = findIn<QQuickItem>(window, QStringLiteral("frequencyRoleLabel"));
    QVERIFY(vfoLabel && roleLabel);
    QTRY_COMPARE(vfoLabel->property("text").toString(), QStringLiteral("VFO A"));
    // Where the digits start: A and B and split do not move them (the display
    // jumped left and right, reported 18 Dec 2026).
    const auto digitsX = [&] { return vfoLabel->mapToScene(QPointF(vfoLabel->width(), 0)).x(); };
    QTRY_VERIFY(vfoLabel->width() > 0);
    const double digitsAtA = digitsX();
    // The label itself does not move either: the fixed font makes "VFO A" and
    // "VFO B" equally wide (reported 19 Dec 2026).
    const double textAtA = vfoLabel->property("contentWidth").toDouble();
    radio.setVfo(QStringLiteral("vfo_b"));
    QTRY_VERIFY_WITH_TIMEOUT(findIn<QObject>(window, QStringLiteral("vfoB"))->property("checked").toBool(), 3000);
    // Markers like LogRunner: letter of the active VFO, in split the TX line of the other.
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->property("vfoName").toString(), QStringLiteral("B"), 3000);
    QCOMPARE(waterfall->property("splitHz").toDouble(), 0.0);
    QTRY_COMPARE(vfoLabel->property("text").toString(), QStringLiteral("VFO B"));
    QVERIFY(vfoLabel->isVisible());
    QVERIFY(roleLabel->isVisible()); // the place stays reserved, empty
    QCOMPARE(roleLabel->property("text").toString(), QString());
    QCOMPARE(roleLabel->width(), vfoLabel->width());
    QTest::qWait(100);
    QCOMPARE(digitsX(), digitsAtA);
    // Within a pixel: on macOS the fixed font sets "B" 0.27 px narrower than "A"
    // (b12 build, 19 Dec 2026), which nobody sees.
    QVERIFY2(std::abs(vfoLabel->property("contentWidth").toDouble() - textAtA) < 1.0,
             qPrintable(QStringLiteral("%1 / %2").arg(vfoLabel->property("contentWidth").toDouble()).arg(textAtA)));
    radio.setVfo(QStringLiteral("split"), true);
    QTRY_VERIFY_WITH_TIMEOUT(waterfall->property("splitHz").toDouble() > 0.0, 3000);
    QCOMPARE(waterfall->property("splitName").toString(), QStringLiteral("A"));
    QTRY_COMPARE(roleLabel->property("text").toString(), QStringLiteral("RX"));
    QTest::qWait(100);
    QCOMPARE(digitsX(), digitsAtA);
    // On air in split the display shows the transmitting VFO with "TX" and is not
    // tuned; without split nothing changes (reported 18 Dec 2026). Transmitting is
    // locked in this test, so the function the display uses is asked directly.
    {
        const auto view = [&](bool onAir) {
            QVariant out;
            const bool called = QMetaObject::invokeMethod(window, "frequencyView", Q_RETURN_ARG(QVariant, out),
                                                          Q_ARG(QVariant, radio.vfo()), Q_ARG(QVariant, onAir),
                                                          Q_ARG(QVariant, radio.frequencyHz()));
            return called ? (out.canConvert<QJSValue>() ? out.value<QJSValue>().toVariant().toMap() : out.toMap())
                          : QVariantMap();
        };
        const QVariantMap rx = view(false);
        QVERIFY(!rx.isEmpty());
        QCOMPARE(rx.value(QStringLiteral("vfoLabel")).toString(), QStringLiteral("VFO B"));
        QCOMPARE(rx.value(QStringLiteral("roleLabel")).toString(), QStringLiteral("RX"));
        QCOMPARE(rx.value(QStringLiteral("hz")).toDouble(), radio.frequencyHz());
        QVERIFY(rx.value(QStringLiteral("tunable")).toBool());
        const QVariantMap tx = view(true);
        QCOMPARE(tx.value(QStringLiteral("vfoLabel")).toString(), QStringLiteral("VFO A"));
        QCOMPARE(tx.value(QStringLiteral("roleLabel")).toString(), QStringLiteral("TX"));
        QCOMPARE(tx.value(QStringLiteral("hz")).toDouble(), radio.vfo().value(QStringLiteral("freq_a_hz")).toDouble());
        QCOMPARE(tx.value(QStringLiteral("hz")).toDouble(), waterfall->property("splitHz").toDouble());
        QVERIFY(!tx.value(QStringLiteral("tunable")).toBool());
    }
    // Left of the digits and right of them, on one baseline.
    {
        auto* display = findIn<QQuickItem>(window, QStringLiteral("frequency"));
        const auto x = [](QQuickItem* i) { return i->mapToScene(QPointF()).x(); };
        const auto base = [](QQuickItem* i) {
            return i->mapToScene(QPointF(0, i->property("baselineOffset").toDouble())).y();
        };
        // The row places the label once it is visible: wait for it.
        QTRY_VERIFY2(x(vfoLabel) < x(roleLabel),
                     qPrintable(QStringLiteral("%1 %2").arg(x(vfoLabel)).arg(x(roleLabel))));
        // Within a pixel: macOS rounds the text widths differently (996 / 997 px, b12).
        QTRY_VERIFY2(
            std::abs((x(roleLabel) + roleLabel->width()) - (x(display) + display->width())) <= 1.0,
            qPrintable(
                QStringLiteral("%1 / %2").arg(x(roleLabel) + roleLabel->width()).arg(x(display) + display->width())));
        QVERIFY(std::abs(base(vfoLabel) - base(roleLabel)) <= 0.5);
    }
    radio.setVfo(QStringLiteral("split"), false);
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->property("splitHz").toDouble(), 0.0, 3000);
    QTRY_COMPARE(roleLabel->property("text").toString(), QString());
    {
        QVariant out;
        QVERIFY(QMetaObject::invokeMethod(window, "frequencyView", Q_RETURN_ARG(QVariant, out),
                                          Q_ARG(QVariant, radio.vfo()), Q_ARG(QVariant, true),
                                          Q_ARG(QVariant, radio.frequencyHz())));
        const QVariantMap onAir = out.canConvert<QJSValue>() ? out.value<QJSValue>().toVariant().toMap() : out.toMap();
        QCOMPARE(onAir.value(QStringLiteral("vfoLabel")).toString(), QStringLiteral("VFO B"));
        QCOMPARE(onAir.value(QStringLiteral("roleLabel")).toString(), QString());
        QVERIFY(onAir.value(QStringLiteral("tunable")).toBool());
    }
    radio.setFrequency(144'300'000.0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.band().value(QStringLiteral("band")).toString(), QStringLiteral("2m"), 3000);
    // Beacon sync and MM beacon only on QO-100. What the MM receiver has read stays in
    // multimedia_beacon after leaving the band; that alone kept the MM beacon button
    // on 2 m (reported 12 Dec 2026).
    QTRY_VERIFY_WITH_TIMEOUT(radio.multimedia().contains(QStringLiteral("qo100")) &&
                                 !radio.multimedia().value(QStringLiteral("qo100")).toBool(),
                             10000);
    {
        const auto shown = [&] {
            QStringList out;
            for (const char* row : {"panelRow1", "panelRow2"}) {
                if (QQuickItem* grid = findItem(window->contentItem(), QString::fromLatin1(row))) {
                    for (QQuickItem* child : grid->childItems()) {
                        if (child->objectName() == QLatin1String("sectionButton")) {
                            out << child->property("text").toString();
                        }
                    }
                }
            }
            return out;
        };
        QTRY_VERIFY2_WITH_TIMEOUT(!shown().contains(QStringLiteral("MM beacon")) &&
                                      !shown().contains(QStringLiteral("Beacon sync")),
                                  qPrintable(shown().join(QLatin1Char(','))), 3000);
        QVERIFY(shown().contains(QStringLiteral("Detail")));
    }
}

// Band plans of the direct bands: without gaps, ascending, within the band limits, only
// known modes. On 2 m the strip shows the plan.
void TstApp::mainWindowBandPlans() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    {
        const QStringList kinds{QStringLiteral("cw"),     QStringLiteral("digital"), QStringLiteral("phone"),
                                QStringLiteral("beacon"), QStringLiteral("fm"),      QStringLiteral("sat"),
                                QStringLiteral("other")};
        for (const bands::DirectBand& band : bands::directBands()) {
            const QVariantList plan = mainWindow_->radio->bandPlan(QString::fromStdString(band.key));
            QVERIFY2(!plan.isEmpty(), band.key.c_str());
            double previous = -1.0;
            for (const QVariant& piece : plan) {
                const QVariantList p = piece.toList();
                QCOMPARE(p.size(), 4);
                const double low = p[0].toDouble();
                const double high = p[1].toDouble();
                QVERIFY2(low < high, band.key.c_str());
                QVERIFY2(previous < 0 || low == previous, band.key.c_str()); // without gaps
                QVERIFY2(low >= double(band.lowHz) && high <= double(band.highHz), band.key.c_str());
                QVERIFY2(kinds.contains(p[2].toString()), qPrintable(p[2].toString()));
                previous = high;
            }
        }
        auto* strip = findIn<QQuickItem>(window, QStringLiteral("bandplanStrip"));
        QVERIFY(strip != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(
            strip->isVisible() && waterfall->lowHz() < 144'300'000.0 && waterfall->highHz() > 144'300'000.0, 3000);
        // The piece below 144.300 MHz is SSB.
        bool ssb = false;
        for (QQuickItem* piece : strip->childItems()) {
            const QVariantList data = piece->property("modelData").toList();
            if (piece->isVisible() && data.value(3).toString() == QStringLiteral("SSB")) {
                const double x = waterfall->xOf(144'300'000.0);
                ssb = piece->x() <= x && x <= piece->x() + piece->width();
            }
        }
        QVERIFY2(ssb, "kein SSB-Stueck unter 144,300 MHz");
        if (const QString shot = qEnvironmentVariable("STYXMTR_LAYOUTSHOT"); !shot.isEmpty()) {
            QTest::qWait(500);
            window->grabWindow().save(QString(shot).replace(QStringLiteral(".png"), QStringLiteral("_2m.png")));
        }
    }
    QVERIFY(!findIn<QObject>(window, QStringLiteral("autoVfoButton"))->property("enabled").toBool());
    const QImage image = window->grabWindow();
    QVERIFY(!image.isNull());
}

// The designs and the settings window: switching without warnings.
void TstApp::mainWindowScaleInSAndWaveform() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    auto& engine = *mainWindow_->engine;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto& theme = mainWindow_->theme;
    auto& shots = mainWindow_->shots;
    auto& settings = mainWindow_->settings;
    theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme != nullptr);
    shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    settings = findIn<QObject>(window, QStringLiteral("settingsDialog"));
    QVERIFY(settings != nullptr);
    radio.setFrequency(qo100::beaconMiddle().downlinkHz + 50'000.0);
    // Unit and peaks (like LogRunner's scopeScale.js): with the beacon locked the scale is
    // in S, and the peaks arrive with every pass.
    radio.setScope(QStringLiteral("scope_peaks"), QStringLiteral("5"));
    QTRY_VERIFY_WITH_TIMEOUT(radio.beacon().value(QStringLiteral("locked")).toBool(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.sweepPeaks().isEmpty(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(radio.sweepS9BelowDb()), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->property("unit").toString(), QStringLiteral("s"), 3000);
    // Detail view with AF waveform: the time base goes out with the request and comes back
    // with the image.
    radio.setWaveDivMs(30);
    radio.setViewsWanted(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(!radio.detailView().value(QStringLiteral("audio_wave")).toByteArray().isEmpty(), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.detailView().value(QStringLiteral("wave_div_ms")).toInt(), 30, 3000);
    radio.setViewsWanted(false, false);
    QVERIFY(radio.detailView().isEmpty());
}

// The S9 line can be grabbed: dragging it up spreads the scale around the
// fixed bottom edge, a click on it does not tune, a double click resets.
void TstApp::mainWindowDragS9Line() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto* tip = findIn<QObject>(window, QStringLiteral("pointerFrequency"));
    QVERIFY(tip);
    const auto scope = [&](const char* key) { return radio.scope().value(QLatin1String(key)).toDouble(); };
    radio.setScope(QStringLiteral("scope_ref"), 0);
    radio.setScope(QStringLiteral("scope_range"), 60);
    QTRY_COMPARE_WITH_TIMEOUT(scope("scope_range"), 60.0, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(waterfall->s9Y()) && waterfall->s9Y() > 20.0, 5000);
    const double frequency = radio.frequencyHz();
    const double x = waterfall->width() * 0.6;
    const auto at = [&](double y) { return waterfall->mapToScene(QPointF(x, y)).toPoint(); };
    // Over the line the pointer says what dragging does.
    // It moves as long as the level settles, so the pointer has to follow it.
    const auto overLine = [&] {
        QTest::mouseMove(window, at(waterfall->s9Y()));
        return tip->property("text").toString().startsWith(QStringLiteral("S9"));
    };
    QTRY_VERIFY_WITH_TIMEOUT(overLine(), 5000);
    // Up by a third of its height: the range shrinks, the bottom edge stays.
    const double line = std::round(waterfall->s9Y());
    const double target = std::round(line * 2.0 / 3.0);
    const double bottomBefore = -scope("scope_ref") - scope("scope_range");
    QTest::mousePress(window, Qt::LeftButton, {}, at(line));
    const QVariantMap wanted = waterfall->s9Drag(target, false, waterfall->s9BelowDb(), 0.0, 60.0);
    for (int i = 1; i <= 4; ++i) {
        QTest::mouseMove(window, at(line + (target - line) * i / 4.0));
        QTest::qWait(30);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, at(target));
    QTRY_COMPARE_WITH_TIMEOUT(scope("scope_range"), wanted.value(QStringLiteral("range")).toDouble(), 3000);
    QTRY_COMPARE_WITH_TIMEOUT(scope("scope_ref"), wanted.value(QStringLiteral("ref")).toDouble(), 3000);
    QVERIFY(scope("scope_range") < 60.0);
    QVERIFY(std::abs(-scope("scope_ref") - scope("scope_range") - bottomBefore) <= 1.0);
    QCOMPARE(radio.frequencyHz(), frequency); // grabbing is not tuning
    // Double click on the line: back to 0 dB and 60 dB.
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(waterfall->s9Y()) && std::abs(waterfall->s9Y() - target) <= 6.0, 3000);
    QTest::mouseDClick(window, Qt::LeftButton, {}, at(std::round(waterfall->s9Y())));
    QTRY_COMPARE_WITH_TIMEOUT(scope("scope_range"), 60.0, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(scope("scope_ref"), 0.0, 3000);
    QCOMPARE(radio.frequencyHz(), frequency);
    QTest::mouseMove(window, QPoint(2, 2)); // away again
}

// Anchored (VFO line dragged in the detail view), a signal stays in its place although
// the data arrive around a VFO that has moved: curve and waterfall alike.
void TstApp::traceAnchored() {
    app::TraceItem trace;
    trace.setProperty("split", 0.5);
    trace.setProperty("widthHz", 200.0); // 1 Hz per value and pixel
    trace.setSize(QSizeF(200, 200));
    const auto feed = [&](int number, double centre) {
        QByteArray points(200, char(0));
        points[100 + int(1000.0 - centre)] = char(-1); // the signal sits at 1000 Hz
        trace.setProperty("centerHz", centre);
        trace.setFrame(double(number));
        trace.setPoints(points);
        QCoreApplication::processEvents();
    };
    for (int i = 0; i < 40; ++i) {
        feed(i, 1000.0);
    }
    for (int i = 40; i < 60; ++i) {
        feed(i, 1030.0);
    }
    const auto draw = [&] {
        QImage canvas(200, 200, QImage::Format_RGB32);
        QPainter painter(&canvas);
        trace.paint(&painter);
        return canvas;
    };
    const auto bright = [](const QImage& image, int x, int y) { return image.pixel(x, y) != image.pixel(20, y); };
    QImage image = draw(); // as always: around the VFO, the signal jumps
    QVERIFY(bright(image, 70, 105) && !bright(image, 100, 105));
    QVERIFY(bright(image, 100, 130));
    trace.setProperty("anchorHz", 1000.0);
    image = draw();
    QVERIFY(bright(image, 100, 105) && !bright(image, 70, 105)); // new rows
    QVERIFY(bright(image, 100, 130)); // old rows
    QVERIFY(bright(image, 100, 50) && !bright(image, 70, 50)); // curve
}

// The VFO line can be dragged in FIX: the frequency follows, a press without
// movement stays a click, and in CENT, in RADE and with the VFO lock nothing is grabbed.
void TstApp::mainWindowDragVfoLine() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    app::WaterfallItem* waterfall = mainWindow_->waterfall;
    auto* grab = findIn<QObject>(window, QStringLiteral("vfoGrab"));
    QVERIFY(grab);
    const double before = radio.frequencyHz();
    const QString modeBefore = radio.mode();
    const QVariant scopeBefore = radio.scope().value(QStringLiteral("scope_mode"));
    radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("fixed"));
    radio.setMode(QStringLiteral("USB"));
    QTRY_VERIFY_WITH_TIMEOUT(waterfall->hzAt(waterfall->width()) > waterfall->hzAt(0), 5000);
    const double low = waterfall->hzAt(0);
    const double perPixel = (waterfall->hzAt(waterfall->width()) - low) / waterfall->width();
    const double start = std::round(low + perPixel * std::round(waterfall->width() * 0.4));
    const double y = waterfall->height() * 0.75; // in the waterfall, away from the S9 line
    const double x = std::round((start - low) / perPixel);
    const auto at = [&](double px) { return waterfall->mapToScene(QPointF(px, y)).toPoint(); };
    const auto drag = [&](double by) {
        QTest::mouseMove(window, at(x));
        QTest::mousePress(window, Qt::LeftButton, {}, at(x));
        for (int i = 1; i <= 4; ++i) {
            QTest::mouseMove(window, at(x + by * i / 4.0));
            QTest::qWait(30);
        }
    };
    const auto release = [&](double by) { QTest::mouseRelease(window, Qt::LeftButton, {}, at(x + by)); };
    radio.setFrequency(start);
    QTRY_COMPARE(radio.frequencyHz(), start);

    // Dragging: the line stays under the pointer and follows before the button is
    // released, on the grid of the large frequency display, not the step under Darstellung.
    auto* store =
        mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme")->property("store").value<QObject*>();
    const QVariant pointerStep = store->property("pointerStep");
    const int stepBefore = radio.stepHz();
    store->setProperty("pointerStep", 100'000);
    radio.setStepHz(100);
    const auto lineAt = [&] { return (waterfall->vfoHz() - low) / perPixel; };
    drag(100);
    QVERIFY(grab->property("active").toBool());
    const double reach = 2.0 + 100 / perPixel;
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(lineAt() - (x + 100)) <= reach, 3000);
    release(100);
    store->setProperty("pointerStep", pointerStep);
    radio.setStepHz(stepBefore);
    QVERIFY(!grab->property("active").toBool());
    const double dragged = radio.frequencyHz();
    QVERIFY(std::abs(lineAt() - (x + 100)) <= reach);
    QCOMPARE(std::fmod(dragged, 100.0), 0.0);
    QTest::qWait(150);
    QCOMPARE(radio.frequencyHz(), dragged); // nothing follows the release

    // Without movement it is a click, on the line as well.
    radio.setFrequency(start);
    QTest::qWait(600); // not a double click
    QTest::mouseClick(window, Qt::LeftButton, {}, at(x + 2));
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(radio.frequencyHz() - waterfall->hzAt(x + 2)) <= perPixel + 1, 3000);
    QVERIFY(radio.frequencyHz() != start);

    // A press beside the line does not grab it.
    radio.setFrequency(start - 50 * perPixel);
    QTest::qWait(600);
    QTest::mousePress(window, Qt::LeftButton, {}, at(x));
    QVERIFY(!grab->property("held").toBool());
    release(0);

    // Locked: VFO lock, RADE and CENT.
    const auto refuses = [&] {
        radio.setFrequency(start);
        return !grab->property("allowed").toBool();
    };
    radio.setVfo(QStringLiteral("vfo_lock"), true);
    QTRY_VERIFY(!grab->property("allowed").toBool());
    radio.setVfo(QStringLiteral("vfo_lock"), false);
    QTRY_VERIFY(grab->property("allowed").toBool());
    radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("center"));
    QTRY_VERIFY(refuses());
    radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("fixed"));
    QTRY_VERIFY(grab->property("allowed").toBool());
    radio.setMode(QStringLiteral("RADE"));
    if (radio.mode() == QStringLiteral("RADE")) {
        QVERIFY(!grab->property("allowed").toBool());
    }
    radio.setMode(QStringLiteral("USB"));
    QTRY_VERIFY(grab->property("allowed").toBool());

    // A lock in the middle of a drag ends it; the release does not tune.
    radio.setFrequency(start);
    QTest::qWait(600);
    drag(60);
    radio.setVfo(QStringLiteral("vfo_lock"), true);
    QTRY_VERIFY(!grab->property("active").toBool());
    const double stopped = radio.frequencyHz();
    radio.setVfo(QStringLiteral("vfo_lock"), false);
    release(120);
    QTest::qWait(150);
    QCOMPARE(radio.frequencyHz(), stopped);

    radio.setScope(QStringLiteral("scope_mode"), scopeBefore);
    radio.setMode(modeBefore);
    radio.setFrequency(before);
    QTest::mouseMove(window, QPoint(2, 2)); // away again
}

void TstApp::mainWindowDesignsAndSettings() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& theme = mainWindow_->theme;
    auto& shots = mainWindow_->shots;
    auto& settings = mainWindow_->settings;
    for (const char* choice : {"hell", "dunkel"}) {
        theme->setProperty("choice", QString::fromLatin1(choice));
        QCOMPARE(theme->property("dark").toBool(), std::string(choice) == "dunkel");
        QTest::qWait(400);
        if (!shots.isEmpty()) {
            window->grabWindow().save(shots + QStringLiteral("/main_%1.png").arg(QLatin1String(choice)));
        }
    }
    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(settings->property("visible").toBool());
    QTest::qWait(400);
    if (!shots.isEmpty()) {
        qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings.png"));
    }
}

// Radio: bands and converters, receive calibration.
void TstApp::mainWindowSettingsTrxControl() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    auto& theme = mainWindow_->theme;
    auto& shots = mainWindow_->shots;
    auto& settings = mainWindow_->settings;
    {
        QQuickItem* tabs = findItem(window->contentItem(), QStringLiteral("settingsTabs"));
        QVERIFY(tabs != nullptr);
        tabs->setProperty("currentIndex", 2);
        QQuickItem* lnb = findItem(window->contentItem(), QStringLiteral("lnbField"));
        QQuickItem* calibrate = findItem(window->contentItem(), QStringLiteral("calibrateButton"));
        QVERIFY(lnb && calibrate);
        QTRY_VERIFY(lnb->isVisible() && calibrate->isVisible());
        QCOMPARE(lnb->property("placeholderText").toString().remove(QRegularExpression(QStringLiteral("\\D"))),
                 QStringLiteral("9750"));
        // The TX converter of QO-100 can be entered, the other bands stay closed.
        {
            QQuickItem* converter = findItem(window->contentItem(), QStringLiteral("txConverterField"));
            QVERIFY(converter && converter->isVisible() && converter->isEnabled());
            QCOMPARE(converter->property("text").toString(), QString());
            converter->setProperty("text", QStringLiteral("1967,998500"));
            QVERIFY(converter->property("acceptableInput").toBool());
            converter->setProperty("text", QStringLiteral("432"));
            QVERIFY(!converter->property("acceptableInput").toBool());
            converter->setProperty("text", QString());
        }
        // The LNB to the Hz: six decimals of MHz, not seven.
        {
            const QVariant before = lnb->property("text");
            lnb->setProperty("text", QStringLiteral("9749,976118"));
            QVERIFY(lnb->property("acceptableInput").toBool());
            lnb->setProperty("text", QStringLiteral("9749.976118"));
            QVERIFY(lnb->property("acceptableInput").toBool());
            lnb->setProperty("text", QStringLiteral("9749,9761181"));
            QVERIFY(!lnb->property("acceptableInput").toBool());
            lnb->setProperty("text", before);
        }
        QTest::qWait(300);
        if (!shots.isEmpty()) {
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_trx.png"));
        }
        // Clock correction: a long state line wraps in the left column, the
        // explanation stays where the others are.
        {
            QQuickItem* state = findItem(window->contentItem(), QStringLiteral("xoStateText"));
            QQuickItem* hint = findItem(window->contentItem(), QStringLiteral("xoRowHint"));
            QQuickItem* other = findItem(window->contentItem(), QStringLiteral("beaconCorrectionRowHint"));
            QVERIFY(state && hint && other);
            state->setProperty("text", QStringLiteral("im Pluto: 40.000.080 Hz, +2,000 ppm gegen 40 MHz · externe "
                                                      "Referenz: die Korrektur verstimmt sie"));
            QTRY_VERIFY(state->isVisible());
            QVERIFY2(state->width() <= 380.5, qPrintable(QString::number(state->width())));
            QCOMPARE(hint->mapToScene(QPointF(0, 0)).x(), other->mapToScene(QPointF(0, 0)).x());
        }
        // Receive calibration is there with both kinds of connection, with the same
        // explanation: on the network the computer at the Pluto measures.
        {
            QQuickItem* hint = findItem(window->contentItem(), QStringLiteral("calibrationRowHint"));
            QVERIFY(hint && radio.remoteAddress().isEmpty());
            QTRY_VERIFY(calibrate->isEnabled());
            const QString localHint = hint->property("text").toString();
            radio.setRemote(QStringLiteral("127.0.0.1:1"), QString());
            QVERIFY(calibrate->isEnabled());
            QCOMPARE(hint->property("text").toString(), localHint);
            radio.setRemote({}, {});
            QVERIFY(calibrate->isEnabled());
            QCOMPARE(hint->property("text").toString(), localHint);
        }
        // Receive calibration: the note on another sample rate wraps in the left
        // column, the explanation stays where the others are.
        {
            QQuickItem* note = findItem(window->contentItem(), QStringLiteral("calibrationRateMismatch"));
            QQuickItem* hint = findItem(window->contentItem(), QStringLiteral("calibrationRowHint"));
            QQuickItem* other = findItem(window->contentItem(), QStringLiteral("beaconCorrectionRowHint"));
            QVERIFY(note && hint && other);
            note->setProperty("visible", true);
            QTRY_VERIFY(note->isVisible() && note->width() > 0);
            QTRY_VERIFY2(note->width() <= 380.5, qPrintable(QString::number(note->width())));
            QTRY_VERIFY2(note->property("lineCount").toInt() >= 2,
                         qPrintable(note->property("text").toString())); // wrapped
            QCOMPARE(hint->mapToScene(QPointF(0, 0)).x(), other->mapToScene(QPointF(0, 0)).x());
            note->setProperty("visible", false);
        }
        // Three groups below the connection: "Pluto" with the clock correction, "StyXmtr"
        // with the beacon correction, at the end what is the same for every radio.
        {
            QQuickItem* pluto = findItem(window->contentItem(), QStringLiteral("plutoGroupHeading"));
            QQuickItem* styx = findItem(window->contentItem(), QStringLiteral("styxmtrGroupHeading"));
            QQuickItem* xo = findItem(window->contentItem(), QStringLiteral("xoRowHint"));
            QQuickItem* beacon = findItem(window->contentItem(), QStringLiteral("beaconCorrectionRowHint"));
            QVERIFY(pluto && styx && xo && beacon);
            const auto y = [](QQuickItem* i) { return i->mapToScene(QPointF(0, 0)).y(); };
            QVERIFY(y(pluto) < y(xo));
            QVERIFY(y(xo) < y(styx));
            QVERIFY(y(styx) < y(beacon));
            QQuickItem* all = findItem(window->contentItem(), QStringLiteral("allRadiosGroupHeading"));
            QQuickItem* level = findItem(window->contentItem(), QStringLiteral("levelOffsetField"));
            QVERIFY(all && level);
            QVERIFY(y(beacon) < y(level));
            QVERIFY(y(level) < y(all));
            double above = y(all);
            for (const char* name :
                 {"lowLoadPreset", "stationCallsignField", "pttMaxMinutes", "fmDeviationChoice", "radeWholeNb"}) {
                QQuickItem* item = findItem(window->contentItem(), QString::fromLatin1(name));
                QVERIFY2(item != nullptr, name);
                QVERIFY2(y(item) > above, name);
                above = y(item);
            }
            if (!shots.isEmpty()) { // the end of the page
                QQuickItem* page = findItem(window->contentItem(), QStringLiteral("trxPage"));
                auto* flick = qobject_cast<QQuickItem*>(page->property("contentItem").value<QObject*>());
                QVERIFY(flick != nullptr);
                flick->setProperty("contentY", flick->property("contentHeight").toDouble() - flick->height());
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(
                    shots + QStringLiteral("/settings_trx_all_radios.png"));
                flick->setProperty("contentY", 0.0);
            }
        }
        // Offset compensation: both check boxes and fields present, off by default.
        {
            QQuickItem* rxOn = findItem(window->contentItem(), QStringLiteral("rxOffsetOn"));
            QQuickItem* txHz = findItem(window->contentItem(), QStringLiteral("txOffsetHz"));
            QVERIFY(rxOn && txHz && findItem(window->contentItem(), QStringLiteral("txOffsetOn")) &&
                    findItem(window->contentItem(), QStringLiteral("rxOffsetHz")));
            QVERIFY(!rxOn->property("checked").toBool());
            if (!shots.isEmpty()) { // scroll to the group
                QQuickItem* page = findItem(window->contentItem(), QStringLiteral("trxPage"));
                QObject* flick = page ? page->property("contentItem").value<QObject*>() : nullptr;
                if (auto* item = qobject_cast<QQuickItem*>(flick)) {
                    const QPointF at = rxOn->mapToItem(item->childItems().value(0), QPointF(0, 0));
                    item->setProperty("contentY", std::max(0.0, at.y() - 60.0));
                }
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                         QStringLiteral("/settings_trx_offset.png"));
                if (auto* item = qobject_cast<QQuickItem*>(flick)) {
                    item->setProperty("contentY", 0.0);
                }
            }
        }
        // Open input on closing: typed but closed without Enter, the window asks. Tested at the
        // TX offset because it applies without reconnecting; the RX offset goes through the
        // same row.
        {
            auto* settingsWindow = qobject_cast<QQuickWindow*>(settings);
            QVERIFY(settingsWindow != nullptr);
            QQuickItem* txHz = findItem(window->contentItem(), QStringLiteral("txOffsetHz"));
            QObject* popup = settings->findChild<QObject*>(QStringLiteral("settingsCloseQuestion"));
            QVERIFY(txHz && popup);
            const auto press = [&](const char* name) {
                QQuickItem* button = findItem(window->contentItem(), QString::fromLatin1(name));
                QVERIFY(button != nullptr);
                // With the mouse: a button that takes the focus would already have accepted the input.
                QTest::mouseClick(settingsWindow, Qt::LeftButton, {},
                                  button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
            };
            const auto type = [&](const char* text) {
                txHz->forceActiveFocus();
                QTRY_VERIFY(txHz->hasActiveFocus());
                QVERIFY(QMetaObject::invokeMethod(txHz, "selectAll"));
                for (const char ch : std::string(text)) {
                    QTest::keyClick(settingsWindow, ch);
                }
                QCOMPARE(txHz->property("text").toString(), QString::fromLatin1(text));
            };
            radio.setTxOffsetHz(0);
            settingsWindow->requestActivate();
            // Without input it closes without asking.
            txHz->forceActiveFocus();
            QVERIFY(settingsWindow->close());
            QTRY_VERIFY(!settingsWindow->isVisible());
            QVERIFY(!popup->property("visible").toBool());
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            // Esc with open input: confirmation prompt, Cancel leaves everything open.
            type("250");
            QTest::keyClick(settingsWindow, Qt::Key_Escape);
            QTRY_VERIFY(popup->property("visible").toBool());
            QVERIFY(settingsWindow->isVisible());
            // Like a small window: with a title bar.
            QQuickItem* title = findItem(window->contentItem(), QStringLiteral("settingsCloseTitle"));
            QVERIFY(title != nullptr);
            QVERIFY(!title->property("text").toString().isEmpty());
            if (!shots.isEmpty()) {
                QTest::qWait(300);
                settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_close_question.png"));
            }
            // The question does not take the focus: the input is still open.
            QVERIFY(txHz->hasActiveFocus());
            press("settingsCloseCancel");
            QTRY_VERIFY(!popup->property("visible").toBool());
            QVERIFY(settingsWindow->isVisible());
            QCOMPARE(txHz->property("text").toString(), QStringLiteral("250"));
            QCOMPARE(radio.txOffsetHz(), 0);
            QTRY_VERIFY(txHz->hasActiveFocus());
            // Esc with the prompt open closes only the prompt.
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            QTest::keyClick(settingsWindow, Qt::Key_Escape);
            QTRY_VERIFY(!popup->property("visible").toBool());
            QVERIFY(settingsWindow->isVisible());
            QCOMPARE(radio.txOffsetHz(), 0);
            // Window title: Discard closes, the value stays, the field shows the old one again.
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            press("settingsCloseDiscard");
            QTRY_VERIFY(!settingsWindow->isVisible());
            QCOMPARE(radio.txOffsetHz(), 0);
            QCOMPARE(txHz->property("text").toString(), QString());
            // Apply saves like Enter.
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            type("250");
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            press("settingsCloseApply");
            QTRY_VERIFY(!settingsWindow->isVisible());
            QCOMPARE(radio.txOffsetHz(), 250);
            QCOMPARE(txHz->property("text").toString(), QStringLiteral("+250"));
            // Enter in the field with the prompt open applies as well.
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            type("300");
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            QTest::keyClick(settingsWindow, Qt::Key_Return);
            QTRY_VERIFY(!settingsWindow->isVisible());
            QCOMPARE(radio.txOffsetHz(), 300);
            // After applying nothing is open any more.
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            QVERIFY(settingsWindow->close());
            QTRY_VERIFY(!settingsWindow->isVisible());
            radio.setTxOffsetHz(0);
            // Check boxes and selections: they apply immediately, but on closing the window still
            // asks. Clicked like the mouse does: flip the check box, then toggled; the selection
            // via incrementCurrentIndex, which sends activated like the mouse wheel.
            QQuickItem* txOn = findItem(window->contentItem(), QStringLiteral("txOffsetOn"));
            QQuickItem* spotRows = findItem(window->contentItem(), QStringLiteral("spotRowsBox"));
            auto* store = theme->property("store").value<QObject*>();
            QVERIFY(txOn && spotRows && store);
            const auto click = [&] {
                QVERIFY(QMetaObject::invokeMethod(txOn, "toggle"));
                QVERIFY(QMetaObject::invokeMethod(txOn, "toggled"));
            };
            const int rows = store->property("spotRows").toInt();
            const int rowsIndex = spotRows->property("currentIndex").toInt();
            QVERIFY(rowsIndex < 4); // there is a next one
            radio.setTxOffsetOn(false);
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            // Discard restores both, and both follow the value again afterwards.
            click();
            QVERIFY(radio.txOffsetOn());
            QVERIFY(QMetaObject::invokeMethod(spotRows, "incrementCurrentIndex"));
            QCOMPARE(store->property("spotRows").toInt(), rows + 1);
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            const QString question =
                findItem(window->contentItem(), QStringLiteral("settingsCloseText"))->property("text").toString();
            QVERIFY2(question.contains(txOn->property("text").toString()), qPrintable(question));
            press("settingsCloseDiscard");
            QTRY_VERIFY(!settingsWindow->isVisible());
            QVERIFY(!radio.txOffsetOn());
            QVERIFY(!txOn->property("checked").toBool());
            QCOMPARE(store->property("spotRows").toInt(), rows);
            QCOMPARE(spotRows->property("currentIndex").toInt(), rowsIndex);
            radio.setTxOffsetOn(true);
            QVERIFY(txOn->property("checked").toBool());
            radio.setTxOffsetOn(false);
            store->setProperty("spotRows", rows + 1);
            QCOMPARE(spotRows->property("currentIndex").toInt(), rowsIndex + 1);
            store->setProperty("spotRows", rows);
            // Apply keeps the change.
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            click();
            QVERIFY(!settingsWindow->close());
            QTRY_VERIFY(popup->property("visible").toBool());
            press("settingsCloseApply");
            QTRY_VERIFY(!settingsWindow->isVisible());
            QVERIFY(radio.txOffsetOn());
            // There and back is no change: no prompt.
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
            click();
            click();
            QVERIFY(settingsWindow->close());
            QTRY_VERIFY(!settingsWindow->isVisible());
            QVERIFY(radio.txOffsetOn());
            radio.setTxOffsetOn(false);
            QMetaObject::invokeMethod(settings, "open");
            QTRY_VERIFY(settingsWindow->isVisible());
        }
        // FreeDV on the whole NB transponder: at the very bottom of the page, follows the
        // setting in both directions.
        {
            QQuickItem* whole = findItem(window->contentItem(), QStringLiteral("radeWholeNb"));
            QVERIFY(whole != nullptr);
            const bool before = radio.radeWholeNb();
            radio.setRadeWholeNb(false);
            QTRY_VERIFY(!whole->property("checked").toBool());
            whole->setProperty("checked", true); // like a click: first checked, then toggled
            QVERIFY(QMetaObject::invokeMethod(whole, "toggled"));
            QVERIFY(radio.radeWholeNb());
            radio.setRadeWholeNb(before);
            // Below the check box there is nothing more on the page.
            QQuickItem* row = findItem(window->contentItem(), QStringLiteral("radeWholeNbRow"));
            QVERIFY(row && row->parentItem());
            const double bottom = row->y() + row->height();
            for (QQuickItem* sibling : row->parentItem()->childItems()) {
                if (sibling != row && sibling->isVisible()) {
                    QVERIFY(sibling->y() < bottom);
                }
            }
        }
        // Beacon correction: on by default, the check box follows the setting.
        {
            QQuickItem* correction = findItem(window->contentItem(), QStringLiteral("beaconCorrection"));
            QVERIFY(correction != nullptr);
            const bool before = radio.beaconCorrection();
            radio.setBeaconCorrection(true);
            QTRY_VERIFY(correction->property("checked").toBool());
            correction->setProperty("checked", false); // like a click: first checked, then toggled
            QVERIFY(QMetaObject::invokeMethod(correction, "toggled"));
            QVERIFY(!radio.beaconCorrection());
            // The status line no longer says "locked", but that the correction is off.
            if (QQuickItem* line = findItem(mainWindow_->window->contentItem(), QStringLiteral("beaconText"));
                line && radio.beacon().contains(QStringLiteral("lock"))) {
                QTRY_VERIFY2(line->property("text").toString().contains(QStringLiteral("Korrektur deaktiviert")),
                             qPrintable(line->property("text").toString()));
                QVERIFY(!line->property("text").toString().contains(QStringLiteral("eingerastet")));
            }
            // QTOC does not take the click then, it says why.
            QQuickItem* qtoc = findItem(mainWindow_->window->contentItem(), QStringLiteral("txCalibrateButton"));
            QQuickItem* calStatus = findItem(mainWindow_->window->contentItem(), QStringLiteral("txCalibrationStatus"));
            if (qtoc && calStatus && qtoc->isEnabled()) {
                QMetaObject::invokeMethod(qtoc, "clicked");
                QTRY_VERIFY2(calStatus->property("text").toString().startsWith(
                                 QStringLiteral("QTOC braucht die Bakenkorrektur")),
                             qPrintable(calStatus->property("text").toString()));
                QVERIFY(!radio.txCalibration().value(QStringLiteral("running")).toBool());
            }
            radio.setBeaconCorrection(before);
        }
        // 2R2T mode: off by default, the check box follows the setting.
        {
            QQuickItem* dual = findItem(window->contentItem(), QStringLiteral("mode2r2t"));
            QVERIFY(dual != nullptr);
            const bool before = radio.mode2r2t();
            radio.setMode2r2t(false);
            QTRY_VERIFY(!dual->property("checked").toBool());
            dual->setProperty("checked", true); // like a click: first checked, then toggled
            QVERIFY(QMetaObject::invokeMethod(dual, "toggled"));
            QVERIFY(radio.mode2r2t());
            radio.setMode2r2t(before);
        }
        // Maximum transmit time: 5 minutes by default, 0 to 15; the field follows the
        // setting, and foot switch, MIDI and console get it at once.
        {
            QQuickItem* maxField = findItem(window->contentItem(), QStringLiteral("pttMaxMinutes"));
            QVERIFY(maxField != nullptr);
            if (!shots.isEmpty()) { // scroll to the group
                QQuickItem* page = findItem(window->contentItem(), QStringLiteral("trxPage"));
                QObject* flick = page ? page->property("contentItem").value<QObject*>() : nullptr;
                if (auto* item = qobject_cast<QQuickItem*>(flick)) {
                    const QPointF at = maxField->mapToItem(item->childItems().value(0), QPointF(0, 0));
                    item->setProperty("contentY", std::max(0.0, at.y() - 160.0));
                }
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                         QStringLiteral("/settings_trx_pttmax.png"));
                if (auto* item = qobject_cast<QQuickItem*>(flick)) {
                    item->setProperty("contentY", 0.0);
                }
            }
            const int before = radio.pttMaxMinutes();
            radio.setPttMaxMinutes(app::Radio::kPttMaxMinutesDefault);
            QTRY_COMPARE(maxField->property("value").toInt(), 5);
            QCOMPARE(maxField->property("to").toInt(), 15);
            QCOMPARE(radio.midi()->engine().pttMax(), std::chrono::seconds(300));
            maxField->setProperty("value", 12); // like the arrows: first the value, then valueModified
            QVERIFY(QMetaObject::invokeMethod(maxField, "valueModified"));
            QCOMPARE(radio.pttMaxMinutes(), 12);
            QCOMPARE(QSettings().value(QStringLiteral("ptt/max_minutes")).toInt(), 12);
            QCOMPARE(radio.midi()->engine().pttMax(), std::chrono::seconds(720));
            QCOMPARE(radio.console()->engine().pttMax(), std::chrono::seconds(720));
            QCOMPARE(radio.footSwitch()->maxKeyed(), std::chrono::seconds(720));
            // The PTT timer applies to every transmission; the PTT bar under the
            // instruments shows the time left and is hidden at 0.
            QCOMPARE(radio.pttLimitS(), 720);
            auto* pttMeter = findIn<QObject>(mainWindow_->window, QStringLiteral("pttMeter"));
            QVERIFY(pttMeter);
            QTRY_COMPARE(pttMeter->property("limitS").toInt(), 720); // shown from 1 s on
            QTRY_COMPARE(pttMeter->property("valueText").toString(), QStringLiteral("12:00"));
            QCOMPARE(pttMeter->property("fraction").toDouble(), 1.0);
            radio.setPttMaxMinutes(0); // off: no limit anywhere
            QCOMPARE(radio.pttLimitS(), 0);
            QTRY_COMPARE(pttMeter->property("limitS").toInt(), 0); // hidden
            QCOMPARE(radio.footSwitch()->maxKeyed(), std::chrono::seconds(0));
            radio.setPttMaxMinutes(25); // clamped
            QCOMPARE(radio.pttMaxMinutes(), 15);
            radio.setPttMaxMinutes(before);
        }
        // PTT control: one table for all USB relays, it grows with the modules found.
        tabs->setProperty("currentIndex", 3);
        {
            const auto item = [&](const QString& name) { return findItem(window->contentItem(), name); };
            const QString relaysKey = QStringLiteral("ptt/relays");
            const auto stored = [&] { return QSettings().value(relaysKey).toString(); };
            using core::RelayKind;
            QTRY_VERIFY(item(QStringLiteral("relayTable")) && item(QStringLiteral("relayTable"))->isVisible());
            radio.setPttRelaysFound({}); // whatever is plugged into this computer
            QTRY_VERIFY(item(QStringLiteral("relayNone"))->isVisible());
            QVERIFY(!radio.pttRelayCheck(QStringLiteral("ch340:COM250")).isEmpty()); // not in the list
            radio.setPttRelaysFound(
                {{RelayKind::Tiny45, "HW348", 2}, {RelayKind::Ch340, "COM250", 0}, {RelayKind::Ch340, "COM99", 0}});
            QCOMPARE(radio.pttRelays().size(), 3);
            QTRY_VERIFY(item(QStringLiteral("relayModule_ch340:COM99")) != nullptr);
            QTRY_VERIFY(item(QStringLiteral("relayEvent_tiny45:HW348_2")) != nullptr); // it says so itself
            QTRY_VERIFY(!item(QStringLiteral("relayNone"))->isVisible());
            QVERIFY(!item(QStringLiteral("relayCount_tiny45:HW348"))->isEnabled());
            QCOMPARE(stored(), QString()); // seeing them switches nothing on
            // Sorted, one below the other, columns in line.
            const auto at = [&](const QString& name) { return item(name)->mapToScene(QPointF(0, 0)); };
            QTRY_VERIFY(at(QStringLiteral("relayPort_ch340:COM99")).y() <
                        at(QStringLiteral("relayPort_ch340:COM250")).y());
            QTRY_VERIFY(at(QStringLiteral("relayPort_ch340:COM250")).y() <
                        at(QStringLiteral("relayPort_tiny45:HW348")).y());
            QCOMPARE(at(QStringLiteral("relayDelay_ch340:COM99_1")).x(),
                     at(QStringLiteral("relayDelay_tiny45:HW348_2")).x());
            QCOMPARE(at(QStringLiteral("relayCheck_ch340:COM99")).x(),
                     at(QStringLiteral("relayCheck_tiny45:HW348")).x());

            // Both kinds in use at once, each relay with an event and a delay of its own.
            const QString com = QStringLiteral("ch340:COM250");
            const QString tiny = QStringLiteral("tiny45:HW348");
            QQuickItem* enabled = item(QStringLiteral("relayEnabled_") + com);
            QMetaObject::invokeMethod(enabled, "click");
            QMetaObject::invokeMethod(item(QStringLiteral("relayEnabled_") + tiny), "click");
            QCOMPARE(stored(), QStringLiteral("ch340:COM250 ptt:30 tiny45:HW348 ptt:30 ptt:30"));
            // The closing prompt also knows rows built after the window was opened.
            QVariant changed;
            QMetaObject::invokeMethod(settings, "changedControls", Q_RETURN_ARG(QVariant, changed));
            QCOMPARE(changed.toList().size(), 2);
            radio.setPttRelayCount(tiny, 8); // the board has two
            QCOMPARE(stored(), QStringLiteral("ch340:COM250 ptt:30 tiny45:HW348 ptt:30 ptt:30"));
            radio.setPttRelayCount(com, 4);
            QTRY_VERIFY(item(QStringLiteral("relayEvent_") + com + QStringLiteral("_4")) != nullptr);
            QCOMPARE(item(QStringLiteral("relayEnabled_") + com), enabled); // the row stays, so does its focus
            QQuickItem* event2 = item(QStringLiteral("relayEvent_") + com + QStringLiteral("_2"));
            QQuickItem* delay2 = item(QStringLiteral("relayDelay_") + com + QStringLiteral("_2"));
            QVERIFY(event2 && delay2);
            QCOMPARE(delay2->property("from").toInt(), 30); // PTT never below 30 ms
            radio.setPttRelayDelay(com, 1, 5);
            QCOMPARE(delay2->property("value").toInt(), 30);
            radio.setPttRelayDelay(com, 1, 150);
            QTRY_COMPARE(delay2->property("value").toInt(), 150);
            QMetaObject::invokeMethod(event2, "activated", Q_ARG(int, 1));
            QTRY_COMPARE(event2->property("currentText").toString(), QStringLiteral("CONNECT"));
            QCOMPARE(item(QStringLiteral("relayEvent_") + com + QStringLiteral("_2")), event2);
            QCOMPARE(delay2->property("from").toInt(), 0);
            QCOMPARE(delay2->property("value").toInt(), 0);
            radio.setPttRelayDelay(com, 1, 5000);
            radio.setPttRelayEvent(tiny, 1, QStringLiteral("connect"));
            QCOMPARE(stored(),
                     QStringLiteral("ch340:COM250 ptt:30 connect:5000 ptt:30 ptt:30 tiny45:HW348 ptt:30 connect:0"));
            radio.setPttRelayEvent(com, 1, QStringLiteral("ptt"));
            QTRY_COMPARE(delay2->property("value").toInt(), 150); // the delay it had, not the shortest
            radio.setPttRelayCount(com, 1);
            radio.setPttRelayCount(com, 4); // back again, as "Verwerfen" does
            QCOMPARE(stored(),
                     QStringLiteral("ch340:COM250 ptt:30 ptt:150 ptt:30 ptt:30 tiny45:HW348 ptt:30 connect:0"));

            // Unplugged: one in use stays in the table and says so, the others go.
            radio.setPttRelaysFound({{RelayKind::Tiny45, "HW348", 2}});
            QCOMPARE(radio.pttRelays().size(), 2);
            QTRY_VERIFY(item(QStringLiteral("relayModule_ch340:COM99")) == nullptr);
            QTRY_VERIFY(item(QStringLiteral("relayPort_") + com) != nullptr);
            QVERIFY(item(QStringLiteral("relayPort_") + com)->property("text").toString() != QStringLiteral("COM250"));
            QVERIFY(!item(QStringLiteral("relayCheck_") + com)->isEnabled());
            QVERIFY(!radio.pttRelayCheck(com).isEmpty()); // COM250 does not exist
            // Switched off, its row stays until the next search and its values for longer.
            radio.setPttRelayEnabled(com, false);
            QCOMPARE(radio.pttRelays().size(), 2);
            radio.setPttRelaysFound({{RelayKind::Tiny45, "HW348", 2}});
            QCOMPARE(radio.pttRelays().size(), 1);
            QVERIFY(stored().startsWith(QStringLiteral("ch340:COM250 off ptt:30 ptt:150")));

            // By hand: a port with another chip.
            QVERIFY(!radio.addPttRelay(QStringLiteral("  ")));
            QVERIFY(!radio.addPttRelay(QStringLiteral("COM 251")));
            QVERIFY(radio.addPttRelay(QStringLiteral(" COM251 ")));
            QVERIFY(stored().contains(QStringLiteral("ch340:COM251 ptt:30")));
            // A relay on a GPO: its button in the group GPO of a column.
            {
                auto* store = theme->property("store").value<QObject*>();
                const QString form = theme->property("layout").toInt() == 2 ? QStringLiteral("2") : QStringLiteral("1");
                QVERIFY(store);
                const QByteArray rightKey = (QStringLiteral("sidebarRight") + form).toLatin1();
                const QByteArray leftKey = (QStringLiteral("sidebarLeft") + form).toLatin1();
                const QVariant right = store->property(rightKey);
                const QVariant left = store->property(leftKey);
                QVERIFY(theme->property("sidebarChoices").toStringList().contains(QStringLiteral("gpo")));
                QVERIFY(theme->property("userChoices").toStringList().contains(QStringLiteral("gpo")));
                QVERIFY(QMetaObject::invokeMethod(theme, "setSidebarPlace", Q_ARG(QVariant, QStringLiteral("right")),
                                                  Q_ARG(QVariant, 1), Q_ARG(QVariant, QStringLiteral("gpo"))));
                QTRY_VERIFY(item(QStringLiteral("gpoButton_8")) != nullptr);
                QQuickItem* button = item(QStringLiteral("gpoButton_1"));
                QVERIFY(!button->isEnabled());
                QCOMPARE(button->property("text").toString(), QStringLiteral("GPO 1"));
                const QString com251 = QStringLiteral("ch340:COM251");
                radio.setPttRelaysFound({{RelayKind::Ch340, "COM251", 0}});
                QTRY_VERIFY(item(QStringLiteral("relayEvent_") + com251 + QStringLiteral("_1")) != nullptr);
                QMetaObject::invokeMethod(item(QStringLiteral("relayEvent_") + com251 + QStringLiteral("_1")),
                                          "activated", Q_ARG(int, 2));
                QVERIFY(stored().contains(QStringLiteral("ch340:COM251 gpo1:0")));
                QTRY_VERIFY(button->isEnabled());
                QVERIFY(!item(QStringLiteral("gpoButton_2"))->isEnabled());
                // The name from the page User-Btn.
                QQuickItem* name = item(QStringLiteral("gpoName_1"));
                QVERIFY(name);
                name->setProperty("text", QStringLiteral(" PA & LNA "));
                QMetaObject::invokeMethod(name, "editingFinished");
                QTRY_COMPARE(button->property("text").toString(), QStringLiteral("PA && LNA"));
                QCOMPARE(name->property("text").toString(), QStringLiteral("PA & LNA"));
                // COM251 does not exist: off again, with a message.
                QMetaObject::invokeMethod(button, "click");
                QTRY_VERIFY(radio.errorText().startsWith(QStringLiteral("GPO 1: ")));
                QTRY_VERIFY(!button->property("highlighted").toBool());
                if (!shots.isEmpty()) {
                    tabs->setProperty("currentIndex", 12);
                    QTest::qWait(300);
                    if (auto* flick = qobject_cast<QQuickItem*>(
                            item(QStringLiteral("userPage"))->property("contentItem").value<QObject*>())) {
                        flick->setProperty("contentY", flick->property("contentHeight").toReal() - flick->height());
                    }
                    QTest::qWait(300);
                    qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                             QStringLiteral("/settings_user_gpo.png"));
                    tabs->setProperty("currentIndex", 3);
                    window->grabWindow().save(shots + QStringLiteral("/main_gpo.png"));
                }
                name->setProperty("text", QString());
                QMetaObject::invokeMethod(name, "editingFinished");
                QTRY_COMPARE(button->property("text").toString(), QStringLiteral("GPO 1"));
                QVERIFY(!QSettings().contains(QStringLiteral("gpo/name1")));
                store->setProperty(rightKey, right);
                store->setProperty(leftKey, left);
            }
            // Without an answer from the board there is no serial: shown, but not to be used.
            radio.setPttRelaysFound({{RelayKind::Tiny45, "", 1}});
            QTRY_VERIFY(item(QStringLiteral("relayEnabled_tiny45:")) != nullptr);
            QVERIFY(!item(QStringLiteral("relayEnabled_tiny45:"))->isEnabled());
            QSettings().remove(relaysKey);
            radio.setPttRelaysFound({});
        }
        // Foot switch: check box, live display and press with a preset line (without adapter).
        {
            app::FootSwitch* foot = radio.footSwitch();
            QVERIFY(foot != nullptr);
            QQuickItem* enabled = findItem(window->contentItem(), QStringLiteral("footSwitchEnabled"));
            QQuickItem* state = findItem(window->contentItem(), QStringLiteral("footSwitchState"));
            QVERIFY(enabled && state);
            QVERIFY(!enabled->property("checked").toBool());
            foot->injectLine(1); // the foot is already on it
            foot->setPort(QStringLiteral("COM250"));
            QTRY_VERIFY(enabled->property("checked").toBool());
            QTRY_VERIFY(foot->pressed());
            QVERIFY(foot->waitingForRelease());
            QVERIFY(state->property("text").toString().contains(QStringLiteral("COM250")));
            foot->injectLine(0);
            QTRY_VERIFY(!foot->pressed());
            QVERIFY(!foot->waitingForRelease());
            foot->setLine(QStringLiteral("dsr"));
            QCOMPARE(QSettings().value(QStringLiteral("ptt/foot_line")).toString(), QStringLiteral("dsr"));
            foot->setLine(QStringLiteral("rts")); // an output: stays
            QCOMPARE(foot->line(), QStringLiteral("dsr"));
            foot->injectLine(-1);
            QTRY_VERIFY(!foot->present());
            foot->setLine(QStringLiteral("cts"));
            foot->setPort(QString());
            QTRY_VERIFY(!enabled->property("checked").toBool());
            QVERIFY(!QSettings().contains(QStringLiteral("ptt/foot_port")));
        }
        // CW key: page 10, source and display; COM250 does not exist.
        tabs->setProperty("currentIndex", 10);
        {
            app::CwKeyerInput* keyer = radio.cwKeyer();
            app::CwPaddleInput* paddle = radio.cwPaddle();
            QQuickItem* off = findItem(window->contentItem(), QStringLiteral("cwSource_off"));
            QQuickItem* enabled = findItem(window->contentItem(), QStringLiteral("cwSource_esp32"));
            QQuickItem* ftdi = findItem(window->contentItem(), QStringLiteral("cwSource_ftdi"));
            QQuickItem* state = findItem(window->contentItem(), QStringLiteral("cwKeyerState"));
            QQuickItem* paddleState = findItem(window->contentItem(), QStringLiteral("cwPaddleState"));
            QQuickItem* wpm = findItem(window->contentItem(), QStringLiteral("cwKeyerWpm"));
            QVERIFY(off && enabled && ftdi && state && paddleState && wpm);
            QTRY_VERIFY(enabled->isVisible());
            QVERIFY(off->property("checked").toBool());
            QVERIFY(!enabled->property("checked").toBool());
            QVERIFY(!state->isVisible() && !paddleState->isVisible());
            // FTDI selected, then ESP32: only ever one source.
            QMetaObject::invokeMethod(ftdi, "clicked");
            QTRY_COMPARE(paddle->port(), QStringLiteral("auto"));
            QTRY_VERIFY(paddleState->isVisible());
            QVERIFY(!state->isVisible());
            QTRY_VERIFY(!paddle->problem().isEmpty()); // no FTDI adapter is plugged in here
            if (!shots.isEmpty()) {
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                         QStringLiteral("/settings_cw_ftdi.png"));
            }
            QMetaObject::invokeMethod(enabled, "clicked");
            QTRY_COMPARE(keyer->port(), QStringLiteral("auto"));
            QCOMPARE(paddle->port(), QString());
            keyer->setPort(QStringLiteral("COM250"));
            QTRY_VERIFY(enabled->property("checked").toBool());
            QTRY_VERIFY(state->isVisible());
            QTRY_VERIFY(!keyer->problem().isEmpty());
            QTRY_COMPARE(state->property("text").toString(), keyer->problem());
            if (!shots.isEmpty()) {
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_cw.png"));
            }
            // The network buffer, 0..500 ms, in the INI under cw/net_buffer_ms.
            QQuickItem* buffer = findItem(window->contentItem(), QStringLiteral("cwNetBuffer"));
            QVERIFY(buffer != nullptr);
            QCOMPARE(buffer->property("value").toInt(), keyer->netBufferMs());
            keyer->setNetBufferMs(80);
            QTRY_COMPARE(buffer->property("value").toInt(), 80);
            QCOMPARE(QSettings().value(QStringLiteral("cw/net_buffer_ms")).toInt(), 80);
            keyer->setNetBufferMs(9000);
            QCOMPARE(keyer->netBufferMs(), app::CwKeyerInput::kNetBufferMaxMs);
            keyer->setNetBufferMs(app::CwKeyerInput::kNetBufferDefaultMs);
            QSettings().remove(QStringLiteral("cw/net_buffer_ms"));
            QMetaObject::invokeMethod(off, "clicked");
            QTRY_VERIFY(!enabled->property("checked").toBool());
            QVERIFY(!QSettings().contains(QStringLiteral("cw/keyer_port")));
            QVERIFY(!QSettings().contains(QStringLiteral("cw/paddle_port")));
        }
        // Darstellung: Farbdesign as a selection, three headings, all selections 200 wide,
        // Layout: the three standard layouts (requested by the author, 19 Dec 2026).
        tabs->setProperty("currentIndex", 0);
        {
            QQuickItem* page = findItem(window->contentItem(), QStringLiteral("appearancePage"));
            QVERIFY(page != nullptr);
            QTRY_VERIFY(page->isVisible());
            for (const char* name : {"bandscopeHeading", "sidebarHeading", "mainWindowHeading"}) {
                QQuickItem* heading = findItem(page, QString::fromLatin1(name));
                QVERIFY2(heading != nullptr && heading->isVisible(), name);
                QVERIFY(heading->property("font").value<QFont>().bold());
            }
            QCOMPARE(findItem(page, QStringLiteral("bandscopeHeading"))->property("text").toString(),
                     QStringLiteral("Bandscope"));
            for (const char* name : {"themeBox", "languageBox", "spotRowsBox", "pointerStepBox", "meterStyleBox",
                                     "meterInertiaBox", "layoutBox"}) {
                QQuickItem* box = findItem(page, QString::fromLatin1(name));
                QVERIFY2(box != nullptr, name);
                if (QByteArray(name) != "spotRowsBox") {
                    QVERIFY2(qRound(box->width()) == 200,
                             qPrintable(QStringLiteral("%1 %2").arg(QLatin1String(name)).arg(box->width())));
                }
            }
            // Reihenfolge linke and rechte Spalte under Bedienspalte: seven places each,
            // fixed on the left, each with a box of the groups and "–"; a group already in
            // the column swaps places (requested by the author, 12 and 17 Dec 2026).
            {
                auto* store = theme->property("store").value<QObject*>();
                QVERIFY(store);
                QCOMPARE(store->property("sidebarRight1").toString(), QString());
                const auto yOf = [&](const char* name) {
                    return findItem(page, QString::fromLatin1(name))->mapToScene(QPointF(0, 0)).y();
                };
                // Hauptfenster with Layout above Bedienspalte; Vollbild and Panel-Reihe 2 in
                // Bedienspalte, before Datum und Uhrzeit (requested by the author, 17 Dec 2026).
                QVERIFY(yOf("mainWindowHeading") < yOf("layoutBox"));
                QVERIFY(yOf("layoutBox") < yOf("sidebarHeading"));
                QVERIFY(yOf("sidebarHeading") < yOf("meterInertiaBox"));
                QVERIFY(yOf("meterInertiaBox") < yOf("fullScreenBox"));
                QVERIFY(yOf("fullScreenBox") < yOf("panelRow1ExclusiveBox"));
                QVERIFY(yOf("panelRow1ExclusiveBox") < yOf("panelRow2ExclusiveBox"));
                QVERIFY(yOf("panelRow2ExclusiveBox") < yOf("sidebarLeft_1"));
                // No zone setting any more: Clock Local and Clock UTC are groups.
                QVERIFY(findItem(page, QStringLiteral("clockZoneBox")) == nullptr);
                QVERIFY(yOf("sidebarLeft_7") < yOf("sidebarOrder_1"));
                QVERIFY(yOf("sidebarOrder_7") < yOf("modeShownFlow"));
                QVERIFY(findItem(page, QStringLiteral("sidebarOrder_8")) == nullptr);
                QVERIFY(findItem(page, QStringLiteral("clockShownBox")) == nullptr); // no tick since 17 Dec 2026
                // Memory-Receiver at the very bottom: 1 to 8, eight by default
                // (requested by the author, 17 Dec 2026).
                {
                    QVERIFY(yOf("modeShownFlow") < yOf("followBandplan"));
                    QVERIFY(yOf("followBandplan") < yOf("memoryRxHeading"));
                    QVERIFY(yOf("modeShownFlow") < yOf("memoryReceiversBox"));
                    QQuickItem* count = findItem(page, QStringLiteral("memoryReceiversBox"));
                    QCOMPARE(count->property("count").toInt(), 8);
                    QCOMPARE(count->property("currentValue").toInt(), 8);
                    QVERIFY(QMetaObject::invokeMethod(count, "activated", Q_ARG(int, 2)));
                    QTRY_COMPARE(store->property("memoryReceivers").toInt(), 3);
                    QVERIFY(store->setProperty("memoryReceivers", 8));
                    QTRY_COMPARE(count->property("currentValue").toInt(), 8);
                    // A cable per receiver shown (requested by the author, 30 Dec 2026).
                    const auto cableShown = [&](int number) {
                        QQuickItem* row = findItem(page, QStringLiteral("memoryRxCableRow_%1").arg(number));
                        return row != nullptr && row->property("visible").toBool();
                    };
                    QVERIFY(cableShown(1) && cableShown(8));
                    QVERIFY(store->setProperty("memoryReceivers", 2));
                    QTRY_VERIFY(cableShown(2) && !cableShown(3) && !cableShown(8));
                    QVERIFY(store->setProperty("memoryReceivers", 8));
                    QTRY_VERIFY(cableShown(8));
                    QVERIFY(yOf("memoryReceiversBox") < yOf("memoryRxCable_1"));
                    QVERIFY(yOf("memoryRxCable_8") < yOf("memoryRxRefSlider"));
                    // A chosen card that is not plugged in stays visible as the choice.
                    QQuickItem* cable = findItem(page, QStringLiteral("memoryRxCable_1"));
                    QCOMPARE(cable->property("currentIndex").toInt(), 0);
                    radio.setMemoryRxOutput(0, QStringLiteral("Unplugged cable"));
                    QTRY_COMPARE(cable->property("currentText").toString(), QStringLiteral("Unplugged cable"));
                    radio.setMemoryRxOutput(0, QString());
                    QTRY_COMPARE(cable->property("currentIndex").toInt(), 0);
                    // Likewise a TCI port per receiver shown.
                    const auto portShown = [&](int number) {
                        QQuickItem* row = findItem(page, QStringLiteral("memoryRxTciRow_%1").arg(number));
                        return row != nullptr && row->property("visible").toBool();
                    };
                    QVERIFY(portShown(1) && portShown(8));
                    QVERIFY(store->setProperty("memoryReceivers", 2));
                    QTRY_VERIFY(portShown(2) && !portShown(3) && !portShown(8));
                    if (const QString folder = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !folder.isEmpty()) {
                        QTest::qWait(300);
                        QQuickItem* view = findItem(page, QStringLiteral("memoryRxTci_1"));
                        while (view != nullptr && !view->property("contentY").isValid()) {
                            view = view->parentItem();
                        }
                        QVERIFY(view != nullptr);
                        const QVariant scrolled = view->property("contentY");
                        view->setProperty("contentY", view->property("contentHeight").toReal() - view->height());
                        QTest::qWait(300);
                        page->window()->grabWindow().save(folder + QStringLiteral("/settings_memory_tci.png"));
                        view->setProperty("contentY", scrolled);
                    }
                    QVERIFY(store->setProperty("memoryReceivers", 8));
                    QTRY_VERIFY(portShown(8));
                    QTRY_VERIFY(yOf("memoryRxCable_8") < yOf("memoryRxTci_1"));
                    QTRY_VERIFY(yOf("memoryRxTci_8") < yOf("memoryRxRefSlider"));
                    QCOMPARE(findItem(page, QStringLiteral("memoryRxTciPort_3"))->property("text").toString(),
                             QStringLiteral("50013"));
                    QVERIFY(!findItem(page, QStringLiteral("memoryRxTci_3"))->property("checked").toBool());
                    // No choice of the layout of a receiver since 18 Dec 2026, nor of the
                    // arrangement of the columns.
                    QVERIFY(findItem(page, QStringLiteral("memoryRxLayoutBox")) == nullptr);
                    QVERIFY(findItem(page, QStringLiteral("sidebarStyleBox")) == nullptr);
                }
                // Mode Follow Bandplan right below the modes, off as delivered and not
                // locked by a standard layout (requested by the author, 2 Jan 2027).
                {
                    QQuickItem* follow = findItem(page, QStringLiteral("followBandplan"));
                    QVERIFY(follow != nullptr && follow->isVisible() && follow->isEnabled());
                    QVERIFY(!radio.followBandplan() && !follow->property("checked").toBool());
                    QVERIFY(QMetaObject::invokeMethod(follow, "click"));
                    QVERIFY(radio.followBandplan());
                    radio.setFollowBandplan(false);
                    QTRY_VERIFY(!follow->property("checked").toBool());
                }
                // Under a heading of its own, below it ref. level, range and split of
                // the small band scopes, for all receivers (requested by the author,
                // 20 Dec 2026): the defaults of the detail view, never locked.
                {
                    QVERIFY(yOf("modeShownFlow") < yOf("memoryRxHeading"));
                    QVERIFY(yOf("memoryRxHeading") < yOf("memoryReceiversBox"));
                    QVERIFY(yOf("memoryReceiversBox") < yOf("memoryRxRefSlider"));
                    QVERIFY(yOf("memoryRxRefSlider") < yOf("memoryRxRangeSlider"));
                    QVERIFY(yOf("memoryRxRangeSlider") < yOf("memoryRxSplitSlider"));
                    QCOMPARE(store->property("memoryRxRef").toDouble(), 0.0);
                    QCOMPARE(store->property("memoryRxRange").toDouble(), 60.0);
                    QCOMPARE(store->property("memoryRxSplit").toDouble(), 0.38);
                    QQuickItem* ref = findItem(page, QStringLiteral("memoryRxRefSlider"));
                    QQuickItem* range = findItem(page, QStringLiteral("memoryRxRangeSlider"));
                    QQuickItem* split = findItem(page, QStringLiteral("memoryRxSplitSlider"));
                    QCOMPARE(split->property("value").toDouble(), 38.0);
                    QVERIFY(QMetaObject::invokeMethod(ref, "moved", Q_ARG(double, -10.0)));
                    QVERIFY(QMetaObject::invokeMethod(range, "moved", Q_ARG(double, 80.0)));
                    QVERIFY(QMetaObject::invokeMethod(split, "moved", Q_ARG(double, 50.0)));
                    QCOMPARE(store->property("memoryRxRef").toDouble(), -10.0);
                    QCOMPARE(store->property("memoryRxRange").toDouble(), 80.0);
                    QCOMPARE(store->property("memoryRxSplit").toDouble(), 0.5);
                    // Every receiver follows.
                    QQuickItem* trace = findItem(mainWindow_->window->contentItem(), QStringLiteral("memoryRxTrace"));
                    QVERIFY(trace);
                    QCOMPARE(trace->property("split").toDouble(), 0.5);
                    QCOMPARE(trace->property("rangeDb").toDouble(), 80.0 * 160 / 144);
                    // Free in a standard layout too.
                    QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout",
                                                      Q_ARG(QVariant, QStringLiteral("Layout StyXmtr Def#1"))));
                    QTRY_VERIFY(!findItem(page, QStringLiteral("spotRowsBox"))->isEnabled());
                    QVERIFY(ref->isEnabled() && range->isEnabled() && split->isEnabled());
                    QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Test"))));
                    store->setProperty("memoryRxRef", 0.0);
                    store->setProperty("memoryRxRange", 60.0);
                    store->setProperty("memoryRxSplit", 0.38);
                }
                const QStringList keys{QStringLiteral("instruments"), QStringLiteral("bandMode"),
                                       QStringLiteral("receive"),     QStringLiteral("vfo"),
                                       QStringLiteral("audio"),       QStringLiteral("transmit"),
                                       QStringLiteral("panelRow1")};
                const QStringList leftKeys{QStringLiteral("memoryRx"),
                                           QStringLiteral("panelRow2"),
                                           QString(),
                                           QString(),
                                           QString(),
                                           QString(),
                                           QString()};
                const auto box = [&](int place) {
                    return findItem(page, QStringLiteral("sidebarOrder_%1").arg(place));
                };
                const auto leftBox = [&](int place) {
                    return findItem(page, QStringLiteral("sidebarLeft_%1").arg(place));
                };
                const qreal boxX = box(1)->mapToScene(QPointF(0, 0)).x();
                // "–", four instruments, five groups, GPO, two panel rows, Clock Local, Clock UTC,
                // Rufzeichen, Memory-Receiver.
                const int choices = 17;
                for (int i = 0; i < keys.size(); ++i) {
                    QQuickItem* b = box(i + 1);
                    QVERIFY2(b != nullptr && b->isVisible(), qPrintable(keys[i]));
                    QCOMPARE(qRound(b->width()), 200); // like the other boxes of the page
                    QCOMPARE(b->property("count").toInt(), choices);
                    QCOMPARE(b->property("currentValue").toString(), keys[i]);
                    // The number left of its box, all boxes one below the other.
                    QQuickItem* number = findItem(page, QStringLiteral("sidebarOrderPos_%1").arg(i + 1));
                    QVERIFY(number != nullptr);
                    QCOMPARE(number->property("text").toString(), QString::number(i + 1));
                    const qreal x = b->mapToScene(QPointF(0, 0)).x();
                    QCOMPARE(qRound(x), qRound(boxX));
                    QVERIFY(number->mapToScene(QPointF(number->width(), 0)).x() <= x);
                    QVERIFY(b->property("displayText").toString() != QString()); // a name, not empty
                    QQuickItem* l = leftBox(i + 1);
                    QVERIFY(l != nullptr && l->isVisible());
                    QCOMPARE(qRound(l->mapToScene(QPointF(0, 0)).x()), qRound(boxX));
                    QCOMPARE(l->property("count").toInt(), choices);
                    QCOMPARE(l->property("currentValue").toString(), leftKeys[i]);
                }
                QCOMPARE(leftBox(3)->property("displayText").toString(), QStringLiteral("–"));
                // Place 1 gets VFO: Instrumente takes its place 4.
                QVERIFY(QMetaObject::invokeMethod(box(1), "activated", Q_ARG(int, 7)));
                QCOMPARE(store->property("sidebarRight1").toString(),
                         QStringLiteral("vfo,bandMode,receive,instruments,audio,transmit,panelRow1"));
                QTRY_COMPARE(box(1)->property("currentValue").toString(), QStringLiteral("vfo"));
                QTRY_COMPARE(box(4)->property("currentValue").toString(), QStringLiteral("instruments"));
                // "–" empties a place.
                QVERIFY(QMetaObject::invokeMethod(box(7), "activated", Q_ARG(int, 0)));
                QTRY_COMPARE(box(7)->property("currentValue").toString(), QString());
                // Memory-Receiver on the right: the left box lets go of it.
                QVERIFY(QMetaObject::invokeMethod(box(7), "activated", Q_ARG(int, 16)));
                QTRY_COMPARE(box(7)->property("currentValue").toString(), QStringLiteral("memoryRx"));
                QTRY_COMPARE(leftBox(1)->property("currentValue").toString(), QString());
                // Back to the default.
                QVERIFY(store->setProperty("sidebarRight1", QString()));
                QVERIFY(store->setProperty("sidebarLeft1", QString()));
                for (int i = 0; i < keys.size(); ++i) {
                    QTRY_COMPARE(box(i + 1)->property("currentValue").toString(), keys[i]);
                    QTRY_COMPARE(leftBox(i + 1)->property("currentValue").toString(), leftKeys[i]);
                }
            }
            // Sprache above Farbdesign (requested by the author, 12 Dec 2026).
            QVERIFY(findItem(page, QStringLiteral("languageBox"))->mapToScene(QPointF(0, 0)).y() <
                    findItem(page, QStringLiteral("themeBox"))->mapToScene(QPointF(0, 0)).y());
            // Instrumente: two ticks, each bound to its value, both off by default.
            {
                auto* store = theme->property("store").value<QObject*>();
                for (const auto& [box, key] : {std::pair{"instrumentNamesBox", "instrumentNames"},
                                               std::pair{"instrumentSwitchBox", "instrumentSwitch"}}) {
                    QQuickItem* b = findItem(page, QString::fromLatin1(box));
                    QVERIFY2(b != nullptr && b->isVisible(), box);
                    QCOMPARE(b->property("checked").toBool(), false);
                    QVERIFY(QMetaObject::invokeMethod(b, "toggle"));
                    QVERIFY(QMetaObject::invokeMethod(b, "toggled"));
                    QCOMPARE(store->property(key).toBool(), true);
                    QVERIFY(store->setProperty(key, false));
                    QTRY_COMPARE(b->property("checked").toBool(), false);
                }
            }
            QQuickItem* layoutBox = findItem(page, QStringLiteral("layoutBox"));
            // And the tests' own layout "Test" (tst_app.h).
            QCOMPARE(layoutBox->property("model").toStringList(),
                     (QStringList{QStringLiteral("Layout StyXmtr Def#1"), QStringLiteral("Layout StyXmtr Def#2"),
                                  QStringLiteral("Layout StyXmtr Def#3"), QStringLiteral("Test")}));
            QQuickItem* themeBox = findItem(page, QStringLiteral("themeBox"));
            QCOMPARE(themeBox->property("count").toInt(), 3);
            // After a restart every box shows the stored value, not its first entry
            // (reported by the author, 12 Dec 2026). ComboBox.indexOfValue() in the
            // currentIndex binding ran while the box was built, before its model was
            // set, returned -1 and never ran again. Since then dialog.indexIn().
            {
                auto* store = theme->property("store").value<QObject*>();
                QVERIFY(store);
                for (const auto& [box, key] :
                     {std::pair{"meterStyleBox", "meterStyle"}, std::pair{"meterInertiaBox", "meterInertia"},
                      std::pair{"pointerStepBox", "pointerStep"}}) {
                    QCOMPARE(findItem(page, QString::fromLatin1(box))->property("currentValue"), store->property(key));
                }
                QCOMPARE(themeBox->property("currentValue"), theme->property("choice"));
                const QVariantList list{QVariantMap{{QStringLiteral("value"), QStringLiteral("classic")}},
                                        QVariantMap{{QStringLiteral("value"), QStringLiteral("groups")}}};
                QVariant found;
                QVERIFY(QMetaObject::invokeMethod(settings, "indexIn", Q_RETURN_ARG(QVariant, found),
                                                  Q_ARG(QVariant, QVariant(list)),
                                                  Q_ARG(QVariant, QStringLiteral("groups"))));
                QCOMPARE(found.toInt(), 1);
                QVERIFY(QMetaObject::invokeMethod(settings, "indexIn", Q_RETURN_ARG(QVariant, found),
                                                  Q_ARG(QVariant, QVariant(list)),
                                                  Q_ARG(QVariant, QStringLiteral("unknown"))));
                QCOMPARE(found.toInt(), 0);
                // No QML file binds currentIndex to indexOfValue() again.
                const QRegularExpression wrong(QStringLiteral(R"(currentIndex:[^\n]*\bindexOfValue\()"));
                QDirIterator files(QStringLiteral(":/qt/qml/StyxMTR"), {QStringLiteral("*.qml")}, QDir::Files,
                                   QDirIterator::Subdirectories);
                int scanned = 0;
                while (files.hasNext()) {
                    QFile file(files.next());
                    QVERIFY(file.open(QIODevice::ReadOnly));
                    QVERIFY2(!wrong.match(QString::fromUtf8(file.readAll())).hasMatch(), qPrintable(file.fileName()));
                    ++scanned;
                }
                QVERIFY(scanned > 10);
            }
            QVERIFY(findItem(page, QStringLiteral("theme_dunkel")) == nullptr); // no radio buttons any more
            if (qEnvironmentVariableIsSet("STYXMTR_SHOT")) {
                QTest::qWait(200);
                page->window()->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT") +
                                                  QStringLiteral("/settings_display.png"));
                // And scrolled down to Reihenfolge.
                QQuickItem* orderRow = findItem(page, QStringLiteral("sidebarOrderRow"));
                auto* flick = page->property("contentItem").value<QQuickItem*>();
                if (orderRow && flick) {
                    auto* content = flick->property("contentItem").value<QQuickItem*>();
                    flick->setProperty("contentY", orderRow->mapToItem(content, QPointF(0, 0)).y() - 120);
                    QTest::qWait(200);
                    page->window()->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT") +
                                                      QStringLiteral("/settings_display_order.png"));
                    flick->setProperty("contentY", 0);
                }
            }
        }
        // Audio: every page scrolls, with the wide bar of the main window.
        tabs->setProperty("currentIndex", 1);
        {
            QQuickItem* page = findItem(window->contentItem(), QStringLiteral("soundPage"));
            QVERIFY(page != nullptr);
            QTRY_VERIFY(page->isVisible());
            QQuickItem* bar = nullptr;
            for (QQuickItem* child : page->childItems()) {
                if (QString::fromLatin1(child->metaObject()->className()).contains(QStringLiteral("ScrollBar")) &&
                    child->property("orientation").toInt() == Qt::Vertical) {
                    bar = child;
                }
            }
            QVERIFY(bar != nullptr);
            if (!shots.isEmpty()) { // top of page with AF set 1 and 2
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                         QStringLiteral("/settings_sound_top.png"));
            }
            // In a low window the page no longer fits: the bar shows only a part, and it lies next
            // to the controls.
            const QSize before = window->size();
            window->resize(before.width(), 450);
            QTRY_VERIFY(bar->isVisible() && bar->property("size").toDouble() < 0.95);
            QVERIFY(page->property("rightPadding").toDouble() >= bar->width());
            bar->setProperty("position", 1.0 - bar->property("size").toDouble()); // scroll to the end
            QTest::qWait(300);
            if (!shots.isEmpty()) {
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_sound.png"));
            }
            window->resize(before);
        }
        // MIDI: learning starts and can be cancelled.
        tabs->setProperty("currentIndex", 5);
        QQuickItem* learnButton = findItem(window->contentItem(), QStringLiteral("midiLearn"));
        QVERIFY(learnButton != nullptr);
        QTRY_VERIFY(learnButton->isVisible());
        QMetaObject::invokeMethod(learnButton, "clicked");
        QVERIFY(!radio.midi()->learning().isEmpty());
        QCOMPARE(learnButton->property("text").toString(), QStringLiteral("Abbrechen"));
        QMetaObject::invokeMethod(learnButton, "clicked");
        QVERIFY(radio.midi()->learning().isEmpty());
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_midi.png"));
        }
        // Console: the same images as on the keypad, click an element.
        tabs->setProperty("currentIndex", 6);
        QQuickItem* key1 = findItem(window->contentItem(), QStringLiteral("consoleKey1"));
        QVERIFY(key1 != nullptr);
        QTRY_VERIFY(key1->isVisible());
        // The name field shows the adopted own template, by default it stays empty.
        QQuickItem* templateField = findItem(window->contentItem(), QStringLiteral("consoleTemplateName"));
        QVERIFY(templateField != nullptr);
        QCOMPARE(radio.console()->saveTemplate(QStringLiteral("UI Probe")), QString());
        QTRY_COMPARE(templateField->property("text").toString(), QStringLiteral("UI Probe"));
        QVERIFY(radio.console()->applyTemplate(app::Console::factoryTemplate()));
        QTRY_COMPARE(templateField->property("text").toString(), QString());
        QFile::remove(QDir(app::Console::templateFolder()).filePath(QStringLiteral("UI_Probe.json")));
        radio.console()->reloadTemplates();
        QQuickItem* knob = findItem(window->contentItem(), QStringLiteral("consoleDial20"));
        QVERIFY(knob != nullptr);
        QMetaObject::invokeMethod(knob, "clicked");
        QQuickItem* picked = findItem(window->contentItem(), QStringLiteral("consolePicked"));
        QVERIFY(picked != nullptr);
        QTRY_VERIFY(picked->property("text").toString().contains(QStringLiteral("Knopf")));
        QQuickItem* function = findItem(window->contentItem(), QStringLiteral("consoleFunction"));
        QVERIFY(function != nullptr);
        QTRY_COMPARE(function->property("currentValue").toString(), QStringLiteral("vfo_dyn"));
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_console.png"));
        }
        // The selection as a menu per group: for an image button e.g. "Betriebsart".
        QQuickItem* consolePage = findItem(window->contentItem(), QStringLiteral("consolePage"));
        QVERIFY(consolePage != nullptr);
        consolePage->setProperty("selected", 1);
        QTRY_COMPARE(function->property("currentValue").toString(), QStringLiteral("memory:1"));
        QMetaObject::invokeMethod(function, "clicked");
        QObject* menu = findIn<QObject>(window, QStringLiteral("consoleMenu"));
        if (menu == nullptr) {
            menu = window->contentItem()->findChild<QObject*>(QStringLiteral("consoleMenu"));
        }
        QVERIFY(menu != nullptr);
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(menu->property("count").toInt() > 5);
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                     QStringLiteral("/settings_console_menu.png"));
        }
        QMetaObject::invokeMethod(menu, "close");
        // About like LogRunner: logo matching the design, version, data folder.
        tabs->setProperty("currentIndex", 8);
        QQuickItem* logo = findItem(window->contentItem(), QStringLiteral("aboutLogo"));
        QQuickItem* version = findItem(window->contentItem(), QStringLiteral("aboutVersion"));
        QVERIFY(logo && version);
        QTRY_VERIFY(logo->isVisible());
        QTRY_COMPARE(logo->property("status").toInt(), 1); // Image.Ready
        QVERIFY(logo->property("source").toString().contains(QStringLiteral("logo_")));
        QCOMPARE(version->property("text").toString(), QStringLiteral(STYXMTR_VERSION));
        const QVariantMap facts = radio.aboutFacts();
        for (const char* key : {"data_dir", "config_path", "mmbeacon_dir", "voicekeyer_dir", "settings", "platform"}) {
            QVERIFY2(!facts.value(QString::fromLatin1(key)).toString().isEmpty(), key);
        }
        // GPL notice with the address of the source code.
        QQuickItem* license = findItem(window->contentItem(), QStringLiteral("aboutLicense"));
        QVERIFY(license != nullptr);
        QVERIFY(license->property("text").toString().contains(QStringLiteral("github.com/DL1EGL/StyXmtr")));
        // The attribution OnAir's license terms require, word for word.
        QQuickItem* onAir = findItem(window->contentItem(), QStringLiteral("aboutOnAir"));
        QVERIFY(onAir != nullptr);
        QVERIFY(onAir->isVisible());
        QCOMPARE(onAir->property("text").toString(),
                 QStringLiteral("Based on OnAir by Kristijonas Adomaitis - https://on-air.dev\n"
                                "OnAir contributors: "
                                "https://github.com/adswill/OnAir-SDR/blob/main/CONTRIBUTORS.md"));
        // Registration: why, above the state.
        QQuickItem* why = findItem(window->contentItem(), QStringLiteral("registrationWhy"));
        QVERIFY(why != nullptr);
        QVERIFY(why->property("text").toString().contains(QStringLiteral("Kostenlos, unverbindlich")));
        // Below it the support: Ko-fi and PayPal, both addresses in plain text.
        QQuickItem* supportHint = findItem(window->contentItem(), QStringLiteral("supportHint"));
        QVERIFY(supportHint && findItem(window->contentItem(), QStringLiteral("supportKofi")) &&
                findItem(window->contentItem(), QStringLiteral("supportPaypal")));
        QVERIFY(supportHint->property("text").toString().contains(QStringLiteral("Kaffee")));
        QObject* settingsDialog = settings;
        const QVariantMap urls = settingsDialog->property("supportUrls").toMap();
        QVERIFY(urls.value(QStringLiteral("kofi")).toString().startsWith(QStringLiteral("https://ko-fi.com/")));
        QVERIFY(urls.value(QStringLiteral("paypal")).toString().startsWith(QStringLiteral("https://www.paypal.com/")));
        // The key from the e-mail goes in by paste; spaces and line breaks from the mail fall away.
        QQuickItem* keyField = findItem(window->contentItem(), QStringLiteral("settingsKeyField"));
        QVERIFY(keyField != nullptr);
        QVERIFY(keyField->property("selectByMouse").toBool());
        QObject* keyMenu = keyField->findChild<QObject*>(QStringLiteral("keyFieldMenu"));
        QVERIFY(keyMenu != nullptr);
        QGuiApplication::clipboard()->setText(QStringLiteral("  PT1-abc\r\n def \n"));
        QTRY_VERIFY(keyField->property("canPaste").toBool());
        QMetaObject::invokeMethod(keyField, "paste");
        QCOMPARE(keyField->property("text").toString(), QStringLiteral("PT1-abcdef"));
        // "Übernehmen" always answers: a wrong key in `warn`, and the key stays in the field.
        QQuickItem* keyApply = findItem(window->contentItem(), QStringLiteral("settingsKeyApply"));
        QQuickItem* keyResult = findItem(window->contentItem(), QStringLiteral("settingsKeyResult"));
        QVERIFY(keyApply && keyResult);
        // The page need not be the shown one here, so the text is checked, not the visibility.
        QVERIFY(keyResult->property("text").toString().isEmpty());
        keyField->setProperty("text", QStringLiteral("PT1-kein.gueltiger.schluessel"));
        QMetaObject::invokeMethod(keyApply, "clicked");
        QVERIFY(!keyResult->property("accepted").toBool());
        QVERIFY(!keyResult->property("text").toString().isEmpty());
        QCOMPARE(keyField->property("text").toString(), QStringLiteral("PT1-kein.gueltiger.schluessel"));
        keyField->setProperty("text", QString());
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_about.png"));
        }
        // New version: without checking no hint and no download.
        QVERIFY(findItem(window->contentItem(), QStringLiteral("aboutUpdate")) != nullptr);
        QQuickItem* download = findItem(window->contentItem(), QStringLiteral("updateDownload"));
        QVERIFY(download != nullptr && !download->isVisible());
        QQuickItem* hint = findItem(window->contentItem(), QStringLiteral("updateHint"));
        QVERIFY(hint != nullptr && !hint->isVisible());
        // With STYXMTR_LIVE_UPDATE against the real GitHub: hint and download button.
        if (qEnvironmentVariableIsSet("STYXMTR_LIVE_UPDATE")) {
            radio.updates()->setCurrentVersion(QStringLiteral("0.7.0b1"));
            radio.updates()->check();
            QTRY_VERIFY_WITH_TIMEOUT(download->isVisible(), 20000);
            QVERIFY(hint->isVisible());
            if (!shots.isEmpty()) {
                QTest::qWait(300);
                qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                         QStringLiteral("/settings_about_update.png"));
            }
        }
        // Bug report: "Zum Fehlerbericht" leads there, the report is created by itself and
        // contains all sections.
        auto* toReport = findIn<QObject>(window, QStringLiteral("aboutToReport"));
        QVERIFY(toReport != nullptr);
        QMetaObject::invokeMethod(toReport, "clicked");
        QCOMPARE(tabs->property("currentIndex").toInt(), 9);
        QQuickItem* reportText = findItem(window->contentItem(), QStringLiteral("reportText"));
        QVERIFY(reportText != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(reportText->property("text").toString().contains(QStringLiteral("== Protokoll")),
                                 20000);
        const QString report = reportText->property("text").toString();
        QVERIFY(report.startsWith(QStringLiteral("StyXmtr-Fehlerbericht")));
        for (const char* section :
             {"== System ==", "== Verbindung ==", "== Registrierung ==", "== Ton ==", "== MIDI ==",
              "== Schnittstellen ==", "== Pluto und libiio ==", "== Konfiguration ==", "== Einstellungen =="}) {
            QVERIFY2(report.contains(QString::fromLatin1(section)), section);
        }
        QVERIFY(report.contains(QStringLiteral("Qt: ") + QString::fromLatin1(qVersion())));
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots + QStringLiteral("/settings_report.png"));
        }
        tabs->setProperty("currentIndex", 0);
    }
    QMetaObject::invokeMethod(settings, "close");
    QTRY_VERIFY(!settings->property("visible").toBool());
}

// Settings > Farbschemata: copy, preview, discard, save, rename, errors, delete, and the
// question on closing (K21).
void TstApp::mainWindowColorSchemeEditor() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& shots = mainWindow_->shots;
    QObject* settings = mainWindow_->settings;
    auto* settingsWindow = qobject_cast<QQuickWindow*>(settings);
    QVERIFY(settingsWindow != nullptr);
    auto* store =
        mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme")->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    auto* waterfall = mainWindow_->waterfall;
    auto* schemes = app::ScopeSchemes::instance();
    const QString before = store->property("scopeColors").toString();
    store->setProperty("scopeColors", QStringLiteral("def3"));
    QObject* popup = settings->findChild<QObject*>(QStringLiteral("settingsCloseQuestion"));
    QQuickItem* tabs = findItem(window->contentItem(), QStringLiteral("settingsTabs"));
    QVERIFY(popup && tabs);
    QQuickItem* editor = nullptr;
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const auto call = [&](const char* method) { QVERIFY(QMetaObject::invokeMethod(editor, method)); };
    const auto click = [&](const char* name) {
        QQuickItem* button = item(name);
        QVERIFY2(button != nullptr, name);
        QVERIFY2(button->isEnabled(), name);
        QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    };
    const auto press = [&](const char* name) { // buttons of the question: with the mouse
        QQuickItem* button = item(name);
        QVERIFY(button != nullptr);
        QTest::mouseClick(settingsWindow, Qt::LeftButton, {},
                          button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
    };
    const auto setName = [&](const QString& name) {
        QVERIFY(QMetaObject::invokeMethod(editor, "setName", Q_ARG(QVariant, name)));
    };
    const auto openPage = [&] {
        QMetaObject::invokeMethod(settings, "open");
        QTRY_VERIFY(settingsWindow->isVisible());
        tabs->setProperty("currentIndex", 11);
        editor = item("colorSchemeEditor");
        QVERIFY(editor != nullptr);
        QTRY_VERIFY(editor->isVisible());
    };
    const auto colorsOf = [&] { return editor->property("colors").toStringList(); };

    // The page has its button in the bar and starts with the scheme of Bandscope > Colors.
    openPage();
    QVERIFY(item("colorSchemesTab") != nullptr);
    QCOMPARE(item("settingsTitle")->property("text").toString(), item("colorSchemesTab")->property("text").toString());
    QCOMPARE(editor->property("choice").toString(), QStringLiteral("def3"));
    QVERIFY(editor->property("builtin").toBool());
    QVERIFY(!item("schemeName")->isEnabled());
    QVERIFY(!item("schemeSave")->isEnabled());
    QVERIFY(!item("schemeDelete")->isEnabled());
    QCOMPARE(colorsOf().size(), 5);
    QCOMPARE(colorsOf().first(), QStringLiteral("#060a1a"));
    QVERIFY(item("schemeColor4") != nullptr);

    // The area under the spectrum trace belongs to the scheme: a gradient for Def#3,
    // and the box stays locked there like the colours.
    QQuickItem* fill = item("schemeFill");
    QVERIFY(fill != nullptr);
    QVERIFY(!fill->isEnabled());
    QCOMPARE(fill->property("currentIndex").toInt(), 0);
    QCOMPARE(schemes->palette(QStringLiteral("def3")).fill, QStringLiteral("gradient"));
    QCOMPARE(schemes->palette(QStringLiteral("def1")).fill, QStringLiteral("line"));

    // "Neu": an unsaved copy, shown at once in all displays.
    click("schemeNew");
    QVERIFY(editor->property("dirty").toBool());
    const QString copyName = editor->property("name").toString();
    QVERIFY(copyName.startsWith(QStringLiteral("StyXmtr Def#3 ")));
    QVERIFY(schemes->previewing());
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->colors(), QStringLiteral("preview"), 2000);
    QVERIFY(!item("schemeChoice")->isEnabled());
    QVERIFY(
        QMetaObject::invokeMethod(editor, "setColor", Q_ARG(QVariant, 0), Q_ARG(QVariant, QStringLiteral("#102030"))));
    QCOMPARE(schemes->palette(QStringLiteral("preview")).map.front(), qRgb(16, 32, 48));
    call("insertColor"); // behind colour 1: halfway to colour 2
    QCOMPARE(colorsOf().size(), 6);
    QCOMPARE(colorsOf().at(1), QStringLiteral("#0f2754"));
    QCOMPARE(editor->property("selectedIndex").toInt(), 1);
    call("removeColor");
    QCOMPARE(colorsOf().size(), 5);
    QVERIFY(
        QMetaObject::invokeMethod(editor, "setColor", Q_ARG(QVariant, -1), Q_ARG(QVariant, QStringLiteral("#ff00ff"))));
    QCOMPARE(schemes->palette(QStringLiteral("preview")).curve, QColor(255, 0, 255));
    // The fill choice is part of the preview at once, for every option.
    QVERIFY(fill->isEnabled());
    for (const auto& [index, value] : {std::pair(1, "solid"), std::pair(2, "line"), std::pair(0, "gradient")}) {
        QVERIFY(QMetaObject::invokeMethod(fill, "activated", Q_ARG(int, index)));
        QCOMPARE(editor->property("fill").toString(), QString::fromLatin1(value));
        QCOMPARE(schemes->palette(QStringLiteral("preview")).fill, QString::fromLatin1(value));
        QTRY_COMPARE(fill->property("currentIndex").toInt(), index);
    }
    if (!shots.isEmpty()) {
        QTest::qWait(300);
        settingsWindow->grabWindow().save(shots + QStringLiteral("/settings_colorschemes.png"));
    }

    // Closing asks; Discard ends the preview and saves nothing.
    QVERIFY(!settingsWindow->close());
    QTRY_VERIFY(popup->property("visible").toBool());
    const QString question = item("settingsCloseText")->property("text").toString();
    QVERIFY2(question.contains(copyName), qPrintable(question));
    press("settingsCloseDiscard");
    QTRY_VERIFY(!settingsWindow->isVisible());
    QVERIFY(!schemes->previewing());
    QVERIFY(schemes->names().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->colors(), QStringLiteral("def3"), 2000);

    // Apply saves the copy, and it becomes the scheme of Bandscope > Colors.
    openPage();
    click("schemeNew");
    setName(QStringLiteral("Test F3"));
    QVERIFY(
        QMetaObject::invokeMethod(editor, "setColor", Q_ARG(QVariant, 4), Q_ARG(QVariant, QStringLiteral("#ffffff"))));
    QVERIFY(QMetaObject::invokeMethod(item("schemeFill"), "activated", Q_ARG(int, 2)));
    QVERIFY(!settingsWindow->close());
    QTRY_VERIFY(popup->property("visible").toBool());
    press("settingsCloseApply");
    QTRY_VERIFY(!settingsWindow->isVisible());
    QCOMPARE(schemes->names(), QStringList{QStringLiteral("Test F3")});
    QCOMPARE(store->property("scopeColors").toString(), QStringLiteral("user:Test F3"));
    QVERIFY(!schemes->previewing());
    QTRY_COMPARE_WITH_TIMEOUT(waterfall->colors(), QStringLiteral("user:Test F3"), 2000);
    QCOMPARE(schemes->scheme(QStringLiteral("Test F3")).value(QStringLiteral("map")).toStringList().last(),
             QStringLiteral("#ffffff"));
    // Saved with the scheme: in the file, and the displays draw the line only.
    QCOMPARE(schemes->scheme(QStringLiteral("Test F3")).value(QStringLiteral("fill")).toString(),
             QStringLiteral("line"));
    QCOMPARE(schemes->palette(QStringLiteral("user:Test F3")).fill, QStringLiteral("line"));
    {
        QFile file(QDir(schemes->folder()).filePath(QStringLiteral("Test F3.json")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("fill")).toString(),
                 QStringLiteral("line"));
    }

    // Opened again the page shows it; a new name with "Speichern" renames it.
    openPage();
    QCOMPARE(editor->property("choice").toString(), QStringLiteral("user:Test F3"));
    QVERIFY(!editor->property("builtin").toBool());
    QVERIFY(item("schemeName")->isEnabled());
    QVERIFY(item("schemeDelete")->isEnabled());
    setName(QStringLiteral("Test F3b"));
    QVERIFY(editor->property("dirty").toBool());
    click("schemeSave");
    QCOMPARE(schemes->names(), QStringList{QStringLiteral("Test F3b")});
    QCOMPARE(store->property("scopeColors").toString(), QStringLiteral("user:Test F3b"));
    QCOMPARE(editor->property("choice").toString(), QStringLiteral("user:Test F3b"));
    QVERIFY(!editor->property("dirty").toBool());
    QVERIFY(!editor->property("messageIsError").toBool());
    QVERIFY(!editor->property("message").toString().isEmpty());

    // A taken name is refused, the page shows why; Verwerfen goes back.
    click("schemeNew");
    setName(QStringLiteral("StyXmtr Def#2"));
    click("schemeSave");
    QVERIFY(editor->property("messageIsError").toBool());
    QVERIFY(item("schemeMessage")->isVisible());
    QVERIFY(editor->property("dirty").toBool());
    click("schemeDiscard");
    QVERIFY(!editor->property("dirty").toBool());
    QVERIFY(!schemes->previewing());
    QCOMPARE(schemes->names(), QStringList{QStringLiteral("Test F3b")});

    // Apply in the question with a scheme that cannot be saved: the window stays open on the page.
    click("schemeNew");
    setName(QString());
    tabs->setProperty("currentIndex", 0);
    QVERIFY(!settingsWindow->close());
    QTRY_VERIFY(popup->property("visible").toBool());
    press("settingsCloseApply");
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(settingsWindow->isVisible());
    QCOMPARE(tabs->property("currentIndex").toInt(), 11);
    QVERIFY(editor->property("messageIsError").toBool());
    click("schemeDiscard");
    QVERIFY(settingsWindow->close());
    QTRY_VERIFY(!settingsWindow->isVisible());

    // Deleting asks on the page; the displays go back to Default.
    openPage();
    click("schemeDelete");
    QVERIFY(item("schemeDeleteQuestion")->isVisible());
    click("schemeDeleteNo");
    QVERIFY(!item("schemeDeleteQuestion")->isVisible());
    QCOMPARE(schemes->names().size(), 1);
    click("schemeDelete");
    click("schemeDeleteYes");
    QVERIFY(schemes->names().isEmpty());
    QCOMPARE(store->property("scopeColors").toString(), QStringLiteral("def1"));
    QCOMPARE(editor->property("choice").toString(), QStringLiteral("def1"));
    QVERIFY(settingsWindow->close());
    QTRY_VERIFY(!settingsWindow->isVisible());
    store->setProperty("scopeColors", before);
}

// The footer opens Settings > Radio with the connection at the top.
void TstApp::mainWindowFooterOpensTrxControl() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    QQuickWindow* window = mainWindow_->window;
    auto& theme = mainWindow_->theme;
    auto& shots = mainWindow_->shots;
    auto& settings = mainWindow_->settings;
    {
        auto* footer = findIn<QObject>(window, QStringLiteral("connectionButton"));
        QVERIFY(footer != nullptr);
        QMetaObject::invokeMethod(footer, "clicked");
        QTRY_VERIFY(settings->property("visible").toBool());
        QQuickItem* tabs = findItem(window->contentItem(), QStringLiteral("settingsTabs"));
        QCOMPARE(tabs->property("currentIndex").toInt(), 2);
        QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("connectionPanel"));
        QQuickItem* choice = findItem(window->contentItem(), QStringLiteral("radioChoice"));
        QVERIFY(panel && choice);
        QTRY_VERIFY(panel->isVisible());
        QCOMPARE(choice->property("currentIndex").toInt(), 0); // at the emulated transponder
        QVERIFY(!findItem(window->contentItem(), QStringLiteral("radioDelete"))->property("enabled").toBool());
        QVERIFY(!findItem(window->contentItem(), QStringLiteral("radioDetails"))->isVisible());
        QVERIFY(findItem(window->contentItem(), QStringLiteral("connectButton"))->property("enabled").toBool());
        // The scroll bar lies next to the controls, not on top of them.
        {
            QQuickItem* page = findItem(window->contentItem(), QStringLiteral("trxPage"));
            QQuickItem* connect = findItem(window->contentItem(), QStringLiteral("connectButton"));
            QVERIFY(page && connect);
            auto* bar = page->property("ScrollBar.vertical").value<QQuickItem*>();
            if (bar == nullptr) { // attached property: search via the children
                for (QQuickItem* child : page->childItems()) {
                    if (QString::fromLatin1(child->metaObject()->className()).contains(QStringLiteral("ScrollBar")) &&
                        child->property("orientation").toInt() == Qt::Vertical) {
                        bar = child;
                    }
                }
            }
            QVERIFY(bar != nullptr);
            QTRY_VERIFY(bar->isVisible()); // the page is longer than the window
            // Transmit buffer: empty shows the value of the configuration.
            QQuickItem* txBuffer = findItem(window->contentItem(), QStringLiteral("txBufferField"));
            QVERIFY(txBuffer != nullptr);
            QCOMPARE(txBuffer->property("placeholderText").toString(), QStringLiteral("120"));
            // Sample rate: first "as in the configuration", then the four steps.
            QQuickItem* rateBox = findItem(window->contentItem(), QStringLiteral("sampleRateChoice"));
            QVERIFY(rateBox != nullptr);
            QCOMPARE(rateBox->property("count").toInt(), 5);
            QCOMPARE(rateBox->property("currentIndex").toInt(), 0);
            // The choice of the radio ends with the left column of the HintRows below.
            QQuickItem* hintRight = findItem(window->contentItem(), QStringLiteral("xoRowHint"));
            QVERIFY(hintRight != nullptr);
            QCOMPARE(choice->width(), 380.0); // the fields below it: mainWindowRadioSelector
            QVERIFY(choice->mapToScene(QPointF(choice->width(), 0)).x() < hintRight->mapToScene(QPointF(0, 0)).x());
            // The spacing follows the bar one tick later.
            QTRY_VERIFY2(connect->mapToItem(page, QPointF(connect->width(), 0)).x() <= bar->x(),
                         qPrintable(QStringLiteral("Knopf bis %1, Leiste ab %2")
                                        .arg(connect->mapToItem(page, QPointF(connect->width(), 0)).x())
                                        .arg(bar->x())));
        }
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            qobject_cast<QQuickWindow*>(settings)->grabWindow().save(shots +
                                                                     QStringLiteral("/settings_connection.png"));
        }
        tabs->setProperty("currentIndex", 0);
        // Height of the waterfall display with the mouse wheel: 10 px per notch.
        {
            QQuickItem* height = findItem(window->contentItem(), QStringLiteral("scopeHeightSlider"));
            QVERIFY(height != nullptr);
            QTRY_VERIFY(height->isVisible());
            // In a standard layout (the tests run in their own layout "Test").
            QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout",
                                              Q_ARG(QVariant, QStringLiteral("Layout StyXmtr Def#1"))));
            const int before = theme->property("store").value<QObject*>()->property("scopeHeight").toInt();
            // Over the window, like a real mouse: only that way does the wheel reach the
            // WheelHandler.
            const QPointF at = height->mapToScene(QPointF(height->width() / 2, height->height() / 2));
            QWheelEvent up(at, height->window()->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton,
                           Qt::NoModifier, Qt::NoScrollPhase, false);
            // Locked under a standard layout (named layouts): the wheel changes nothing.
            QVERIFY(theme->property("layoutLocked").toBool());
            QCoreApplication::sendEvent(height->window(), &up);
            QTest::qWait(100);
            QCOMPARE(theme->property("store").value<QObject*>()->property("scopeHeight").toInt(), before);
            // In an own layout it turns.
            QVariant saved;
            QVERIFY(QMetaObject::invokeMethod(theme, "saveLayoutAs", Q_RETURN_ARG(QVariant, saved),
                                              Q_ARG(QVariant, QStringLiteral("Wheel"))));
            QVERIFY(saved.toBool());
            QTRY_VERIFY(height->isEnabled());
            QCoreApplication::sendEvent(height->window(), &up);
            QTRY_COMPARE_WITH_TIMEOUT(theme->property("store").value<QObject*>()->property("scopeHeight").toInt(),
                                      before + 10, 2000);
            QTRY_COMPARE_WITH_TIMEOUT(height->property("value").toDouble(), double(before + 10), 2000);
            // Magic Mouse on the Mac: Qt sees a trackpad, a swipe arrives in partial steps. Four
            // times 30 make one notch; the overrun does not count.
            static const QPointingDevice trackpad(
                QStringLiteral("Magic Mouse (Test)"), 4711, QInputDevice::DeviceType::TouchPad,
                QPointingDevice::PointerType::Finger,
                QInputDevice::Capability::Position | QInputDevice::Capability::Scroll |
                    QInputDevice::Capability::PixelScroll,
                1, 0);
            auto swipe = [&](int delta, Qt::ScrollPhase phase) {
                QWheelEvent part(at, height->window()->mapToGlobal(at), QPoint(0, delta / 4), QPoint(0, delta),
                                 Qt::NoButton, Qt::NoModifier, phase, false, Qt::MouseEventNotSynthesized, &trackpad);
                QCoreApplication::sendEvent(height->window(), &part);
            };
            swipe(30, Qt::ScrollBegin);
            swipe(30, Qt::ScrollUpdate);
            swipe(30, Qt::ScrollUpdate);
            swipe(30, Qt::ScrollUpdate);
            swipe(0, Qt::ScrollEnd);
            QTRY_COMPARE_WITH_TIMEOUT(theme->property("store").value<QObject*>()->property("scopeHeight").toInt(),
                                      before + 20, 2000);
            for (int i = 0; i < 8; ++i) {
                swipe(60, Qt::ScrollMomentum);
            }
            QTest::qWait(100);
            QCOMPARE(theme->property("store").value<QObject*>()->property("scopeHeight").toInt(), before + 20);
            QVERIFY(QMetaObject::invokeMethod(theme, "deleteLayout", Q_RETURN_ARG(QVariant, saved),
                                              Q_ARG(QVariant, QStringLiteral("Wheel"))));
            QVERIFY(theme->property("layoutLocked").toBool());
            theme->property("store").value<QObject*>()->setProperty("scopeHeight", before);
            QTRY_COMPARE_WITH_TIMEOUT(height->property("value").toDouble(), double(before), 2000);
            QVERIFY(QMetaObject::invokeMethod(theme, "selectLayout", Q_ARG(QVariant, QStringLiteral("Test"))));
        }
        // Arrow keys (reported 21 Dec 2026, before only the mouse worked): after a click
        // the slider has the focus, right one step up, left one step down, with the
        // same result as dragging.
        {
            QObject* store = theme->property("store").value<QObject*>();
            const auto sliderIn = [&](const char* name) -> QQuickItem* {
                QQuickItem* item = findItem(window->contentItem(), QString::fromLatin1(name));
                if (item == nullptr || item->inherits("QQuickSlider")) {
                    return item;
                }
                for (QQuickItem* child : item->childItems()) {
                    if (child->inherits("QQuickSlider")) {
                        return child;
                    }
                }
                return nullptr;
            };
            struct Case {
                const char* name;
                const char* key;
                double step;
            };
            for (const Case& c :
                 {Case{"scopeHeightSlider", "scopeHeight", 10.0}, Case{"fineTuneRefSlider", "fineTuneRef", 1.0}}) {
                QQuickItem* slider = sliderIn(c.name);
                QVERIFY2(slider != nullptr, c.name);
                QTRY_VERIFY(slider->isVisible() && slider->isEnabled());
                const double before = store->property(c.key).toDouble();
                // Scrolled into view first: on the Mac (taller font) the second slider lies
                // below the visible part of the page.
                for (QQuickItem* up = slider->parentItem(); up != nullptr; up = up->parentItem()) {
                    if (up->inherits("QQuickFlickable")) {
                        const double y =
                            slider->mapToItem(up->property("contentItem").value<QQuickItem*>(), QPointF(0, 0)).y();
                        const double most = std::max(0.0, up->property("contentHeight").toDouble() - up->height());
                        up->setProperty("contentY", std::clamp(y - up->height() / 2, 0.0, most));
                        break;
                    }
                }
                QTest::qWait(50);
                // Click on the handle: it stays where it is, the slider gets the focus.
                QQuickItem* handle = slider->property("handle").value<QQuickItem*>();
                QVERIFY(handle != nullptr);
                const QPointF at = handle->mapToScene(QPointF(handle->width() / 2, handle->height() / 2));
                QVERIFY2(slider->window()->contentItem()->contains(at),
                         qPrintable(QStringLiteral("%1 at %2,%3, window %4 x %5")
                                        .arg(QLatin1String(c.name))
                                        .arg(at.x())
                                        .arg(at.y())
                                        .arg(slider->window()->width())
                                        .arg(slider->window()->height())));
                QTest::mouseClick(slider->window(), Qt::LeftButton, Qt::NoModifier, at.toPoint());
                QTRY_VERIFY2(slider->hasActiveFocus(),
                             [&] {
                                 QQuickItem* focused = slider->window()->activeFocusItem();
                                 return QStringLiteral("%1: focus on %2 %3, policy %4, value %5")
                                     .arg(QLatin1String(c.name))
                                     .arg(focused ? QString::fromLatin1(focused->metaObject()->className())
                                                  : QStringLiteral("-"))
                                     .arg(focused ? focused->objectName() : QString())
                                     .arg(slider->property("focusPolicy").toInt())
                                     .arg(slider->property("value").toDouble())
                                     .toLocal8Bit();
                             }()
                                 .constData());
                QObject* radioObject = window->property("radio").value<QObject*>();
                QVERIFY(radioObject != nullptr);
                const QVariant stepBefore = radioObject->property("stepHz");
                QCOMPARE(store->property(c.key).toDouble(), before);
                QTest::keyClick(slider->window(), Qt::Key_Right);
                QTRY_COMPARE_WITH_TIMEOUT(store->property(c.key).toDouble(), before + c.step, 2000);
                QTest::keyClick(slider->window(), Qt::Key_Left);
                QTRY_COMPARE_WITH_TIMEOUT(store->property(c.key).toDouble(), before, 2000);
                // The arrow keys of the main window (tuning step, tuning) stay quiet.
                QCOMPARE(radioObject->property("stepHz"), stepBefore);
            }
        }
        QMetaObject::invokeMethod(settings, "close");
    }
}

// The language changes without a restart and comes back.
// Status line below the large frequency display (K26, requested by the author,
// 21 Dec 2026): list or tiles, chosen under Settings > Darstellung, off hides it.
// Each entry follows the state its button shows.
void TstApp::mainWindowStatusLine() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    QQuickWindow* window = mainWindow_->window;
    QObject* theme = mainWindow_->engine->singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme != nullptr);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    const QString before = store->property("statusLine").toString();
    store->setProperty("statusLine", QStringLiteral("list")); // the default; an earlier run may have left another
    // Wide enough for the whole page: at the start size the page is wider than the
    // window, and on the Mac (wider font) tiles at the end of a row lie outside it.
    const QSize sizeBefore = window->size();
    window->resize(1600 + window->property("memoryColumnWidth").toInt(), sizeBefore.height());
    const auto restoreSize = qScopeGuard([&] { window->resize(sizeBefore); });
    auto* strip = findIn<QQuickItem>(window, QStringLiteral("statusStrip"));
    QVERIFY(strip != nullptr);
    QTRY_VERIFY(strip->isVisible());
    const auto entry = [&](const char* key) {
        return findIn<QQuickItem>(window, QStringLiteral("status_") + QString::fromLatin1(key));
    };
    const auto text = [&](const char* key) {
        QQuickItem* item = entry(key);
        if (!item) {
            return QString();
        }
        for (QQuickItem* child : item->childItems()) {
            if (child->inherits("QQuickText")) {
                return child->property("text").toString();
            }
        }
        return QString();
    };
    const auto colour = [&](const char* key) {
        QQuickItem* item = entry(key);
        for (QQuickItem* child : item ? item->childItems() : QList<QQuickItem*>()) {
            if (child->inherits("QQuickText")) {
                return child->property("color").value<QColor>();
            }
        }
        return QColor();
    };
    // All 26 functions are there; memories and memory receivers one by one.
    for (const char* key :
         {"band",   "mode", "filter", "agc",   "nr",   "sql", "notch",  "afset1",   "afset2",  "afmute",
          "rxmute", "vfoa", "vfob",   "split", "ptt",  "rit", "xit",    "autovfo",  "autorit", "micmute",
          "micnr",  "eq",   "vox",    "peep",  "cwid", "mr1", "record", "iqrecord", "qtoc"}) {
        QVERIFY2(entry(key) != nullptr, key);
    }
    QVERIFY(entry("m1") == nullptr); // memory buttons have no state
    // Two rows of whole groups in alphabetical order of their names (requested by the
    // author, 22 Dec 2026): Audio, Band/Mode, Empfang, Memory-Receiver / Recording,
    // Transmit, Tune, VFO. All eight receivers on show, so both rows are at their longest.
    const QVariant receiverCount = store->property("memoryReceivers");
    store->setProperty("memoryReceivers", 8);
    QTRY_VERIFY(entry("mr8") != nullptr);
    const QList<QStringList> expectedRows{{"afset1", "afset2", "afmute", "rxmute", "micmute", "micnr", "eq",  "band",
                                           "mode",   "filter", "nr",     "notch",  "agc",     "sql",   "mr1", "mr2",
                                           "mr3",    "mr4",    "mr5",    "mr6",    "mr7",     "mr8"},
                                          {"record", "iqrecord", "ptt", "vox", "peep", "cwid", "qtoc", "vfoa", "vfob",
                                           "split", "rit", "xit", "autovfo", "autorit"}};
    for (int r = 0; r < expectedRows.size(); ++r) {
        auto* row = findIn<QQuickItem>(window, QStringLiteral("statusRow%1").arg(r + 1));
        QVERIFY(row != nullptr);
        QTRY_VERIFY(row->width() > 0); // laid out
        // On one line when the entries fit, else wrapped (the Mac and Linux have wider
        // fonts than Windows, the test window is narrow).
        double need = 0;
        int count = 0;
        for (QQuickItem* child : row->childItems()) {
            if (child->objectName().startsWith(QStringLiteral("status_")) && child->isVisible()) {
                need += child->width();
                ++count;
            }
        }
        need += row->property("spacing").toDouble() * std::max(0, count - 1);
        if (need <= row->width()) {
            QTRY_COMPARE(row->height(), 16.0); // on one line, nothing wrapped
        } else {
            QVERIFY2(row->height() > 16.0, qPrintable(QStringLiteral("need %1 of %2").arg(need).arg(row->width())));
        }
        QStringList keys;
        double right = 0;
        for (QQuickItem* child : row->childItems()) {
            right = std::max(right, child->x() + child->width());
            if (child->objectName().startsWith(QStringLiteral("status_"))) {
                keys << child->objectName().mid(7);
            }
        }
        QCOMPARE(keys, expectedRows.at(r));
        qInfo() << "status row" << r + 1 << "right" << right << "of" << row->width() << "height" << row->height();
    }
    store->setProperty("memoryReceivers", receiverCount);
    QTRY_COMPARE(text("mode"), radio.mode());
    // VFO A/B and split as on the buttons; PTT in dim while receiving.
    radio.setVfo(QStringLiteral("vfo_a"));
    QTRY_COMPARE_WITH_TIMEOUT(colour("vfoa"), theme->property("text").value<QColor>(), 3000);
    QCOMPARE(colour("vfob"), theme->property("dim").value<QColor>());
    radio.setVfo(QStringLiteral("split"), true);
    QTRY_COMPARE_WITH_TIMEOUT(colour("split"), theme->property("text").value<QColor>(), 3000);
    radio.setVfo(QStringLiteral("split"), false);
    QTRY_COMPARE_WITH_TIMEOUT(colour("split"), theme->property("dim").value<QColor>(), 3000);
    QCOMPARE(colour("ptt"), theme->property("dim").value<QColor>());
    // RIT: off in dim, on in text with its offset.
    const QColor dim = theme->property("dim").value<QColor>();
    const QColor normal = theme->property("text").value<QColor>();
    radio.setVfo(QStringLiteral("rit"), false);
    QTRY_COMPARE(colour("rit"), dim);
    QCOMPARE(text("rit"), QStringLiteral("RIT"));
    radio.setVfo(QStringLiteral("rit_offset"), 120);
    radio.setVfo(QStringLiteral("rit"), true);
    QTRY_COMPARE_WITH_TIMEOUT(text("rit"), QStringLiteral("RIT +120"), 3000);
    QCOMPARE(colour("rit"), normal);
    // Mic Mute in warn.
    auto* transmit = radio.property("transmit").value<QObject*>();
    QVERIFY(transmit != nullptr);
    transmit->setProperty("micMuted", true);
    QTRY_COMPARE(colour("micmute"), theme->property("warn").value<QColor>());
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/status_list.png"));
    }
    // Tiles: the frame shows the state.
    store->setProperty("statusLine", QStringLiteral("tiles"));
    QTRY_COMPARE(strip->property("look").toString(), QStringLiteral("tiles"));
    QQuickItem* frame = nullptr;
    QVERIFY(entry("rit") != nullptr);
    for (QQuickItem* child : entry("rit")->childItems()) {
        if (child->inherits("QQuickRectangle")) {
            frame = child;
        }
    }
    QVERIFY(frame != nullptr);
    QTRY_VERIFY(frame->isVisible());
    QCOMPARE(QQmlProperty::read(frame, QStringLiteral("border.color")).value<QColor>(),
             theme->property("accent").value<QColor>());
    if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/status_tiles.png"));
        for (int r = 1; r <= 2; ++r) {
            auto* row = findIn<QQuickItem>(window, QStringLiteral("statusRow%1").arg(r));
            qInfo() << "tiles row" << r << "height" << row->height() << "of width" << row->width();
        }
    }
    transmit->setProperty("micMuted", false);
    radio.setVfo(QStringLiteral("rit"), false);
    radio.setVfo(QStringLiteral("rit_offset"), 0);
    // Memory receivers: on only while switched on (filled does not count), green
    // while holding the audio (requested by the author, 21 Dec 2026).
    {
        store->setProperty("statusLine", QStringLiteral("list"));
        auto* column = findIn<QObject>(window, QStringLiteral("memoryRxColumn"));
        QVERIFY(column != nullptr);
        QObject* rxStore = nullptr;
        for (QObject* child : column->children()) {
            if (child->property("category").toString() == QStringLiteral("ui/memoryRx")) {
                rxStore = child;
            }
        }
        QVERIFY(rxStore != nullptr);
        const QString saved = rxStore->property("receivers").toString();
        const double hz = radio.frequencyHz();
        const QString filledOff = QStringLiteral("[{\"hz\":%1,\"mode\":\"USB\",\"on\":false}]").arg(hz, 0, 'f', 0);
        rxStore->setProperty("receivers", filledOff);
        QTRY_COMPARE(colour("mr1"), dim); // filled, but off
        rxStore->setProperty("receivers", QString(filledOff).replace(QStringLiteral("false"), QStringLiteral("true")));
        QTRY_COMPARE(colour("mr1"), normal);
        column->setProperty("held", 0);
        QTRY_COMPARE(colour("mr1"), theme->property("good").value<QColor>());
        column->setProperty("held", -1);
        QTRY_COMPARE(colour("mr1"), normal);
        rxStore->setProperty("receivers", saved);
        // Only as many as set under Darstellung > Memory-Receiver.
        const QVariant count = store->property("memoryReceivers");
        store->setProperty("memoryReceivers", 3);
        QTRY_COMPARE(column->property("shownCount").toInt(), 3);
        QTRY_VERIFY(entry("mr4") == nullptr);
        QVERIFY(entry("mr3") != nullptr);
        store->setProperty("memoryReceivers", count);
    }
    // Tiles take clicks like the buttons, functions with more values step through them
    // (requested by the author, 22 Dec 2026); the list only shows.
    {
        const auto click = [&](const char* key) {
            QQuickItem* item = entry(key);
            const QPoint at = item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
            QVERIFY2(window->contentItem()->contains(at), key);
            QTest::mouseClick(window, Qt::LeftButton, {}, at);
        };
        const auto rx = [&](const char* key) { return radio.property("rx").toMap().value(QString::fromLatin1(key)); };
        const auto vfo = [&](const char* key) { return radio.property("vfo").toMap().value(QString::fromLatin1(key)); };
        // List: no reaction.
        const QVariant agcBefore = rx("agc");
        QTRY_VERIFY(entry("agc")->width() > 0);
        click("agc");
        QTest::qWait(200);
        QCOMPARE(rx("agc"), agcBefore);
        store->setProperty("statusLine", QStringLiteral("tiles"));
        QTRY_COMPARE(strip->property("look").toString(), QStringLiteral("tiles"));
        QTest::qWait(100);
        // Between the band scope and the large frequency display (requested by the
        // author, 22 Dec 2026), 16 px from the band edges above and from the
        // frequency row below.
        auto* below = findIn<QQuickItem>(window, QStringLiteral("frequencyRow"));
        auto* txLine = findIn<QQuickItem>(window, QStringLiteral("txLine"));
        QVERIFY(below != nullptr && txLine != nullptr);
        QQuickItem* above = txLine->parentItem();
        QCOMPARE(strip->parentItem(), below->parentItem());
        QCOMPARE(strip->y() - above->y() - above->height(), 16.0);
        QCOMPARE(below->y() - strip->y() - strip->height(), 16.0);
        // The tile stays the same item when its state changes.
        QPointer<QQuickItem> tile = entry("agc");
        // AGC: off, slow, fast and round again.
        radio.setRx(QStringLiteral("agc"), QStringLiteral("off"));
        QTRY_COMPARE_WITH_TIMEOUT(rx("agc").toString(), QStringLiteral("off"), 3000);
        for (const char* wanted : {"slow", "fast", "off"}) {
            click("agc");
            QTRY_COMPARE_WITH_TIMEOUT(rx("agc").toString(), QString::fromLatin1(wanted), 3000);
        }
        QVERIFY(!tile.isNull());
        QCOMPARE(tile.data(), entry("agc"));
        // A new value moves nothing, neither as a list nor as tiles (requested by the
        // author, 22 Dec 2026).
        const auto places = [&] {
            QStringList out;
            for (int r = 1; r <= 2; ++r) {
                auto* line = findIn<QQuickItem>(window, QStringLiteral("statusRow%1").arg(r));
                for (QQuickItem* child : line->childItems()) {
                    double textX = 0;
                    for (QQuickItem* part : child->childItems()) {
                        if (part->inherits("QQuickText")) {
                            textX = part->x();
                            if (part->width() > child->width() + 0.5) {
                                out << QStringLiteral("too wide: %1 %2 > %3")
                                           .arg(child->objectName())
                                           .arg(part->width())
                                           .arg(child->width());
                            }
                        }
                    }
                    if (child->width() > 0) {
                        out << QStringLiteral("%1 %2 %3 %4 %5")
                                   .arg(child->objectName())
                                   .arg(child->x())
                                   .arg(child->y())
                                   .arg(child->width())
                                   .arg(textX);
                    }
                }
            }
            return out;
        };
        const QString modeStart = radio.mode();
        for (const char* look : {"list", "tiles"}) {
            store->setProperty("statusLine", QString::fromLatin1(look));
            QTRY_COMPARE(strip->property("look").toString(), QString::fromLatin1(look));
            QTest::qWait(100);
            const QStringList placesBefore = places();
            QVERIFY2(placesBefore.filter(QStringLiteral("too wide")).isEmpty(),
                     qPrintable(placesBefore.filter(QStringLiteral("too wide")).join(QStringLiteral(", "))));
            const auto still = [&](const char* what) {
                QTest::qWait(50);
                QVERIFY2(places() == placesBefore, what);
            };
            for (const char* value : {"slow", "fast", "off"}) {
                radio.setRx(QStringLiteral("agc"), QString::fromLatin1(value));
                QTRY_COMPARE_WITH_TIMEOUT(rx("agc").toString(), QString::fromLatin1(value), 3000);
                still("agc");
            }
            for (const int hz : {-2500, 5, 2500}) {
                for (const char* key : {"rit", "xit"}) {
                    radio.setVfo(QString::fromLatin1(key) + QStringLiteral("_offset"), hz);
                    radio.setVfo(QString::fromLatin1(key), true);
                    QTRY_VERIFY_WITH_TIMEOUT(text(key).size() > 4, 3000);
                    still(key);
                }
            }
            for (const char* key : {"rit", "xit"}) {
                radio.setVfo(QString::fromLatin1(key), false);
                QTRY_COMPARE_WITH_TIMEOUT(text(key).size(), 3, 3000);
                radio.setVfo(QString::fromLatin1(key) + QStringLiteral("_offset"), 0);
                still(key);
            }
            for (const QVariant& mode : window->property("shownModes").toList()) {
                radio.setMode(mode.toString());
                QTRY_COMPARE_WITH_TIMEOUT(text("mode"), mode.toString(), 5000);
                still("mode");
            }
            radio.setMode(modeStart);
            QTRY_COMPARE_WITH_TIMEOUT(text("mode"), modeStart, 5000);
        }
        // Filter: four values, back where it began.
        const QString filterBefore = rx("filter").toString();
        QStringList filters;
        for (int i = 0; i < 4; ++i) {
            const QString now = rx("filter").toString();
            click("filter");
            QTRY_VERIFY_WITH_TIMEOUT(rx("filter").toString() != now, 3000);
            filters << rx("filter").toString();
        }
        QCOMPARE(QSet<QString>(filters.begin(), filters.end()).size(), 4);
        QCOMPARE(filters.last(), filterBefore);
        // SQL: off, level, level and voice, off.
        radio.setRx(QStringLiteral("squelch_on"), false);
        QTRY_VERIFY_WITH_TIMEOUT(!rx("squelch_on").toBool(), 3000);
        click("sql");
        QTRY_VERIFY_WITH_TIMEOUT(rx("squelch_on").toBool() && rx("squelch_mode").toString() == QStringLiteral("level"),
                                 3000);
        click("sql");
        QTRY_COMPARE_WITH_TIMEOUT(rx("squelch_mode").toString(), QStringLiteral("voice"), 3000);
        click("sql");
        QTRY_VERIFY_WITH_TIMEOUT(!rx("squelch_on").toBool(), 3000);
        radio.setRx(QStringLiteral("squelch_mode"), QStringLiteral("level"));
        // On and off.
        for (const char* key : {"rit", "xit", "split"}) {
            click(key);
            QTRY_VERIFY2(vfo(key).toBool(), key);
            click(key);
            QTRY_VERIFY2(!vfo(key).toBool(), key);
        }
        click("vfob");
        QTRY_COMPARE_WITH_TIMEOUT(vfo("vfo").toString(), QStringLiteral("b"), 3000);
        click("vfoa");
        QTRY_COMPARE_WITH_TIMEOUT(vfo("vfo").toString(), QStringLiteral("a"), 3000);
        click("micmute");
        QTRY_VERIFY(transmit->property("micMuted").toBool());
        click("micmute");
        QTRY_VERIFY(!transmit->property("micMuted").toBool());
        // Mode: through all that are offered and back.
        const QString modeBefore = radio.mode();
        const int modes = window->property("shownModes").toList().size();
        QVERIFY(modes > 1);
        for (int i = 0; i < modes; ++i) {
            const QString now = radio.mode();
            click("mode");
            QTRY_VERIFY_WITH_TIMEOUT(radio.mode() != now, 5000);
        }
        QCOMPARE(radio.mode(), modeBefore);
        // Band: through all in the list and back.
        const auto band = [&] { return radio.property("band").toMap().value(QStringLiteral("band")).toString(); };
        const double hzBefore = radio.frequencyHz();
        const QString bandBefore = band();
        const int bands = window->property("statusBands").toList().size();
        QVERIFY(bands > 1);
        for (int i = 0; i < bands; ++i) {
            const QString now = band();
            click("band");
            QTRY_VERIFY_WITH_TIMEOUT(band() != now, 5000);
        }
        QCOMPARE(band(), bandBefore);
        radio.setFrequency(hzBefore);
        QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), hzBefore, 5000);
        radio.setMode(modeBefore);
        QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), modeBefore, 5000);
        // Transmit is locked in this test: PTT takes no click.
        QVERIFY(!transmit->property("available").toBool());
        QVERIFY(!entry("ptt")->property("clickable").toBool());
        // Memory receiver: empty no click; off, on, held, off.
        auto* column = findIn<QObject>(window, QStringLiteral("memoryRxColumn"));
        QObject* rxStore = nullptr;
        for (QObject* child : column->children()) {
            if (child->property("category").toString() == QStringLiteral("ui/memoryRx")) {
                rxStore = child;
            }
        }
        QVERIFY(rxStore != nullptr);
        const QString saved = rxStore->property("receivers").toString();
        rxStore->setProperty("receivers", QStringLiteral("[]"));
        QTRY_VERIFY(!entry("mr1")->property("clickable").toBool());
        rxStore->setProperty(
            "receivers",
            QStringLiteral("[{\"hz\":%1,\"mode\":\"USB\",\"on\":false}]").arg(radio.frequencyHz(), 0, 'f', 0));
        QTRY_VERIFY(entry("mr1")->property("clickable").toBool());
        QVERIFY(column->property("viewsWanted").toBool());
        click("mr1");
        QTRY_COMPARE(colour("mr1"), normal);
        click("mr1");
        QTRY_COMPARE(column->property("held").toInt(), 0);
        QTRY_COMPARE(colour("mr1"), theme->property("good").value<QColor>());
        click("mr1");
        QTRY_COMPARE(column->property("held").toInt(), -1);
        QTRY_COMPARE(colour("mr1"), theme->property("placeholder").value<QColor>());
        rxStore->setProperty("receivers", saved);
    }
    // Off: hidden. The choice in the settings writes the same key.
    store->setProperty("statusLine", QStringLiteral("off"));
    QTRY_VERIFY(!strip->isVisible());
    auto* box = findIn<QObject>(window, QStringLiteral("statusLineBox"));
    QVERIFY(box != nullptr);
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 1)));
    QTRY_COMPARE(store->property("statusLine").toString(), QStringLiteral("list"));
    QTRY_VERIFY(strip->isVisible());
    // „Status“ and „Interaktiv“ (requested by the author, 22 Dec 2026).
    QTRY_COMPARE(box->property("currentText").toString(), QStringLiteral("Status"));
    QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 2)));
    QTRY_COMPARE(store->property("statusLine").toString(), QStringLiteral("tiles"));
    QTRY_COMPARE(box->property("currentText").toString(), QStringLiteral("Interaktiv"));
    store->setProperty("statusLine", before);
}

void TstApp::mainWindowFollowsLanguage() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& engine = *mainWindow_->engine;
    QQuickWindow* window = mainWindow_->window;
    auto& shots = mainWindow_->shots;
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(translations != nullptr);
    auto* settingsButton = findIn<QObject>(window, QStringLiteral("settingsButton"));
    QVERIFY(settingsButton != nullptr);
    // The decimal sign follows the selected language; frequencies group with a space
    // (since 21 Dec 2026, the footer in MHz): English 10 489.800000, German 10 489,800000.
    auto* statusFrequency = findIn<QObject>(window, QStringLiteral("statusFrequency"));
    QVERIFY(statusFrequency != nullptr);
    const QRegularExpression englishKhz(QStringLiteral("^\\d{1,3}(\u00a0\\d{3})*\\.\\d{6} MHz"));
    const QRegularExpression germanKhz(QStringLiteral("^\\d{1,3}(\u00a0\\d{3})*,\\d{6} MHz"));
    // Buttons have the same name in all languages (English); the numbers show that the
    // language changes.
    translations->setProperty("language", QStringLiteral("en"));
    QTRY_VERIFY2(englishKhz.match(statusFrequency->property("text").toString()).hasMatch(),
                 qPrintable(statusFrequency->property("text").toString()));
    if (!shots.isEmpty()) {
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/main_en.png"));
    }
    QCOMPARE(settingsButton->property("text").toString(), QStringLiteral("Settings"));
    translations->setProperty("language", QStringLiteral("fr"));
    QTRY_VERIFY2(!englishKhz.match(statusFrequency->property("text").toString()).hasMatch(),
                 qPrintable(statusFrequency->property("text").toString()));
    QCOMPARE(settingsButton->property("text").toString(), QStringLiteral("Settings"));
    translations->setProperty("language", QStringLiteral("de"));
    QCOMPARE(settingsButton->property("text").toString(), QStringLiteral("Settings"));
    QTRY_VERIFY2(germanKhz.match(statusFrequency->property("text").toString()).hasMatch(),
                 qPrintable(statusFrequency->property("text").toString()));
    // Downlink and uplink below the band scope in MHz, grouped the same way, and the
    // decimals too: 10 489,800 000 (since 23 Dec 2026).
    auto* txLine = findIn<QObject>(window, QStringLiteral("txLine"));
    QVERIFY(txLine != nullptr);
    const QRegularExpression downUp(QStringLiteral("^Downlink \\d{1,3}(\u00a0\\d{3})*,\\d{3}\u00a0\\d{3} MHz(, Uplink "
                                                   "\\d{1,3}(\u00a0\\d{3})*,\\d{3}\u00a0\\d{3} MHz)?"));
    QTRY_VERIFY2(downUp.match(txLine->property("text").toString()).hasMatch(),
                 qPrintable(txLine->property("text").toString()));
    // With an up-converter also what the Pluto itself transmits on.
    {
        auto& radio = *mainWindow_->radio;
        const QVariant powerWas = radio.powerMaxDbm();
        const auto text = [txLine] { return txLine->property("text").toString(); };
        QVERIFY(!text().contains(QStringLiteral("Pluto")));
        radio.setTxConverterMhz(1968.0);
        const QRegularExpression withPluto(
            QStringLiteral(", Uplink 2\u00a0400,(\\d{3}\u00a0\\d{3}) MHz, Pluto 432,\\1 MHz"));
        QTRY_VERIFY2_WITH_TIMEOUT(withPluto.match(text()).hasMatch(), qPrintable(text()), 15000);
        radio.setTxConverterMhz(QString());
        radio.setPowerMaxDbm(powerWas.isValid() ? powerWas : QVariant(std::nan("")));
        QTRY_VERIFY2_WITH_TIMEOUT(radio.connected() && downUp.match(text()).hasMatch() &&
                                      !text().contains(QStringLiteral("Pluto")),
                                  qPrintable(text()), 15000);
    }
    // The large display in kHz: the decimal sign of the language after the kHz digit,
    // spaces between the groups before it, "kHz" after the digits.
    auto* unit = findIn<QQuickItem>(window, QStringLiteral("frequencyDisplayUnit"));
    QVERIFY(unit != nullptr);
    QCOMPARE(unit->property("text").toString(), QStringLiteral("kHz"));
    QVERIFY(unit->isVisible());
    QStringList separators;
    std::function<void(QQuickItem*)> collect = [&](QQuickItem* item) {
        for (QQuickItem* child : item->childItems()) {
            if (child->inherits("QQuickText") && child->isVisible() && child->opacity() > 0.5 &&
                child->opacity() < 0.7) {
                separators << child->property("text").toString();
            }
            collect(child);
        }
    };
    collect(unit->parentItem());
    QVERIFY2(separators.contains(QStringLiteral(",")) && separators.contains(QStringLiteral(" ")) &&
                 !separators.contains(QStringLiteral(".")),
             qPrintable(separators.join(QLatin1Char('|'))));
}

void TstApp::mainWindowWithoutWarnings() {
    if (!mainWindow_) {
        QSKIP("The main window did not load (mainWindowLoads).");
    }
    auto& radio = *mainWindow_->radio;
    auto& warnings = mainWindow_->warnings;
    // The steps after this one start without the window, whatever happens here.
    const auto drop = qScopeGuard([this] { mainWindow_.reset(); });
    QSettings().remove(QStringLiteral("ui"));
    QSettings().remove(QStringLiteral("scope"));
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n'))));
    radio.close();
}
