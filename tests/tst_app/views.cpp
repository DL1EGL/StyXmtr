// tst_app: Trace, spectrogram and waveform views, bulletins and web pages.
#include "tst_app.h"

#include <QSet>

#include <random>

// Detail and beacon sync like the large waterfall: one row per pixel of height -
// taller means more rows, not stretched.
void TstApp::traceRowsFollowHeight() {
    app::TraceItem trace;
    trace.setProperty("split", 0.5);
    trace.setSize(QSizeF(400, 200));
    for (int i = 0; i < 5; ++i) {
        trace.setPoints(QByteArray(400, char(40 + i)));
        QCoreApplication::processEvents();
    }
    QVERIFY(trace.rows() >= 5);
    QImage canvas(400, 600, QImage::Format_RGB32);
    {
        QPainter painter(&canvas);
        trace.paint(&painter);
    }
    QCOMPARE(trace.shownRows(), 100);
    trace.setSize(QSizeF(400, 600));
    {
        QPainter painter(&canvas);
        trace.paint(&painter);
    }
    QCOMPARE(trace.shownRows(), 300);

    // Silence in RADE: all identical images. With an image number each one counts - the
    // waterfall keeps running instead of showing the last noise.
    app::TraceItem quiet;
    quiet.setSize(QSizeF(400, 200));
    for (int i = 0; i < 5; ++i) {
        quiet.setFrame(double(i));
        quiet.setPoints(QByteArray(400, char(0)));
        QCoreApplication::processEvents();
    }
    QCOMPARE(quiet.rows(), 5);
    quiet.setPoints(QByteArray(400, char(0))); // the same image requested once more
    QCoreApplication::processEvents();
    QCOMPARE(quiet.rows(), 5);
}

// In a shown window the new row comes in the polish of the next frame, together
// with the bindings of the same poll: not from the event loop, which drew a second
// frame per poll. In a hidden window the event loop takes it, the waterfall keeps running.
void TstApp::traceRowInPolish() {
    QQuickWindow window;
    window.resize(400, 200);
    auto* trace = new app::TraceItem(window.contentItem());
    trace->setSize(QSizeF(400, 200));
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    trace->setFrame(1.0);
    trace->setPoints(QByteArray(400, char(40)));
    QCoreApplication::sendPostedEvents(trace, QEvent::MetaCall);
    QCOMPARE(trace->rows(), 0);
    QTRY_COMPARE(trace->rows(), 1);

    window.hide();
    QTRY_VERIFY(!window.isExposed());
    trace->setFrame(2.0);
    trace->setPoints(QByteArray(400, char(50)));
    QCoreApplication::sendPostedEvents(trace, QEvent::MetaCall);
    QCOMPARE(trace->rows(), 2);
}

// Detail and AF follow Bandscope > Levels as well. Auto: noise a few dB wide stays in
// the lower part of the map with all its gradations. Fixed: bottomDb to bottomDb +
// rangeDb, like the curve.
void TstApp::traceLevels() {
    app::TraceItem trace;
    trace.setSize(QSizeF(400, 200));
    trace.setProperty("dbBase", -130.0);
    trace.setProperty("dbStep", 0.5);
    trace.setProperty("bottomDb", -130.0);
    trace.setProperty("rangeDb", 60.0);
    trace.setProperty("adaptRate", 0.06);
    // Noise around -110 dB (level 40), spread +-2 dB.
    QByteArray noise(400, char(0));
    for (int i = 0; i < noise.size(); ++i) {
        noise[i] = char(40 + (i * 37) % 9 - 4);
    }
    for (int n = 0; n < 80; ++n) {
        trace.setFrame(double(n));
        trace.setPoints(noise);
        QCoreApplication::processEvents();
    }
    QSet<int> stages;
    int high = 0;
    for (int c = 0; c < noise.size(); ++c) {
        const int stage = trace.historyStage(0, c);
        QVERIFY(stage >= 0);
        stages.insert(stage);
        high = std::max(high, stage);
    }
    QVERIFY2(high <= 96, qPrintable(QString::number(high))); // lower part of 0..255
    QCOMPARE(stages.size(), 9);

    trace.setProperty("autoLevels", false);
    trace.setFrame(1000.0);
    trace.setPoints(noise);
    QCoreApplication::processEvents();
    // -110 dB on -130..-70: a third of the scale.
    QCOMPARE(trace.historyStage(0, 4), int(std::lround((40 * 0.5) / 60.0 * 255.0)));
}

