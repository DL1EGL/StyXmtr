// tst_app: Layout 2, the S-meter and the manual screenshots.
#include <QClipboard>
#include <QGuiApplication>
#include <QRegularExpression>
#include <cmath>
#include "tst_app.h"

// Layout 2 (requested by a user): exactly one display at the top, below it the control
// areas, any number of them, in an area that scrolls by itself.
void TstApp::layoutTwo() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    // A window of the usual screen height; the page 2136 wide beside the memory column, so
    // that the fourteen buttons of area 2 (with User-Btn, HamDRM, ALT-Modem, CW Decoder and, where the RADE library
    // is there, FreeDV) stay in one row. In a narrower
    // window they wrap and area 2 no longer fits into 1000 px.
    window->resize(2136 + window->property("memoryColumnWidth").toInt(), 1000);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    QVERIFY(theme != nullptr);
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setFrequency(qo100::beaconMiddle().downlinkHz + 50'000.0);

    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    const auto click = [&](const char* name) {
        QQuickItem* button = item(name);
        QVERIFY2(button != nullptr, name);
        QMetaObject::invokeMethod(button, "clicked");
    };
    const auto shown = [&](const char* name) {
        QQuickItem* section = item(name);
        return section != nullptr && section->isVisible();
    };

    QVERIFY(item("panelRow2")->isVisible());
    QVERIFY(!item("area2")->isVisible());
    // Memory buttons: a long press stores frequency and mode like Set, without tuning
    // afterwards; Set stays.
    {
        QQuickItem* keys = item("memoryKeys");
        QVERIFY(keys != nullptr);
        QList<QQuickItem*> mem;
        std::function<void(QQuickItem*)> collect = [&](QQuickItem* from) {
            for (QQuickItem* c : from->childItems()) {
                if (c->objectName() == QLatin1String("memoryKey")) {
                    mem << c;
                }
                collect(c);
            }
        };
        collect(keys);
        QVERIFY(mem.size() >= 10);
        std::sort(mem.begin(), mem.end(), [](QQuickItem* a, QQuickItem* b) {
            return a->property("text").toString().mid(1).section(QLatin1Char(' '), 0, 0).toInt() <
                   b->property("text").toString().mid(1).section(QLatin1Char(' '), 0, 0).toInt();
        });
        const auto slotHz = [&](int index) {
            const QJsonArray slots =
                QJsonDocument::fromJson(
                    keys->property("store").value<QObject*>()->property("slots").toString().toUtf8())
                    .array();
            return index < slots.size() && slots[index].isObject()
                       ? std::llround(slots[index].toObject().value(QStringLiteral("hz")).toDouble())
                       : 0LL;
        };
        // A data mode stores no filter (earlier tests may leave one, QTOC does).
        radio.setMode(QStringLiteral("USB"));
        QTRY_COMPARE(radio.mode(), QStringLiteral("USB"));
        const qlonglong first = std::llround(radio.frequencyHz());
        // Filter, NR and squelch are stored too.
        radio.setRx(QStringLiteral("squelch"), 35);
        radio.setRx(QStringLiteral("squelch_mode"), QStringLiteral("voice"));
        radio.setRx(QStringLiteral("squelch_on"), true);
        QTRY_VERIFY(radio.rx().value(QStringLiteral("squelch_on")).toBool());
        radio.setRx(QStringLiteral("filter"), QStringLiteral("fil3"));
        radio.setRx(QStringLiteral("filter_width"), 1700);
        radio.setRx(QStringLiteral("nr_mode"), QStringLiteral("omlsa"));
        radio.setRx(QStringLiteral("nr_level"), 70);
        QTRY_COMPARE(radio.rx().value(QStringLiteral("nr_level")).toInt(), 70);
        QVERIFY(mem[1]->property("enabled").toBool()); // operable even when empty
        QMetaObject::invokeMethod(mem[1], "pressed");
        QMetaObject::invokeMethod(mem[1], "pressAndHold");
        QMetaObject::invokeMethod(mem[1], "clicked"); // release
        QCOMPARE(slotHz(1), first);
        QCOMPARE(std::llround(radio.frequencyHz()), first);
        radio.setFrequency(double(first + 20'000));
        QTRY_COMPARE(std::llround(radio.frequencyHz()), first + 20'000);
        radio.setRx(QStringLiteral("filter"), QStringLiteral("fil1"));
        radio.setRx(QStringLiteral("nr_mode"), QStringLiteral("off"));
        radio.setRx(QStringLiteral("nr_level"), 20);
        radio.setRx(QStringLiteral("squelch"), 0);
        radio.setRx(QStringLiteral("squelch_mode"), QStringLiteral("level"));
        radio.setRx(QStringLiteral("squelch_on"), false);
        QTRY_VERIFY(!radio.rx().value(QStringLiteral("squelch_on")).toBool());
        QTRY_COMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil1"));
        QMetaObject::invokeMethod(mem[1], "pressed");
        QMetaObject::invokeMethod(mem[1], "clicked"); // a short click tunes
        QTRY_COMPARE(std::llround(radio.frequencyHz()), first);
        QTRY_COMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil3"));
        QTRY_COMPARE(radio.rx().value(QStringLiteral("filter_width")).toInt(), 1700);
        QCOMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("omlsa"));
        QCOMPARE(radio.rx().value(QStringLiteral("nr_level")).toInt(), 70);
        QTRY_VERIFY(radio.rx().value(QStringLiteral("squelch_on")).toBool());
        QCOMPARE(radio.rx().value(QStringLiteral("squelch")).toInt(), 35);
        QCOMPARE(radio.rx().value(QStringLiteral("squelch_mode")).toString(), QStringLiteral("voice"));
        radio.setRx(QStringLiteral("squelch"), 0);
        radio.setRx(QStringLiteral("squelch_mode"), QStringLiteral("level"));
        radio.setRx(QStringLiteral("squelch_on"), false);
        // No Set any more: a long press stores. Clr, + and − stand in the row of the keys.
        radio.setFrequency(double(first + 40'000));
        QTRY_COMPARE(std::llround(radio.frequencyHz()), first + 40'000);
        QMetaObject::invokeMethod(mem[2], "pressed");
        QMetaObject::invokeMethod(mem[2], "pressAndHold");
        QMetaObject::invokeMethod(mem[2], "clicked");
        QCOMPARE(slotHz(2), first + 40'000);
        QVERIFY(findItem(keys, QStringLiteral("memorySet")) == nullptr);
        {
            double right = -1.0;
            for (const char* name : {"memoryClear", "memoryPlus", "memoryMinus"}) {
                QQuickItem* b = findItem(keys, QString::fromLatin1(name));
                QVERIFY(b != nullptr);
                const QPointF at = b->mapToItem(keys, QPointF(0, 0));
                QCOMPARE(at.y(), mem[0]->mapToItem(keys, QPointF(0, 0)).y());
                QVERIFY(at.x() > right);
                right = at.x() + b->width();
            }
            QVERIFY(mem[0]->mapToItem(keys, QPointF(0, 0)).x() > right);
        }
        // A short click on an empty button does nothing.
        QMetaObject::invokeMethod(mem[4], "pressed");
        QMetaObject::invokeMethod(mem[4], "clicked");
        QCOMPARE(slotHz(4), 0LL);
        QCOMPARE(std::llround(radio.frequencyHz()), first + 40'000);
        // With the mouse: press, hold, release.
        const QPoint at = mem[3]->mapToScene(QPointF(mem[3]->width() / 2, mem[3]->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at);
        QTest::qWait(1200);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, at);
        QTRY_COMPARE(slotHz(3), first + 40'000);
        QCOMPARE(std::llround(radio.frequencyHz()), first + 40'000);
        // Clr: short, then a button - only that one is empty; long - all.
        const auto centerOf = [](QQuickItem* it) {
            return it->mapToScene(QPointF(it->width() / 2, it->height() / 2)).toPoint();
        };
        QQuickItem* clear = findItem(keys, QStringLiteral("memoryClear")); // not the one of the left column
        QVERIFY(clear != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centerOf(clear));
        QTRY_VERIFY(keys->property("clearArmed").toBool());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, centerOf(mem[2]));
        QTRY_COMPARE(slotHz(2), 0LL);
        QCOMPARE(slotHz(1), first);
        QCOMPARE(slotHz(3), first + 40'000);
        QVERIFY(!keys->property("clearArmed").toBool());
        QCOMPARE(std::llround(radio.frequencyHz()), first + 40'000); // not tuned
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, centerOf(clear));
        QTest::qWait(1200);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, centerOf(clear));
        QTRY_COMPARE(slotHz(1), 0LL);
        QCOMPARE(slotHz(3), 0LL);
        QVERIFY(!keys->property("clearArmed").toBool());
        // − goes down to 8 keys, not below (last: it rebuilds the keys).
        {
            QObject* keyStore = keys->property("store").value<QObject*>();
            QQuickItem* minus = findItem(keys, QStringLiteral("memoryMinus"));
            QVERIFY(keyStore && minus);
            const int count = keyStore->property("count").toInt();
            keyStore->setProperty("count", 9);
            QTRY_VERIFY(minus->isEnabled());
            QMetaObject::invokeMethod(minus, "clicked");
            QCOMPARE(keyStore->property("count").toInt(), 8);
            QTRY_VERIFY(!minus->isEnabled());
            keyStore->setProperty("count", count);
        }
        radio.setFrequency(double(first));
    }
    // Layout 1: the tabs of the device controls switch individually instead of replacing
    // each other.
    {
        const auto layout1Button = [&](const QString& text) -> QQuickItem* {
            for (const char* row : {"panelRow1", "panelRow2"}) {
                for (QQuickItem* child : item(row)->childItems()) {
                    if (child->objectName() == QLatin1String("sectionButton") &&
                        child->property("text").toString() == text) {
                        return child;
                    }
                }
            }
            return nullptr;
        };
        QTRY_VERIFY(layout1Button(QStringLiteral("Beacon sync")) != nullptr);
        for (const char* text : {"Beacon sync", "Receive", "Transmit"}) {
            QQuickItem* button = layout1Button(QString::fromUtf8(text));
            QVERIFY2(button != nullptr, text);
            QMetaObject::invokeMethod(button, "clicked");
        }
        for (const char* name : {"tab1_beaconPanel", "tab1_rxPanel", "tab1_txPanel"}) {
            QTRY_VERIFY2(shown(name), name);
        }
        QVERIFY(!item("rigControlsSection")->isVisible());
        if (!qEnvironmentVariable("STYXMTR_SHOT_DIR").isEmpty()) {
            QTest::qWait(500);
            window->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT_DIR") + QStringLiteral("/layout1_tabs.png"));
        }
        QQuickItem* txTitle = findItem(item("tab1_txPanel"), QStringLiteral("sectionTitle"));
        QVERIFY(txTitle != nullptr && txTitle->isVisible());
        QMetaObject::invokeMethod(layout1Button(QStringLiteral("Receive")), "clicked");
        QTRY_VERIFY(!shown("tab1_rxPanel"));
        QVERIFY(shown("tab1_beaconPanel") && shown("tab1_txPanel"));
        QVERIFY(layout1Button(QStringLiteral("Beacon sync"))->property("checked").toBool());
        QVERIFY(!layout1Button(QStringLiteral("Receive"))->property("checked").toBool());
        for (const char* text : {"Beacon sync", "Transmit"}) {
            QMetaObject::invokeMethod(layout1Button(QString::fromUtf8(text)), "clicked");
        }
        QTRY_VERIFY(!shown("tab1_beaconPanel") && !shown("tab1_txPanel"));
        // Recording also in layout 1, with both rows.
        QQuickItem* recording = layout1Button(QStringLiteral("Recording"));
        QVERIFY(recording != nullptr);
        QMetaObject::invokeMethod(recording, "clicked");
        QTRY_VERIFY(shown("recordingSection"));
        for (const char* name : {"recordButton", "iqRecordButton"}) {
            QQuickItem* button = findItem(item("recordingSection"), QString::fromLatin1(name));
            QVERIFY2(button != nullptr && button->isVisible(), name);
        }
        QMetaObject::invokeMethod(recording, "clicked");
        QTRY_VERIFY(!shown("recordingSection"));
    }
    // MM beacon: MER plot 25 % wider, the hint stays inside the plot area.
    // A panel of its own at the top of the window: freshly created, so still without MER.
    {
        QQmlComponent component(&engine);
        component.setData("import QtQuick; import StyxMTR; MmBeaconPanel { z: 100; width: 1200 }", QUrl());
        std::unique_ptr<QObject> created(
            component.createWithInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}}));
        auto* mm = qobject_cast<QQuickItem*>(created.get());
        QVERIFY2(mm != nullptr, qPrintable(component.errorString()));
        mm->setParentItem(window->contentItem());
        QQuickItem* plot = findItem(mm, QStringLiteral("mmMerPlot"));
        QQuickItem* hint = findItem(mm, QStringLiteral("mmMerHint"));
        QVERIFY(plot && hint);
        QTRY_COMPARE(plot->width(), 319.0);
        QVERIFY(hint->isVisible());
        QVERIFY(hint->x() >= 46);
        QVERIFY(hint->x() + hint->width() <= plot->width() - 6);
        QVERIFY(hint->property("contentWidth").toDouble() <= hint->width() + 0.5);
        QVERIFY(hint->y() >= 6 && hint->y() + hint->height() <= plot->height() - 18);
        const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
        if (!shots.isEmpty()) {
            QTest::qWait(300);
            const QSharedPointer<QQuickItemGrabResult> grab = mm->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(shots + QStringLiteral("/mmbeacon.png"));
        }
    }
    store->setProperty("layout", 2);
    QTRY_VERIFY(item("area2")->isVisible());
    // No panel rows in layout 2 (since 17 Dec 2026 not even hidden).
    QTRY_VERIFY(item("panelRow2") == nullptr || !item("panelRow2")->isVisible());
    QVERIFY(!item("rigControlsSection")->isVisible());
    QTRY_VERIFY(item("area1Button_beacon") != nullptr); // on QO-100 with beacon
    // The buttons stand above the areas, no longer in the side bar under PTT.
    QQuickItem* sidebar = item("sidebar");
    QVERIFY(findItem(sidebar, QStringLiteral("area1Button_detail")) == nullptr);
    QVERIFY(findItem(sidebar, QStringLiteral("area2Button_rxPanel")) == nullptr);
    QVERIFY(item("area1Buttons")->isVisible() && item("area2Buttons")->isVisible());
    // Vertical line left of the sidebar: 1 px, 8 to the sidebar, 8 from the top edge
    // of the window and from the status bar (the visible area, which the vertical
    // scroll bar spans).
    {
        QQuickItem* line = item("sidebarLine");
        QVERIFY(line && line->isVisible());
        QCOMPARE(qRound(line->width()), 1);
        QCOMPARE(qRound(sidebar->mapToScene(QPointF(0, 0)).x() - line->mapToScene(QPointF(1, 0)).x()), 8);
        QQuickItem* bar = item("verticalBar");
        const QRectF area = bar->mapRectToScene(QRectF(0, 0, bar->width(), bar->height()));
        const QRectF drawn = line->mapRectToScene(QRectF(0, 0, line->width(), line->height()));
        QCOMPARE(qRound(drawn.top() - area.top()), 8);
        QCOMPARE(qRound(area.bottom() - drawn.bottom()), 8);
    }
    // The button bar of area 2 does not scroll: it lies above the scroll area.
    QTRY_VERIFY(item("area2Buttons")->mapToScene(QPointF(0, 0)).y() < item("area2")->mapToScene(QPointF(0, 0)).y());

    // Area 1: the buttons replace each other, at most one display is ever on.
    click("area1Button_detail");
    QTRY_VERIFY(shown("area1_detail"));
    click("area1Button_sMeter");
    QTRY_VERIFY(shown("area1_sMeter"));
    QVERIFY(!shown("area1_detail"));
    click("area1Button_beacon");
    QTRY_VERIFY(shown("area1_beacon"));
    QVERIFY(!shown("area1_sMeter"));
    QVERIFY(item("area1Button_beacon")->property("checked").toBool());
    QVERIFY(!item("area1Button_sMeter")->property("checked").toBool());
    // All displays in area 1 equally tall: once through all of them, then each measures the
    // same height, also the lower S-meter plot and beacon sync. The S-meter plot grows
    // along with it.
    QVector<double> heights;
    double plotBefore = -1;
    for (int round = 0; round < 2; ++round) {
        heights.clear();
        for (const char* key : {"beacon", "detail", "sMeter"}) {
            QQuickItem* b = item(QByteArray("area1Button_").append(key).constData());
            QVERIFY2(b != nullptr, key);
            if (!b->property("checked").toBool()) {
                QMetaObject::invokeMethod(b, "clicked");
            }
            QTRY_VERIFY(shown(QByteArray("area1_").append(key).constData()));
            QTest::qWait(300);
            heights.append(item(QByteArray("area1_").append(key).constData())->height());
            if (round == 0 && std::string(key) == "sMeter") {
                plotBefore = item("smeterPlot")->height();
            }
        }
    }
    QVERIFY2(heights[0] == heights[1] && heights[1] == heights[2],
             qPrintable(QStringLiteral("%1 %2 %3").arg(heights[0]).arg(heights[1]).arg(heights[2])));
    QQuickItem* stretched = findItem(item("area1_sMeter"), QStringLiteral("smeterPlot"));
    QVERIFY(stretched != nullptr);
    QVERIFY2(stretched->height() > 146,
             qPrintable(QString::number(stretched->height()))); // stretched to the height of Detail
    Q_UNUSED(plotBefore);
    if (!qEnvironmentVariable("STYXMTR_SHOT_DIR").isEmpty()) {
        window->grabWindow().save(qEnvironmentVariable("STYXMTR_SHOT_DIR") + QStringLiteral("/layout2_smeter.png"));
    }
    click("area1Button_beacon");
    QTRY_VERIFY(shown("area1_beacon"));
    click("area1Button_beacon");
    QTRY_VERIFY(!shown("area1_beacon"));
    // Panel-Reihe 1 without "Nur ein Panel zugleich" (Settings > Darstellung, 18 Dec
    // 2026): the displays one below the other; switched on again, the topmost stays.
    QCOMPARE(store->property("panelRow1Exclusive2").toBool(), true);
    QVERIFY(store->setProperty("panelRow1Exclusive2", false));
    click("area1Button_detail");
    click("area1Button_sMeter");
    QTRY_VERIFY(shown("area1_detail") && shown("area1_sMeter"));
    QVERIFY(item("area1Button_detail")->property("checked").toBool());
    QVERIFY(item("area1Button_sMeter")->property("checked").toBool());
    {
        QQuickItem* upper = item("area1_detail");
        QTRY_VERIFY(item("area1_sMeter")->mapToScene(QPointF(0, 0)).y() >=
                    upper->mapToScene(QPointF(0, upper->height())).y() - 0.5);
    }
    QVERIFY(store->setProperty("panelRow1Exclusive2", true));
    QTRY_VERIFY(shown("area1_detail") && !shown("area1_sMeter"));
    // Area 1 down to its buttons and Detail again before the next click: closing in
    // the same few frames left the layout counting S-Plot as well (no person
    // clicks that fast).
    {
        QQuickItem* area1 = item("area1");
        QQuickItem* buttons = item("area1Buttons");
        QQuickItem* detail = item("area1_detail");
        QTRY_VERIFY2(
            std::abs(area1->height() - buttons->height() - detail->height()) < 1.0,
            qPrintable(QStringLiteral("%1 %2 %3").arg(area1->height()).arg(buttons->height()).arg(detail->height())));
    }
    click("area1Button_detail");
    QTRY_VERIFY(!shown("area1_detail"));
    // The waterfall belongs to the controls (area 2), not to the displays.
    QVERIFY(item("area1Button_scope") == nullptr);
    QVERIFY(item("area2Button_scopePanel") != nullptr);
    click("area1Button_detail");
    QTRY_VERIFY(shown("area1_detail"));

    // Area 2: each button on its own; with many open the area scrolls.
    for (const char* key : {"rxPanel", "txPanel", "tune", "audioPanel", "recordingPanel", "transcriptionPanel",
                            "cwPanel", "hamdrmPanel", "altPanel", "scopePanel"}) {
        click(QByteArray("area2Button_").append(key).constData());
    }
    for (const char* key : {"rxPanel", "txPanel", "tune", "audioPanel", "recordingPanel", "transcriptionPanel",
                            "cwPanel", "hamdrmPanel", "altPanel", "scopePanel", "memories", "voiceKeyer"}) {
        QTRY_VERIFY2(shown(QByteArray("area2_").append(key).constData()), key);
    }
    // Area 2 has headings per sub-area, area 1 does not.
    QQuickItem* rxTitle = findItem(item("area2_rxPanel"), QStringLiteral("sectionTitle"));
    QVERIFY(rxTitle != nullptr && rxTitle->isVisible());
    QCOMPARE(rxTitle->property("text").toString(), QStringLiteral("Empfang"));
    QQuickItem* detailTitle = findItem(item("area1_detail"), QStringLiteral("sectionTitle"));
    QVERIFY(detailTitle == nullptr || !detailTitle->isVisible());
    QQuickItem* bar = item("area2Bar");
    QVERIFY(bar != nullptr);
    QTRY_VERIFY(bar->property("size").toDouble() < 0.95);
    QVERIFY(item("area2")->property("rightPadding").toDouble() >= bar->width());
    // Visible on overflow, without the mouse over it.
    QCOMPARE(bar->property("policy").toInt(), 2); // ScrollBar.AlwaysOn
    QTRY_VERIFY(bar->opacity() > 0.99);
    // Area 2 fills the rest of the window: flush with the bottom of the window.
    QQuickItem* area = item("area2");
    const QPointF bottom = area->mapToScene(QPointF(0, area->height()));
    qInfo() << "area2 y" << area->mapToScene(QPointF(0, 0)).y() << "h" << area->height() << "bottom" << bottom.y()
            << "window" << window->height();
    // Every sub-area as tall as its content: Receive, Transmit and Waterfall used to be 213
    // px tall each, their content ended at 100, 150 and 133 px.
    // Measured is the bottom edge of the lowest visible control.
    QTest::qWait(800);
    for (const char* key : {"audioPanel", "rxPanel", "memories", "txPanel", "tune", "voiceKeyer", "recordingPanel",
                            "transcriptionPanel", "cwPanel", "hamdrmPanel", "altPanel", "scopePanel"}) {
        QQuickItem* sec = item(QByteArray("area2_").append(key).constData());
        double lowest = 0;
        std::function<void(QQuickItem*)> walk = [&](QQuickItem* it) {
            for (QQuickItem* c : it->childItems()) {
                if (!c->isVisible() || c->height() <= 0 || c->width() <= 0) {
                    continue;
                }
                const QString cls = QString::fromLatin1(c->metaObject()->className());
                const bool leaf = c->childItems().isEmpty() || cls.contains(QStringLiteral("Label")) ||
                                  cls.contains(QStringLiteral("Button")) || cls.contains(QStringLiteral("Slider")) ||
                                  cls.contains(QStringLiteral("ComboBox")) ||
                                  cls.contains(QStringLiteral("Canvas"))
                                  // A setter row counts in full: the check box sits centred
                                  // in its row (Squelch at the bottom of Receive).
                                  || cls.startsWith(QStringLiteral("CtlCheck"));
                if (leaf) {
                    lowest = std::max(lowest, c->mapToItem(sec, QPointF(0, c->height())).y());
                } else {
                    walk(c);
                }
            }
        };
        walk(sec);
        QVERIFY2(
            sec->height() - lowest <= 12,
            qPrintable(QStringLiteral("%1: Bereich %2 px, Inhalt bis %3 px").arg(key).arg(sec->height()).arg(lowest)));
    }
    QVERIFY2(bottom.y() <= window->height() && bottom.y() > window->height() - 60,
             qPrintable(QString::number(bottom.y())));
    // Recording has two rows: audio and I/Q.
    for (const char* name : {"recordButton", "iqRecordButton", "iqPlayButton", "iqFileButton"}) {
        auto* button = item("area2_recordingPanel")->findChild<QQuickItem*>(QLatin1String(name));
        QVERIFY2(button != nullptr && button->isVisible(), name);
    }
    QTest::qWait(400);
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        window->grabWindow().save(shots + QStringLiteral("/layout2.png"));
        const QSharedPointer<QQuickItemGrabResult> grab = item("area2_recordingPanel")->grabToImage();
        QVERIFY(grab);
        QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
        QVERIFY(ready.wait(3000));
        grab->image().save(shots + QStringLiteral("/recording.png"));
        const QSharedPointer<QQuickItemGrabResult> tuneGrab = item("area2_tune")->grabToImage();
        QVERIFY(tuneGrab);
        QSignalSpy tuneReady(tuneGrab.data(), &QQuickItemGrabResult::ready);
        QVERIFY(tuneReady.wait(3000));
        tuneGrab->image().save(shots + QStringLiteral("/tune.png"));
        const QSharedPointer<QQuickItemGrabResult> textGrab = item("area2_transcriptionPanel")->grabToImage();
        QVERIFY(textGrab);
        QSignalSpy textReady(textGrab.data(), &QQuickItemGrabResult::ready);
        QVERIFY(textReady.wait(3000));
        textGrab->image().save(shots + QStringLiteral("/transcription.png"));
    }
    // Tune: the signal buttons keep one fixed width in the full-width area 2, like the
    // combo boxes of the Bandscope section; they do not grow with the window.
    {
        QQuickItem* tune = item("area2_tune");
        const auto widthOf = [&](const char* name) {
            QQuickItem* it = findItem(tune, QString::fromLatin1(name));
            return it ? it->width() : -1.0;
        };
        const qreal width = widthOf("tuneSineButton");
        qInfo() << "tune buttons" << width << "area" << tune->width();
        QVERIFY2(width >= 96 && width < 160, qPrintable(QString::number(width)));
        for (const char* name : {"tuneTwoToneButton", "tunePulseButton", "tuneNoiseButton", "tuneSpeechButton",
                                 "txCalibrateButton", "txCalibrateApplyButton"}) {
            QCOMPARE(widthOf(name), width);
        }
        // In a wide window (2000 px) they used to stretch to a third of the row each.
        const QSize keep = window->size();
        const int wide = 1900 + window->property("memoryColumnWidth").toInt(); // beside the memory column
        window->resize(wide, keep.height());
        QTRY_COMPARE(window->width(), wide);
        QTRY_VERIFY(tune->width() > 1500);
        QTest::qWait(300);
        qInfo() << "tune buttons wide" << widthOf("tuneSineButton") << "area" << tune->width();
        QCOMPARE(widthOf("tuneSineButton"), width);
        QCOMPARE(widthOf("tuneSpeechButton"), width);
        window->resize(keep);
        QTRY_COMPARE(window->size(), keep);
    }
    // The detail view adapts to the width like the main waterfall: at a window width of
    // 1260 px the halves lay on top of each other and the right one reached under the side
    // bar.
    {
        const QSize keep = window->size();
        const int narrow = 1260 + window->property("memoryColumnWidth").toInt(); // beside the memory column
        window->resize(narrow, 1000);
        QQuickItem* dv = findItem(item("area1_detail"), QStringLiteral("detailView"));
        QVERIFY(dv != nullptr);
        // Only check once the window has the new width and is laid out again.
        QTRY_COMPARE(window->width(), narrow);
        QTRY_VERIFY(dv->width() < 1000);
        QTest::qWait(300);
        const auto rect = [&](const char* name) {
            QQuickItem* it = findItem(dv, QString::fromLatin1(name));
            return it ? it->mapRectToScene(QRectF(0, 0, it->width(), it->height())) : QRectF();
        };
        // Too narrow for the full labels: one row, labels shortened, values not shortened.
        QQuickItem* audioControls = findItem(dv, QStringLiteral("detailAudioControls"));
        QVERIFY(audioControls != nullptr);
        QVERIFY(audioControls->height() < 40);
        QQuickItem* spanSlider = findItem(dv, QStringLiteral("detailAudioSpan"));
        QVERIFY(spanSlider != nullptr);
        const QList<QQuickItem*> parts = spanSlider->childItems();
        QQuickItem* valueLabel = nullptr;
        for (QQuickItem* g : parts) {
            if (QString::fromLatin1(g->metaObject()->className()).startsWith(QStringLiteral("Label"))) {
                valueLabel = g; // the last one is the value
            }
        }
        QVERIFY(valueLabel != nullptr);
        QVERIFY2(valueLabel->width() >= valueLabel->implicitWidth() - 0.5,
                 qPrintable(valueLabel->property("text").toString()));
        QTRY_VERIFY(rect("detailAudioControls").right() <= item("sidebar")->mapToScene(QPointF(0, 0)).x());
        QVERIFY(rect("detailIfControls").right() < rect("detailAudioControls").left());
        QVERIFY(rect("detailIfTrace").right() < rect("detailAudioTrace").left());
        QVERIFY(rect("detailAudioTrace").right() <= item("sidebar")->mapToScene(QPointF(0, 0)).x());
        // The filter stands in the IF half from beginning to end.
        QQuickItem* ifTrace = findItem(dv, QStringLiteral("detailIfTrace"));
        QVERIFY(ifTrace != nullptr);
        QTRY_VERIFY(ifTrace->property("passFrom").toDouble() >= 0.0);
        QVERIFY(ifTrace->property("passTo").toDouble() > ifTrace->property("passFrom").toDouble());
        // AF: the dashed 1 kHz line only in the view "Spectrum", without a binding
        // loop (marker once read the Trace's own view, which shares its signal).
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Binding loop")));
        {
            QQuickItem* af = findItem(dv, QStringLiteral("detailAudioTrace"));
            QVERIFY(af != nullptr);
            const QString viewBefore = af->property("view").toString();
            QObject* detailStore = nullptr;
            for (QObject* o : dv->findChildren<QObject*>()) {
                if (o->property("category").toString() == QStringLiteral("ui/detail")) {
                    detailStore = o;
                }
            }
            QVERIFY(detailStore != nullptr);
            detailStore->setProperty("audioView", QStringLiteral("spectrum"));
            QTRY_COMPARE(af->property("view").toString(), QStringLiteral("spectrum"));
            QVERIFY(af->property("markerDashed").toBool());
            QVERIFY2(af->property("marker").toDouble() > 0.0 && af->property("marker").toDouble() < 1.0,
                     qPrintable(QString::number(af->property("marker").toDouble())));
            for (const char* other : {"all", "waterfall"}) {
                detailStore->setProperty("audioView", QString::fromLatin1(other));
                QTRY_COMPARE(af->property("marker").toDouble(), -1.0);
            }
            detailStore->setProperty("audioView", viewBefore);
            QVERIFY(!ifTrace->property("markerDashed").toBool());
        }
        if (!shots.isEmpty()) {
            const QSharedPointer<QQuickItemGrabResult> grab = dv->grabToImage();
            QVERIFY(grab);
            QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            grab->image().save(shots + QStringLiteral("/detail.png"));
        }
        QTest::qWait(300);
        if (!shots.isEmpty()) {
            window->grabWindow().save(shots + QStringLiteral("/w1260.png"));
        }
        window->resize(keep);
    }
    click("area2Button_txPanel");
    QTRY_VERIFY(!shown("area2_txPanel"));
    QVERIFY(shown("area2_rxPanel"));

    // A remembered layout 3 (Zoom, which existed only briefly) counts as layout 2.
    store->setProperty("layout", 3);
    QTRY_VERIFY(item("area2")->isVisible());
    store->setProperty("layout", 2);

    // Back to layout 1: the usual buttons and areas.
    store->setProperty("layout", 1);
    QTRY_VERIFY(item("panelRow2") != nullptr && item("panelRow2")->isVisible());
    QVERIFY(!item("area2")->isVisible());
    radio.close();
    resetUiSettings();
}

// A long press on the large frequency display opens the ten-key pad; MHz, kHz
// and Hz apply the entry in that unit, a frequency out of reach stays open
// with a note, a short click still steps the digit.
void TstApp::frequencyKeypad() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    QQuickItem* display = item("frequency");
    QVERIFY(display != nullptr);
    QTRY_VERIFY(radio.frequencyHz() > 0);
    auto* keypad = display->findChild<QObject*>(QStringLiteral("frequencyKeypad"));
    QVERIFY(keypad != nullptr);
    const QPoint at = display->mapToScene(QPointF(display->width() / 2, display->height() / 2)).toPoint();
    // A short click does not open it.
    QTest::mouseClick(window, Qt::LeftButton, {}, at);
    QTest::qWait(300);
    QVERIFY(!keypad->property("visible").toBool());
    // A long press does.
    QTest::mousePress(window, Qt::LeftButton, {}, at);
    QTest::qWait(1200);
    QTest::mouseRelease(window, Qt::LeftButton, {}, at);
    QTRY_VERIFY(keypad->property("visible").toBool());
    auto* pad = keypad->property("contentItem").value<QQuickItem*>();
    QVERIFY(pad != nullptr);
    const auto press = [&](const QString& name) {
        QQuickItem* key = findItem(pad, name);
        QVERIFY2(key != nullptr, qPrintable(name));
        QVERIFY(QMetaObject::invokeMethod(key, "clicked"));
    };
    const auto entry = [&] { return keypad->property("entry").toString(); };
    const auto open = [&] {
        QTest::mousePress(window, Qt::LeftButton, {}, at);
        QTest::qWait(1200);
        QTest::mouseRelease(window, Qt::LeftButton, {}, at);
        QTRY_VERIFY(keypad->property("visible").toBool());
    };
    // It opens with the frequency of the VFO, in MHz (the factory unit), marked
    // like selected text (requested by the author, 22 Dec 2026).
    const QString separator = keypad->property("separator").toString();
    const auto mhzText = [&](double hz) {
        QString text = QString::number(hz / 1e6, 'f', 6);
        while (text.endsWith(QLatin1Char('0'))) {
            text.chop(1);
        }
        if (text.endsWith(QLatin1Char('.'))) {
            text.chop(1);
        }
        return text.replace(QLatin1Char('.'), separator);
    };
    QQuickItem* field = findItem(pad, QStringLiteral("frequencyKeypadEntry"));
    QVERIFY(field != nullptr);
    // The pad has its size and stands in the middle of the window.
    QVERIFY(keypad->property("width").toDouble() > 200.0);
    QCOMPARE(keypad->property("x").toDouble(),
             double(qMax(0, qRound((window->width() - keypad->property("implicitWidth").toDouble()) / 2))));
    QCOMPARE(entry(), mhzText(radio.frequencyHz()));
    QCOMPARE(field->property("selectedText").toString(), entry());
    QVERIFY(field->hasActiveFocus());
    // Another unit rewrites it, the frequency stays, still selected.
    const double vfo = radio.frequencyHz();
    press(QStringLiteral("keypadUnit_khz"));
    QCOMPARE(keypad->property("unit").toString(), QStringLiteral("khz"));
    QCOMPARE(QString(entry()).replace(separator, QStringLiteral(".")).toDouble() * 1e3, vfo);
    press(QStringLiteral("keypadUnit_hz"));
    const QString hzText = QString::number(qint64(vfo));
    QCOMPARE(entry(), hzText);
    QCOMPARE(field->property("selectedText").toString(), entry());
    // Edited in the middle (reported by the author, 22 Dec 2026): the cursor
    // before the last two digits, ⌫ takes the digit before it, a pad key goes in there.
    QVERIFY(field->setProperty("cursorPosition", hzText.size() - 2));
    QCOMPARE(field->property("selectedText").toString(), QString());
    press(QStringLiteral("keypadErase"));
    press(QStringLiteral("keypadDigit5"));
    QString edited = hzText;
    edited[edited.size() - 3] = QLatin1Char('5');
    QCOMPARE(entry(), edited);
    QCOMPARE(field->property("cursorPosition").toInt(), hzText.size() - 2);
    // The same with the keyboard: End, two to the left, Backspace, a digit, Del.
    QTest::keyClick(window, Qt::Key_End);
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTest::keyClick(window, Qt::Key_7);
    QTest::keyClick(window, Qt::Key_Delete);
    edited[edited.size() - 3] = QLatin1Char('7');
    edited.remove(edited.size() - 2, 1);
    QCOMPARE(entry(), edited);
    QTest::keyClick(window, Qt::Key_End);
    QTest::keyClick(window, Qt::Key_0);
    edited += QLatin1Char('0');
    QCOMPARE(entry(), edited);
    // Letters do not go in.
    QTest::keyClick(window, Qt::Key_A);
    QCOMPARE(entry(), edited);
    press(QStringLiteral("keypadEnter"));
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), edited.toDouble(), 3000);
    // The unit chosen is remembered: the next time in Hz. The first digit replaces
    // the marked frequency.
    open();
    QCOMPARE(keypad->property("unit").toString(), QStringLiteral("hz"));
    // Out of reach: 5 kHz, the unit chosen after the digit. The pad stays open and says why.
    press(QStringLiteral("keypadDigit5"));
    QCOMPARE(entry(), QStringLiteral("5"));
    press(QStringLiteral("keypadUnit_khz"));
    QCOMPARE(entry(), QStringLiteral("0") + separator + QStringLiteral("005"));
    press(QStringLiteral("keypadClear"));
    press(QStringLiteral("keypadDigit5"));
    press(QStringLiteral("keypadEnter"));
    QVERIFY(keypad->property("visible").toBool());
    QVERIFY(!keypad->property("message").toString().isEmpty());
    // The unit before the first digit: MHz, then 10489,62 with the separator key;
    // the erase key takes back a wrong digit.
    press(QStringLiteral("keypadClear"));
    press(QStringLiteral("keypadUnit_mhz"));
    QCOMPARE(entry(), QString());
    for (const char* d : {"1", "0", "4", "8", "9"}) {
        press(QStringLiteral("keypadDigit") + QLatin1String(d));
    }
    press(QStringLiteral("keypadSeparator"));
    press(QStringLiteral("keypadDigit6"));
    press(QStringLiteral("keypadDigit7"));
    press(QStringLiteral("keypadErase"));
    press(QStringLiteral("keypadDigit2"));
    QVERIFY(keypad->property("visible").toBool()); // a unit applies nothing
    press(QStringLiteral("keypadEnter"));
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'620'000.0, 3000);
    // Typed on the keyboard, it replaces the marked frequency, the comma as
    // separator, Enter applies in the unit last used (MHz above).
    open();
    QCOMPARE(entry(), QStringLiteral("10489") + separator + QStringLiteral("62"));
    for (const char c : std::string("10489")) {
        QTest::keyClick(window, Qt::Key(Qt::Key_0 + (c - '0')));
    }
    QTest::keyClick(window, Qt::Key_Comma);
    QTest::keyClick(window, Qt::Key_7);
    QCOMPARE(entry(), QStringLiteral("10489") + separator + QStringLiteral("7"));
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'700'000.0, 3000);
    // The Enter key of the pad does the same, for a touch screen.
    open();
    for (const char* d : {"1", "4", "4", "8"}) {
        press(QStringLiteral("keypadDigit") + QLatin1String(d));
    }
    press(QStringLiteral("keypadSeparator"));
    press(QStringLiteral("keypadDigit5"));
    press(QStringLiteral("keypadEnter"));
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 1'448'500'000.0, 3000);
    // No keys „Kopieren“ and „Einfügen“ (requested by the author, 22 Dec 2026):
    // Ctrl+C, Ctrl+V and the menu of the right mouse button do it.
    open();
    QVERIFY(findItem(pad, QStringLiteral("keypadCopy")) == nullptr);
    QVERIFY(findItem(pad, QStringLiteral("keypadPaste")) == nullptr);
    QClipboard* clipboard = QGuiApplication::clipboard();
    clipboard->setText(QStringLiteral("nothing yet"));
    const QString mouseOpened = entry();
    // Selected with the mouse, then the menu of the right mouse button: it keeps the
    // selection, and „Kopieren“ there takes only that part.
    const QPoint fieldEnd = field->mapToScene(QPointF(field->width() - 2, field->height() / 2)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, {}, fieldEnd); // cursor at the end
    QTRY_COMPARE(field->property("selectedText").toString(), QString());
    QVERIFY(QMetaObject::invokeMethod(field, "select", Q_ARG(int, 0), Q_ARG(int, 3)));
    auto* menu = keypad->findChild<QObject*>(QStringLiteral("frequencyKeypadMenu"));
    QVERIFY(menu != nullptr);
    QTest::mouseClick(window, Qt::RightButton, {}, fieldEnd);
    QTRY_VERIFY(menu->property("visible").toBool());
    QCOMPARE(field->property("selectedText").toString(), mouseOpened.left(3));
    const auto menuItem = [&](const char* name) { return keypad->findChild<QObject*>(QString::fromLatin1(name)); };
    QVERIFY(QMetaObject::invokeMethod(menuItem("frequencyKeypadMenuCopy"), "triggered"));
    QCOMPARE(clipboard->text(), mouseOpened.left(3));
    QObject* selectAll = menuItem("frequencyKeypadSelectAll");
    QVERIFY(selectAll != nullptr);
    QVERIFY(QMetaObject::invokeMethod(selectAll, "triggered"));
    QTRY_COMPARE(field->property("selectedText").toString(), mouseOpened);
    QVERIFY(QMetaObject::invokeMethod(menuItem("frequencyKeypadCut"), "triggered"));
    QCOMPARE(entry(), QString());
    QCOMPARE(clipboard->text(), mouseOpened);
    QVERIFY(QMetaObject::invokeMethod(menuItem("frequencyKeypadMenuPaste"), "triggered"));
    QCOMPARE(entry(), mouseOpened);
    QMetaObject::invokeMethod(menu, "close");
    QTRY_VERIFY(!menu->property("visible").toBool());
    QMetaObject::invokeMethod(keypad, "close");
    QTRY_VERIFY(!keypad->property("visible").toBool());
    // Ctrl+C takes the selection, or the whole entry; Ctrl+V puts the clipboard
    // at the cursor.
    open();
    const QString opened = entry();
    QVERIFY(field->setProperty("cursorPosition", 0));
    QTest::keySequence(window, QKeySequence::Copy);
    QCOMPARE(clipboard->text(), opened);
    press(QStringLiteral("keypadClear"));
    QCOMPARE(entry(), QString());
    QTest::keySequence(window, QKeySequence::Paste);
    QCOMPARE(entry(), opened);
    QVERIFY(field->setProperty("cursorPosition", 0));
    QVERIFY(QMetaObject::invokeMethod(field, "select", Q_ARG(int, 0), Q_ARG(int, 2)));
    QTest::keySequence(window, QKeySequence::Copy);
    QCOMPARE(clipboard->text(), opened.left(2));
    // With spaces and a unit, as the frequency display or a log writes it: the unit is chosen.
    clipboard->setText(QStringLiteral("10 489 620,5 kHz"));
    QVERIFY(QMetaObject::invokeMethod(field, "selectAll"));
    QTest::keySequence(window, QKeySequence::Paste);
    QCOMPARE(keypad->property("unit").toString(), QStringLiteral("khz"));
    QCOMPARE(entry(), QStringLiteral("10489620") + separator + QStringLiteral("5"));
    // No frequency: the entry stays, the pad says so. Ctrl+V does the same.
    clipboard->setText(QStringLiteral("DL1EGL"));
    QTest::keySequence(window, QKeySequence::Paste);
    QCOMPARE(entry(), QStringLiteral("10489620") + separator + QStringLiteral("5"));
    QVERIFY(!keypad->property("message").toString().isEmpty());
    clipboard->setText(QStringLiteral("10.489.620"));
    QTest::keySequence(window, QKeySequence::Paste);
    QCOMPARE(entry(), QStringLiteral("10489620") + separator + QStringLiteral("5"));
    press(QStringLiteral("keypadEnter"));
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'620'500.0, 3000);
    // A point as separator in any language, and MHz.
    open();
    clipboard->setText(QStringLiteral("144.300 MHz"));
    QTest::keySequence(window, QKeySequence::Paste);
    QCOMPARE(keypad->property("unit").toString(), QStringLiteral("mhz"));
    QCOMPARE(entry(), QStringLiteral("144") + separator + QStringLiteral("300"));
    press(QStringLiteral("keypadEnter"));
    QTRY_VERIFY(!keypad->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 144'300'000.0, 3000);
    // Dragged by its title bar, the pad follows the mouse and stays in the window;
    // it opens in the middle again.
    open();
    QQuickItem* bar = findItem(pad, QStringLiteral("frequencyKeypadTitleBar"));
    QVERIFY(bar != nullptr);
    const QPointF startPos(keypad->property("x").toDouble(), keypad->property("y").toDouble());
    const QPoint grip = bar->mapToScene(QPointF(bar->width() / 2, bar->height() / 2)).toPoint();
    QTest::mousePress(window, Qt::LeftButton, {}, grip);
    for (int step = 1; step <= 10; ++step) {
        QTest::mouseMove(window, grip + QPoint(-12 * step, 8 * step), 10);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, grip + QPoint(-120, 80));
    QTRY_COMPARE(keypad->property("x").toDouble(), startPos.x() - 120);
    QCOMPARE(keypad->property("y").toDouble(), startPos.y() + 80);
    QVERIFY(keypad->property("visible").toBool());
    QTest::mousePress(window, Qt::LeftButton, {}, grip + QPoint(-120, 80));
    for (int step = 1; step <= 10; ++step) {
        QTest::mouseMove(window, grip + QPoint(-120 - 400 * step, 80), 10);
    }
    QTest::mouseRelease(window, Qt::LeftButton, {}, grip + QPoint(-4120, 80));
    QTRY_COMPARE(keypad->property("x").toDouble(), 0.0);
    QMetaObject::invokeMethod(keypad, "close");
    QTRY_VERIFY(!keypad->property("visible").toBool());
    open();
    QCOMPARE(QPointF(keypad->property("x").toDouble(), keypad->property("y").toDouble()), startPos);
    QMetaObject::invokeMethod(keypad, "close");
    QTRY_VERIFY(!keypad->property("visible").toBool());
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        // As it opens: the frequency of the VFO, marked.
        open();
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/keypad.png"));
        QQuickItem* shotField = findItem(pad, QStringLiteral("frequencyKeypadEntry"));
        QTest::mouseClick(window, Qt::RightButton, {},
                          shotField->mapToScene(QPointF(shotField->width() - 40, shotField->height() / 2)).toPoint());
        QTest::qWait(300);
        window->grabWindow().save(shots + QStringLiteral("/keypad_menu.png"));
        QMetaObject::invokeMethod(keypad->findChild<QObject*>(QStringLiteral("frequencyKeypadMenu")), "close");
        QMetaObject::invokeMethod(keypad, "close");
    }
}

