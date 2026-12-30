// The CW decoder in the program (app/cw_reader.h) and its panel. How well it reads is
// tested in tst_cw.
#include "tst_app.h"

#include "dsp/onnx_runtime.h"
#include "dsp/roger.h"

#include <cstring>

namespace {

using Event = dsp::cw::Event;

// `text` in Morse at 650 Hz as receive audio, then silence.
std::string morseAudio(const std::string& text, double pauseS) {
    constexpr double kRate = app::CwReader::kFeedRateHz;
    dsp::RogerTone tone(kRate, "cw_id", -12.0, text, 22);
    const dsp::FVec audio = tone(std::size_t((tone.durationS() + pauseS) * kRate));
    std::string pcm(audio.size() * 2, '\0');
    for (std::size_t i = 0; i < audio.size(); ++i) {
        const auto v = std::int16_t(audio[i] * 32767.0f);
        std::memcpy(pcm.data() + 2 * i, &v, 2);
    }
    return pcm;
}

// Block by block, but never more than the decoder has caught up with.
void feedAll(app::CwReader& reader, const std::string& pcm) {
    constexpr std::size_t kBlock = 9600; // 0.1 s
    for (std::size_t at = 0; at < pcm.size(); at += kBlock) {
        QTRY_VERIFY_WITH_TIMEOUT(reader.backlogS() < 5.0, 20000);
        reader.feed(pcm.substr(at, kBlock));
    }
    QTRY_VERIFY_WITH_TIMEOUT(reader.backlogS() == 0.0, 20000);
}

QStringList textsOf(app::CwReader& reader) {
    QStringList out;
    for (const app::CwLines::Line& line : reader.lines()->lines()) {
        out << line.text + line.pending;
    }
    return out;
}

} // namespace

void TstApp::cwReaderFindsCallsigns() {
    using app::CwReader;
    QCOMPARE(CwReader::callsignsIn(QStringLiteral("CQ CQ DE DL0ABC DL0ABC/P K")),
             QStringList({QStringLiteral("DL0ABC"), QStringLiteral("DL0ABC/P")}));
    QCOMPARE(CwReader::callsignsIn(QStringLiteral("4Z1TL, R2DA. 9A1A? E71A EA8/DL0ABC W1AW")),
             QStringList({QStringLiteral("4Z1TL"), QStringLiteral("R2DA"), QStringLiteral("9A1A"),
                          QStringLiteral("E71A"), QStringLiteral("EA8/DL0ABC"), QStringLiteral("W1AW")}));
    // Reports, locators, numbers and power are none.
    QCOMPARE(CwReader::callsignsIn(QStringLiteral("UR 5NN 599 UR5NN JO31 JO31IE QO100 QO 100 5W 73 TU")),
             QStringList());
}

// Events of the decoder into lines: what may still change is replaced, an end closes the
// line, a transmission without text leaves none, one that never pauses is split.
void TstApp::cwReaderBuildsLines() {
    app::CwReader reader;
    const double hz = 10'489'520'000.0;
    const Event begin{Event::Kind::Begin, {}, 612.0};
    const Event end{Event::Kind::End, {}, 612.0};
    const auto text = [](const char* t) { return Event{Event::Kind::Text, t, 612.0}; };

    reader.apply({begin}, " C", 612.0, hz);
    QCOMPARE(textsOf(reader), QStringList{QStringLiteral("C")});
    reader.apply({text("CQ DE")}, " DL0", 612.0, hz);
    QCOMPARE(textsOf(reader), QStringList{QStringLiteral("CQ DE DL0")});
    QCOMPARE(reader.lines()->lines()[0].pending, QStringLiteral(" DL0"));
    QCOMPARE(reader.lines()->lines()[0].callsigns, QStringList());
    reader.apply({text(" DL0ABC K"), end}, "", 0.0, hz);
    QCOMPARE(textsOf(reader), QStringList{QStringLiteral("CQ DE DL0ABC K")});
    QVERIFY(reader.lines()->lines()[0].pending.isEmpty());
    QCOMPARE(reader.lines()->lines()[0].callsigns, QStringList{QStringLiteral("DL0ABC")});
    QCOMPARE(reader.lines()->lines()[0].frequencyHz, hz);

    // Nothing but a guess that vanishes again.
    reader.apply({begin}, "E", 612.0, hz);
    QCOMPARE(reader.lines()->rowCount(), 2);
    reader.apply({end}, "", 0.0, hz);
    QCOMPARE(reader.lines()->rowCount(), 1);

    reader.clear();
    QCOMPARE(reader.lines()->rowCount(), 0);
    reader.apply({begin}, "", 612.0, hz);
    QStringList words;
    for (int i = 0; i < 200; ++i) {
        reader.apply({text(i == 0 ? "PARIS" : " PARIS")}, "", 612.0, hz);
        words << QStringLiteral("PARIS");
    }
    const QStringList pieces = textsOf(reader);
    QCOMPARE(pieces.size(), 4);
    for (const QString& piece : pieces) {
        QVERIFY2(piece.size() <= app::CwReader::kLineChars + 6, qPrintable(piece));
    }
    QCOMPARE(pieces.join(QLatin1Char(' ')), words.join(QLatin1Char(' ')));
}