// Detail, fine tuning and memory receivers average the waterfall rows over 4
// frames (requested by the author, 18 Dec 2026): one detail frame scatters its
// noise by 5 to 6 dB, so the waterfall was speckled and brighter than the large
// one. The curve stays as it was.
void TstApp::traceRowAverages() {
    std::mt19937 random(4711);
    std::exponential_distribution<double> power(1.0); // noise power of one FFT bin
    const auto noiseFrame = [&] {
        QByteArray frame(400, char(0));
        for (int i = 0; i < frame.size(); ++i) {
            const double db = -110.0 + 10.0 * std::log10(power(random) + 1e-12);
            frame[i] = char(std::clamp(int(std::lround((db + 130.0) / 0.5)), 0, 255));
        }
        return frame;
    };
    const auto spreadOf = [](const app::TraceItem& trace) {
        double sum = 0.0;
        double square = 0.0;
        const int n = 400;
        for (int c = 0; c < n; ++c) {
            const double stage = trace.historyStage(0, c);
            sum += stage;
            square += stage * stage;
        }
        const double mean = sum / n;
        return std::sqrt(std::max(square / n - mean * mean, 0.0));
    };
    const auto make = [](app::TraceItem& trace, int averages) {
        trace.setSize(QSizeF(400, 200));
        trace.setProperty("dbBase", -130.0);
        trace.setProperty("dbStep", 0.5);
        trace.setProperty("bottomDb", -130.0);
        trace.setProperty("rangeDb", 60.0);
        trace.setProperty("adaptRate", 0.06);
        trace.setProperty("autoLevels", false); // the stages as they come, for measuring
        trace.setProperty("rowAverages", averages);
    };
    app::TraceItem single;
    app::TraceItem averaged;
    make(single, 1);
    make(averaged, 4);
    QCOMPARE(averaged.property("rowAverages").toInt(), 4);
    for (int n = 0; n < 12; ++n) {
        const QByteArray frame = noiseFrame();
        for (app::TraceItem* trace : {&single, &averaged}) {
            trace->setFrame(double(n));
            trace->setPoints(frame);
        }
        QCoreApplication::processEvents();
    }
    const double one = spreadOf(single);
    const double four = spreadOf(averaged);
    qInfo() << "Streuung in Farbstufen: einzeln" << one << "gemittelt" << four;
    QVERIFY2(four < one / 1.6, qPrintable(QStringLiteral("%1 %2").arg(one).arg(four)));
    // The curve is not averaged: it shows the newest frame.
    QCOMPARE(averaged.property("points").toByteArray(), single.property("points").toByteArray());
    // Tuning (another centre) starts afresh: the next row is that frame alone.
    averaged.setProperty("smoothKey", 1000.0);
    single.setProperty("smoothKey", 1000.0);
    const QByteArray fresh = noiseFrame();
    for (app::TraceItem* trace : {&single, &averaged}) {
        trace->setFrame(100.0);
        trace->setPoints(fresh);
    }
    QCoreApplication::processEvents();
    for (int c = 0; c < 400; c += 37) {
        QVERIFY(std::abs(averaged.historyStage(0, c) - single.historyStage(0, c)) <= 1);
    }
    // Steady frames stay what they are.
    app::TraceItem steady;
    make(steady, 4);
    for (int n = 0; n < 6; ++n) {
        steady.setFrame(double(n));
        steady.setPoints(QByteArray(400, char(40)));
        QCoreApplication::processEvents();
    }
    QCOMPARE(steady.historyStage(0, 10), int(std::lround((40 * 0.5) / 60.0 * 255.0)));
}