// Layout 2: when an opened area does not fit, the window grows (at most to the screen).
void TstApp::layoutTwoGrowsToFit() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* store = theme->property("store").value<QObject*>();
    QVERIFY(store != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    store->setProperty("layout", 2);
    const auto item = [&](const char* name) { return findItem(window->contentItem(), QString::fromLatin1(name)); };
    QTRY_VERIFY(item("area2") != nullptr && item("area2")->isVisible());
    const int cap = window->property("maxFitHeight").toInt();
    const auto bottomOf = [&](const char* name) {
        QQuickItem* i = item(name);
        return i->mapToScene(QPointF(0, i->height())).y();
    };
    // Smallest height: S-Plot in area 1 with the button bar and 150 px of area 2 below.
    window->resize(1600, window->minimumHeight());
    QTRY_COMPARE(window->height(), window->minimumHeight());
    const int small = window->height();
    QVERIFY(QMetaObject::invokeMethod(item("area1Button_sMeter"), "clicked"));
    QTRY_VERIFY(item("area1_sMeter")->isVisible() && item("area1_sMeter")->height() > 0);
    QTRY_VERIFY2(
        window->height() >= cap || bottomOf("area2Buttons") + 150 <= window->height() + 1,
        qPrintable(
            QStringLiteral("height %1 cap %2 bar %3").arg(window->height()).arg(cap).arg(bottomOf("area2Buttons"))));
    QVERIFY2(window->height() > small, qPrintable(QStringLiteral("height %1 bar %2 area1 %3")
                                                      .arg(window->height())
                                                      .arg(bottomOf("area2Buttons"))
                                                      .arg(item("area1_sMeter")->height())));
    // Already fits: opening another display does not grow it further.
    const int fitted = window->height();
    QVERIFY(QMetaObject::invokeMethod(item("area1Button_sMeter"), "clicked"));
    QTest::qWait(200);
    QCOMPARE(window->height(), fitted);

    // Area 2: an area opened for the first time must fit below the button bar.
    window->resize(1600, window->minimumHeight());
    QTRY_COMPARE(window->height(), window->minimumHeight());
    QVERIFY(QMetaObject::invokeMethod(item("area2Button_audioPanel"), "clicked"));
    QTRY_VERIFY(item("area2_audioPanel")->isVisible());
    // The four groups (microphone, equalizer, VOX, RX-Mute) stand 28 apart like the
    // groups in the Bandscope section.
    {
        QQuickItem* rxMute = findItem(item("area2_audioPanel"), QStringLiteral("rxMuteButton"));
        QVERIFY(rxMute != nullptr);
        QQuickItem* grid = rxMute->parentItem()->parentItem();
        QTRY_VERIFY(grid->width() > 0.0);
        QTest::qWait(100);
        std::map<int, double> rightOf; // left edge of a group -> its right edge
        for (QQuickItem* child : grid->childItems()) {
            if (child->isVisible() && child->width() > 0.0) {
                double& right = rightOf[int(std::lround(child->x()))];
                right = std::max(right, child->x() + child->width());
            }
        }
        QCOMPARE(rightOf.size(), std::size_t(4));
        for (auto next = std::next(rightOf.begin()); next != rightOf.end(); ++next) {
            const double gap = next->first - std::prev(next)->second;
            QVERIFY2(std::abs(gap - 28.0) <= 1.0, qPrintable(QStringLiteral("gap %1").arg(gap)));
        }
        // The button VOX spans its three sliders.
        QQuickItem* vox = findItem(grid, QStringLiteral("voxPanelButton"));
        QQuickItem* strips = findItem(grid, QStringLiteral("voxStrips"));
        QVERIFY(vox != nullptr && strips != nullptr);
        QVERIFY(std::abs(vox->x() - strips->x()) <= 1.0);
        QVERIFY2(std::abs(vox->width() - strips->width()) <= 1.0,
                 qPrintable(QStringLiteral("%1 / %2").arg(vox->width()).arg(strips->width())));
        if (const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR"); !shots.isEmpty()) {
            const auto shot = item("area2_audioPanel")->grabToImage();
            QSignalSpy ready(shot.data(), &QQuickItemGrabResult::ready);
            QVERIFY(ready.wait(3000));
            QVERIFY(shot->saveToFile(shots + QStringLiteral("/audio_panel.png")));
        }
    }
    QTRY_VERIFY2(window->height() >= cap ||
                     bottomOf("area2Buttons") + item("area2_audioPanel")->height() <= window->height() + 1,
                 qPrintable(QStringLiteral("height %1 cap %2 bar %3 area %4")
                                .arg(window->height())
                                .arg(cap)
                                .arg(bottomOf("area2Buttons"))
                                .arg(item("area2_audioPanel")->height())));
    QVERIFY(window->height() > window->minimumHeight());
    // Closing it does not shrink the window.
    const int opened = window->height();
    QVERIFY(QMetaObject::invokeMethod(item("area2Button_audioPanel"), "clicked"));
    QTest::qWait(200);
    QCOMPARE(window->height(), opened);
    resetUiSettings();
}