// Audio in, text out. A change of frequency begins a new line with the new frequency; the
// own transmission and other modes stay out.
void TstApp::cwReaderReadsTheAudio() {
    if (!dsp::ort::runtime().error.empty()) {
        QSKIP("ONNX Runtime fehlt");
    }
    app::CwReader::Receiver receiver{10'489'520'000.0, QStringLiteral("CW"), 600.0};
    app::CwReader reader;
    reader.setSource([&receiver] { return receiver; });
    const std::string call = morseAudio("CQ DE DL0ABC K", 3.0);

    reader.feed(call); // off: nothing is kept
    QCOMPARE(reader.backlogS(), 0.0);
    reader.start();
    QVERIFY(reader.running());
    feedAll(reader, call);
    // The tone of the CW ID is 650 Hz.
    QTRY_VERIFY(std::abs(reader.state().value(QStringLiteral("toneHz")).toDouble() - 650.0) < 3.0);
    receiver.frequencyHz += 1000.0;
    reader.setSource([&receiver] { return receiver; });
    feedAll(reader, call);

    reader.setTransmitting(true);
    QVERIFY(reader.state().value(QStringLiteral("transmitting")).toBool());
    feedAll(reader, call);
    reader.setTransmitting(false);
    QTest::qWait(int(app::CwReader::kAfterTxS * 1000) + 100);
    receiver.mode = QStringLiteral("USB");
    reader.setSource([&receiver] { return receiver; });
    QVERIFY(!reader.state().value(QStringLiteral("cwMode")).toBool());
    feedAll(reader, call);
    receiver.mode = QStringLiteral("CW-R-D");
    reader.setSource([&receiver] { return receiver; });
    feedAll(reader, morseAudio("DL0ABC DE DL0XYZ", 0.5));
    reader.stop(); // the text on its way still arrives
    QVERIFY(!reader.running());

    const QString cq = QStringLiteral("CQ DE DL0ABC K");
    QTRY_COMPARE(textsOf(reader), QStringList({cq, cq, QStringLiteral("DL0ABC DE DL0XYZ")}));
    const auto& lines = reader.lines()->lines();
    QCOMPARE(lines[0].frequencyHz, 10'489'520'000.0);
    QCOMPARE(lines[1].frequencyHz, 10'489'521'000.0);
    QVERIFY(lines[2].pending.isEmpty());
    QCOMPARE(reader.state().value(QStringLiteral("droppedS")).toDouble(), 0.0);
    QVERIFY(reader.state().value(QStringLiteral("error")).toString().isEmpty());

    // On and off again right away, and once more.
    reader.start();
    reader.stop();
    reader.start();
    QVERIFY(reader.running());
}

// The panel: the button switches the decoder, the text stands in the list with callsigns
// in bold and the uncertain end in dim, the list follows it, Copy and Clear.
void TstApp::cwPanelShowsTheText() {
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1500, 950);
    QQuickItem* panel = findItem(window->contentItem(), QStringLiteral("cwPanel"));
    QVERIFY(panel != nullptr);
    QQuickItem* section = panel;
    while (section != nullptr &&
           !QString::fromLatin1(section->metaObject()->className()).startsWith(QStringLiteral("Section"))) {
        section = section->parentItem();
    }
    QVERIFY(section != nullptr);
    section->setProperty("open", true);
    QTRY_VERIFY(panel->isVisible());
    const auto item = [&](const char* name) { return findItem(panel, QString::fromLatin1(name)); };
    const auto textOf = [&](const char* name) { return item(name)->property("text").toString(); };

    // Without a rig there is no CW mode: the panel says so, also while off.
    QVERIFY(textOf("cwStatus").contains(QStringLiteral("CW-R-D")));
    app::CwReader* reader = radio.cwReader();
    QVERIFY(!item("cwCopy")->isEnabled());
    QMetaObject::invokeMethod(item("cwButton"), "clicked");
    QTRY_VERIFY(reader->running() || !reader->state().value(QStringLiteral("error")).toString().isEmpty());
    QMetaObject::invokeMethod(item("cwButton"), "clicked");
    if (dsp::ort::runtime().error.empty()) {
        QTRY_VERIFY(!reader->running());
    }
    reader->stop();
    app::CwReader::Receiver receiver{10'489'520'000.0, QStringLiteral("CW"), 600.0};
    reader->setSource([&receiver] { return receiver; });
    const auto noSource = qScopeGuard([&] { reader->setSource({}); });
    if (dsp::ort::runtime().error.empty()) {
        QTRY_VERIFY(textOf("cwStatus").isEmpty());
        QMetaObject::invokeMethod(item("cwButton"), "clicked");
        QTRY_COMPARE(textOf("cwStatus"), QStringLiteral("sucht einen Ton"));
        QVERIFY(item("cwButton")->property("highlighted").toBool());
    }

    const Event begin{Event::Kind::Begin, {}, 612.0};
    const Event end{Event::Kind::End, {}, 612.0};
    for (int i = 0; i < 9; ++i) {
        reader->apply({begin, {Event::Kind::Text, "CQ CQ DE DL0ABC DL0ABC PSE K", 612.0}, end}, "", 0.0,
                      receiver.frequencyHz + 700.0 * i);
    }
    QQuickItem* list = item("cwList");
    QTRY_COMPARE(list->property("count").toInt(), 9);
    QTRY_VERIFY(list->property("atYEnd").toBool());
    // A running line that wraps keeps the end in view.
    reader->apply({begin}, "", 612.0, receiver.frequencyHz);
    for (int i = 0; i < 7; ++i) {
        reader->apply({{Event::Kind::Text, "DL0ABC DE DL0XYZ GM UR RST 599 599 = ", 612.0}}, "NAME", 612.0,
                      receiver.frequencyHz);
        QCoreApplication::processEvents();
    }
    QTRY_COMPARE(list->property("count").toInt(), 10);
    QTRY_VERIFY(list->property("contentHeight").toDouble() > list->height());
    QTRY_VERIFY(list->property("atYEnd").toBool());
    QTRY_COMPARE(textOf("cwStatus").isEmpty(), !dsp::ort::runtime().error.empty());

    QStringList texts;
    std::function<void(QQuickItem*)> collect = [&](QQuickItem* it) {
        for (QQuickItem* c : it->childItems()) {
            if (c->objectName() == QLatin1String("cwText")) {
                texts << c->property("text").toString();
            }
            collect(c);
        }
    };
    collect(list);
    QVERIFY(!texts.isEmpty());
    const QString all = texts.join(QLatin1Char('\n'));
    QVERIFY2(all.contains(QStringLiteral("<b>DL0ABC</b> DE <b>DL0XYZ</b> GM")), qPrintable(all));
    QVERIFY2(all.contains(QStringLiteral(">NAME</font>")), qPrintable(all));

    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/cw_layout1.png"));
        auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
        theme->setProperty("choice", QStringLiteral("hell"));
        QTest::qWait(400);
        const QSharedPointer<QQuickItemGrabResult> grab = section->grabToImage();
        QVERIFY(grab);
        QSignalSpy ready(grab.data(), &QQuickItemGrabResult::ready);
        QVERIFY(ready.wait(3000));
        grab->image().save(shots + QStringLiteral("/cw_hell.png"));
    }

    // Scrolled up by hand: new text does not pull the list down.
    list->setProperty("follow", false);
    list->setProperty("contentY", list->property("originY"));
    reader->apply({{Event::Kind::Text, " AND SOME MORE WORDS TO WRAP THE LINE ONCE MORE", 612.0}}, "", 612.0,
                  receiver.frequencyHz);
    QTest::qWait(100);
    QVERIFY(!list->property("atYEnd").toBool());

    QMetaObject::invokeMethod(item("cwCopy"), "clicked");
    const QString copied = QGuiApplication::clipboard()->text();
    const QString expected =
        QStringLiteral("  %1 kHz  CQ CQ DE DL0ABC DL0ABC PSE K\n").arg(QLocale().toString(10'489'520.7, 'f', 1));
    QVERIFY2(copied.contains(expected), qPrintable(copied));
    QCOMPARE(textOf("cwCopy"), QStringLiteral("Copied"));
    QMetaObject::invokeMethod(item("cwClear"), "clicked");
    QTRY_COMPARE(list->property("count").toInt(), 0);
    QVERIFY(list->property("follow").toBool());
    reader->stop();
}

// Photo of the section for the manual (5.9), like manualShots: only with
// STYXMTR_MANUAL_SHOTS, language from STYXMTR_SHOT_LANG, light design. The lines are
// set, not read.
void TstApp::manualShotCwDecoder() {
    const QString dir = qEnvironmentVariable("STYXMTR_MANUAL_SHOTS");
    if (dir.isEmpty()) {
        QSKIP("nur mit STYXMTR_MANUAL_SHOTS");
    }
    if (!dsp::ort::runtime().error.empty()) {
        QSKIP("ONNX Runtime fehlt");
    }
    QDir().mkpath(dir);
    resetUiSettings();
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    auto* theme = engine.singletonInstance<QObject*>("StyxMTR", "Theme");
    auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
    QVERIFY(theme && translations);
    theme->setProperty("choice", QStringLiteral("hell"));
    translations->setProperty("language", qEnvironmentVariable("STYXMTR_SHOT_LANG", QStringLiteral("de")));
    window->setFlag(Qt::WindowTransparentForInput); // no tooltip where the mouse happens to be
    window->resize(1500, 1000);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("cwSection"));
    QVERIFY(section != nullptr);
    // Alone in its row, so that it stands in view as a whole.
    for (QQuickItem* item : window->findChildren<QQuickItem*>()) {
        if (item != section &&
            QString::fromLatin1(item->metaObject()->className()).startsWith(QStringLiteral("Section"))) {
            item->setProperty("open", false);
        }
    }
    QMetaObject::invokeMethod(section, "toggled", Q_ARG(bool, true));
    QTRY_VERIFY(section->isVisible());

    app::CwReader* reader = radio.cwReader();
    app::CwReader::Receiver receiver{10'489'510'300.0, QStringLiteral("CW"), 600.0};
    reader->setSource([&receiver] { return receiver; });
    const auto noSource = qScopeGuard([&] {
        reader->stop();
        reader->setSource({});
    });
    reader->start();
    QTRY_VERIFY(reader->running());
    const Event begin{Event::Kind::Begin, {}, 612.0};
    const Event end{Event::Kind::End, {}, 612.0};
    const auto over = [&](const char* text, double hz) {
        reader->apply({begin, {Event::Kind::Text, text, 612.0}, end}, "", 612.0, hz);
    };
    over("CQ CQ CQ DE DL1EGL DL1EGL PSE K", 10'489'510'300.0);
    over("DL1EGL DE F4XYZ F4XYZ K", 10'489'510'300.0);
    over("F4XYZ DE DL1EGL GM UR RST 599 599 HW? F4XYZ DE DL1EGL K", 10'489'510'300.0);
    receiver.frequencyHz = 10'489'533'700.0;
    reader->apply({begin, {Event::Kind::Text, "CQ CQ DE F4XYZ F4XYZ ", 612.0}}, "PSE", 612.0, receiver.frequencyHz);
    QTest::qWait(1'500);
    const QImage image = window->grabWindow();
    const double ratio = window->effectiveDevicePixelRatio();
    const QRectF scene = section->mapRectToScene(QRectF(-6, -6, section->width() + 12, section->height() + 12));
    const QRect cut(int(scene.x() * ratio), int(scene.y() * ratio), int(scene.width() * ratio),
                    int(scene.height() * ratio));
    QVERIFY(image.rect().bottom() >= cut.bottom());
    QVERIFY(image.copy(cut.intersected(image.rect())).save(dir + QStringLiteral("/cw_decoder.png")));
}