// Colour scheme Bandscope > Colors: Spectravue also recolours the rows already in
// the waterfall; back to Def#1 as before. Def#1 to Def#3 share the map and differ
// in the fill (since 12 Dec 2026, before StyXmtr Default and Heat).
void TstApp::scopeColorsRecolor() {
    app::TraceItem trace;
    trace.setProperty("split", 0.5);
    trace.setSize(QSizeF(200, 200));
    for (int i = 0; i < 120; ++i) {
        trace.setFrame(double(i));
        trace.setPoints(QByteArray(200, char(-128))); // level 128 of 255
        QCoreApplication::processEvents();
    }
    auto pixel = [&trace] {
        QImage canvas(200, 200, QImage::Format_RGB32);
        QPainter painter(&canvas);
        trace.paint(&painter);
        return canvas.pixel(100, 190);
    };
    const QRgb before = pixel();
    const app::ScopePalette defaultPalette = app::builtinPalette(QStringLiteral("def1"));
    for (const auto& [id, fill] : {std::pair{"def1", "line"}, std::pair{"def2", "solid"}, std::pair{"def3", "gradient"}}) {
        const app::ScopePalette def = app::builtinPalette(QString::fromLatin1(id));
        QCOMPARE(def.map, defaultPalette.map);
        QCOMPARE(def.curve, QColor(232, 200, 60));
        QCOMPARE(def.plotCurve, QColor(232, 200, 60));
        QCOMPARE(def.plotArea, QColor(232, 200, 60, 69));
        QCOMPARE(def.fill, QString::fromLatin1(fill));
    }
    QStringList ids;
    for (const app::BuiltinScheme& b : app::builtinSchemes()) {
        ids << b.id + QLatin1Char('=') + b.name;
    }
    QCOMPARE(ids, (QStringList{QStringLiteral("def1=StyXmtr Def#1"), QStringLiteral("def2=StyXmtr Def#2"),
                               QStringLiteral("def3=StyXmtr Def#3"), QStringLiteral("spectravue=Spectravue")}));
    const app::ScopePalette spectravuePalette = app::builtinPalette(QStringLiteral("spectravue"));
    QCOMPARE(spectravuePalette.map.size(), std::size_t(9));
    QCOMPARE(spectravuePalette.curve, QColor(255, 136, 0));
    QCOMPARE(app::paletteAt(spectravuePalette, 0.75), qRgb(255, 136, 0));
    QCOMPARE(before, app::paletteAt(defaultPalette, 128.0 / 255.0));
    trace.setProperty("colors", QStringLiteral("spectravue"));
    const QRgb other = pixel();
    QCOMPARE(other, app::paletteAt(spectravuePalette, 128.0 / 255.0));
    QVERIFY(other != before);
    trace.setProperty("colors", QStringLiteral("def1"));
    QCOMPARE(pixel(), before);

    app::WaterfallItem waterfall;
    QSignalSpy changed(&waterfall, &app::WaterfallItem::colorsChanged);
    waterfall.setProperty("colors", QStringLiteral("spectravue"));
    QCOMPARE(changed.count(), 1);
    // The colours at the old support points stay exactly the same.
    QCOMPARE(app::paletteAt(defaultPalette, 0.75), qRgb(232, 200, 60));
    QCOMPARE(app::paletteAt(defaultPalette, 0.125), qRgb(10, 28, 73));
    // The built-in schemes give exactly the colour tables of design/tokens.json.
    {
        QFile file(QStringLiteral(STYXMTR_TEST_DIR "/../design/tokens.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject color =
            QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("color")).toObject();
        for (const auto& [table, palette] : {std::pair{QStringLiteral("waterfallLut161"), defaultPalette},
                                             std::pair{QStringLiteral("waterfallLutSpectravue161"), spectravuePalette}}) {
            const QJsonArray lut = color.value(table).toArray();
            QCOMPARE(lut.size(), 161);
            for (int level = 0; level <= 160; ++level) {
                QCOMPARE(QColor::fromRgb(app::paletteAt(palette, double(level) / 160.0)).name(),
                         lut.at(level).toString().toLower());
            }
        }
    }
    QCOMPARE(app::builtinPalette(QStringLiteral("unbekannt")).map, defaultPalette.map);
    QCOMPARE(app::ScopeSchemes::instance()->palette(QStringLiteral("user:fehlt")).map, defaultPalette.map);
}

// Own colour schemes: files in the folder, saved, renamed, deleted,
// imported (SDR++ JSON, WSJT-X .pal) and exported; the displays follow.
// The colour schemes that come with StyXmtr: copied once into the folder, an
// own scheme of the same name wins, a deleted one does not come back.
void TstApp::shippedColorSchemes() {
    auto* schemes = app::ScopeSchemes::instance();
    const QString before = schemes->folder();
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    schemes->setFolder(QDir(dir.path()).filePath(QStringLiteral("ColorSchemes")));
    QSettings().remove(QStringLiteral("colorschemes/shipped"));
    const QStringList own = {QStringLiteral("#101010"), QStringLiteral("#f0f0f0")};
    QCOMPARE(schemes->save({{QStringLiteral("name"), QStringLiteral("Glow")}, {QStringLiteral("map"), own}}), QString());

    const QStringList copied = schemes->installShipped();
    QCOMPARE(copied.size(), 8); // nine come with StyXmtr, Glow is already an own one
    QVERIFY(!copied.contains(QStringLiteral("Glow")));
    for (const QString& name : {QStringLiteral("SDR#"), QStringLiteral("Linrad")}) {
        QVERIFY2(schemes->names().contains(name), qPrintable(name));
    }
    QCOMPARE(schemes->scheme(QStringLiteral("Glow")).value(QStringLiteral("map")).toStringList(), own);
    QCOMPARE(schemes->scheme(QStringLiteral("Nature")).value(QStringLiteral("author")).toString(),
             QStringLiteral("Alexandru Csete (SatNOGS)"));
    // The copy belongs to the user: it can be edited and deleted.
    QVERIFY(QFileInfo(QDir(schemes->folder()).filePath(QStringLiteral("Linrad.json"))).isWritable());
    QCOMPARE(schemes->remove(QStringLiteral("Linrad")), QString());
    QVERIFY(schemes->installShipped().isEmpty());
    QVERIFY(!schemes->names().contains(QStringLiteral("Linrad")));

    QSettings().remove(QStringLiteral("colorschemes/shipped"));
    schemes->setFolder(before);
}

void TstApp::ownColorSchemes() {
    auto* schemes = app::ScopeSchemes::instance();
    QVERIFY(schemes->folder().startsWith(configDir_.path()));
    const QDir folder(schemes->folder());
    QVERIFY(schemes->names().isEmpty());
    QCOMPARE(app::mapAt({qRgb(0, 0, 0), qRgb(255, 255, 255)}, 0.5), qRgb(128, 128, 128));

    QSignalSpy changed(schemes, &app::ScopeSchemes::changed);
    const auto scheme = [](const QString& name, const QStringList& map, const QString& curve = {}) {
        return QVariantMap{{QStringLiteral("name"), name},
                           {QStringLiteral("author"), QStringLiteral("DL1EGL")},
                           {QStringLiteral("map"), map},
                           {QStringLiteral("curve"), curve}};
    };
    const QStringList night = {QStringLiteral("#000000"), QStringLiteral("#ff0000"), QStringLiteral("#ffffff")};
    QCOMPARE(schemes->save(scheme(QStringLiteral("Nacht"), night, QStringLiteral("#00ff00"))), QString());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(schemes->names(), QStringList{QStringLiteral("Nacht")});
    QVERIFY(QFileInfo::exists(folder.filePath(QStringLiteral("Nacht.json"))));
    {
        QFile file(folder.filePath(QStringLiteral("Nacht.json")));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(object.value(QStringLiteral("name")).toString(), QStringLiteral("Nacht"));
        QCOMPARE(object.value(QStringLiteral("author")).toString(), QStringLiteral("DL1EGL"));
        QCOMPARE(object.value(QStringLiteral("map")).toArray().size(), 3);
        QCOMPARE(object.value(QStringLiteral("curve")).toString(), QStringLiteral("#00ff00"));
    }
    app::ScopePalette own = schemes->palette(QStringLiteral("user:Nacht"));
    QCOMPARE(app::paletteAt(own, 0.5), qRgb(255, 0, 0));
    QCOMPARE(own.curve, QColor(0, 255, 0));
    QCOMPARE(schemes->plotCurve(QStringLiteral("user:Nacht")), QColor(0, 255, 0));
    QCOMPARE(schemes->plotArea(QStringLiteral("user:Nacht")), QColor(0, 255, 0, 69));
    QCOMPARE(schemes->scheme(QStringLiteral("nacht")).value(QStringLiteral("map")).toStringList(), night);

    // Without a curve colour: the colour at 0.75 of the map, here grey 191.
    QCOMPARE(schemes->save(scheme(QStringLiteral("Grau"), {QStringLiteral("#000000"), QStringLiteral("#ffffff")})),
             QString());
    QCOMPARE(schemes->palette(QStringLiteral("user:Grau")).curve, QColor(191, 191, 191));
    QCOMPARE(schemes->names(), (QStringList{QStringLiteral("Grau"), QStringLiteral("Nacht")}));

    // Refused: built-in names, no name, one colour, seventeen colours, no colour, duplicate.
    QVERIFY(!schemes->save(scheme(QStringLiteral("styxmtr def#1"), night)).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("StyXmtr Def#3"), night)).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("Spectravue"), night)).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("  "), night)).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("Eins"), {QStringLiteral("#000000")})).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("Viele"), QStringList(17, QStringLiteral("#000000")))).isEmpty());
    QVERIFY(!schemes->save(scheme(QStringLiteral("Rot"), {QStringLiteral("rot"), QStringLiteral("#000000")})).isEmpty());
    QVERIFY(!schemes->rename(QStringLiteral("Grau"), QStringLiteral("NACHT")).isEmpty());
    QCOMPARE(schemes->names().size(), 2);

    // The detail view takes the own scheme and follows when it is saved anew.
    app::TraceItem trace;
    trace.setProperty("split", 0.5);
    trace.setSize(QSizeF(200, 200));
    for (int i = 0; i < 120; ++i) {
        trace.setFrame(double(i));
        trace.setPoints(QByteArray(200, char(-128))); // level 128 of 255
        QCoreApplication::processEvents();
    }
    auto pixel = [&trace] {
        QImage canvas(200, 200, QImage::Format_RGB32);
        QPainter painter(&canvas);
        trace.paint(&painter);
        return canvas.pixel(100, 190);
    };
    trace.setProperty("colors", QStringLiteral("user:Nacht"));
    QCOMPARE(pixel(), app::paletteAt(own, 128.0 / 255.0));
    const QStringList blue = {QStringLiteral("#000000"), QStringLiteral("#0000ff"), QStringLiteral("#ffffff")};
    QCOMPARE(schemes->save(scheme(QStringLiteral("Nacht"), blue)), QString());
    QCOMPARE(pixel(), app::paletteAt(schemes->palette(QStringLiteral("user:Nacht")), 128.0 / 255.0));
    QVERIFY(qBlue(pixel()) > 200 && qRed(pixel()) < 20);

    // Renamed: new file, old one gone; the old choice falls back to Default.
    QCOMPARE(schemes->rename(QStringLiteral("Nacht"), QStringLiteral("Mitternacht")), QString());
    QVERIFY(!QFileInfo::exists(folder.filePath(QStringLiteral("Nacht.json"))));
    QVERIFY(QFileInfo::exists(folder.filePath(QStringLiteral("Mitternacht.json"))));
    QCOMPARE(pixel(), app::paletteAt(app::builtinPalette(QStringLiteral("def1")), 128.0 / 255.0));
    QCOMPARE(schemes->names(), (QStringList{QStringLiteral("Grau"), QStringLiteral("Mitternacht")}));

    // The waterfall follows a saved scheme as well.
    app::WaterfallItem waterfall;
    waterfall.setProperty("colors", QStringLiteral("user:Grau"));
    QSignalSpy recolored(&waterfall, &app::WaterfallItem::colorsChanged);
    QCOMPARE(schemes->save(scheme(QStringLiteral("Grau"), blue)), QString());
    QCOMPARE(recolored.count(), 1);

    // Names that do not suit a file name still get a file.
    QCOMPARE(schemes->save(scheme(QStringLiteral("A/B: C?"), night)), QString());
    QVERIFY(QFileInfo::exists(folder.filePath(QStringLiteral("A_B_ C_.json"))));
    QCOMPARE(schemes->save(scheme(QStringLiteral("CON"), night)), QString());
    QVERIFY(QFileInfo::exists(folder.filePath(QStringLiteral("_CON.json"))));

    // Read again: a broken file and a duplicate name are left out.
    const auto writeFile = [&](const QString& name, const QByteArray& data) {
        QFile file(folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(data);
    };
    writeFile(QStringLiteral("kaputt.json"), "kein json");
    writeFile(QStringLiteral("zweimal.json"), R"({"name": "grau", "map": ["#000000", "#ffffff"]})");
    schemes->reload();
    QCOMPARE(schemes->names(), (QStringList{QStringLiteral("A/B: C?"), QStringLiteral("CON"), QStringLiteral("Grau"),
                                            QStringLiteral("Mitternacht")}));

    // Import SDR++: 20 colours become 16, first and last stay; the same name twice gets (2).
    QTemporaryDir outside;
    QStringList twenty;
    for (int i = 0; i < 20; ++i) {
        twenty << QColor(i * 13, 0, 255 - i * 13).name();
    }
    const QString sdrpp = outside.filePath(QStringLiteral("classic.json"));
    {
        QFile file(sdrpp);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject{{QStringLiteral("name"), QStringLiteral("Classic")},
                                             {QStringLiteral("author"), QStringLiteral("someone")},
                                             {QStringLiteral("map"), QJsonArray::fromStringList(twenty)}})
                       .toJson());
    }
    QVariantMap imported = schemes->importFile(sdrpp);
    QCOMPARE(imported.value(QStringLiteral("error")).toString(), QString());
    QCOMPARE(imported.value(QStringLiteral("name")).toString(), QStringLiteral("Classic"));
    QStringList map = schemes->scheme(QStringLiteral("Classic")).value(QStringLiteral("map")).toStringList();
    QCOMPARE(map.size(), 16);
    QCOMPARE(map.first(), twenty.first());
    QCOMPARE(map.last(), twenty.last());
    QCOMPARE(schemes->importFile(sdrpp).value(QStringLiteral("name")).toString(), QStringLiteral("Classic (2)"));

    // Import WSJT-X/JS8Call: name from the file, one colour gets black in front.
    const auto writePal = [&](const QString& name, const QByteArray& data) {
        QFile file(outside.filePath(name));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(data);
        }
        return outside.filePath(name);
    };
    imported = schemes->importFile(writePal(QStringLiteral("Wsjt.pal"), "0;0;0\r\n255;0;0\r\n\r\n255;255;255\r\n"));
    QCOMPARE(imported.value(QStringLiteral("name")).toString(), QStringLiteral("Wsjt"));
    QCOMPARE(schemes->scheme(QStringLiteral("Wsjt")).value(QStringLiteral("map")).toStringList(), night);
    imported = schemes->importFile(writePal(QStringLiteral("Einzeln.pal"), "0;255;0\n"));
    QCOMPARE(schemes->scheme(QStringLiteral("Einzeln")).value(QStringLiteral("map")).toStringList(),
             (QStringList{QStringLiteral("#000000"), QStringLiteral("#00ff00")}));
    imported = schemes->importFile(writePal(QStringLiteral("Falsch.pal"), "0;0;0\n300;0;0\n"));
    QVERIFY(imported.value(QStringLiteral("error")).toString().contains(QStringLiteral("2")));
    QVERIFY(!schemes->names().contains(QStringLiteral("Falsch")));

    // Export: the curve as shown, so a receiver sees the same; import it back under a new name.
    const QString exported = outside.filePath(QStringLiteral("weiter/Mitternacht.json"));
    QCOMPARE(schemes->exportFile(QStringLiteral("Mitternacht"), exported), QString());
    {
        QFile file(exported);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
        QCOMPARE(object.value(QStringLiteral("curve")).toString(),
                 schemes->palette(QStringLiteral("user:Mitternacht")).curve.name());
    }
    QCOMPARE(schemes->importFile(exported).value(QStringLiteral("name")).toString(),
             QStringLiteral("Mitternacht (2)"));

    // QML sees the same (LinePlot: trace and fill of the time plots).
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nimport StyxMTR\nQtObject {"
                      " property color curve: ScopeSchemes.plotCurve('user:Mitternacht');"
                      " property color def2: ScopeSchemes.plotCurve('def2');"
                      " property int count: ScopeSchemes.names.length }",
                      QUrl());
    std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object, qPrintable(component.errorString()));
    QCOMPARE(object->property("curve").value<QColor>(), schemes->plotCurve(QStringLiteral("user:Mitternacht")));
    QCOMPARE(object->property("def2").value<QColor>(), QColor(232, 200, 60));
    QCOMPARE(object->property("count").toInt(), schemes->names().size());

    // Deleted: file gone, choice falls back to Default.
    QCOMPARE(schemes->remove(QStringLiteral("Mitternacht")), QString());
    QVERIFY(!QFileInfo::exists(folder.filePath(QStringLiteral("Mitternacht.json"))));
    QVERIFY(!schemes->remove(QStringLiteral("Mitternacht")).isEmpty());
    QCOMPARE(schemes->palette(QStringLiteral("user:Mitternacht")).map,
             app::builtinPalette(QStringLiteral("def1")).map);

    // Leave the folder empty for the following tests.
    for (const QString& name : schemes->names()) {
        QCOMPARE(schemes->remove(name), QString());
    }
    QFile::remove(folder.filePath(QStringLiteral("kaputt.json")));
    QFile::remove(folder.filePath(QStringLiteral("zweimal.json")));
    schemes->reload();
    QVERIFY(schemes->names().isEmpty());
}