// The S-meter did not stay steady: with only noise in the channel it delivered no value
// every few hundred milliseconds although the beacon was locked. Now it shows S1 then
// and disappears only without a reference.
void TstApp::sMeterStaysWhileLocked() {
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setFrequency(qo100::beaconMiddle().downlinkHz + 50'000.0); // only noise in the channel
    QTRY_VERIFY_WITH_TIMEOUT(radio.beacon().value(QStringLiteral("locked")).toBool(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.sMeter().contains(QStringLiteral("s")), 5000);
    int samples = 0, gaps = 0;
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < 8000) {
        QTest::qWait(100);
        if (!radio.beacon().value(QStringLiteral("locked")).toBool()) {
            continue; // without a beacon it may be missing
        }
        ++samples;
        if (!radio.sMeter().contains(QStringLiteral("s"))) {
            ++gaps;
        }
    }
    QVERIFY(samples > 50);
    QVERIFY2(gaps == 0, qPrintable(QStringLiteral("%1 von %2 Abfragen ohne S-Meter").arg(gaps).arg(samples)));
    QVERIFY(radio.sMeter().value(QStringLiteral("s")).toDouble() >= 1.0);
    radio.close();
}

// Screenshots for the manual in the light design.
// Only with STYXMTR_MANUAL_SHOTS=<folder>, language from STYXMTR_SHOT_LANG (de, en,
// es, fr, it, pt). Real fonts only with QT_QPA_PLATFORM=windows instead of offscreen.
void TstApp::manualShots() {
    const QString dir = qEnvironmentVariable("STYXMTR_MANUAL_SHOTS");
    if (dir.isEmpty()) {
        QSKIP("nur mit STYXMTR_MANUAL_SHOTS");
    }
    QDir().mkpath(dir);
    const QString language = qEnvironmentVariable("STYXMTR_SHOT_LANG", QStringLiteral("de"));
    // Transmit enabled (only against the simulator), so that the sliders are not grey.
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    resetUiSettings();
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    // 1000 px tall: the side bar is longer since Squelch and AF were added, at 800 px PTT
    // and the area buttons were missing. The memory column comes on top (297 px), so
    // that the page keeps its width of 1280.
    window->resize(1280 + window->property("memoryColumnWidth").toInt(), 1000);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(theme && translations);
    theme->setProperty("choice", QStringLiteral("hell"));
    translations->setProperty("language", language);

    const auto shoot = [&](const QString& name, QQuickWindow* from = nullptr) {
        QTest::qWait(600);
        QVERIFY((from ? from : window)->grabWindow().save(dir + QLatin1Char('/') + name + QStringLiteral(".png")));
    };
    // A section of the window image (with background, unlike grabToImage).
    // bottom > 0: only up to this height in the element (e.g. to below PTT).
    const auto shootItem = [&](QQuickItem* item, const QString& name, qreal bottom = 0) {
        QVERIFY(item != nullptr && item->isVisible());
        QTest::qWait(700);
        QQuickWindow* from = item->window(); // also the settings window
        const QImage image = from->grabWindow();
        const double ratio = from->effectiveDevicePixelRatio();
        const qreal height = bottom > 0 ? bottom : item->height();
        const QRectF scene = item->mapRectToScene(QRectF(-6, -6, item->width() + 12, height + 12));
        const QRect cut = QRect(int(scene.x() * ratio), int(scene.y() * ratio), int(scene.width() * ratio),
                                int(scene.height() * ratio))
                              .intersected(QRect(0, 0, image.width(),
                                                 image.height() - int(30 * ratio))); // without the status line
        QVERIFY(!cut.isEmpty());
        QVERIFY(image.copy(cut).save(dir + QLatin1Char('/') + name + QStringLiteral(".png")));
    };

    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    // QO-100: beacon locked, scale in S, five peaks marked.
    radio.setFrequency(qo100::beaconMiddle().downlinkHz + 50'000.0);
    radio.setScope(QStringLiteral("scope_peaks"), QStringLiteral("5"));
    QTRY_VERIFY_WITH_TIMEOUT(radio.beacon().value(QStringLiteral("locked")).toBool(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(radio.sweepS9BelowDb()), 5000);
    QTest::qWait(12000); // fill the waterfall
    shoot(QStringLiteral("main_qo100"));
    // Memory receivers (6.4): MR1 on the lower CW beacon, MR2 on the middle beacon,
    // the beacon 800 or 1500 Hz above the receiver (USB); only the column, down to
    // the end of MR2.
    {
        auto* column = findIn<QQuickItem>(window, QStringLiteral("memoryRxColumn"));
        QVERIFY(column);
        int index = 0;
        for (const double hz : {qo100::beacons()[0].downlinkHz - 800.0, qo100::beaconMiddle().downlinkHz - 1500.0}) {
            QVariantMap m;
            m.insert(QStringLiteral("hz"), hz);
            m.insert(QStringLiteral("mode"), QStringLiteral("USB"));
            m.insert(QStringLiteral("on"), true);
            QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, index++), Q_ARG(QVariant, QVariant(m))));
        }
        QTRY_VERIFY_WITH_TIMEOUT(radio.auxSlots().value(1).toMap().value(QStringLiteral("state")).toString() ==
                                     QLatin1String("receiving"),
                                 5000);
        column->setProperty("held", 1); // MR2 heard, as after AF: its speaker turns green
        QTest::qWait(25000); // fill the band scopes
        QList<QQuickItem*> windows;
        for (QQuickItem* c : column->findChild<QQuickItem*>(QStringLiteral("memoryRxWindows"))->childItems()) {
            if (c->objectName() == QLatin1String("memoryRxWindow")) {
                windows << c;
            }
        }
        QVERIFY(windows.size() == 8);
        shootItem(column, QStringLiteral("memory_rx"),
                  windows.at(1)->mapToItem(column, QPointF(0, windows.at(1)->height())).y());
        column->setProperty("held", -1);
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 0), Q_ARG(QVariant, QVariant())));
        QVERIFY(QMetaObject::invokeMethod(column, "put", Q_ARG(QVariant, 1), Q_ARG(QVariant, QVariant())));
    }
    // The side bar down to below PTT, without the area buttons below it (separate image in
    // 4.4).
    {
        auto* sidebar = findIn<QQuickItem>(window, QStringLiteral("sidebar"));
        auto* pttLit = findIn<QQuickItem>(window, QStringLiteral("pttLit"));
        QVERIFY(sidebar && pttLit);
        const qreal pttBottom = pttLit->mapToItem(sidebar, QPointF(0, pttLit->height())).y();
        shootItem(sidebar, QStringLiteral("sidebar"), pttBottom);
    }

    // Zoom: 8x in FIX, span around the signal at 10.489,748 MHz, the VFO lies off to the
    // right so that the edge arrow is visible. StyXmtr compensates the ref. level itself
    // (the noise floor stays put). Only the band scope.
    {
        auto* bar = findIn<QQuickItem>(window, QStringLiteral("zoomBar"));
        auto* scopeArea = findIn<QQuickItem>(window, QStringLiteral("waterfallSection"));
        QVERIFY(bar && scopeArea);
        const QString mode = radio.scope().value(QStringLiteral("scope_mode")).toString();
        radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("fixed"));
        radio.setScope(QStringLiteral("scope_zoom"), QStringLiteral("8x"));
        QTRY_VERIFY_WITH_TIMEOUT(bar->isVisible(), 5000);
        bar->setProperty("position", 0.44);
        QTRY_VERIFY_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_zoom_pos")).toDouble() > 0.4, 3000);
        QTest::qWait(12000);
        shootItem(scopeArea, QStringLiteral("main_zoom"));
        radio.setScope(QStringLiteral("scope_zoom"), QStringLiteral("1x"));
        radio.setScope(QStringLiteral("scope_mode"), mode);
        QTRY_VERIFY_WITH_TIMEOUT(!bar->isVisible(), 5000);
    }
    // Settings, TRX control.
    auto* settings = findIn<QObject>(window, QStringLiteral("settingsDialog"));
    QVERIFY(settings != nullptr);
    QMetaObject::invokeMethod(settings, "open");
    QTRY_VERIFY(settings->property("visible").toBool());
    QQuickItem* tabs = findItem(window->contentItem(), QStringLiteral("settingsTabs"));
    QVERIFY(tabs != nullptr);
    tabs->setProperty("currentIndex", 2);
    // With a radio of the operator's own, so that its fields are visible.
    QVERIFY(radio.addRadio());
    QVERIFY(radio.updateRadio({{QStringLiteral("link"), QStringLiteral("ethernet")},
                               {QStringLiteral("address"), QStringLiteral("192.168.1.50")},
                               {QStringLiteral("model"), QStringLiteral("Pluto Plus")}}));
    shoot(QStringLiteral("settings_trx"), qobject_cast<QQuickWindow*>(settings));
    QVERIFY(radio.removeRadio());
    QVERIFY(radio.selectRadio(QStringLiteral("synth")));
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    tabs->setProperty("currentIndex", 3);
    // With the foot switch on, so that the live display is visible.
    radio.footSwitch()->injectLine(0);
    radio.footSwitch()->setPort(QStringLiteral("COM5"));
    QTRY_VERIFY(radio.footSwitch()->present());
    // Three modules, two of them in use. Without the setters: they reconnect.
    QSettings().setValue(QStringLiteral("ptt/relays"),
                         QStringLiteral("ch340:COM7 ptt:100 connect:0 gpo1:0 gpo2:0 tiny45:HW348 ptt:30 connect:5000"));
    radio.setPttRelaysFound({{core::RelayKind::Ch340, "COM7", 0},
                             {core::RelayKind::Ch340, "COM9", 0},
                             {core::RelayKind::Tiny45, "HW348", 2}});
    shoot(QStringLiteral("settings_ptt"), qobject_cast<QQuickWindow*>(settings));
    QSettings().remove(QStringLiteral("ptt/relays"));
    radio.setPttRelaysFound({});
    radio.footSwitch()->setPort(QString());
    // MIDI: a template applied, a message under "Zuletzt".
    QVERIFY(radio.midi()->applyTemplate(QStringLiteral("Korg nanoKONTROL2 (ungeprüft)")));
    radio.midi()->inject(0xB0, 0, 64);
    tabs->setProperty("currentIndex", 5);
    shoot(QStringLiteral("settings_midi"), qobject_cast<QQuickWindow*>(settings));
    QSettings().remove(QStringLiteral("midi"));
    // Console: Keypad and Dialpad in the image, NR selected. Taller, so that both devices
    // are visible without scrolling.
    tabs->setProperty("currentIndex", 6);
    QQuickItem* consolePage = findItem(window->contentItem(), QStringLiteral("consolePage"));
    QVERIFY(consolePage != nullptr);
    consolePage->setProperty("selected", 4);
    // Scrolled all the way down: devices, function selection and hint.
    auto* flick = consolePage->property("contentItem").value<QObject*>();
    QVERIFY(flick != nullptr);
    QTest::qWait(300);
    flick->setProperty(
        "contentY", std::max(0.0, flick->property("contentHeight").toDouble() - flick->property("height").toDouble()));
    shoot(QStringLiteral("settings_console"), qobject_cast<QQuickWindow*>(settings));
    flick->setProperty("contentY", 0.0);
    // About: logo, version and next to it the check for new versions.
    // Only logo and version check: below them would be the paths of this test run.
    tabs->setProperty("currentIndex", 8);
    {
        auto* logo = findIn<QQuickItem>(window, QStringLiteral("aboutLogo"));
        QVERIFY(logo != nullptr);
        shootItem(logo->parentItem(), QStringLiteral("settings_about"));
    }
    tabs->setProperty("currentIndex", 0);
    shoot(QStringLiteral("settings_display"), qobject_cast<QQuickWindow*>(settings));
    QMetaObject::invokeMethod(settings, "close");
    QTRY_VERIFY(!settings->property("visible").toBool());

    // 2 m: without beacon, S9 = -93 dBm.
    radio.setFrequency(145'500'000.0);
    radio.setMode(QStringLiteral("USB"));
    QTRY_VERIFY_WITH_TIMEOUT(radio.band().value(QStringLiteral("direct")).toBool(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(std::isfinite(radio.sweepS9BelowDb()), 5000);
    QTest::qWait(12000);
    shoot(QStringLiteral("main_2m"));
    // Device controls: the tabs Transmit, Receive and Waterfall. The other areas closed, so
    // that it stands at the top without scrolling.
    auto* rigControls = findIn<QQuickItem>(window, QStringLiteral("rigControls"));
    auto* section = findIn<QQuickItem>(window, QStringLiteral("rigControlsSection"));
    QVERIFY(rigControls && section);
    int closed = 0;
    for (QQuickItem* item : window->findChildren<QQuickItem*>()) {
        if (item != section &&
            QString::fromLatin1(item->metaObject()->className()).startsWith(QStringLiteral("Section"))) {
            item->setProperty("open", false);
            ++closed;
        }
    }
    section->setProperty("open", true);
    // Wider, so that all columns of the tabs are visible (at 1280 px Transmit cuts off the
    // right column, Receive the FM deviation); the memory column comes on top.
    window->resize(1700 + window->property("memoryColumnWidth").toInt(), 900);
    QTest::qWait(800);
    qInfo() << "Bereiche zu:" << closed << "Geraet bedienen bei"
            << section->mapRectToScene(QRectF(0, 0, section->width(), section->height()));
    for (const char* tab : {"tx", "rx", "scope"}) {
        QMetaObject::invokeMethod(rigControls, "tabChosen", Q_ARG(QString, QString::fromLatin1(tab)));
        shootItem(section, QStringLiteral("rig_%1").arg(QLatin1String(tab)));
    }
    radio.close();
}

// Transcription: the button in the panel opens the one window, the window shows
// the lines with the newest at the bottom, callsigns in bold and a line of its
// own where the frequency changes; Clear empties it, closing switches it off.
// Without a model the recognition reports why and the window still opens.
// Photo of the transcription window for the manual (5.8), like manualShots: only
// with STYXMTR_MANUAL_SHOTS, language from STYXMTR_SHOT_LANG, light design.
// The lines are set, not recognized; the translation goes into German for the
// German manual, into English for the others (only these two exist).
void TstApp::manualShotTranscription() {
    const QString dir = qEnvironmentVariable("STYXMTR_MANUAL_SHOTS");
    if (dir.isEmpty()) {
        QSKIP("nur mit STYXMTR_MANUAL_SHOTS");
    }
    QDir().mkpath(dir);
    const QString language = qEnvironmentVariable("STYXMTR_SHOT_LANG", QStringLiteral("de"));
    const bool german = language == QLatin1String("de");
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    resetUiSettings();
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(theme && translations);
    theme->setProperty("choice", QStringLiteral("hell"));
    translations->setProperty("language", language);
    auto* textWindow = window->findChild<QQuickWindow*>(QStringLiteral("transcriptionWindow"));
    QVERIFY(textWindow != nullptr);
    app::Transcriber* transcriber = radio.transcriber();
    transcriber->setModelFolders({}, false);

    const auto line = [&](const char* utc, double hz, const char* lang, const char* text, QStringList calls,
                          const char* toGerman, const char* toEnglish) {
        QVariantMap l{{QStringLiteral("utc"), QString::fromLatin1(utc)},
                      {QStringLiteral("frequencyHz"), hz},
                      {QStringLiteral("language"), QString::fromLatin1(lang)},
                      {QStringLiteral("text"), QString::fromUtf8(text)},
                      {QStringLiteral("callsigns"), calls},
                      {QStringLiteral("cut"), false}};
        const char* translation = german ? toGerman : toEnglish;
        if (translation != nullptr) {
            l[QStringLiteral("translation")] = QString::fromUtf8(translation);
            l[QStringLiteral("translationLanguage")] = german ? QStringLiteral("de") : QStringLiteral("en");
        }
        transcriber->addLine(l);
    };
    line("09:26", 10'489'850'000.0, "fr", "Bonjour à tous, ici F4XYZ, je reçois DL1EGL 59 sur le satellite.",
         {"F4XYZ", "DL1EGL"}, "Hallo zusammen, hier F4XYZ, ich empfange DL1EGL 59 über den Satelliten.",
         "Hello everyone, this is F4XYZ, I receive DL1EGL 59 via the satellite.");
    line("09:27", 10'489'850'000.0, "fr", "Merci pour le contact, 73 et à bientôt.", {},
         "Danke für die Verbindung, 73 und bis bald.", "Thanks for the contact, 73 and see you soon.");
    line("09:31", 10'489'728'000.0, "de", "Hier ist DL1EGL, ich höre dich gut, Rapport 59, zurück zu dir.", {"DL1EGL"},
         nullptr, "This is DL1EGL, I hear you well, report 59, back to you.");
    line("10:02", 10'489'970'000.0, "en", "CQ satellite, this is DL1EGL calling CQ.", {"DL1EGL"},
         "CQ Satellit, hier ist DL1EGL und ruft CQ.", nullptr);
    QMetaObject::invokeMethod(textWindow, "open");
    QTRY_VERIFY(textWindow->isVisible());
    textWindow->resize(820, 360);
    QTest::qWait(800);
    QVERIFY(textWindow->grabWindow().save(dir + QStringLiteral("/transcription.png")));
    textWindow->close();
}

void TstApp::transcriptionWindowShowsLines() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* textWindow = window->findChild<QQuickWindow*>(QStringLiteral("transcriptionWindow"));
    QVERIFY(textWindow != nullptr);
    QVERIFY(!textWindow->isVisible());
    app::Transcriber* transcriber = radio.transcriber();
    // No models here: the start fails with a reason instead of loading anything.
    transcriber->setModelFolders({}, false);
    QCOMPARE(transcriber->model(), app::Transcriber::defaultModel());
    QCOMPARE(transcriber->language(), QStringLiteral("auto"));

    const auto line = [](const char* utc, double hz, const char* lang, const char* text, QStringList calls) {
        return QVariantMap{{QStringLiteral("utc"), QString::fromLatin1(utc)},
                           {QStringLiteral("frequencyHz"), hz},
                           {QStringLiteral("language"), QString::fromLatin1(lang)},
                           {QStringLiteral("text"), QString::fromUtf8(text)},
                           {QStringLiteral("callsigns"), calls},
                           {QStringLiteral("cut"), false}};
    };
    QVariantMap translated = line("09:26", 10'489'850'000.0, "fr", "Ok, j'entre. Ici F5DMD, à toi.", {"F5DMD"});
    translated[QStringLiteral("translation")] = QStringLiteral("Ok, ich gehe rein. Hier F5DMD, zu dir.");
    translated[QStringLiteral("translationLanguage")] = QStringLiteral("de");
    transcriber->addLine(translated);
    transcriber->addLine(line("09:27", 10'489'850'100.0, "fr", "Tu sais, en mars j'avais fait la main droite.", {}));
    transcriber->addLine(line("09:37", 10'489'728'000.0, "de", "Und dann Mikrofon, zurück zu dir, DL5DAJ, DG2DBT.",
                              {"DL5DAJ", "DG2DBT"}));
    // The own transmission (Own TX) with a locator.
    QVariantMap own = line("10:02", 10'489'970'000.0, "en", "CQ satellite, this is DL1EGL in JO31 calling CQ.",
                           {"DL1EGL"});
    own[QStringLiteral("locators")] = QStringList{QStringLiteral("JO31")};
    own[QStringLiteral("own")] = true;
    transcriber->addLine(own);

    QMetaObject::invokeMethod(textWindow, "open");
    QTRY_VERIFY(textWindow->isVisible());
    QVERIFY(!transcriber->running());
    // Without a model the start fails with a reason; where the transcription is not
    // offered (Raspberry Pi) the start does nothing and there is no reason.
    if (transcriber->supported()) {
        QVERIFY(!transcriber->state().value(QStringLiteral("error")).toString().isEmpty());
    }
    textWindow->resize(820, 420);
    QQuickItem* list = findItem(textWindow->contentItem(), QStringLiteral("transcriptionList"));
    QVERIFY(list != nullptr);
    QTRY_COMPARE(list->property("count").toInt(), 4);
    QCOMPARE(findItem(textWindow->contentItem(), QStringLiteral("transcriptionCount"))->property("text").toString(),
             QStringLiteral("4 Durchgänge"));
    QStringList texts;
    QStringList translations;
    std::function<void(QQuickItem*)> collect = [&](QQuickItem* it) {
        for (QQuickItem* c : it->childItems()) {
            if (c->objectName() == QLatin1String("transcriptionText")) {
                texts << c->property("text").toString();
            }
            if (c->objectName() == QLatin1String("transcriptionTranslation") && c->isVisible()) {
                translations << c->property("text").toString();
            }
            collect(c);
        }
    };
    QTRY_VERIFY((texts.clear(), translations.clear(), collect(list), texts.size() == 4));
    // The translation under its text, the callsign in bold there too; only there.
    QCOMPARE(translations.size(), 1);
    QCOMPARE(translations.first(), QStringLiteral("Ok, ich gehe rein. Hier <b>F5DMD</b>, zu dir."));
    QVERIFY2(texts.join(QLatin1Char('\n')).contains(QStringLiteral("<b>DL5DAJ</b>, <b>DG2DBT</b>")),
             qPrintable(texts.join(QLatin1Char('\n'))));
    QVERIFY2(texts.join(QLatin1Char('\n')).contains(QStringLiteral("<b>DL1EGL</b> in <b>JO31</b>")),
             qPrintable(texts.join(QLatin1Char('\n'))));
    QVERIFY(texts.join(QLatin1Char('\n')).contains(QStringLiteral("j&apos;entre")) ||
            texts.join(QLatin1Char('\n')).contains(QStringLiteral("j'entre")));

    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        textWindow->grabWindow().save(shots + QStringLiteral("/transcription_window.png"));
    }

    // Copy puts every line into the clipboard.
    transcriber->copyToClipboard();
    const QString copied = QGuiApplication::clipboard()->text();
    const QString expected =
        QStringLiteral("09:37  %1 kHz  DE  Und dann Mikrofon").arg(QLocale().toString(10'489'728.0, 'f', 1));
    QVERIFY2(copied.contains(expected), qPrintable(copied));
    QVERIFY2(copied.contains(QStringLiteral("à toi.\n    DE  Ok, ich gehe rein. Hier F5DMD, zu dir.\n")),
             qPrintable(copied));
    QVERIFY2(copied.contains(QStringLiteral(" kHz  TX EN  CQ satellite")), qPrintable(copied));
    // Clear empties the window.
    QMetaObject::invokeMethod(findItem(textWindow->contentItem(), QStringLiteral("transcriptionClear")), "clicked");
    QTRY_COMPARE(list->property("count").toInt(), 0);
    // Closing the window: hidden, and nothing runs.
    textWindow->close();
    QTRY_VERIFY(!textWindow->isVisible());
    QVERIFY(!transcriber->running());

    // The settings are remembered.
    transcriber->setModel(QStringLiteral("small"));
    transcriber->setLanguage(QStringLiteral("fr"));
    transcriber->setTranslate(QStringLiteral("de"));
    QTRY_COMPARE(QSettings().value(QStringLiteral("ui/transcription/model")).toString(), QStringLiteral("small"));
    QCOMPARE(QSettings().value(QStringLiteral("ui/transcription/language")).toString(), QStringLiteral("fr"));
    QCOMPARE(QSettings().value(QStringLiteral("ui/transcription/translate")).toString(), QStringLiteral("de"));
    transcriber->setTranslate(QStringLiteral("xx")); // unknown: off
    QCOMPARE(transcriber->translate(), QStringLiteral("off"));
    // Own TX: off from the start, the button in the panel switches it, remembered.
    QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("transcriptionPanel"));
    QVERIFY(panel != nullptr);
    QQuickItem* ownTx = findItem(panel, QStringLiteral("ownTxBox"));
    QVERIFY(ownTx != nullptr);
    QVERIFY(QByteArray(ownTx->metaObject()->className()).contains("CheckBox"));
    QCOMPARE(ownTx->property("text").toString(), QStringLiteral("Own TX"));
    QVERIFY(!transcriber->ownTx());
    QVERIFY(!ownTx->property("checked").toBool());
    QMetaObject::invokeMethod(ownTx, "toggle");
    QMetaObject::invokeMethod(ownTx, "toggled");
    QTRY_VERIFY(transcriber->ownTx());
    QVERIFY(ownTx->property("checked").toBool());
    QTRY_VERIFY(QSettings().value(QStringLiteral("ui/transcription/ownTx")).toBool());
    QMetaObject::invokeMethod(ownTx, "toggle");
    QMetaObject::invokeMethod(ownTx, "toggled");
    QTRY_VERIFY(!transcriber->ownTx());
}

// Without the model the button asks first: size, source and folder, Download and
// Cancel; nothing starts and nothing loads. With the files there it opens at once.
// Choosing a translation asks the same way.
void TstApp::transcriptionAsksBeforeDownloading() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* textWindow = window->findChild<QQuickWindow*>(QStringLiteral("transcriptionWindow"));
    QVERIFY(textWindow != nullptr);
    app::Transcriber* transcriber = radio.transcriber();
    QTemporaryDir dir;
    transcriber->setModelFolders({dir.path()}, false);
    transcriber->setModel(QStringLiteral("small"));
    transcriber->setTranslate(QStringLiteral("off"));
    const QVariantMap models = transcriber->models();
    QCOMPARE(models.value(QStringLiteral("folder")).toString(), QDir::toNativeSeparators(dir.path()));
    const double small = models.value(QStringLiteral("model")).toMap().value(QStringLiteral("bytes")).toDouble();
    QVERIFY2(small > 190e6 && small < 192e6, qPrintable(QString::number(small)));
    QCOMPARE(models.value(QStringLiteral("translate")).toMap().value(QStringLiteral("bytes")).toDouble(), 0.0);

    QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("transcriptionPanel"));
    QVERIFY(panel != nullptr);
    QMetaObject::invokeMethod(findItem(panel, QStringLiteral("transcriptionButton")), "clicked");
    QTRY_COMPARE(panel->property("ask").toString(), QStringLiteral("model"));
    const QString question = panel->property("question").toString();
    for (const QString& part : {QStringLiteral("Small"), QStringLiteral("191 MB"), QStringLiteral("huggingface.co"),
                                QDir::toNativeSeparators(dir.path())}) {
        QVERIFY2(question.contains(part), qPrintable(question));
    }
    QVERIFY(!textWindow->isVisible());
    QVERIFY(!transcriber->running());
    QVERIFY(!transcriber->models().value(QStringLiteral("running")).toBool());
    QMetaObject::invokeMethod(findItem(panel, QStringLiteral("modelQuestionCancel")), "clicked");
    QTRY_COMPARE(panel->property("ask").toString(), QString());

    // A translation asks for its models in the same way.
    QMetaObject::invokeMethod(findItem(panel, QStringLiteral("transcriptionTranslate")), "chosen",
                              Q_ARG(QVariant, QStringLiteral("de")));
    QTRY_COMPARE(panel->property("ask").toString(), QStringLiteral("translate"));
    QVERIFY2(panel->property("question").toString().contains(QStringLiteral("github.com")),
             qPrintable(panel->property("question").toString()));
    QMetaObject::invokeMethod(findItem(panel, QStringLiteral("transcriptionTranslate")), "chosen",
                              Q_ARG(QVariant, QStringLiteral("off")));
    QTRY_COMPARE(panel->property("ask").toString(), QString());

    // The files there (only the size counts): no question, the window opens.
    for (const auto& f : app::ModelDownload::pack(QStringLiteral("small")).files) {
        QFile file(dir.filePath(f.path));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(f.size));
    }
    QTRY_COMPARE(transcriber->models().value(QStringLiteral("model")).toMap().value(QStringLiteral("bytes")).toDouble(),
                 0.0);
    Q_EMIT transcriber->modelsChanged();
    QMetaObject::invokeMethod(findItem(panel, QStringLiteral("transcriptionButton")), "clicked");
    QTRY_VERIFY(textWindow->isVisible());
    QCOMPARE(panel->property("ask").toString(), QString());
    textWindow->close();
    QTRY_VERIFY(!transcriber->running());
}

