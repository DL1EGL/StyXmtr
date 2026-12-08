// tst_app: Trace, spectrogram and waveform views, bulletins and web pages.
#include "tst_app.h"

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

// Colour scheme Bandscope > Colors: Heat also recolours the rows already in the
// waterfall; back to Default as before.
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
    QCOMPARE(before, app::scopePaletteAt(128.0 / 255.0, app::ScopeColors::Default));
    trace.setProperty("colors", QStringLiteral("heat"));
    const QRgb heat = pixel();
    QCOMPARE(heat, app::scopePaletteAt(128.0 / 255.0, app::ScopeColors::Heat));
    QVERIFY(qRed(heat) > 200 && qGreen(heat) < 20);
    trace.setProperty("colors", QStringLiteral("default"));
    QCOMPARE(pixel(), before);

    app::WaterfallItem waterfall;
    QSignalSpy changed(&waterfall, &app::WaterfallItem::colorsChanged);
    waterfall.setProperty("colors", QStringLiteral("heat"));
    QCOMPARE(changed.count(), 1);
    QCOMPARE(app::scopePaletteAt(0.0, app::ScopeColors::Heat), qRgb(0, 0, 0));
    QCOMPARE(app::scopePaletteAt(1.0, app::ScopeColors::Heat), qRgb(255, 255, 255));
    QCOMPARE(app::scopeColorsOf(QStringLiteral("unbekannt")), app::ScopeColors::Default);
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
    const QRgb loud = app::scopePaletteAt(1.0, app::ScopeColors::Default);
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