// Spectrogram: the newest column stands on the left, time runs to the right.
void TstApp::spectrogramRunsRight() {
    app::TraceItem trace;
    trace.setProperty("view", QStringLiteral("spectrogram"));
    trace.setSize(QSizeF(100, 100));
    for (int i = 0; i < 100; ++i) {
        trace.setFrame(double(i));
        trace.setPoints(QByteArray(100, i == 99 ? char(-1) : char(0))); // loud last
        QCoreApplication::processEvents();
    }
    QImage canvas(100, 100, QImage::Format_RGB32);
    {
        QPainter painter(&canvas);
        trace.paint(&painter);
    }
    const QRgb loud = app::paletteAt(app::builtinPalette(QStringLiteral("def1")), 1.0);
    QCOMPARE(canvas.pixel(0, 50), loud);
    QVERIFY(canvas.pixel(99, 50) != loud);
}

// Waveform: like the spectrogram, the newest on the left.
void TstApp::waveformRunsRight() {
    app::WaveItem wave;
    wave.setSize(QSizeF(100, 100));
    // 100 columns of minimum/maximum each (int16 LE); only the newest (last) loud.
    QByteArray bytes;
    for (int c = 0; c < 100; ++c) {
        const std::int16_t lo = c == 99 ? std::int16_t(-30000) : std::int16_t(0);
        const std::int16_t hi = c == 99 ? std::int16_t(30000) : std::int16_t(0);
        for (const std::int16_t v : {lo, hi}) {
            bytes.append(char(v & 0xff));
            bytes.append(char((v >> 8) & 0xff));
        }
    }
    wave.setWave(bytes);
    QImage canvas(100, 100, QImage::Format_RGB32);
    {
        QPainter painter(&canvas);
        wave.paint(&painter);
    }
    const QRgb curve = qRgb(120, 210, 255);
    QCOMPARE(canvas.pixel(0, 10), curve);
    QVERIFY(canvas.pixel(99, 10) != curve);
}