// On the Raspberry Pi the panel offers nothing but the note why; start does
// nothing there.
void TstApp::transcriptionNotOnThePi() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    app::Transcriber* transcriber = radio.transcriber();
    QCOMPARE(transcriber->supported(), app::Transcriber::supportedHere());
    transcriber->setSupported(false); // before the QML reads the constant
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("transcriptionPanel"));
    QVERIFY(panel != nullptr);
    // Open the section the panel sits in, so that visibility means something.
    for (QQuickItem* up = panel; up; up = up->parentItem()) {
        if (QString::fromLatin1(up->metaObject()->className()).startsWith(QStringLiteral("Section"))) {
            up->setProperty("open", true);
        }
    }
    QTRY_VERIFY(panel->isVisible());
    QQuickItem* note = findItem(panel, QStringLiteral("transcriptionUnsupported"));
    QVERIFY(note != nullptr);
    QVERIFY(note->isVisible());
    QVERIFY(note->property("text").toString().contains(QStringLiteral("Raspberry Pi")));
    for (const char* name :
         {"transcriptionButton", "transcriptionModel", "saveTextButton", "ownTxBox", "transcriptionNote"}) {
        QQuickItem* item = findItem(panel, QString::fromLatin1(name));
        QVERIFY2(item != nullptr, name);
        QVERIFY2(!item->isVisible(), name);
    }
    transcriber->start();
    QVERIFY(!transcriber->running());
    QVERIFY(transcriber->state().value(QStringLiteral("error")).toString().isEmpty());
}
