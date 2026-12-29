// tst_app: Waterfall mapping, the radio on the synthetic transponder, the beacon.
#include "tst_app.h"

#include "app/spectrum_smoothing.h"

#include <QSet>

void TstApp::waterfallMapsColumnsToFrequency() {
    app::WaterfallItem item;
    item.setSize(QSizeF(1000, 400));
    QCOMPARE(item.hzAt(500), 0.0);
    QCOMPARE(item.levelAt(500), -1);

    QByteArray points(2000, char(10));
    points[1000] = static_cast<char>(static_cast<unsigned char>(150));
    QSignalSpy edges(&item, &app::WaterfallItem::edgesChanged);
    item.addSweep(points, 1'000.0, 3'000.0);
    QCOMPARE(edges.count(), 1);
    QCOMPARE(item.rows(), 1);
    QCOMPARE(item.hzAt(0), 1'000.0);
    QCOMPARE(item.hzAt(250), 1'500.0);
    QCOMPARE(item.hzAt(1000), 3'000.0);
    QCOMPARE(item.xOf(2'000.0), 500.0);
    QCOMPARE(item.levelAt(500), 150); // column 1000 of 2000 lies under x 500
    QCOMPARE(item.levelAt(499), 10);
    // Same edges, new row: no new signal.
    item.addSweep(points, 1'000.0, 3'000.0);
    QCOMPARE(edges.count(), 1);
    QCOMPARE(item.rows(), 2);
    // Outside the range it is clamped to the edge.
    QCOMPARE(item.hzAt(-50), 1'000.0);
    QCOMPARE(item.hzAt(5000), 3'000.0);
}

// The lines of the scope are drawn as small images: same colour and same smoothing as a
// pen of width 1, also between two pixels and on a scaled screen.
void TstApp::waterfallLineMatchesPen() {
    for (const double scale : {1.0, 1.25, 1.5, 2.0}) {
        for (const double hz : {500.5, 500.0, 500.3}) {
            app::WaterfallItem item;
            item.setSize(QSizeF(1000, 400));
            item.setSpectrumFraction(0.5);
            item.addSweep(QByteArray(1000, char(0)), 0.0, 1'000.0);
            const auto picture = [&](const std::function<void(QPainter&)>& draw) {
                QImage image(QSize(int(1000 * scale), int(400 * scale)), QImage::Format_RGBA8888_Premultiplied);
                image.fill(item.fillColor());
                QPainter painter(&image);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.scale(scale, scale);
                draw(painter);
                return image;
            };
            const QImage without = picture([&](QPainter& painter) { item.paint(&painter); });
            item.setVfoHz(hz);
            const QImage with = picture([&](QPainter& painter) { item.paint(&painter); });
            const QImage pen = picture([&](QPainter& painter) {
                painter.setPen(QPen(QColor(255, 80, 60), 1.0));
                painter.drawLine(QPointF(hz, 0), QPointF(hz, 400));
            });
            const int y = int(100 * scale); // in the spectrum, between the labels and the curve
            const int middle = int(hz * scale);
            QVERIFY(with.pixelColor(middle, y) != without.pixelColor(middle, y));
            for (int x = middle - 4; x <= middle + 4; ++x) {
                if (without.pixelColor(x, y) != item.fillColor()) {
                    continue; // a line of the scale or the grid lies here
                }
                const QColor a = with.pixelColor(x, y);
                const QColor b = pen.pixelColor(x, y);
                const int off = std::max(
                    {std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
                QVERIFY2(
                    off <= 3,
                    qPrintable(QStringLiteral("scale %1, %2 Hz, x %3: off by %4").arg(scale).arg(hz).arg(x).arg(off)));
            }
        }
    }
}

// CENT: when tuning, the trace moves along, also in small steps that only add up to a
// column together.
void TstApp::waterfallFollowsTuning() {
    app::WaterfallItem item;
    item.setSize(QSizeF(1000, 400));
    QByteArray peak(2000, char(10));
    peak[1000] = static_cast<char>(static_cast<unsigned char>(150));
    const QByteArray flat(2000, char(10));
    // 1 Hz per column.
    item.addSweep(peak, 0.0, 2'000.0);
    const int strong = item.historyLevel(0, 1000);
    QVERIFY(strong > item.historyLevel(0, 999));
    // Tuned 100 Hz higher: the trace now stands 100 columns further left.
    item.addSweep(flat, 100.0, 2'100.0);
    QCOMPARE(item.historyLevel(1, 900), strong);
    QVERIFY(item.historyLevel(1, 1000) < strong);
    // The freed right edge is dark.
    QCOMPARE(item.historyLevel(1, 1999), 0);
    // Twice 0.4 columns: only the second time (0.8 -> 1) do the rows move.
    item.addSweep(flat, 100.4, 2'100.4);
    QCOMPARE(item.historyLevel(2, 900), strong);
    item.addSweep(flat, 100.8, 2'100.8);
    QCOMPARE(item.historyLevel(3, 899), strong);
    // Tuned lower: back to the right.
    item.addSweep(flat, 0.0, 2'000.0);
    QCOMPARE(item.historyLevel(4, 1000), strong);
}

// The picture shows the current levels in the current colours, whatever happened to the
// history since the last frame: rows are only drawn when they are shown.
void TstApp::waterfallDrawsCurrentRows() {
    app::WaterfallItem item;
    item.setSpectrumFraction(0.5);
    item.setProperty("autoLevels", false);
    int seed = 1;
    const auto sweep = [&](int columns, double lowHz) {
        QByteArray points(columns, char(0));
        for (char& point : points) {
            seed = (seed * 1103 + 12345) % 65521;
            point = char(static_cast<unsigned char>(seed % 161));
        }
        item.addSweep(points, lowHz, lowHz + 2'000.0);
    };
    const auto matches = [&](int width, int height, int columns, const QString& colors) {
        item.setSize(QSizeF(width, height));
        QImage image(width, height, QImage::Format_RGB32);
        QPainter painter(&image);
        item.paint(&painter);
        painter.end();
        const app::ScopePalette palette = app::builtinPalette(colors);
        const int split = height / 2;
        for (int age = 0; age < height - split; ++age) {
            for (int x = 0; x < width; ++x) {
                const int from = x * columns / width;
                const int to = std::max(from + 1, (x + 1) * columns / width);
                int sum = 0;
                for (int i = from; i < to; ++i) {
                    sum += std::max(0, item.historyLevel(age, i));
                }
                const int level = (sum + (to - from) / 2) / (to - from);
                if (image.pixel(x, split + age) != app::paletteAt(palette, level / 160.0)) {
                    return false;
                }
            }
        }
        return true;
    };
    const QString first = QStringLiteral("def1");
    const QString second = QStringLiteral("spectravue");
    for (int i = 0; i < 40; ++i) {
        sweep(500, 0.0);
    }
    QVERIFY(matches(200, 200, 500, first));
    sweep(500, 0.0); // one new row
    QVERIFY(matches(200, 200, 500, first));
    sweep(500, 40.0); // tuned: all rows moved
    QVERIFY(matches(200, 200, 500, first));
    QVERIFY(matches(200, 400, 500, first)); // taller: rows not shown until now
    QVERIFY(matches(330, 400, 500, first)); // wider
    item.setColors(second);
    QVERIFY(matches(330, 400, 500, second));
    sweep(700, 40.0); // other number of columns, same window
    QVERIFY(matches(330, 400, 700, second));
    for (int i = 0; i < 2300; ++i) { // once around the ring
        sweep(700, 40.0);
    }
    QVERIFY(matches(330, 400, 700, second));
    item.setPaused(true);
    QVERIFY(matches(330, 400, 700, second));
    item.setPaused(false);
    item.clear();
    sweep(700, 40.0);
    QVERIFY(matches(330, 400, 700, second));
}

// Colour map of the waterfall. Auto: noise a few dB wide stays in the lower part of
// the map with its gradations instead of filling all of it. Fixed: the level of the
// spectrum is the colour level.
// Smoothing per time, not per pass (requested by the author, 20 Dec 2026): at
// 0.768 MS/s as before, at 1.344 MS/s each pass counts for less, so that the
// curve is as calm per second.
void TstApp::smoothingFollowsTime() {
    const double reference = app::kSmoothingReferenceSeconds;
    QCOMPARE(reference, 65536.0 / 768000.0);
    for (const double factor : {0.5, 0.3, 0.15}) {
        QVERIFY(std::abs(app::smoothingFor(factor, reference) - factor) < 1e-12);
        QCOMPARE(app::smoothingFor(factor, 0.0), factor); // unknown duration
        const double fast = 65536.0 / 1344000.0;
        const double each = app::smoothingFor(factor, fast);
        QVERIFY(each < factor);
        // 1.75 passes at 1.344 MS/s blend like one at 0.768.
        QVERIFY(std::abs(std::pow(1.0 - each, 1344000.0 / 768000.0) - (1.0 - factor)) < 1e-12);
        QVERIFY(std::abs(app::smoothingFor(factor, 100.0) - (1.0 - std::pow(1.0 - factor, 4.0))) < 1e-12);
    }
    QCOMPARE(app::smoothingFor(1.0, 0.01), 1.0); // off stays off
    // Measured on the curve: noise of ±20 levels, half a second of passes at each
    // rate; the remaining unrest is the same.
    const auto unrest = [](double rateHz) {
        const double seconds = 65536.0 / rateHz;
        std::vector<float> curve;
        std::uint32_t seed = 12345;
        double sum = 0.0;
        int count = 0;
        const int passes = int(std::lround(20.0 / seconds));
        for (int n = 0; n < passes; ++n) {
            QByteArray points(64, '\0');
            for (char& c : points) {
                seed = seed * 1664525u + 1013904223u;
                c = char(100 + int(seed >> 24) % 41 - 20);
            }
            const std::vector<float> before = curve;
            app::smoothSpectrum(curve, points, app::smoothingFor(0.3, seconds));
            if (n > 50) {
                for (std::size_t i = 0; i < curve.size(); ++i) {
                    sum += (curve[i] - 100.0) * (curve[i] - 100.0);
                    ++count;
                }
            }
        }
        return std::sqrt(sum / count);
    };
    const double slow = unrest(768000.0);
    const double quick = unrest(1344000.0);
    QVERIFY2(std::abs(quick - slow) < 0.25 * slow, qPrintable(QStringLiteral("%1 %2").arg(slow).arg(quick)));
}

void TstApp::waterfallLevels() {
    app::WaterfallItem item;
    item.setSize(QSizeF(1000, 400));
    // Noise around level 60 (range 60 dB: 2.67 levels per dB), spread +-4 levels.
    QByteArray noise(2000, char(0));
    for (int i = 0; i < noise.size(); ++i) {
        noise[i] = char(60 + (i * 37) % 9 - 4);
    }
    for (int n = 0; n < 60; ++n) {
        item.addSweep(noise, 1'000.0, 3'000.0);
    }
    int low = 255;
    int high = 0;
    QSet<int> steps;
    for (int c = 0; c < noise.size(); ++c) {
        const int level = item.historyLevel(0, c);
        low = std::min(low, level);
        high = std::max(high, level);
        steps.insert(level);
    }
    QVERIFY2(high <= 60, qPrintable(QString::number(high))); // lower part of the map
    QVERIFY(high > low);
    QCOMPARE(steps.size(), 9); // every input level keeps its own colour

    item.setProperty("autoLevels", false);
    item.addSweep(noise, 1'000.0, 3'000.0);
    for (int c = 0; c < 20; ++c) {
        QCOMPARE(item.historyLevel(0, c), int(static_cast<unsigned char>(noise[c])));
    }
}

// Dragging the S9 line: without Shift the bottom edge stays and the range
// follows, with Shift only the ref. level moves; both stay within the limits of
// the controls (ref. level -20..40 in 0.5, range 20..90 in 1).
void TstApp::waterfallDragsS9() {
    using app::dragS9Scale;
    // Ref. 0, range 60: top -10, bottom -70 dBFS, S9 30 dB below the top (half way).
    // S9 to 40 % from the top: the 30 dB down to the bottom fill 60 %, range 50;
    // the top rises by -10 dB, so the ref. level goes to +10.
    app::ScopeScale s = dragS9Scale(0.4, false, 30.0, 0.0, 60.0);
    QCOMPARE(s.range, 50.0);
    QCOMPARE(s.ref, 10.0);
    // Bottom edge unchanged: -10 - ref - range stays -70.
    QCOMPARE(-10.0 - s.ref - s.range, -70.0);
    // Downwards compresses: S9 to 75 % would need range 120, but the ref. level
    // can only fall to -20, so the range stops at 80 and the bottom edge still stays.
    s = dragS9Scale(0.75, false, 30.0, 0.0, 60.0);
    QCOMPARE(s.range, 80.0);
    QCOMPARE(s.ref, -20.0);
    QCOMPARE(-10.0 - s.ref - s.range, -70.0);
    // From the default S9 now goes close to the top: on 1/6 of the height the 30 dB
    // down to the bottom fill 5/6, range 36, only S9+6 above; ref. +24.
    s = dragS9Scale(1.0 / 6.0, false, 30.0, 0.0, 60.0);
    QCOMPARE(s.range, 36.0);
    QCOMPARE(s.ref, 24.0);
    // Ref. level at its limit stops the spreading: from ref +35 only 5 dB are left.
    s = dragS9Scale(0.1, false, 30.0, 35.0, 60.0);
    QCOMPARE(s.ref, 40.0);
    QCOMPARE(s.range, 55.0);
    // Range limit 20 at the top.
    s = dragS9Scale(0.0, false, 50.0, -20.0, 60.0);
    QCOMPARE(s.range, 20.0);
    QCOMPARE(s.ref, 20.0);
    // Shift: range stays, S9 from 30 to 15 dB below the top, the top falls by 15 dB.
    s = dragS9Scale(0.25, true, 30.0, 0.0, 60.0);
    QCOMPARE(s.range, 60.0);
    QCOMPARE(s.ref, 15.0);
    s = dragS9Scale(0.9, true, 30.0, 0.0, 60.0);
    QCOMPARE(s.ref, -20.0); // 24 dB down, held at -20
    // Steps of the controls.
    s = dragS9Scale(0.43, false, 30.0, 0.0, 60.0);
    QCOMPARE(s.range, std::round(s.range));
    QCOMPARE(s.ref * 2.0, std::round(s.ref * 2.0));

    // The element: S9 line where paintLevels draws it, only with a unit.
    app::WaterfallItem item;
    item.setSize(QSizeF(1000, 400));
    item.setSpectrumFraction(0.5);
    QVERIFY(std::isnan(item.s9Y()));
    // 200 px spectrum (half of 400): y 80 is 40 % from the top.
    const QVariantMap map = item.s9Drag(80.0, false, 30.0, 0.0, 60.0);
    QCOMPARE(map.value(QStringLiteral("range")).toDouble(), 50.0);
    QCOMPARE(map.value(QStringLiteral("ref")).toDouble(), 10.0);
}

// Max Hold: per column the highest raw level, after the hold time the current one;
// cleared on selecting it again, on a new span and on a new scale.
void TstApp::waterfallHoldsPeaks() {
    app::WaterfallItem item;
    item.setSize(QSizeF(1000, 400));
    QByteArray flat(2000, char(10));
    QByteArray peak = flat;
    peak[1000] = static_cast<char>(static_cast<unsigned char>(150));
    // Off: no line.
    item.addSweep(peak, 1'000.0, 3'000.0);
    QCOMPARE(item.holdLevelAt(500), -1);
    // Infinite: the peak stays, even when the signal is gone.
    QSignalSpy changed(&item, &app::WaterfallItem::holdChanged);
    item.setHoldMs(-1);
    QCOMPARE(changed.count(), 1);
    item.addSweep(peak, 1'000.0, 3'000.0);
    item.addSweep(flat, 1'000.0, 3'000.0);
    QCOMPARE(item.levelAt(500), 10);
    QCOMPARE(item.holdLevelAt(500), 150);
    QCOMPARE(item.holdLevelAt(499), 10);
    // Selecting it again clears.
    item.clearHold();
    QCOMPARE(item.holdLevelAt(500), -1);
    item.addSweep(flat, 1'000.0, 3'000.0);
    QCOMPARE(item.holdLevelAt(500), 10);
    // A new span clears.
    item.addSweep(peak, 1'000.0, 3'000.0);
    item.addSweep(flat, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 10);
    // A new scale (ref. level or range) clears.
    item.setHoldScale(QStringLiteral("0/60"));
    item.addSweep(peak, 1'000.0, 4'000.0);
    item.setHoldScale(QStringLiteral("-10/60"));
    QCOMPARE(item.holdLevelAt(500), -1);
    // Hold time: after it the column jumps to the current level.
    item.setHoldMs(50);
    item.addSweep(peak, 1'000.0, 4'000.0);
    item.addSweep(flat, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 150);
    QTest::qWait(80);
    item.addSweep(flat, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 10);
    // Off again: line gone.
    item.setHoldMs(0);
    item.addSweep(peak, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), -1);
    // Smoothed: Max Hold takes the curve, not the raw image.
    // Mean 0.3: upwards the new image counts 0.6, so 10 + 0.6 * 140 = 94.
    QVERIFY(item.setProperty("smoothing", 0.3));
    item.setHoldMs(-1);
    item.addSweep(flat, 1'000.0, 4'000.0);
    item.addSweep(peak, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 150);
    for (int i = 0; i < 40; ++i) { // the curve comes back to 10
        item.addSweep(flat, 1'000.0, 4'000.0);
    }
    changed.clear();
    item.setHoldSmoothed(true);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(item.holdLevelAt(500), -1); // switching clears the line
    item.addSweep(flat, 1'000.0, 4'000.0);
    item.addSweep(peak, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 94);
    item.addSweep(flat, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 94);
    item.setHoldSmoothed(false);
    item.addSweep(peak, 1'000.0, 4'000.0);
    QCOMPARE(item.holdLevelAt(500), 150);
}

void TstApp::radioOpensAndFollowsCommands() {
    app::Radio radio(synthConfig(), {true, false});
    QSignalSpy sweeps(&radio, &app::Radio::sweep);
    radio.open();
    QVERIFY(radio.busy());
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QVERIFY2(radio.errorText().isEmpty(), qPrintable(radio.errorText()));
    QVERIFY(!radio.busy());
    QVERIFY(radio.frequencyHz() > 10.4e9);
    QVERIFY(radio.tuningLowHz() < radio.frequencyHz() && radio.frequencyHz() < radio.tuningHighHz());
    QCOMPARE(radio.mode(), QStringLiteral("USB"));
    QVERIFY(!radio.rx().isEmpty());
    QVERIFY(!radio.scope().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(sweeps.count() >= 5, 5000);

    // Frequency, also outside the range.
    const double dial = qo100::beaconMiddle().downlinkHz + 10'000.0;
    radio.setFrequency(dial);
    QCOMPARE(radio.frequencyHz(), dial);
    // As in Python: in the scale of the display, not the uplink.
    QCOMPARE(radio.txFrequencyHz(), dial);
    radio.setFrequency(radio.tuningHighHz() + 50'000.0);
    QVERIFY(!radio.errorText().isEmpty());
    QCOMPARE(radio.frequencyHz(), dial);

    // Tuning to the grid: from x.xx7 in 1 kHz steps.
    radio.setFrequency(dial + 7.0);
    radio.setStepHz(1000);
    radio.tuneSteps(1);
    QCOMPARE(radio.frequencyHz(), dial + 1000.0);
    radio.setFrequency(dial + 7.0);
    radio.tuneSteps(-1);
    QCOMPARE(radio.frequencyHz(), dial);
    radio.tuneSteps(-2);
    QCOMPARE(radio.frequencyHz(), dial - 2000.0);
    QVERIFY(radio.errorText().isEmpty());

    // Mode and settings come back as the rig reports them.
    radio.setMode(QStringLiteral("LSB"));
    QCOMPARE(radio.mode(), QStringLiteral("LSB"));
    radio.setRx(QStringLiteral("filter"), QStringLiteral("fil3"));
    QCOMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil3"));
    radio.setRx(QStringLiteral("af_gain"), 150.0); // QML delivers double
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 150);
    radio.setScope(QStringLiteral("scope_span"), QStringLiteral("s25"));
    QCOMPARE(radio.scope().value(QStringLiteral("scope_span")).toString(), QStringLiteral("s25"));
    radio.setRx(QStringLiteral("filter"), QStringLiteral("fil9"));
    QVERIFY(!radio.errorText().isEmpty());

    // Audio arrives at the (null) sound card, level and status are running.
    QVERIFY(radio.audio() != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(radio.audio()->stats().played > 48'000 / 2, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.levelDbfs() > -299.0, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("dsp_dropped")), 3000);
    QCOMPARE(radio.status().value(QStringLiteral("dsp_dropped")).toLongLong(), 0LL);

    // AF Mute: silent on the speaker, Recording still records the receive audio
    // (it used to record silence).
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        app::Recorder* recorder = radio.recorder();
        recorder->setFolder(dir.path());
        recorder->setFormat(QStringLiteral("wav"));
        radio.setRx(QStringLiteral("af_mute"), true);
        QVERIFY(radio.audio()->afMuted());
        recorder->toggleRecord();
        QVERIFY(recorder->recordingNow());
        QTest::qWait(1200);
        recorder->toggleRecord();
        QTRY_VERIFY_WITH_TIMEOUT(
            recorder->state().value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Gespeichert")), 5000);
        const QString wav = recorder->state().value(QStringLiteral("file_path")).toString();
        app::audiofile::Reader reader;
        QCOMPARE(QString::fromStdString(reader.open(std::filesystem::path(wav.toStdU16String()), 48'000)), QString());
        std::vector<std::int16_t> values(48'000);
        const std::size_t got = reader.read(values.data(), values.size());
        int peak = 0;
        for (std::size_t i = 0; i < got; ++i) {
            peak = std::max(peak, std::abs(int(values[i])));
        }
        // Not silent; no longer boosted.
        QVERIFY2(got > 24'000 && peak > 300, qPrintable(QStringLiteral("%1 Werte, Spitze %2").arg(got).arg(peak)));
        radio.setRx(QStringLiteral("af_mute"), false);
        QVERIFY(!radio.audio()->afMuted());
    }

    // Volume behind the tap: the audio output applies AF gain, Recording at 10 % does not
    // record 40 dB quieter than at 100 %. The synth signal varies over time by a few dB
    // (measured: twice 100 % gave -8 dB), hence the wide limit; tst_rig checks it exactly.
    {
        const auto recordRms = [&radio](double afGain) {
            QTemporaryDir dir;
            app::Recorder* recorder = radio.recorder();
            recorder->setFolder(dir.path());
            recorder->setFormat(QStringLiteral("wav"));
            radio.setRx(QStringLiteral("af_gain"), afGain);
            recorder->toggleRecord();
            QTest::qWait(1200);
            recorder->toggleRecord();
            if (!QTest::qWaitFor(
                    [recorder] {
                        return recorder->state()
                            .value(QStringLiteral("note"))
                            .toString()
                            .startsWith(QStringLiteral("Gespeichert"));
                    },
                    5000)) {
                return -1;
            }
            const QString wav = recorder->state().value(QStringLiteral("file_path")).toString();
            app::audiofile::Reader reader;
            if (!reader.open(std::filesystem::path(wav.toStdU16String()), 48'000).empty()) {
                return -1;
            }
            std::vector<std::int16_t> values(48'000);
            const std::size_t got = reader.read(values.data(), values.size());
            double sum = 0.0; // RMS value: more stable than the peak of the synth signal
            for (std::size_t i = got / 4; i < got; ++i) { // without the beginning
                sum += double(values[i]) * double(values[i]);
            }
            return got > 4 ? int(std::sqrt(sum / double(got - got / 4))) : -1;
        };
        const int full = recordRms(100.0);
        QCOMPARE(radio.audio()->volume(), 1.0);
        const int low = recordRms(10.0);
        QCOMPARE(radio.audio()->volume(), dsp::volumeFactor(10.0)); // 0.01 on the speaker
        QVERIFY2(full > 30 && low > 30, qPrintable(QStringLiteral("%1 / %2").arg(full).arg(low)));
        const double ratioDb = 20.0 * std::log10(double(low) / double(full));
        QVERIFY2(std::abs(ratioDb) < 15.0,
                 qPrintable(QStringLiteral("%1 dB (%2 / %3)").arg(ratioDb).arg(low).arg(full)));
        radio.setRx(QStringLiteral("af_gain"), 150.0);
    }

    radio.close();
    QVERIFY(!radio.connected());
    radio.setFrequency(dial);
    QVERIFY(!radio.errorText().isEmpty());
}

void TstApp::beaconStandsWhereItsFrequencySays() {
    // Middle beacon (Manchester, 400 Bd) in the centre of a 10 kHz display.
    // Cross-check: tuned 3 kHz off, it no longer stands in the centre.
    app::Radio radio(synthConfig(), {false, true});
    app::WaterfallItem item;
    item.setSize(QSizeF(2000, 300));
    item.setRadio(&radio);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("center"));
    radio.setScope(QStringLiteral("scope_span"), QStringLiteral("s5"));
    const double beacon = qo100::beaconMiddle().downlinkHz;

    auto settle = [&](double vfo) {
        radio.setFrequency(vfo);
        // First a row with the new edges, then a few full averaging rounds.
        QTRY_VERIFY_WITH_TIMEOUT(std::abs((item.lowHz() + item.highHz()) / 2.0 - vfo) < 1.0, 5000);
        const int rows = item.rows();
        QTRY_VERIFY_WITH_TIMEOUT(item.rows() >= rows + 4, 5000);
    };

    settle(beacon);
    const double onBeacon = meanLevel(item, beacon - 200.0, beacon + 200.0);
    const double beside = meanLevel(item, beacon + 3'000.0, beacon + 4'000.0);
    QVERIFY2(onBeacon > beside + 20.0, qPrintable(QStringLiteral("Bake %1, daneben %2").arg(onBeacon).arg(beside)));

    settle(beacon + 3'000.0);
    const double centre = meanLevel(item, beacon + 2'800.0, beacon + 3'200.0);
    const double nowAtBeacon = meanLevel(item, beacon - 200.0, beacon + 200.0);
    QVERIFY2(nowAtBeacon > centre + 20.0, qPrintable(QStringLiteral("Bake %1, Mitte %2").arg(nowAtBeacon).arg(centre)));
    radio.close();
}

// After release the PTT button names the roger peep or CW-ID that still keys the
// rig, and says "PTT" again once the rig is back on receive (author, 19 Dec 2026).
// The simulated rig drops the keying at once, so the tail lasts until the next poll.
void TstApp::pttNamesTail() {
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    resetUiSettings(); // factory values in the layout "Test", start size
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->available(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!tx->micDevice().isEmpty(), 3000);
    auto* button = findIn<QQuickItem>(window, QStringLiteral("rxTxButton"));
    QVERIFY(button != nullptr);
    const auto text = [&] { return button->property("text").toString(); };
    QCOMPARE(text(), QStringLiteral("PTT"));

    const auto release = [&](const QString& peep, const QString& tail, const QString& label) {
        tx->setTx(QStringLiteral("roger_peep"), peep);
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(), peep, 2000);
        QSignalSpy spy(tx, &app::Transmit::pttTailChanged);
        tx->setPtt(true);
        QTRY_VERIFY_WITH_TIMEOUT(tx->ptt(), 3000);
        QCOMPARE(text(), QStringLiteral("PTT"));
        tx->setPtt(false);
        QVERIFY(!tx->ptt());
        if (tail.isEmpty()) {
            QCOMPARE(tx->pttTail(), QString());
            QCOMPARE(spy.count(), 0);
            QCOMPARE(text(), QStringLiteral("PTT"));
            return;
        }
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tx->pttTail(), tail);
        QCOMPARE(text(), label);
        // The longer label still fits the side bar button.
        auto* content = button->property("contentItem").value<QQuickItem*>();
        QVERIFY(content != nullptr);
        const double room = button->width() - button->property("leftPadding").toDouble() -
                            button->property("rightPadding").toDouble();
        QVERIFY2(content->implicitWidth() <= room,
                 qPrintable(QStringLiteral("%1 > %2").arg(content->implicitWidth()).arg(room)));
        QTRY_COMPARE_WITH_TIMEOUT(tx->pttTail(), QString(), 3000);
        QCOMPARE(text(), QStringLiteral("PTT"));
    };
    release(QStringLiteral("quindar"), QStringLiteral("roger"), QStringLiteral("PTT Roger-Peep"));
    const QString callsignBefore = radio.stationCallsign();
    QCOMPARE(radio.setStationCallsign(QStringLiteral("dl1egl")), QString());
    QTRY_VERIFY_WITH_TIMEOUT(!tx->settings().value(QStringLiteral("cw_id_text")).toString().isEmpty(), 2000);
    release(QStringLiteral("cw_id"), QStringLiteral("cw_id"), QStringLiteral("PTT CW-ID"));
    release(QStringLiteral("off"), QString(), QString());
    radio.setStationCallsign(callsignBefore);
}

// What has no effect in the data modes is disabled and dimmed there (requested by the
// author, 23 Dec 2026), stays set and comes back in USB. What still works stays usable.
void TstApp::dataModesGreyOutTransmit() {
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    resetUiSettings();
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1600, 1000);
    const auto item = [&](const char* name) { return findIn<QQuickItem>(window, QLatin1String(name)); };
    // Opacity over all parents: the shade sits on the row, not on every button.
    const auto shade = [](const QQuickItem* at) {
        double value = 1.0;
        for (; at != nullptr; at = at->parentItem()) {
            value *= at->opacity();
        }
        return value;
    };
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setMode(QStringLiteral("USB"));
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->settings().contains(QStringLiteral("tx_highpass")), 5000);
    const bool eqBefore = tx->eqOn();
    tx->setEqOn(true);
    const std::vector<const char*> without{
        "micBoostButton", "eqButton",        "eqPresetBox",     "micMonitorButton", "voxPanelButton",
        "rxMuteButton",   "rogerPeepButton", "micGainSlider",   "eqBand3",          "voxThreshold",
        "voxDelaySlider", "antiVoxBox",      "rxMuteDepth",     "rogerLevel",       "cwIdLevel",
        "micNrButton",    "eqPresetName",    "compLevelSlider", "tbwChoice",        "highpassChoice",
        "micGain",        "micMuteButton",   "voxButton",       "rogerButton",      "voiceKeyer"};
    const std::vector<const char*> with{"rfPowerSlider", "rxTxButton", "afGain", "micVu"};
    for (const char* name : without) {
        QVERIFY2(item(name) != nullptr, name);
        QTRY_VERIFY2_WITH_TIMEOUT(item(name)->isEnabled(), name, 3000);
        QVERIFY2(shade(item(name)) > 0.99, name);
    }
    const auto tile = [&](const QString& key) {
        QVariant rows;
        QMetaObject::invokeMethod(window, "statusRows", Q_RETURN_ARG(QVariant, rows));
        for (const QVariant& row : rows.toList()) {
            for (const QVariant& group : row.toList()) {
                for (const QVariant& cell : group.toList()) {
                    if (cell.toMap().value(QStringLiteral("key")).toString() == key) {
                        return cell.toMap();
                    }
                }
            }
        }
        return QVariantMap();
    };
    QCOMPARE(tile(QStringLiteral("eq")).value(QStringLiteral("state")).toString(), QStringLiteral("on"));
    for (const char* mode : {"USB-D", "LSB-D"}) {
        radio.setMode(QString::fromLatin1(mode));
        QTRY_VERIFY(radio.dataAudio());
        for (const char* name : without) {
            QTRY_VERIFY2_WITH_TIMEOUT(!item(name)->isEnabled(), name, 3000);
            // Once, not twice: the row and the button must not both dim.
            QVERIFY2(std::abs(shade(item(name)) - 0.55) < 0.01, name);
        }
        for (const char* name : with) {
            QVERIFY2(item(name) != nullptr, name);
            QVERIFY2(item(name)->isEnabled() && shade(item(name)) > 0.99, name);
        }
        for (const char* key : {"rxmute", "micmute", "micnr", "eq", "vox", "peep", "cwid"}) {
            const QVariantMap cell = tile(QLatin1String(key));
            QVERIFY2(!cell.isEmpty() && !cell.value(QStringLiteral("can")).toBool(), key);
            QCOMPARE(cell.value(QStringLiteral("state")).toString(), QStringLiteral("off"));
        }
        QVERIFY(tx->eqOn()); // only locked, not changed
    }
    radio.setMode(QStringLiteral("USB"));
    for (const char* name : without) {
        QTRY_VERIFY2_WITH_TIMEOUT(item(name)->isEnabled(), name, 3000);
        QVERIFY2(shade(item(name)) > 0.99, name);
    }
    tx->setEqOn(eqBefore);
}

// Roger peep: the button next to VOX shows the real state, and the selection under
// Transmit follows the value, also after it was operated by hand. On again means
// Quindar again. Transmit values need the TX enable; nothing is ever keyed.
void TstApp::rogerPeepKeyKeepsQuindar() {
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    resetUiSettings(); // factory values in the layout "Test", start size
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->available(), 5000);

    auto* roger = findIn<QQuickItem>(window, QStringLiteral("rogerButton"));
    QVERIFY(roger != nullptr);
    QVERIFY(!roger->property("checkable").toBool());
    // Under Audio: a button like VOX and EQ, in lockstep with the button in the side bar.
    QQuickItem* peepButton = findItem(window->contentItem(), QStringLiteral("rogerPeepButton"));
    QVERIFY(peepButton != nullptr);

    tx->setTx(QStringLiteral("roger_peep"), QStringLiteral("quindar"));
    QTRY_VERIFY_WITH_TIMEOUT(roger->property("on").toBool(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(peepButton->property("checked").toBool(), 2000);
    // The side bar button switches off ...
    QVERIFY(QMetaObject::invokeMethod(roger, "clicked"));
    QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(), QStringLiteral("off"),
                              2000);
    QTRY_VERIFY_WITH_TIMEOUT(!roger->property("on").toBool(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!peepButton->property("checked").toBool(), 2000);
    // ... and the button under Audio on again: Quindar.
    QVERIFY(QMetaObject::invokeMethod(peepButton, "clicked"));
    QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(), QStringLiteral("quindar"),
                              2000);
    QTRY_VERIFY_WITH_TIMEOUT(roger->property("on").toBool(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(peepButton->property("checked").toBool(), 2000);
    // CW ID (19 Dec 2026): its own button and level beside it; the callsign and
    // the WPM of the CW key go to the rig; Quindar or CW, not both.
    {
        QQuickItem* cwButton = findItem(window->contentItem(), QStringLiteral("cwIdButton"));
        QVERIFY(cwButton != nullptr);
        QVERIFY(findItem(window->contentItem(), QStringLiteral("cwIdLevel")) != nullptr);
        const QString callsignBefore = radio.stationCallsign();
        const int wpmBefore = radio.cwKeyer()->wpm();
        QCOMPARE(radio.setStationCallsign(QStringLiteral("dl1egl")), QString());
        radio.cwKeyer()->setWpm(27);
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("cw_id_text")).toString(), radio.txCallsign(),
                                  2000);
        QCOMPARE(radio.txCallsign(), QStringLiteral("DL1EGL"));
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("cw_id_wpm")).toInt(), 27, 2000);
        QTRY_VERIFY(cwButton->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(cwButton, "clicked"));
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(),
                                  QStringLiteral("cw_id"), 2000);
        QTRY_VERIFY(cwButton->property("checked").toBool());
        QTRY_VERIFY(!peepButton->property("checked").toBool());
        QVERIFY(roger->property("on").toBool()); // the side bar shows any peep
        // ... and names it (author, 19 Dec 2026), without moving VOX beside it.
        auto* voxSide = findIn<QQuickItem>(window, QStringLiteral("voxButton"));
        QVERIFY(voxSide != nullptr);
        QTRY_COMPARE(roger->property("text").toString(), QStringLiteral("CW ID"));
        QCOMPARE(voxSide->width(), roger->width());
        // Its own level, stored per AF-Set like the Roger level.
        tx->setTx(QStringLiteral("cw_id_level"), -25);
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("cw_id_level")).toDouble(), -25.0, 2000);
        QCOMPARE(QSettings().value(QStringLiteral("tx_settings/cw_id_level")).toInt(), -25);
        QVERIFY(!QSettings().contains(QStringLiteral("tx_settings/cw_id_text")));
        // The side bar switches off and on again: CW, the kind last chosen.
        QVERIFY(QMetaObject::invokeMethod(roger, "clicked"));
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(), QStringLiteral("off"),
                                  2000);
        // Off, it still names the kind it switches on.
        QTRY_VERIFY(!roger->property("on").toBool());
        QCOMPARE(roger->property("text").toString(), QStringLiteral("CW ID"));
        QVERIFY(QMetaObject::invokeMethod(roger, "clicked"));
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(),
                                  QStringLiteral("cw_id"), 2000);
        // Roger beep under Audio takes over from CW.
        QVERIFY(QMetaObject::invokeMethod(peepButton, "clicked"));
        QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("roger_peep")).toString(),
                                  QStringLiteral("quindar"), 2000);
        QTRY_VERIFY(!cwButton->property("checked").toBool());
        QTRY_COMPARE(roger->property("text").toString(), QStringLiteral("Roger beep"));
        QCOMPARE(voxSide->width(), roger->width());
        tx->setTx(QStringLiteral("cw_id_level"), -10);
        radio.cwKeyer()->setWpm(wpmBefore);
        radio.setStationCallsign(callsignBefore);
    }
    // RX mute likewise under Audio.
    QQuickItem* rxMute = findItem(window->contentItem(), QStringLiteral("rxMuteButton"));
    QVERIFY(rxMute != nullptr);
    const bool muteBefore = tx->settings().value(QStringLiteral("tx_rx_mute")).toBool();
    rxMute->setProperty("checked", !muteBefore);
    QVERIFY(QMetaObject::invokeMethod(rxMute, "clicked"));
    QTRY_COMPARE_WITH_TIMEOUT(tx->settings().value(QStringLiteral("tx_rx_mute")).toBool(), !muteBefore, 2000);
    tx->setTx(QStringLiteral("tx_rx_mute"), muteBefore);
    QVERIFY(!tx->ptt());

    // AF Mute in the data modes (the button used to latch but had no effect): locked there
    // and without indication; free again in USB, the state is kept.
    {
        auto* afMute = findIn<QQuickItem>(window, QStringLiteral("afMuteButton"));
        QVERIFY(afMute != nullptr);
        const QString modeBefore = radio.mode();
        radio.setMode(QStringLiteral("USB"));
        radio.setRx(QStringLiteral("af_mute"), true);
        QTRY_VERIFY_WITH_TIMEOUT(afMute->property("muted").toBool() && afMute->isEnabled(), 2000);
        // On shows the blue frame of a selected button, not a blue face (K3).
        QVERIFY(afMute->property("highlighted").toBool());
        QVERIFY(afMute->property("checked").toBool());
        for (const char* mode : {"USB-D", "CW-D"}) {
            radio.setMode(QString::fromLatin1(mode));
            QTRY_VERIFY_WITH_TIMEOUT(!afMute->isEnabled(), 3000);
            QVERIFY2(!afMute->property("muted").toBool(), mode);
            QVERIFY(!radio.audio() || !radio.audio()->afMuted()); // the audio goes to the program
        }
        radio.setMode(QStringLiteral("USB"));
        QTRY_VERIFY_WITH_TIMEOUT(afMute->isEnabled() && afMute->property("muted").toBool(), 3000);
        radio.setRx(QStringLiteral("af_mute"), false);
        QTRY_VERIFY_WITH_TIMEOUT(!afMute->property("highlighted").toBool(), 2000);
        radio.setMode(modeBefore);
    }

    // Each slider centred under its button: mute depth under RX mute, peep level under
    // roger peep.
    {
        const auto centreX = [window](QQuickItem* item) {
            return item->mapToItem(window->contentItem(), QPointF(item->width() / 2.0, 0.0)).x();
        };
        // Search in the same Audio area as the buttons (there is one per layout).
        QQuickItem* grid = rxMute->parentItem()->parentItem();
        QVERIFY(grid == peepButton->parentItem()->parentItem());
        QQuickItem* depth = findItem(grid, QStringLiteral("rxMuteDepth"));
        QQuickItem* level = findItem(grid, QStringLiteral("rogerLevel"));
        QVERIFY(depth != nullptr && level != nullptr);
        QTest::qWait(300);
        QVERIFY2(std::abs(centreX(depth) - centreX(rxMute)) < 1.5,
                 qPrintable(QStringLiteral("%1 / %2, Knopf %3 breit, Streifen %4 breit, sichtbar %5")
                                .arg(centreX(depth))
                                .arg(centreX(rxMute))
                                .arg(rxMute->width())
                                .arg(depth->parentItem()->width())
                                .arg(rxMute->isVisible())));
        QVERIFY2(std::abs(centreX(level) - centreX(peepButton)) < 1.5,
                 qPrintable(QStringLiteral("%1 / %2").arg(centreX(level)).arg(centreX(peepButton))));
        // The headings separate, each left-aligned above its button.
        const auto leftX = [window](QQuickItem* item) {
            return item->mapToItem(window->contentItem(), QPointF(0.0, 0.0)).x();
        };
        QQuickItem* muteHeading = findItem(grid, QStringLiteral("rxMuteHeading"));
        QQuickItem* peepHeading = findItem(grid, QStringLiteral("rogerPeepHeading"));
        QVERIFY(muteHeading != nullptr && peepHeading != nullptr);
        QCOMPARE(peepHeading->property("text").toString(), QStringLiteral("Roger-Peep"));
        QVERIFY(std::abs(leftX(muteHeading) - leftX(rxMute)) < 1.5);
        QVERIFY2(std::abs(leftX(peepHeading) - leftX(peepButton)) < 1.5,
                 qPrintable(QStringLiteral("%1 / %2").arg(leftX(peepHeading)).arg(leftX(peepButton))));
        // In no language does the heading run past its button into "Roger-Peep"
        // ("RX mute on transmit" was too long). If the system font is wider (Pi), it wraps;
        // it is never drawn wider than the button.
        auto* translations = engine.singletonInstance<QObject*>("StyxMTR", "Translations");
        QVERIFY(translations != nullptr);
        // Even if a check aborts: back to German afterwards, otherwise the following tests
        // fail too.
        const auto backToGerman = qScopeGuard([translations] {
            translations->setProperty("language", QStringLiteral("de"));
            QCoreApplication::processEvents();
        });
        for (const char* language : {"de", "en", "es", "fr", "it", "pt"}) {
            translations->setProperty("language", QString::fromLatin1(language));
            QCoreApplication::processEvents();
            for (QQuickItem* heading : {muteHeading, peepHeading}) {
                QQuickItem* button = heading == muteHeading ? rxMute : peepButton;
                const qreal drawn = heading->property("contentWidth").toReal();
                QVERIFY2(heading->width() <= button->width() + 0.5 && drawn <= button->width() + 0.5,
                         qPrintable(QStringLiteral("%1: \"%2\" %3 px (Zeile %4 px), Knopf %5 px")
                                        .arg(QLatin1String(language))
                                        .arg(heading->property("text").toString())
                                        .arg(drawn)
                                        .arg(heading->implicitWidth())
                                        .arg(button->width())));
            }
        }
    }

    // The preset list shows the preset that applies, also after a selection in the list;
    // changed by hand it shows "– Preset –" again.
    {
        auto* box = findItem(window->contentItem(), QStringLiteral("eqPresetBox"));
        QVERIFY(box != nullptr);
        tx->eqFlat();
        QTRY_COMPARE_WITH_TIMEOUT(box->property("displayText").toString(), QStringLiteral("Flat"), 2000);
        QVERIFY(QMetaObject::invokeMethod(box, "activated", Q_ARG(int, 0)));
        tx->setEqGain(2, 6.0);
        QTRY_COMPARE_WITH_TIMEOUT(box->property("currentIndex").toInt(), -1, 2000);
        QVERIFY(box->property("displayText").toString() != QStringLiteral("Flat"));
        tx->eqFlat();
        QTRY_COMPARE_WITH_TIMEOUT(box->property("displayText").toString(), QStringLiteral("Flat"), 2000);
    }

    tx->setTx(QStringLiteral("roger_peep"), QStringLiteral("off"));
    radio.close();
    QSettings().remove(QStringLiteral("tx/roger_peep"));
}