// StyXmtr remembers what it was connected to: Pluto on this PC, service on the network
// or the emulated transponder.
void TstApp::lastConnectionIsRestored() {
    QSettings settings;
    settings.remove(QStringLiteral("connection"));
    settings.setValue(QStringLiteral("local/uri"), QStringLiteral("ip:192.0.2.7"));
    settings.setValue(QStringLiteral("remote/address"), QStringLiteral("192.0.2.8:52100"));
    settings.setValue(QStringLiteral("remote/token"), QStringLiteral("geheim"));
    wire::Value plain = wire::Value::map(); // without uri, as without --uri
    {
        app::Radio radio(plain, {true, false});
        radio.restoreLastConnection(); // nothing remembered: emulated
        QCOMPARE(radio.uri(), QStringLiteral("synth:"));
        QVERIFY(radio.remoteAddress().isEmpty());
    }
    settings.setValue(QStringLiteral("connection/last"), QStringLiteral("local"));
    {
        app::Radio radio(plain, {true, false});
        radio.restoreLastConnection();
        QCOMPARE(radio.uri(), QStringLiteral("ip:192.0.2.7"));
        QVERIFY(radio.localDevice());
    }
    settings.setValue(QStringLiteral("connection/last"), QStringLiteral("remote"));
    {
        app::Radio radio(plain, {true, false});
        radio.restoreLastConnection();
        QCOMPARE(radio.remoteAddress(), QStringLiteral("192.0.2.8:52100"));
    }
    // Selecting is remembered: the emulated transponder via the connection window.
    {
        app::Radio radio(synthConfig(), {true, false});
        radio.connectLocal(QString());
        QCOMPARE(QSettings().value(QStringLiteral("connection/last")).toString(), QStringLiteral("synth"));
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        radio.close();
    }
    settings.remove(QStringLiteral("connection"));
    settings.remove(QStringLiteral("local"));
    settings.remove(QStringLiteral("remote"));
}

// Bands and converters, receive calibration: measured on the emulated transponder,
// adopted into the settings.
void TstApp::lnbAndCalibrationAreKept() {
    QSettings().remove(QStringLiteral("station"));
    QSettings().remove(QStringLiteral("calibration"));
    app::Radio radio(synthConfig(), {true, false});
    QCOMPARE(radio.configLnbMhz(), 9750.0);
    QVERIFY(!radio.lnbMhz().isValid());
    radio.setLnbMhz(10000.0);
    QCOMPARE(radio.lnbMhz().toDouble(), 10000.0);
    radio.setLnbMhz(500.0); // no LNB oscillator: rejected, the old one stays
    QCOMPARE(radio.lnbMhz().toDouble(), 10000.0);
    QVERIFY(!radio.errorText().isEmpty());
    radio.setLnbMhz(QString());
    QVERIFY(!radio.lnbMhz().isValid());
    // Offset compensation: per check box and value, remembered; too large is rejected.
    QVERIFY(!radio.rxOffsetOn() && !radio.txOffsetOn());
    radio.setRxOffsetHz(500);
    radio.setRxOffsetOn(true);
    radio.setTxOffsetHz(-300);
    QCOMPARE(radio.rxOffsetHz(), 500);
    QVERIFY(radio.rxOffsetOn());
    QCOMPARE(radio.txOffsetHz(), -300);
    QVERIFY(!radio.txOffsetOn());
    QCOMPARE(QSettings().value(QStringLiteral("station/tx_offset_hz")).toInt(), -300);
    radio.setTxOffsetHz(200'000);
    QCOMPARE(radio.txOffsetHz(), -300);
    QVERIFY(radio.errorText().contains(QStringLiteral("TX-Offset")));
    radio.setRxOffsetOn(false);
    radio.setRxOffsetHz(0);
    radio.setTxOffsetHz(0);

    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    // Clock correction: the field shows what is in the Pluto, an entry is
    // written on the reconnect it causes, too large is rejected.
    const auto xo = [&radio](const char* key) { return radio.xoState().value(QLatin1String(key)); };
    QTRY_VERIFY_WITH_TIMEOUT(xo("known").toBool(), 5000);
    QCOMPARE(xo("plutoHz").toDouble(), 40'000'000.0);
    QCOMPARE(radio.xoPpm().toDouble(), 0.0);
    radio.setXoPpm(150.0);
    QVERIFY(radio.errorText().contains(QStringLiteral("Taktkorrektur")));
    QVERIFY(!xo("pending").toBool());
    radio.setXoPpm(1.5);
    QVERIFY(xo("pending").toBool());
    QCOMPARE(radio.xoPpm().toDouble(), 1.5);
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected() && !xo("pending").toBool() && xo("known").toBool(), 10000);
    QCOMPARE(xo("plutoHz").toDouble(), 40'000'060.0);
    QCOMPARE(radio.xoPpm().toDouble(), 1.5);
    radio.setCalibrationTiming(0.25, 2, {30.0, 40.0});
    radio.startCalibration();
    QVERIFY(!radio.connected()); // the measurement disconnects
    QVERIFY(radio.calibration().value(QStringLiteral("running")).toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!radio.calibration().value(QStringLiteral("running")).toBool(), 30000);
    const QVariantMap cal = radio.calibration();
    QVERIFY2(cal.value(QStringLiteral("error")).toString().isEmpty(),
             qPrintable(cal.value(QStringLiteral("error")).toString()));
    const QVariantMap report = cal.value(QStringLiteral("report")).toMap();
    QVERIFY(report.contains(QStringLiteral("gain_db")));
    QVERIFY(report.value(QStringLiteral("noise_dbfs_per_hz")).toDouble() < 0.0);
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000); // and reconnects afterwards
    radio.applyCalibration();
    QVERIFY(radio.calibration().value(QStringLiteral("applied")).toBool());
    const QVariantMap saved = radio.calibration().value(QStringLiteral("saved")).toMap();
    QCOMPARE(saved.value(QStringLiteral("gain_db")).toDouble(), report.value(QStringLiteral("gain_db")).toDouble());
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.close();
    QSettings().remove(QStringLiteral("calibration"));
}

// .blt as in PlutoTRX: HTML bulletins as a light page, the beacon's header replaced,
// bulletins structured, nothing active.
void TstApp::bulletinsShowLikePlutoTrx() {
    const QString club = app::mmpage::page(
        QStringLiteral("qo100dxclub.blt"),
        "~D:0:QO-100 DX Club News~\n<h3>Neu</h3><p onclick=\"x()\">Text</p><script>alert(1)</script>");
    QVERIFY(club.contains(QStringLiteral("Content-Security-Policy")));
    QVERIFY(club.contains(QStringLiteral("<h2>QO-100 DX Club News</h2>")));
    QVERIFY(club.contains(QStringLiteral("background:#fff")));
    QVERIFY(!club.contains(QStringLiteral("~D:")));
    QVERIFY(!club.contains(QStringLiteral("script"), Qt::CaseInsensitive));
    QVERIFY(!club.contains(QStringLiteral("onclick")));
    const QString other = app::mmpage::page(QStringLiteral("amsat.blt"), "~A:3:2026-11-15~\n<p>Hallo</p>");
    QVERIFY(!other.contains(QStringLiteral("2026-11-15")));
    const QString plain = app::mmpage::page(QStringLiteral("notiz.blt"), "Nur Text <ohne Tags>");
    QVERIFY(plain.contains(QStringLiteral("<pre")));
    QVERIFY(plain.contains(QStringLiteral("&lt;ohne Tags&gt;")));

    const QString rundspruch = app::mmpage::bulletinTextToHtml(
        QStringLiteral("Deutscher Amateur-Radio-Club\n"
                       "\n"
                       "Neues vom Satelliten\n"
                       "--------------------\n"
                       "Dies ist eine lange Zeile mit Fliesstext, die der Rundspruch bei siebzig Zeichen\n"
                       "umbricht und die zu einem Absatz gehoert.\n"
                       "\n"
                       "- erster Punkt\n"
                       "- zweiter Punkt\n"
                       "  mit Fortsetzung\n"
                       "--\n"
                       "73 de DL1EGL"));
    QVERIFY(rundspruch.contains(QStringLiteral("<h3>Neues vom Satelliten</h3>")));
    QVERIFY(rundspruch.contains(QStringLiteral("siebzig Zeichen umbricht")));
    QVERIFY(rundspruch.contains(QStringLiteral("<li>zweiter Punkt mit Fortsetzung</li>")));
    QVERIFY(rundspruch.contains(QStringLiteral("<hr>")));
    const QString dlrs = app::mmpage::page(QStringLiteral("DLRS202645.blt"), "<p>Titel\n------\nZeile");
    QVERIFY(dlrs.contains(QStringLiteral("<h3>Titel</h3>")));
}

// The HSModem counterpart: the page with a lock under http://127.0.0.1, plus the data
// via WebSocket in HSModem's format.
void TstApp::hsmodemFeedServesPageAndData() {
    QVariantMap spot{{QStringLiteral("spotter"), QStringLiteral("DL1EGL")},
                     {QStringLiteral("freq_khz"), 10489540.0},
                     {QStringLiteral("dx"), QStringLiteral("PY2ABC")},
                     {QStringLiteral("comment"), QStringLiteral("cq")},
                     {QStringLiteral("time"), QStringLiteral("1200")},
                     {QStringLiteral("locator"), QStringLiteral("JO31")},
                     {QStringLiteral("received"), 100.0}};
    QVariantMap streams{{QStringLiteral("spots"), QVariantList{spot}},
                        {QStringLiteral("skimmer"), QVariantList{}},
                        {QStringLiteral("nb"), QVariantMap{{QStringLiteral("values"), QVariantList{1, 70, -3}},
                                                           {QStringLiteral("received"), 50.0}}}};
    app::HsModemFeed feed(
        [&streams] { return QVariantMap{{QStringLiteral("data"), streams}}; },
        [] { return std::vector<app::HsModemFeed::Bulletin>{{1.0, QStringLiteral("a.blt"), "<p>A</p>"}}; },
        [] { return QByteArray("<html><script>ws</script></html>"); }, 0);
    QVERIFY(feed.start());
    QVERIFY(feed.port() != 0);

    // The page: only under its name, with a lock in front.
    QTcpSocket http;
    http.connectToHost(QHostAddress::LocalHost, feed.port());
    QVERIFY(http.waitForConnected(3000));
    http.write("GET /qo100info.html HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
    QByteArray answer;
    QTRY_VERIFY_WITH_TIMEOUT((answer += http.readAll()).contains("</html>"), 3000);
    QVERIFY(answer.startsWith("HTTP/1.1 200"));
    QVERIFY(answer.contains("Content-Security-Policy: default-src 'none'"));
    QVERIFY(answer.contains(QStringLiteral("connect-src ws://127.0.0.1:%1").arg(feed.port()).toUtf8()));
    QTcpSocket other;
    other.connectToHost(QHostAddress::LocalHost, feed.port());
    QVERIFY(other.waitForConnected(3000));
    other.write("GET /../config.json HTTP/1.1\r\n\r\n");
    QByteArray refused;
    QTRY_VERIFY_WITH_TIMEOUT((refused += other.readAll()).startsWith("HTTP/1.1 404"), 3000);

    // The backlog for a new connection: bulletin, spot, spectrum.
    QWebSocket client;
    QList<QByteArray> messages;
    connect(&client, &QWebSocket::binaryMessageReceived, &client, [&messages](const QByteArray& m) { messages << m; });
    client.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(feed.port())));
    QTRY_VERIFY_WITH_TIMEOUT(messages.size() >= 3, 5000);
    QCOMPARE(messages.at(0), app::HsModemFeed::bulletinMessage("<p>A</p>"));
    QCOMPARE(messages.at(0).at(3), char(16));
    const QByteArray spotFrame = messages.at(1);
    QCOMPARE(spotFrame.at(0), char(0));
    QCOMPARE(int(quint8(spotFrame.at(1))) << 8 | int(quint8(spotFrame.at(2))), spotFrame.size() - 3);
    QCOMPARE(spotFrame.at(3), char(0));
    QCOMPARE(quint8(spotFrame.at(4)), quint8(0xD9));
    QVERIFY(spotFrame.contains("DL1EGL~10489540.0~PY2ABC~cq~1200~JO31"));
    const QByteArray nb = messages.at(2);
    QCOMPARE(nb.size(), 3 + 1 + app::HsModemFeed::kNbPoints);
    QCOMPARE(nb.at(4), char(1));
    QCOMPARE(nb.at(5), char(63)); // limited to 0..63
    QCOMPARE(nb.at(6), char(0));

    // New data follows in step, old data not again.
    messages.clear();
    QVariantMap second = spot;
    second.insert(QStringLiteral("dx"), QStringLiteral("JA1XYZ"));
    second.insert(QStringLiteral("received"), 200.0);
    streams.insert(QStringLiteral("spots"), QVariantList{spot, second});
    QTRY_VERIFY_WITH_TIMEOUT(!messages.isEmpty(), 5000);
    QCOMPARE(messages.size(), 1);
    QVERIFY(messages.at(0).contains("JA1XYZ"));
    client.close();
    feed.stop();

    // A port in use (real HSModem): the counterpart stays off and says so.
    QTcpServer busy;
    QVERIFY(busy.listen(QHostAddress::LocalHost, 0));
    app::HsModemFeed blocked({}, {}, {}, busy.serverPort());
    QVERIFY(!blocked.start());
    QVERIFY(!blocked.error().isEmpty());
}

namespace {
// Run JavaScript in a page and wait for the result.
QVariant runJs(QWebEnginePage& page, const QString& script) {
    QVariant result;
    bool done = false;
    page.runJavaScript(script, [&](const QVariant& value) {
        result = value;
        done = true;
    });
    (void)QTest::qWaitFor([&done] { return done; }, 10000);
    return result;
}
} // namespace

// The pages in Chromium (Qt WebEngine) as in the window: bulletin structured and
// without script; qo100info.html (optional: STYXMTR_QO100INFO=<file>) connects to the
// counterpart and shows its spot.
void TstApp::pagesRenderInWebEngine() {
    QWebEngineProfile profile; // without a name: nothing on disk
    {
        QWebEnginePage page(&profile);
        QSignalSpy loaded(&page, &QWebEnginePage::loadFinished);
        page.setHtml(
            app::mmpage::page(
                QStringLiteral("DLRS202645.blt"),
                "<p>Neu im Rundspruch\n------------------\n- Punkt eins\n<script>document.title='boese'</script>"),
            QUrl(QStringLiteral("about:blank")));
        QVERIFY(loaded.wait(20000));
        QCOMPARE(runJs(page, QStringLiteral("document.querySelector('h3').textContent")).toString(),
                 QStringLiteral("Neu im Rundspruch"));
        QCOMPARE(runJs(page, QStringLiteral("document.querySelectorAll('li').length")).toInt(), 1);
        QCOMPARE(runJs(page, QStringLiteral("getComputedStyle(document.body).backgroundColor")).toString(),
                 QStringLiteral("rgb(255, 255, 255)"));
        QVERIFY(page.title() != QStringLiteral("boese"));
    }
    const QString live = qEnvironmentVariable("STYXMTR_QO100INFO");
    if (live.isEmpty()) {
        qInfo() << "qo100info.html: ohne STYXMTR_QO100INFO nur das Bulletin geprueft";
        return;
    }
    QFile file(live);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray html = file.readAll();
    QVariantMap spot{{QStringLiteral("spotter"), QStringLiteral("DL1EGL")},
                     {QStringLiteral("freq_khz"), 10489540.0},
                     {QStringLiteral("dx"), QStringLiteral("ZZ9TEST")},
                     {QStringLiteral("comment"), QStringLiteral("test")},
                     {QStringLiteral("time"), QStringLiteral("1200")},
                     {QStringLiteral("locator"), QStringLiteral("JO31")},
                     {QStringLiteral("received"), 1.0}};
    app::HsModemFeed feed([spot] { return QVariantMap{{QStringLiteral("spots"), QVariantList{spot}}}; },
                          [] { return std::vector<app::HsModemFeed::Bulletin>(); }, [html] { return html; });
    if (!feed.start()) {
        QSKIP("Port 40134 belegt (laeuft HSModem oder LogRunner?)");
    }
    QWebEnginePage page(&profile);
    QSignalSpy loaded(&page, &QWebEnginePage::loadFinished);
    page.load(feed.pageUrl());
    QVERIFY(loaded.wait(20000));
    QVERIFY(loaded.first().first().toBool());
    QTRY_VERIFY_WITH_TIMEOUT(feed.clients() == 1, 15000);
    QTRY_VERIFY_WITH_TIMEOUT(
        runJs(page, QStringLiteral("document.body.innerText")).toString().contains(QStringLiteral("ZZ9TEST")), 15000);
    qInfo() << "qo100info.html verbunden, Spot sichtbar; Titel:" << page.title();
}
