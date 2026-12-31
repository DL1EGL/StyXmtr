// tst_app: What is remembered between starts, data modes, settings file and updates.
#include "tst_app.h"

#include <QTranslator>

#include "core/licensing.h"

// The waterfall settings survive closing and opening (like LogRunner per Pluto), also
// the fine steps; a rejected one is forgotten.
void TstApp::scopeSettingsComeBack() {
    QSettings().remove(QStringLiteral("scope"));
    app::Radio radio(synthConfig(), {true, false});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setScope(QStringLiteral("scope_resolution"), QStringLiteral("vfine"));
    radio.setScope(QStringLiteral("scope_mode"), QStringLiteral("center"));
    QCOMPARE(radio.scope().value(QStringLiteral("scope_resolution")).toString(), QStringLiteral("vfine"));
    radio.setScope(QStringLiteral("scope_hold"), true);
    QVERIFY(radio.scope().value(QStringLiteral("scope_hold")).toBool());
    radio.close();
    QSettings().setValue(QStringLiteral("scope/scope_bogus"), QStringLiteral("x")); // unknown to the core
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.scope().value(QStringLiteral("scope_resolution")).toString(),
                              QStringLiteral("vfine"), 3000);
    QCOMPARE(radio.scope().value(QStringLiteral("scope_mode")).toString(), QStringLiteral("center"));
    QVERIFY(!QSettings().contains(QStringLiteral("scope/scope_bogus")));
    // Hold does not survive a restart: the waterfall runs after the start.
    QVERIFY(!radio.scope().value(QStringLiteral("scope_hold")).toBool());
    QVERIFY(!QSettings().contains(QStringLiteral("scope/scope_hold")));
    radio.close();
    QSettings().remove(QStringLiteral("scope"));
}

// The instruments get values: S-meter after the beacon locks, device state and levels.
// (Reported as "instruments are not updated".)
void TstApp::instrumentsGetValues() {
    QSettings().remove(QStringLiteral("scope"));
    app::Radio radio(synthConfig(), {true, false});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.beacon().value(QStringLiteral("locked")).toBool(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.sMeter().contains(QStringLiteral("s")), 10000);
    // The synthetic transponder has no hardware: health stays empty, but is present.
    QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("health")), 10000);
    radio.close();
}

// Maximum power as in PlutoTRX: remembered, rounded to 0.5 dB, limited, and on opening
// limit and 100 % of the power.
// Settings in ~/StyXmtr/StyXmtr.ini, without the registry.
// New installation: only then transmit buffer 300 ms and 0.768 MS/s, and only if
// nothing is set yet. The installer's language does not count.
void TstApp::settingsMoveIntoTheFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        QSettings fresh(dir.filePath(QStringLiteral("fresh.ini")), QSettings::IniFormat);
        fresh.setValue(QStringLiteral("ui/language"), QStringLiteral("fr")); // from the installer
        QVERIFY(app::isNewInstall(fresh));
        app::applyNewInstallDefaults(fresh);
        QCOMPARE(fresh.value(QStringLiteral("tx/buffer_ms")).toDouble(), 300.0);
        QCOMPARE(fresh.value(QStringLiteral("rig/sample_rate_hz")).toDouble(), 768'000.0);
        QCOMPARE(fresh.value(QStringLiteral("ui/layout")).toInt(), 2);
        QVERIFY(!app::isNewInstall(fresh));
        fresh.setValue(QStringLiteral("tx/buffer_ms"), 180.0);
        fresh.setValue(QStringLiteral("rig/sample_rate_hz"), 2'304'000.0);
        fresh.setValue(QStringLiteral("ui/layout"), 1);
        app::applyNewInstallDefaults(fresh);
        QCOMPARE(fresh.value(QStringLiteral("ui/layout")).toInt(), 1);
        QCOMPARE(fresh.value(QStringLiteral("tx/buffer_ms")).toDouble(), 180.0);
        QCOMPARE(fresh.value(QStringLiteral("rig/sample_rate_hz")).toDouble(), 2'304'000.0);
    }
    {
        QSettings used(dir.filePath(QStringLiteral("used.ini")), QSettings::IniFormat);
        used.setValue(QStringLiteral("radio/mode"), QStringLiteral("USB"));
        QVERIFY(!app::isNewInstall(used));
    }

    // The folder: ~/StyXmtr, redirectable for test runs with STYXMTR_HOME.
    const QByteArray saved = qgetenv("STYXMTR_HOME");
    qunsetenv("STYXMTR_HOME");
    QCOMPARE(QFileInfo(app::settingsFolder()).fileName(), QStringLiteral("StyXmtr"));
    QCOMPARE(QFileInfo(app::settingsFolder()).absolutePath(), QDir::homePath());
    qputenv("STYXMTR_HOME", dir.path().toLocal8Bit());
    QCOMPARE(QDir(app::settingsFolder()), QDir(dir.filePath(QStringLiteral("StyXmtr"))));
    if (saved.isEmpty()) {
        qunsetenv("STYXMTR_HOME");
    } else {
        qputenv("STYXMTR_HOME", saved);
    }
}

// At every start StyXmtr.ini goes to StyXmtr.ini.bak (19 Dec 2026: the file had lost
// almost all keys during a session). A file with less than half the keys of the backup
// does not replace it.
void TstApp::settingsBackupAtStart() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ini = dir.filePath(QStringLiteral("StyXmtr.ini"));
    const QString bak = ini + QStringLiteral(".bak");
    const auto keysIn = [](const QString& path) { return QSettings(path, QSettings::IniFormat).allKeys().size(); };
    QCOMPARE(app::backupSettingsFile(ini), app::SettingsBackup::Nothing); // no file yet
    {
        QSettings full(ini, QSettings::IniFormat);
        for (int i = 0; i < 10; ++i) {
            full.setValue(QStringLiteral("ui/key%1").arg(i), i);
        }
    }
    QCOMPARE(app::backupSettingsFile(ini), app::SettingsBackup::Written);
    QCOMPARE(keysIn(bak), 10);
    QVERIFY(!QFileInfo::exists(bak + QStringLiteral(".neu")));
    // Shrunk to 3 keys: the backup with 10 stays.
    QVERIFY(QFile::remove(ini));
    {
        QSettings small(ini, QSettings::IniFormat);
        for (int i = 0; i < 3; ++i) {
            small.setValue(QStringLiteral("ui/key%1").arg(i), i);
        }
    }
    QCOMPARE(app::backupSettingsFile(ini), app::SettingsBackup::KeptOlder);
    QCOMPARE(keysIn(bak), 10);
    // Grown back to more than half: replaced.
    {
        QSettings more(ini, QSettings::IniFormat);
        for (int i = 3; i < 6; ++i) {
            more.setValue(QStringLiteral("ui/key%1").arg(i), i);
        }
    }
    QCOMPARE(app::backupSettingsFile(ini), app::SettingsBackup::Written);
    QCOMPARE(keysIn(bak), 6);
}

// All folders next to StyXmtr.ini begin with a capital (author, 19 Dec 2026); the
// old ones are renamed once with their content, the others stay as they are.
void TstApp::foldersGetCapitals() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir root(dir.path());
    for (const char* name : {"console", "voicekeyer", "Aufnahmen"}) {
        QVERIFY(root.mkdir(QString::fromLatin1(name)));
    }
    {
        QFile file(root.filePath(QStringLiteral("voicekeyer/m1.wav")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("RIFF");
    }
    app::capitalizeFolders(dir.path());
    const QStringList now = root.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    QVERIFY2(now.contains(QStringLiteral("Console")) && now.contains(QStringLiteral("VoiceKeyer")) &&
                 now.contains(QStringLiteral("Aufnahmen")),
             qPrintable(now.join(QLatin1Char(','))));
    QVERIFY(!now.contains(QStringLiteral("console")) && !now.contains(QStringLiteral("voicekeyer")));
    QVERIFY(QFileInfo::exists(root.filePath(QStringLiteral("VoiceKeyer/m1.wav"))));
    QCOMPARE(now.size(), 3);
    // A second time changes nothing.
    app::capitalizeFolders(dir.path());
    QCOMPARE(root.entryList(QDir::Dirs | QDir::NoDotAndDotDot), now);
}

void TstApp::diagnosticsHideSecretsAndKeepTheEnd() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Secrets stay hidden, long values are shortened, the rest is shown.
    QSettings settings(dir.filePath(QStringLiteral("t.ini")), QSettings::IniFormat);
    settings.setValue(QStringLiteral("remote/token"), QStringLiteral("geheim123"));
    settings.setValue(QStringLiteral("share/Password"), QStringLiteral("geheim456"));
    settings.setValue(QStringLiteral("license/key"), QStringLiteral("geheim789"));
    settings.setValue(QStringLiteral("remote/address"), QStringLiteral("192.168.1.50"));
    settings.setValue(QStringLiteral("ui/memories/slots"), QString(500, QLatin1Char('x')));
    // Binary data (on the Mac an embedded plist) appears only as a size.
    settings.setValue(QStringLiteral("com/apple/blob"), QByteArray("bplist00\x01\x02\x03Tinfo", 17));
    const QString text = app::diagnostics::settingsText(settings);
    QVERIFY(text.contains(QStringLiteral("com/apple/blob = (binär, ")));
    for (const QChar c : text) {
        QVERIFY2(c.unicode() >= 0x20 || c == QLatin1Char('\n') || c == QLatin1Char('\t'), "Steuerzeichen im Bericht");
    }
    QVERIFY(!text.contains(QStringLiteral("geheim")));
    QCOMPARE(text.count(QStringLiteral("(verborgen)")), 3);
    QVERIFY(text.contains(QStringLiteral("remote/address = 192.168.1.50")));
    QVERIFY(text.contains(QStringLiteral("(500 Zeichen)")));

    // The end of the log; if the file is not enough, the previous one comes before it.
    const QString log = dir.filePath(QStringLiteral("StyXmtr.log"));
    auto writeLines = [](const QString& path, int from, int to) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        for (int i = from; i <= to; ++i) {
            file.write(QByteArray("Zeile ") + QByteArray::number(i) + "\n");
        }
    };
    QVERIFY(app::diagnostics::logTail(log, 5).contains(QStringLiteral("kein Protokoll")));
    writeLines(log + QStringLiteral(".1"), 1, 10);
    writeLines(log, 11, 13);
    const QStringList tail = app::diagnostics::logTail(log, 5).trimmed().split(QLatin1Char('\n'));
    QCOMPARE(tail, QStringList({QStringLiteral("Zeile 9"), QStringLiteral("Zeile 10"), QStringLiteral("Zeile 11"),
                                QStringLiteral("Zeile 12"), QStringLiteral("Zeile 13")}));
    QCOMPARE(app::diagnostics::logTail(log, 2).trimmed(), QStringLiteral("Zeile 12\nZeile 13"));

    // Saving writes UTF-8, and the header lists the sections.
    const QString report = app::diagnostics::compose({{QStringLiteral("Ä"), QStringLiteral("ö\n")}});
    QVERIFY(report.contains(QStringLiteral("\n== Ä ==\nö\n")));
    const QString target = dir.filePath(QStringLiteral("sub/StyXmtr-Diagnose.txt"));
    QCOMPARE(app::diagnostics::save(report, target), QString());
    QFile saved(target);
    // Text mode: on Windows with CRLF, so that every editor separates the lines.
    QVERIFY(saved.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(saved.readAll()), report);
}

// The report names processor, cores and memory, and how much of the machine
// StyXmtr took: a slow machine looks like a slow link otherwise.
void TstApp::diagnosticsNameTheMachineAndTheLoad() {
    const app::machine::Info host = app::machine::info();
    QVERIFY(host.threads > 0);
    QVERIFY(host.memoryTotal > 0);
    QVERIFY(host.memoryAvailable > 0 && host.memoryAvailable <= host.memoryTotal);
    QVERIFY2(host.cores <= host.threads, qPrintable(QString::number(host.cores)));
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QVERIFY(!host.cpu.isEmpty());
    QVERIFY(host.cores > 0);
#endif

    // Before the sampler runs only a note, then own and total load.
    QVERIFY(app::machine::loadText().contains(QStringLiteral("nur im laufenden Programm")));
    app::machine::startLoadSampling();
    const auto before = app::machine::processCpuSeconds();
    QVERIFY(before.has_value());
    QElapsedTimer busy;
    busy.start();
    volatile double sink = 0.0;
    while (busy.elapsed() < 1200) { // one thread fully busy for 1.2 s
        sink = sink + std::sqrt(double(busy.nsecsElapsed()));
    }
    QVERIFY(*app::machine::processCpuSeconds() - *before > 0.8);
    const auto times = app::machine::systemTimes();
    QVERIFY(times.has_value() && times->total > 0.0 && times->busy <= times->total);

    const QString text = app::diagnostics::systemText();
    for (const char* name : {"CPU: ", "Kerne: ", "Arbeitsspeicher: ", "Last StyXmtr: ", "Last gesamt: ",
                             "Last seit Start: "}) {
        QVERIFY2(text.contains(QString::fromLatin1(name)), qPrintable(text));
    }
    QVERIFY2(text.contains(QStringLiteral("%1 Threads").arg(host.threads)), qPrintable(text));
}

void TstApp::powerMaxSetsTheTop() {
    {
        app::Radio radio(synthConfig(),
                         {true, false, true}); // transmit values only with TX enable; nothing is ever keyed
        radio.setPowerMaxDbm(-12.3);
        QCOMPARE(radio.powerMaxDbm().toDouble(), -12.5);
        radio.setPowerMaxDbm(-80.0);
        QCOMPARE(radio.powerMaxDbm().toDouble(), -35.0);
        radio.setPowerMaxDbm(std::numeric_limits<double>::quiet_NaN());
        QVERIFY(!radio.powerMaxDbm().isValid());
        radio.setPowerMaxDbm(-20.0);
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->meter().value(QStringLiteral("power_max_dbm")).toDouble(), -20.0,
                                  5000);
        // 0 % on the slider (for the dBm display of Tune PWR): PTT threshold -40 dBm plus 3 dB.
        QCOMPARE(radio.transmit()->meter().value(QStringLiteral("power_min_dbm")).toDouble(), -37.0);
        radio.close();
        // Empty: 0 dBm, not the configuration's -20 dBm (requested by the author, 22 Dec 2026).
        radio.setPowerMaxDbm(std::numeric_limits<double>::quiet_NaN());
        QVERIFY(!radio.powerMaxDbm().isValid());
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->meter().value(QStringLiteral("power_max_dbm")).toDouble(), 0.0,
                                  5000);
        radio.close();
    }
    QSettings().remove(QStringLiteral("tx/power_max_dbm"));
}

// Tune row: one press transmits immediately with the button's signal, another button
// only changes the signal, the second press on the same one switches to receive. Only
// one ever transmits.
void TstApp::tuneButtonsTakeTurns() {
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    QSettings().remove(QStringLiteral("ui/window"));
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->available() && tx->settings().contains(QStringLiteral("tx_tune")), 5000);
    const auto value = [tx](const char* key) { return tx->settings().value(QLatin1String(key)); };
    // Voice keyer: Repeat and Pause stand as close to M7/M8 as the memory columns to each
    // other, check box and pause field close to their label and flush below each other.
    {
        QQuickItem* keyer = findItem(window->contentItem(), QStringLiteral("voiceKeyer"));
        QVERIFY(keyer != nullptr);
        QQuickItem* repeat = findItem(keyer, QStringLiteral("keyerRepeat"));
        QQuickItem* box = findItem(repeat, QStringLiteral("checkBox"));
        QQuickItem* boxLabel = findItem(repeat, QStringLiteral("checkLabel"));
        QQuickItem* pause = findItem(keyer, QStringLiteral("keyerPause"));
        QQuickItem* pauseLabel = findItem(keyer, QStringLiteral("keyerPauseLabel"));
        QQuickItem* options = findItem(keyer, QStringLiteral("keyerOptions"));
        QVERIFY(box && boxLabel && pause && pauseLabel && options);
        const auto x = [keyer](QQuickItem* item) { return item->mapToItem(keyer, QPointF(0.0, 0.0)).x(); };
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(x(box) - x(pause)) < 1.5, 2000);
        const double widest = std::max(boxLabel->implicitWidth(), pauseLabel->implicitWidth());
        QVERIFY2(x(box) - x(boxLabel) <= widest + 6.0 + 1.5,
                 qPrintable(QStringLiteral("%1 / %2").arg(x(box) - x(boxLabel)).arg(widest)));
        QCOMPARE(keyer->property("columnSpacing").toDouble(), 12.0);
    }
    QQuickItem* noise = findItem(window->contentItem(), QStringLiteral("tuneNoiseButton"));
    QQuickItem* speech = findItem(window->contentItem(), QStringLiteral("tuneSpeechButton"));
    QVERIFY(noise != nullptr && speech != nullptr);

    // The Tune area open, so the listening line is laid out.
    if (!noise->isVisible()) {
        QQuickItem* area = findItem(window->contentItem(), QStringLiteral("area2Button_tune"));
        QVERIFY(area != nullptr);
        QVERIFY(QMetaObject::invokeMethod(area, "clicked"));
        QTRY_VERIFY_WITH_TIMEOUT(noise->isVisible(), 2000);
    }
    QVERIFY(QMetaObject::invokeMethod(noise, "clicked"));
    QTRY_VERIFY_WITH_TIMEOUT(value("tx_tune").toBool(), 3000);
    QCOMPARE(value("tx_tune_signal").toString(), QStringLiteral("noise"));
    QTRY_VERIFY_WITH_TIMEOUT(noise->property("highlighted").toBool(), 2000);
    // First it listens 2 s on the channel, then it transmits.
    // The listening line stands under the signal columns, left with Sine and no
    // wider than the three columns; the remaining time is hidden meanwhile.
    {
        QQuickItem* listen = findItem(window->contentItem(), QStringLiteral("tuneListenLabel"));
        QQuickItem* sine = findItem(window->contentItem(), QStringLiteral("tuneSineButton"));
        QQuickItem* left = findItem(window->contentItem(), QStringLiteral("tuneLeftLabel"));
        QVERIFY(listen && sine && left);
        QTRY_VERIFY_WITH_TIMEOUT(listen->isVisible(), 1500);
        QVERIFY(!left->isVisible());
        const auto where = [&] {
            const QPointF at = listen->mapToItem(nullptr, QPointF());
            const QPointF sineAt = sine->mapToItem(nullptr, QPointF());
            const QPointF speechAt = speech->mapToItem(nullptr, QPointF());
            return QStringLiteral("listen %1,%2 w %3, sine x %4, speech %5,%6 h %7 w %8")
                .arg(at.x()).arg(at.y()).arg(listen->width()).arg(sineAt.x())
                .arg(speechAt.x()).arg(speechAt.y()).arg(speech->height()).arg(speech->width());
        };
        const auto placed = [&] {
            const QPointF at = listen->mapToItem(nullptr, QPointF());
            const QPointF sineAt = sine->mapToItem(nullptr, QPointF());
            const QPointF speechAt = speech->mapToItem(nullptr, QPointF());
            return std::abs(at.x() - sineAt.x()) < 1.5 && at.y() >= speechAt.y() + speech->height() - 0.5 &&
                   at.x() + listen->width() <= speechAt.x() + speech->width() + 1.5;
        };
        QTRY_VERIFY2_WITH_TIMEOUT(placed(), qPrintable(where()), 1500);
    }
    QTRY_VERIFY_WITH_TIMEOUT(value("tx_tune_left_s").toDouble() > 80.0, 6000);
    QVERIFY(!value("tx_tune_listening").toBool());
    QVERIFY(value("tx_tune_left_s").toDouble() <= 90.0);
    // Another button: it keeps transmitting, only the signal changes.
    QVERIFY(QMetaObject::invokeMethod(speech, "clicked"));
    QTRY_COMPARE_WITH_TIMEOUT(value("tx_tune_signal").toString(), QStringLiteral("speech"), 3000);
    QVERIFY(value("tx_tune").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(speech->property("highlighted").toBool() && !noise->property("highlighted").toBool(),
                             2000);
    // Second press on the same one: receive.
    QVERIFY(QMetaObject::invokeMethod(speech, "clicked"));
    QTRY_VERIFY_WITH_TIMEOUT(!value("tx_tune").toBool(), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(!speech->property("highlighted").toBool(), 2000);
    QTRY_VERIFY_WITH_TIMEOUT(!tx->ptt(), 3000);
    radio.close();
}

// Transmit buffer from the settings: rounded, limited, visible on connecting in the
// configuration and in the rig state.
void TstApp::txBufferReachesTheRig() {
    {
        app::Radio radio(synthConfig(), {true, false, true});
        QCOMPARE(radio.configTxBufferMs(), 120.0);
        radio.setTxBufferMs(304.0);
        QCOMPARE(radio.txBufferMs().toDouble(), 300.0);
        radio.setTxBufferMs(20.0);
        QCOMPARE(radio.txBufferMs().toDouble(), 60.0);
        radio.setTxBufferMs(900.0);
        QCOMPARE(radio.txBufferMs().toDouble(), 500.0);
        radio.setTxBufferMs(std::numeric_limits<double>::quiet_NaN());
        QVERIFY(!radio.txBufferMs().isValid());
        radio.setTxBufferMs(300.0);
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("tx_buffer_ms")), 5000);
        QCOMPARE(radio.status().value(QStringLiteral("tx_buffer_ms")).toDouble(), 300.0);
        // Changed while connected: StyXmtr reconnects by itself.
        radio.setTxBufferMs(400.0);
        QTRY_COMPARE_WITH_TIMEOUT(radio.status().value(QStringLiteral("tx_buffer_ms")).toDouble(), 400.0, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        radio.close();
    }
    QSettings().remove(QStringLiteral("tx/buffer_ms"));
    // Sample rate: only the steps, otherwise as in the configuration.
    {
        app::Radio radio(synthConfig(), {true, false, true});
        QCOMPARE(radio.configSampleRateHz(), 1'344'000.0);
        QCOMPARE(radio.sampleRateChoices().size(), 4);
        radio.setSampleRateHz(1'000'000.0);
        QVERIFY(!radio.sampleRateHz().isValid());
        radio.setSampleRateHz(2'304'000.0);
        QCOMPARE(radio.sampleRateHz().toDouble(), 2'304'000.0);
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("rate_hz")), 5000);
        QCOMPARE(radio.status().value(QStringLiteral("rate_hz")).toDouble(), 2'304'000.0);
        // Changed while connected: StyXmtr reconnects by itself.
        radio.setSampleRateHz(768'000.0);
        QTRY_COMPARE_WITH_TIMEOUT(radio.status().value(QStringLiteral("rate_hz")).toDouble(), 768'000.0, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        radio.close();
        radio.setSampleRateHz(std::numeric_limits<double>::quiet_NaN());
        QVERIFY(!radio.sampleRateHz().isValid());
    }
    QSettings().remove(QStringLiteral("rig/sample_rate_hz"));
}

// Does the full rate arrive? Measured: 80 % at 3.072 MS/s on the Pluto with a USB
// network adapter, 95 % at 1.344 MS/s with the LibreSDR.
void TstApp::linkCheckSpotsMissingSamples() {
    const auto run = [](app::LinkCheck& check, double rate, double share, double from, double until,
                        std::int64_t& samples) {
        for (double t = from; t <= until + 1e-9; t += 1.0) {
            check.feed(t, samples, rate);
            samples += static_cast<std::int64_t>(rate * share);
        }
    };
    {
        app::LinkCheck check;
        std::int64_t samples = 0;
        run(check, 3'072'000.0, 0.80, 0.0, 6.0, samples);
        QVERIFY(!check.slow()); // not 8 s yet
        run(check, 3'072'000.0, 0.80, 7.0, 12.0, samples);
        QVERIFY(check.slow());
        QVERIFY(std::abs(check.measuredHz() - 2'457'600.0) < 1.0);
        QCOMPARE(check.wantedHz(), 3'072'000.0);
        run(check, 3'072'000.0, 1.0, 13.0, 30.0, samples); // complete again
        QVERIFY(!check.slow());
    }
    {
        app::LinkCheck check;
        std::int64_t samples = 0;
        run(check, 1'344'000.0, 0.953, 0.0, 12.0, samples);
        QVERIFY(check.slow()); // the user's LibreSDR
    }
    {
        app::LinkCheck check;
        std::int64_t samples = 0;
        run(check, 1'344'000.0, 0.99, 0.0, 30.0, samples);
        QVERIFY(!check.slow()); // small clock deviation: no warning
        // Reconnected with another rate: measurement from scratch, no false alarm.
        samples = 0;
        run(check, 768'000.0, 1.0, 31.0, 34.0, samples);
        QVERIFY(!check.slow());
    }
    // The TX stream with a hold: a single iiod stall (400 ms missing) pulls the
    // window below 97 % for about ten seconds, the transmit buffer bridges it.
    // No warning, only a brief dip, reported once.
    {
        app::LinkCheck check(20.0);
        std::int64_t samples = 0;
        run(check, 768'000.0, 1.0, 0.0, 15.0, samples);
        run(check, 768'000.0, 0.6, 16.0, 16.0, samples);
        bool everSlow = false;
        for (double t = 17.0; t <= 40.0; t += 1.0) {
            check.feed(t, samples, 768'000.0);
            samples += 768'000;
            everSlow = everSlow || check.slow();
        }
        QVERIFY(!everSlow);
        const auto dip = check.takeBriefDip();
        QVERIFY(dip.has_value());
        QVERIFY(*dip < 0.97 * 768'000.0);
        QVERIFY(!check.takeBriefDip().has_value());
    }
    // A lasting shortfall still warns, but only after the hold.
    {
        app::LinkCheck check(20.0);
        std::int64_t samples = 0;
        run(check, 1'344'000.0, 0.90, 0.0, 25.0, samples);
        QVERIFY(!check.slow()); // below since 8 s, the hold has not run out yet
        run(check, 1'344'000.0, 0.90, 26.0, 30.0, samples);
        QVERIFY(check.slow());
        QVERIFY(!check.takeBriefDip().has_value());
    }
}

// Only one StyXmtr per settings folder: the second does not get the lock and wakes the
// first; another folder is independent.
void TstApp::secondStartWakesTheFirst() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    int woken = 0;
    {
        app::SingleInstance first(dir.path());
        QVERIFY(first.claim());
        connect(&first, &app::SingleInstance::activated, this, [&woken] { ++woken; });
        app::SingleInstance second(dir.path());
        QCOMPARE(second.channelName(), first.channelName());
        QVERIFY(!second.claim());
        // The wake-up call blocks; the first one answers in the event loop.
        std::atomic<bool> sent{false};
        std::thread knock([&second, &sent] { sent = second.wakeOther(3000); });
        QTRY_COMPARE_WITH_TIMEOUT(woken, 1, 5000);
        knock.join();
        QVERIFY(sent);
        QTemporaryDir other;
        app::SingleInstance elsewhere(other.path());
        QVERIFY(elsewhere.channelName() != first.channelName());
        QVERIFY(elsewhere.claim());
    }
    // The first one is gone: the lock is free again.
    app::SingleInstance again(dir.path());
    QVERIFY(again.claim());
}

namespace {
// Records the keys that get through the filter.
class KeySink : public QObject {
public:
    QStringList texts;
    bool event(QEvent* event) override {
        if (event->type() == QEvent::KeyPress) {
            texts << static_cast<QKeyEvent*>(event)->text();
            return true;
        }
        return QObject::event(event);
    }
};
} // namespace

// ^ toggles PTT, the dead accent ends up in no field (like LogRunner).
void TstApp::caretKeyTogglesPtt() {
    int toggles = 0;
    app::PttKeyFilter filter([&toggles] { ++toggles; });
    KeySink sink;
    sink.installEventFilter(&filter);
    auto press = [&sink](int key, const QString& text, bool repeat = false) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier, text, repeat);
        QCoreApplication::sendEvent(&sink, &event);
        if (!repeat) {
            QKeyEvent up(QEvent::KeyRelease, key, Qt::NoModifier, text, false);
            QCoreApplication::sendEvent(&sink, &up);
        }
    };
    // Windows as measured: one press on ^ arrives as two presses (0x5e, then 0 with scan
    // code 0x29) and two releases - that must toggle only once.
    [[maybe_unused]] auto native = [&sink](QEvent::Type type, int key, quint32 vk) { // only on Windows
        QKeyEvent event(type, key, Qt::NoModifier, 0x29, vk, 0, QStringLiteral("^"));
        QCoreApplication::sendEvent(&sink, &event);
    };
#ifdef _WIN32
    native(QEvent::KeyPress, Qt::Key_AsciiCircum, 0xdc);
    native(QEvent::KeyPress, 0, 0);
    native(QEvent::KeyRelease, 0, 0);
    native(QEvent::KeyRelease, Qt::Key_AsciiCircum, 0xdc);
    QCOMPARE(toggles, 1);
    native(QEvent::KeyPress, Qt::Key_AsciiCircum, 0xdc);
    native(QEvent::KeyPress, 0, 0);
    native(QEvent::KeyRelease, 0, 0);
    native(QEvent::KeyRelease, Qt::Key_AsciiCircum, 0xdc);
    QCOMPARE(toggles, 2);
    QVERIFY(sink.texts.isEmpty()); // no ^ in the field
    toggles = 0;
#endif
    press(Qt::Key_Dead_Circumflex, QString());
    QCOMPARE(toggles, 1);
    press(Qt::Key_Dead_Circumflex, QString(), true); // held: no second toggle
    QCOMPARE(toggles, 1);
    press(Qt::Key_A, QStringLiteral("Â")); // the keyboard puts the accent on the A
    QCOMPARE(sink.texts, QStringList{QStringLiteral("A")});
    press(Qt::Key_Dead_Circumflex, QString());
    QCOMPARE(toggles, 2);
    press(Qt::Key_AsciiCircum, QStringLiteral("^")); // accent alone: discarded
    QCOMPARE(toggles, 3);
    press(Qt::Key_X, QStringLiteral("x"));
    QCOMPARE(sink.texts, (QStringList{QStringLiteral("A"), QStringLiteral("x")}));
    // Windows raw message: every press toggles once, held does not, release frees it.
    {
        int raw = 0;
        app::PttKeyFilter rawFilter([&raw] { ++raw; });
        const quint64 down = quint64(0x29) << 16;
        const quint64 held = down | (quint64(1) << 30);
        const quint64 up = down | (quint64(1) << 30) | (quint64(1) << 31);
        QVERIFY(rawFilter.handleWindowsKey(0x0100, down, false));
        QVERIFY(rawFilter.handleWindowsKey(0x0100, held, false));
        QVERIFY(rawFilter.handleWindowsKey(0x0101, up, false));
        QCOMPARE(raw, 1);
        QVERIFY(rawFilter.handleWindowsKey(0x0100, down, false));
        QVERIFY(rawFilter.handleWindowsKey(0x0101, up, false));
        QCOMPARE(raw, 2);
        QVERIFY(!rawFilter.handleWindowsKey(0x0100, down, true));         // with Ctrl/Alt: not ours
        QVERIFY(!rawFilter.handleWindowsKey(0x0100, quint64(0x1E) << 16, false)); // a
        QCOMPARE(raw, 2);
    }
    // macOS: the NSEvent with the key's position, before the dead key.
    {
        int mac = 0;
        app::PttKeyFilter macFilter([&mac] { ++mac; });
        QVERIFY(macFilter.handleMacKey(true, 0x0A, false, false));
        QVERIFY(macFilter.handleMacKey(true, 0x0A, true, false)); // held: swallowed, no toggle
        QVERIFY(macFilter.handleMacKey(false, 0x0A, false, false));
        QCOMPARE(mac, 1);
        QVERIFY(macFilter.handleMacKey(true, 0x0A, false, false));
        QVERIFY(macFilter.handleMacKey(false, 0x0A, false, false));
        QCOMPARE(mac, 2);
        QVERIFY(!macFilter.handleMacKey(true, 0x0A, false, true)); // with Cmd/Ctrl/Option: not ours
        QVERIFY(!macFilter.handleMacKey(true, 0x32, false, false)); // the < key next to the Shift key
        QVERIFY(!macFilter.handleMacKey(true, 0x00, false, false)); // a
        QCOMPARE(mac, 2);
    }
    QVERIFY(!app::PttKeyFilter::isPttKey(QKeyEvent(QEvent::KeyPress, Qt::Key_1, Qt::NoModifier, QStringLiteral("1"))));
}

// SIGTERM and SIGINT reach the event loop instead of ending StyXmtr on the spot
// (19 Dec 2026, Pi: kill -TERM left neither "TX stumm" nor "Rig geschlossen" in the log).
void TstApp::quitSignalReachesTheEventLoop() {
#ifdef _WIN32
    // Windows: nothing caught, nothing changed.
    app::QuitSignal windows;
    QVERIFY(!windows.installed());
#else
    struct sigaction before{};
    QCOMPARE(::sigaction(SIGTERM, nullptr, &before), 0);
    {
        app::QuitSignal quit;
        QVERIFY(quit.installed());
        // Only one per process: a second one leaves the handlers of the first alone.
        app::QuitSignal second;
        QVERIFY(!second.installed());
        QSignalSpy spy(&quit, &app::QuitSignal::requested);
        QCOMPARE(::raise(SIGTERM), 0); // without the handler this would end the test run
        QTRY_COMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), SIGTERM);
        QCOMPARE(::raise(SIGINT), 0);
        QTRY_COMPARE(spy.count(), 2);
        QCOMPARE(spy.at(1).at(0).toInt(), SIGINT);
    }
    // Afterwards the previous handler applies again.
    struct sigaction after{};
    QCOMPARE(::sigaction(SIGTERM, nullptr, &after), 0);
    QVERIFY(after.sa_handler == before.sa_handler);
    // And a new one can be installed.
    app::QuitSignal again;
    QVERIFY(again.installed());
#endif
}

// On the Raspberry Pi the software renderer, unless the user chose one (19 Dec 2026,
// measured on the Pi 5: 50 instead of 58-60 % of a core at the same picture).
void TstApp::softwareRendererOnArmLinux() {
    QVERIFY(app::softwareRendererByDefault(true, false, false));
    QVERIFY(!app::softwareRendererByDefault(true, true, false));  // QT_QUICK_BACKEND set
    QVERIFY(!app::softwareRendererByDefault(true, false, true));  // QSG_RHI_BACKEND set
    QVERIFY(!app::softwareRendererByDefault(false, false, false)); // Windows, macOS, Linux on x86
}

// Speed determines how fast the waterfall runs (it used to seem to have no effect), but
// not how often the spectrum is refreshed (it should only affect the waterfall).
void TstApp::scopeSpeedChangesRate() {
    QSettings().remove(QStringLiteral("scope"));
    app::Radio radio(synthConfig(), {true, false});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::WaterfallItem waterfall;
    waterfall.setRadio(&radio);
    int sweeps = 0;
    QObject::connect(&radio, &app::Radio::sweep, &radio, [&sweeps] { ++sweeps; });
    struct Rate {
        double sweeps;
        double rows;
        QString shown;
    };
    auto rate = [&](const char* speed, double rowsPerSweep) {
        radio.setScope(QStringLiteral("scope_speed"), QString::fromLatin1(speed));
        // bound in Main.qml: fast 2, mid 1, slow 0.5
        waterfall.setProperty("rowsPerSweep", rowsPerSweep);
        const QString shown = radio.scope().value(QStringLiteral("scope_speed")).toString();
        QTest::qWait(500);
        sweeps = 0;
        const int rowsBefore = waterfall.rows();
        QTest::qWait(3000);
        return Rate{sweeps / 3.0, (waterfall.rows() - rowsBefore) / 3.0, shown};
    };
    const Rate fast = rate("fast", 2.0);
    const Rate mid = rate("mid", 1.0);
    const Rate slow = rate("slow", 0.5);
    QCOMPARE(fast.shown, QStringLiteral("fast"));
    QCOMPARE(mid.shown, QStringLiteral("mid"));
    QCOMPARE(slow.shown, QStringLiteral("slow"));
    qInfo() << "Bilder je Sekunde: schnell" << fast.sweeps << "mittel" << mid.sweeps << "langsam" << slow.sweeps;
    qInfo() << "Zeilen je Sekunde: schnell" << fast.rows << "mittel" << mid.rows << "langsam" << slow.rows;
    QVERIFY2(fast.rows > mid.rows * 1.5 && mid.rows > slow.rows * 1.5, "Speed aendert den Wasserfall nicht");
    QVERIFY2(std::abs(fast.sweeps - slow.sweeps) < 0.25 * mid.sweeps, "Speed aendert das Spektrum");
    radio.close();
    // remembered, and shown again on the next opening
    app::Radio again(synthConfig(), {true, false});
    again.open();
    QTRY_VERIFY_WITH_TIMEOUT(again.connected(), 10000);
    QCOMPARE(again.scope().value(QStringLiteral("scope_speed")).toString(), QStringLiteral("slow"));
    again.close();
    QSettings().remove(QStringLiteral("scope"));
}

// +20 dB and the EQ curve survive the restart (like LogRunner's console).
void TstApp::micEqIsRemembered() {
    QSettings().remove(QStringLiteral("mic"));
    QSettings().remove(QStringLiteral("mic_eq_presets"));
    {
        app::Transmit tx(false, true, true);
        QVERIFY(!tx.micBoost());
        QVERIFY(!tx.eqOn());
        QVERIFY(!tx.micNr());
        tx.setMicBoost(true);
        tx.setMicNr(true);
        QVERIFY2(tx.micNr(), qPrintable(tx.micNrNote()));
        QVERIFY(tx.micNrNote().isEmpty());
        tx.setEqOn(true);
        tx.setEqLowCut(133);
        tx.setEqGain(3, 4.3);
        tx.setEqGain(20, 9.0); // does not exist: nothing happens
        QCOMPARE(tx.eqGains().size(), 11);
        QCOMPARE(tx.eqGains().at(3).toDouble(), 4.5);
        QCOMPARE(tx.eqLowCut(), 133);
    }
    {
        app::Transmit tx(false, true, true);
        QVERIFY(tx.micBoost());
        QVERIFY(tx.micNr());
        tx.setMicNr(false);
        QVERIFY(!tx.micNr());
        QVERIFY(!QSettings().value(QStringLiteral("mic/nr")).toBool());
        QVERIFY(tx.eqOn());
        QCOMPARE(tx.eqLowCut(), 133);
        QCOMPARE(tx.eqGains().at(3).toDouble(), 4.5);
        // Preset: store the curve, set flat, recall it, delete it.
        QVERIFY(tx.saveEqPreset(QStringLiteral("Höhen/neu")));
        // "Flat" is built in, stands first and replaces the "Flach" button.
        QCOMPARE(tx.eqPresets(), (QStringList{QStringLiteral("Flat"), QStringLiteral("Höhen-neu")}));
        QVERIFY(tx.loadEqPreset(QStringLiteral("Flat")));
        QCOMPARE(tx.eqGains().at(3).toDouble(), 0.0);
        QCOMPARE(tx.eqLowCut(), 50);
        QVERIFY(!tx.saveEqPreset(QStringLiteral("flat"))); // cannot be overwritten
        tx.deleteEqPreset(QStringLiteral("Flat"));          // cannot be deleted
        QCOMPARE(tx.eqPresets().first(), QStringLiteral("Flat"));
        QVERIFY(tx.loadEqPreset(QStringLiteral("Höhen-neu")));
        QCOMPARE(tx.eqGains().at(3).toDouble(), 4.5);
        QCOMPARE(tx.eqLowCut(), 133);
        QVERIFY(!tx.loadEqPreset(QStringLiteral("gibt es nicht")));
        QVERIFY(!tx.saveEqPreset(QStringLiteral("   ")));
        tx.deleteEqPreset(QStringLiteral("Höhen-neu"));
        QCOMPARE(tx.eqPresets(), QStringList{QStringLiteral("Flat")});
        // Gain and VOX (everything for the next start).
        tx.setMicGainDb(12.0);
        // VOX threshold up to 0 dBFS, limited above that.
        tx.setVoxThresholdDbfs(0.0);
        QCOMPARE(tx.voxThresholdDbfs(), 0.0);
        tx.setVoxThresholdDbfs(6.0);
        QCOMPARE(tx.voxThresholdDbfs(), 0.0);
        tx.setVoxThresholdDbfs(-40.0);
        tx.setVoxDelayS(1.26);
        tx.setAntiVoxLevel(55);
        tx.setVox(true);
        QCOMPARE(tx.voxDelayS(), 1.3);
        tx.setVoxDelayS(5.0);
        QCOMPARE(tx.voxDelayS(), 2.0); // like LogRunner at most 2 s
        tx.setVoxDelayS(1.3);
    }
    {
        app::Transmit tx(false, true, true);
        QCOMPARE(tx.micGainDb(), 12.0);
        QCOMPARE(tx.voxThresholdDbfs(), -40.0);
        QCOMPARE(tx.voxDelayS(), 1.3);
        QCOMPARE(tx.antiVoxLevel(), 55);
        QVERIFY(tx.vox());
        QVERIFY(tx.antiVox());
        tx.setAntiVoxLevel(0);
        QVERIFY(!tx.antiVox());
        QVERIFY(!tx.micMuted()); // Mic Mute is a state and is not kept
    }
    // The active preset survives the restart as long as the curve matches; changed by hand
    // or deleted, none applies any more.
    {
        app::Transmit tx(false, true, true);
        tx.setEqGain(5, 3.0);
        QVERIFY(tx.saveEqPreset(QStringLiteral("Mitten")));
        QCOMPARE(tx.eqPreset(), QStringLiteral("Mitten"));
        tx.setEqOn(false); // on/off does not change the curve
        QCOMPARE(tx.eqPreset(), QStringLiteral("Mitten"));
        tx.setEqGain(5, 3.0); // the same value: stays
        QCOMPARE(tx.eqPreset(), QStringLiteral("Mitten"));
    }
    {
        app::Transmit tx(false, true, true);
        QCOMPARE(tx.eqPreset(), QStringLiteral("Mitten"));
        tx.setEqGain(5, 4.0); // by hand: no preset any more
        QVERIFY(tx.eqPreset().isEmpty());
        QVERIFY(tx.loadEqPreset(QStringLiteral("Mitten")));
        QCOMPARE(tx.eqPreset(), QStringLiteral("Mitten"));
        QCOMPARE(tx.eqGains().at(5).toDouble(), 3.0);
        tx.eqFlat();
        QCOMPARE(tx.eqPreset(), QStringLiteral("Flat"));
    }
    {
        app::Transmit tx(false, true, true);
        QCOMPARE(tx.eqPreset(), QStringLiteral("Flat"));
        QVERIFY(tx.loadEqPreset(QStringLiteral("Mitten")));
        tx.deleteEqPreset(QStringLiteral("Mitten"));
        QVERIFY(tx.eqPreset().isEmpty()); // the curve stays, the preset does not
        QCOMPARE(tx.eqGains().at(5).toDouble(), 3.0);
    }
    {
        app::Transmit tx(false, true, true);
        QVERIFY(tx.eqPreset().isEmpty());
    }
    QSettings().remove(QStringLiteral("mic"));
    QSettings().remove(QStringLiteral("mic_eq_presets"));
    QSettings().remove(QStringLiteral("vox"));
}

// Frequency, mode, receive, VFO and transmit values are back as they were after the
// restart.
void TstApp::rigSettingsAreRemembered() {
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings", "scope"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
    double wantedHz = 0.0;
    QString wantedMode;
    QVariant wantedNr;
    {
        app::Radio radio(synthConfig(), {true, false, true}); // nothing is ever keyed
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->available(), 5000);
        const QStringList modes = radio.modes();
        QVERIFY(modes.size() > 1);
        wantedMode = modes.at(0) == radio.mode() ? modes.at(1) : modes.at(0);
        if (modes.contains(QStringLiteral("LSB")) && radio.mode() != QStringLiteral("LSB")) {
            wantedMode = QStringLiteral("LSB");
        }
        radio.setMode(wantedMode);
        QCOMPARE(radio.mode(), wantedMode);
        wantedHz = std::round((radio.frequencyHz() + 12340.0) / 10.0) * 10.0;
        radio.setFrequency(wantedHz);
        QCOMPARE(radio.frequencyHz(), wantedHz);
        radio.setRx(QStringLiteral("af_gain"), 37);
        radio.setRx(QStringLiteral("af_mute"), true); // state: is not kept
        radio.setVfo(QStringLiteral("rit_offset"), 120);
        radio.transmit()->setTx(QStringLiteral("roger_peep"), QStringLiteral("quindar"));
        radio.transmit()->setTx(QStringLiteral("tx_tune_power"), 33);
        QCOMPARE(radio.errorText(), QString());
        radio.close();
    }
    {
        app::Radio radio(synthConfig(), {true, false, true});
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QCOMPARE(radio.mode(), wantedMode);
        QCOMPARE(radio.frequencyHz(), wantedHz);
        QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 37);
        QVERIFY(!radio.rx().value(QStringLiteral("af_mute")).toBool());
        QCOMPARE(radio.vfo().value(QStringLiteral("rit_offset")).toInt(), 120);
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->settings().value(QStringLiteral("roger_peep")).toString(),
                                  QStringLiteral("quindar"), 5000);
        QCOMPARE(radio.transmit()->settings().value(QStringLiteral("tx_tune_power")).toInt(), 33);
        radio.close();
    }
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings", "scope"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
}

// Bug: split and RIT off, program closed - on the next start both were on again.
// StyXmtr.ini knows no types, false came back as the text "false", and the rig took
// every non-empty text as "on". Here the values are in the settings the way the INI
// file delivers them.
void TstApp::storedSwitchesFromIniStayOff() {
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
    const auto start = [](const QString& text) {
        QSettings settings;
        for (const char* key : {"vfo_settings/split", "vfo_settings/rit", "vfo_settings/xit", "rx_settings/auto_notch",
                                "tx_settings/tx_clip_envelope", "tx_settings/tx_rx_mute"}) {
            settings.setValue(QString::fromLatin1(key), text);
        }
        settings.setValue(QStringLiteral("vfo_settings/rit_offset"), QStringLiteral("120"));
    };
    for (const bool on : {false, true}) {
        start(on ? QStringLiteral("true") : QStringLiteral("false"));
        app::Radio radio(synthConfig(), {true, false, true});
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->available(), 5000);
        QCOMPARE(radio.vfo().value(QStringLiteral("split")).toBool(), on);
        QCOMPARE(radio.vfo().value(QStringLiteral("rit")).toBool(), on);
        QCOMPARE(radio.vfo().value(QStringLiteral("xit")).toBool(), on);
        QCOMPARE(radio.vfo().value(QStringLiteral("rit_offset")).toInt(), 120); // numbers as text already worked
        QCOMPARE(radio.rx().value(QStringLiteral("auto_notch")).toBool(), on);
        QTRY_COMPARE_WITH_TIMEOUT(radio.transmit()->settings().value(QStringLiteral("tx_clip_envelope")).toBool(), on,
                                  5000);
        QCOMPARE(radio.transmit()->settings().value(QStringLiteral("tx_rx_mute")).toBool(), on);
        radio.close();
    }
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
}

// Bug: "RADE cannot be understood". When starting in a data mode, StyXmtr played the
// remembered USB values (NR, filter) over the rig's data defaults. Now: data defaults
// apply, the USB values come back on switching to USB, and what is changed in the data
// mode does not replace them.
void TstApp::dataModeKeepsItsDefaultsAfterRestart() {
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
    QSettings settings;
    settings.setValue(QStringLiteral("rx_settings/nr_mode"), QStringLiteral("omlsa"));
    settings.setValue(QStringLiteral("rx_settings/filter"), QStringLiteral("fil1"));
    settings.setValue(QStringLiteral("radio/mode"), QStringLiteral("USB-D"));
    {
        app::Radio radio(synthConfig(), {true, false, true});
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB-D"), 3000);
        QCOMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("off"));
        QCOMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil0"));
        // Adjusted in the data mode: not remembered as a USB value.
        radio.setRx(QStringLiteral("filter"), QStringLiteral("fil2"));
        QCOMPARE(QSettings().value(QStringLiteral("rx_settings/filter")).toString(), QStringLiteral("fil1"));
        radio.setMode(QStringLiteral("USB"));
        QCOMPARE(radio.rx().value(QStringLiteral("nr_mode")).toString(), QStringLiteral("omlsa"));
        QCOMPARE(radio.rx().value(QStringLiteral("filter")).toString(), QStringLiteral("fil1"));
        radio.close();
    }
    for (const char* group : {"radio", "rx_settings", "vfo_settings", "tx_settings"}) {
        QSettings().remove(QString::fromLatin1(group));
    }
}

// RADE V1 and V2 are not a default yet: whoever leaves StyXmtr in RADE starts in USB;
// an old RADE entry likewise.
void TstApp::radeIsNotRemembered() {
    QSettings().remove(QStringLiteral("radio"));
    for (const char* stored : {"RADE", "RADE2"}) {
        QSettings().setValue(QStringLiteral("radio/mode"), QString::fromLatin1(stored));
        app::Radio radio(synthConfig(), {true, false, true});
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB"), 3000);
        radio.setMode(QString::fromLatin1(stored));
        qInfo("%s: nach dem Wechsel %s", stored, qPrintable(radio.mode()));
        if (radio.mode() == QLatin1String(stored)) { // RADE built: switched, but not remembered
            radio.close();
            QCOMPARE(QSettings().value(QStringLiteral("radio/mode")).toString(), QStringLiteral("USB"));
        } else {
            radio.close();
        }
    }
    QSettings().remove(QStringLiteral("radio"));
}

// FreeDV on QO-100: RADE starts with VFO A on 10489.640 MHz without split; whoever
// leaves the DIGI segment with the VFO is back in USB.
void TstApp::radeStartsOnCallingFrequency() {
    QSettings().remove(QStringLiteral("radio"));
    QSettings().remove(QStringLiteral("rade"));
    QSettings().remove(QStringLiteral("vfo_settings"));
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB"), 3000);
    radio.setFrequency(10'489'800'000.0);
    radio.setVfo(QStringLiteral("split"), true);
    QVERIFY(radio.vfo().value(QStringLiteral("split")).toBool());
    radio.setMode(QStringLiteral("RADE"));
    if (radio.mode() != QLatin1String("RADE")) {
        radio.close();
        QSKIP("RADE ist in diesem Bau nicht dabei");
    }
    QCOMPARE(radio.frequencyHz(), app::Radio::kRadeCallingHz);
    QVERIFY(!radio.vfo().value(QStringLiteral("split")).toBool());
    QCOMPARE(radio.vfo().value(QStringLiteral("vfo")).toString(), QStringLiteral("a"));
    radio.setFrequency(10'489'600'000.0); // in the DIGI segment: stays RADE
    QCOMPARE(radio.mode(), QStringLiteral("RADE"));
    radio.setFrequency(10'489'700'000.0); // out: USB
    QCOMPARE(radio.mode(), QStringLiteral("USB"));
    // With the check box under Radio the whole NB transponder applies, only outside
    // it does it become USB.
    QVERIFY(!radio.radeWholeNb()); // off by default
    // Beacon correction: on by default, off applies without reconnecting.
    QVERIFY(!radio.mode2r2t()); // 2R2T mode off by default
    QVERIFY(radio.beaconCorrection());
    radio.setBeaconCorrection(false);
    QTRY_VERIFY(radio.beacon().contains(QStringLiteral("correction")) &&
                !radio.beacon().value(QStringLiteral("correction")).toBool());
    radio.setBeaconCorrection(true);
    QTRY_VERIFY(radio.beacon().value(QStringLiteral("correction")).toBool());
    radio.setRadeWholeNb(true);
    radio.setFrequency(10'489'800'000.0);
    radio.setMode(QStringLiteral("RADE")); // no jump to the calling frequency
    QCOMPARE(radio.mode(), QStringLiteral("RADE"));
    QCOMPARE(radio.frequencyHz(), 10'489'800'000.0);
    radio.setFrequency(10'489'700'000.0); // SSB segment: stays RADE
    QCOMPARE(radio.mode(), QStringLiteral("RADE"));
    radio.setFrequency(10'489'510'000.0);
    QCOMPARE(radio.mode(), QStringLiteral("RADE"));
    // Beyond the beacons the rig does not tune on QO-100; the way out is another band.
    radio.setFrequency(144'300'000.0);
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 144'300'000.0, 3000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB"), 3000);
    radio.setRadeWholeNb(false);
    radio.setFrequency(10'489'800'000.0); // back to QO-100
    QTRY_COMPARE_WITH_TIMEOUT(radio.frequencyHz(), 10'489'800'000.0, 3000);
    // RADE V2 jumps as well.
    radio.setMode(QStringLiteral("RADE2"));
    QCOMPARE(radio.mode(), QStringLiteral("RADE2"));
    QCOMPARE(radio.frequencyHz(), app::Radio::kRadeCallingHz);
    radio.setMode(QStringLiteral("USB"));
    radio.close();
    QSettings().remove(QStringLiteral("radio"));
    QSettings().remove(QStringLiteral("rade"));
    QSettings().remove(QStringLiteral("vfo_settings"));
}

// Data modes: when switching to USB-D, LSB-D, CW-D or CW-R-D, RIT, XIT and SQL are off;
// afterwards they may be switched on again. Receive and transmit levels are fixed dB
// values from the settings, 0 dB by default; AF and the sliders of the AF sets have no
// effect there.
void TstApp::dataModesFixedLevelsNoRitSql() {
    for (const char* group : {"radio", "vfo_settings", "rx_settings"}) {
        QSettings().remove(QLatin1String(group));
    }
    for (const char* key :
         {"audio/data_output_db", "audio/data_input_db", "audio/cw_data_output_db", "audio/cw_data_input_db"}) {
        QSettings().remove(QLatin1String(key));
    }
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(radio.mode(), QStringLiteral("USB"), 3000);
    QVERIFY(radio.audio() != nullptr && radio.transmit() != nullptr);
    QCOMPARE(radio.dataOutputDb(), 0.0); // by default
    QCOMPARE(radio.cwDataInputDb(), 0.0);
    radio.setMode(QStringLiteral("USB"));
    radio.setRx(QStringLiteral("af_gain"), 40);
    QTRY_VERIFY(std::abs(radio.audio()->volume() - dsp::volumeFactor(40.0)) < 1e-6);
    radio.setVfo(QStringLiteral("rit"), true);
    radio.setVfo(QStringLiteral("xit"), true);
    radio.setRx(QStringLiteral("squelch_on"), true);
    QTRY_VERIFY(radio.vfo().value(QStringLiteral("rit")).toBool() && radio.vfo().value(QStringLiteral("xit")).toBool());
    QTRY_VERIFY(radio.rx().value(QStringLiteral("squelch_on")).toBool());

    radio.setMode(QStringLiteral("USB-D"));
    QCOMPARE(radio.mode(), QStringLiteral("USB-D"));
    QTRY_VERIFY(!radio.vfo().value(QStringLiteral("rit")).toBool());
    QTRY_VERIFY(!radio.vfo().value(QStringLiteral("xit")).toBool());
    QTRY_VERIFY(!radio.rx().value(QStringLiteral("squelch_on")).toBool());
    QVERIFY(std::abs(radio.audio()->volume() - 1.0) < 1e-6); // 0 dB, not AF 40 %
    QVERIFY(std::abs(radio.transmit()->dataGain() - 1.0) < 1e-6);
    // AF has no effect here.
    radio.setRx(QStringLiteral("af_gain"), 10);
    QVERIFY(std::abs(radio.audio()->volume() - 1.0) < 1e-6);
    // Afterwards RIT may be switched on again.
    radio.setVfo(QStringLiteral("rit"), true);
    QTRY_VERIFY(radio.vfo().value(QStringLiteral("rit")).toBool());
    radio.setVfo(QStringLiteral("rit"), false);
    // The fixed levels take effect immediately and only in their mode.
    radio.setDataOutputDb(-6.0);
    radio.setDataInputDb(6.0);
    radio.setCwDataOutputDb(-12.0);
    radio.setCwDataInputDb(-3.0);
    QVERIFY(std::abs(radio.audio()->volume() - std::pow(10.0, -6.0 / 20.0)) < 1e-6);
    QVERIFY(std::abs(radio.transmit()->dataGain() - std::pow(10.0, 6.0 / 20.0)) < 1e-6);
    radio.setDataOutputDb(99.0); // limited
    QCOMPARE(radio.dataOutputDb(), app::Radio::kDataLevelMaxDb);
    radio.setDataOutputDb(-6.0);
    radio.setMode(QStringLiteral("CW-D"));
    QVERIFY(std::abs(radio.audio()->volume() - std::pow(10.0, -12.0 / 20.0)) < 1e-6);
    QVERIFY(std::abs(radio.transmit()->dataGain() - std::pow(10.0, -3.0 / 20.0)) < 1e-6);
    // Back in USB: AF again.
    radio.setMode(QStringLiteral("USB"));
    QTRY_VERIFY(std::abs(radio.audio()->volume() -
                         dsp::volumeFactor(radio.rx().value(QStringLiteral("af_gain")).toDouble())) < 1e-6);
    radio.close();
    for (const char* group : {"radio", "vfo_settings", "rx_settings"}) {
        QSettings().remove(QLatin1String(group));
    }
    for (const char* key :
         {"audio/data_output_db", "audio/data_input_db", "audio/cw_data_output_db", "audio/cw_data_input_db"}) {
        QSettings().remove(QLatin1String(key));
    }
}

// Bug: after releasing PTT no roger peep came. With a peep set, the rig holds PTT for
// the tone (250 ms + tail). Only on the emulated transponder (synth:), never on a
// device.
void TstApp::rogerPeepAfterRelease() {
    QSettings().remove(QStringLiteral("tx_settings"));
    QSettings().remove(QStringLiteral("radio"));
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->available(), 5000);
    radio.setMode(QStringLiteral("USB"));
    radio.transmit()->setTx(QStringLiteral("roger_peep"), QStringLiteral("quindar"));
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->ptt(), 5000);
    QTest::qWait(500);
    radio.transmit()->poll(1);
    QVERIFY(radio.transmit()->rigKeyed());
    QElapsedTimer clock;
    clock.start();
    radio.transmit()->setPtt(false);
    // The rig keeps transmitting until the peep is through.
    QTest::qWait(100);
    radio.transmit()->poll(1);
    QVERIFY2(radio.transmit()->rigKeyed(), "die PTT fiel sofort: kein Roger-Peep");
    while (radio.transmit()->rigKeyed() && clock.elapsed() < 5000) {
        QTest::qWait(20);
        radio.transmit()->poll(1);
    }
    qInfo() << "PTT fiel nach" << clock.elapsed() << "ms";
    QVERIFY(!radio.transmit()->rigKeyed());
    QVERIFY(clock.elapsed() >= 250);
    // With VOX no roger peep: PTT drops immediately.
    radio.transmit()->setVox(true);
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->ptt(), 5000);
    QTest::qWait(300);
    radio.transmit()->setPtt(false);
    QTest::qWait(100);
    radio.transmit()->poll(1);
    QVERIFY2(!radio.transmit()->rigKeyed(), "mit VOX kam ein Roger-Peep");
    radio.transmit()->setVox(false);
    QSettings().remove(QStringLiteral("vox"));
    // CW ID (19 Dec 2026): the rig keeps transmitting while the callsign goes out.
    // DL1EGL at 60 WPM: 67 dots of 20 ms = 1.34 s, then the tail.
    radio.transmit()->setCwIdSource(QStringLiteral("DL1EGL"), 60);
    radio.transmit()->setTx(QStringLiteral("roger_peep"), QStringLiteral("cw_id"));
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->ptt(), 5000);
    QTest::qWait(300);
    clock.restart();
    radio.transmit()->setPtt(false);
    QTest::qWait(1000);
    radio.transmit()->poll(1);
    QVERIFY2(radio.transmit()->rigKeyed(), "die PTT fiel vor dem Ende der CW-ID");
    while (radio.transmit()->rigKeyed() && clock.elapsed() < 8000) {
        QTest::qWait(20);
        radio.transmit()->poll(1);
    }
    qInfo() << "PTT fiel nach der CW-ID nach" << clock.elapsed() << "ms";
    QVERIFY(!radio.transmit()->rigKeyed());
    QVERIFY(clock.elapsed() >= 1340);
    // Without a callsign no CW ID: PTT drops at once.
    radio.transmit()->setCwIdSource(QString(), 60);
    radio.transmit()->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(radio.transmit()->ptt(), 5000);
    QTest::qWait(300);
    radio.transmit()->setPtt(false);
    QTest::qWait(100);
    radio.transmit()->poll(1);
    QVERIFY2(!radio.transmit()->rigKeyed(), "CW-ID ohne Rufzeichen");
    radio.close();
    QSettings().remove(QStringLiteral("tx_settings"));
    QSettings().remove(QStringLiteral("radio"));
}

// "No cable": no sound card is opened, the receive audio still reaches recording, HamDRM and TCI,
// and the PTT stays off by hand because nothing would go out.
void TstApp::dataModesWithoutCable() {
    {
        // Without the null devices of the tests: still no real sound card.
        std::atomic<int> fed{0};
        app::AudioOut out(
            [&fed](double) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                ++fed;
                return std::string(320, '\0');
            },
            false, 120, 500, app::kNoAudioDevice);
        out.start();
        QTRY_VERIFY_WITH_TIMEOUT(fed > 20, 3000);
        QCOMPARE(out.stats().device, std::string());
        out.stop();
        std::atomic<int> silent{0};
        std::atomic<bool> loud{false};
        app::AudioIn in(
            [&](const std::vector<std::int16_t>& chunk) {
                ++silent;
                if (std::any_of(chunk.begin(), chunk.end(), [](std::int16_t v) { return v != 0; })) {
                    loud = true;
                }
            },
            false, app::kNoAudioDevice);
        in.start();
        QTRY_VERIFY_WITH_TIMEOUT(silent > 5, 3000);
        QVERIFY(!loud);
        QCOMPARE(in.deviceName(), std::string());
        in.stop();
        // Plugging in and out does not concern a path without a card.
        app::AudioDevices now;
        now.playback = {"Lautsprecher (Realtek)"};
        now.capture = {"Mikrofon (Realtek)"};
        const app::AudioRouteCheck check = app::checkAudioRoute(now, app::kNoAudioDevice, true, "", app::kNoAudioDevice,
                                                                false, "");
        QVERIFY(!check.restartSpeaker && !check.reopenMic && !check.micLost);
    }
    const auto clean = [] {
        QSettings().remove(QStringLiteral("radio"));
        QSettings().remove(QStringLiteral("audio"));
    };
    clean();
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->available(), 5000);
    for (const QString& mode : {QStringLiteral("USB-D"), QStringLiteral("CW-R-D")}) {
        const bool cw = mode.startsWith(QStringLiteral("CW"));
        radio.setMode(mode);
        QVERIFY(radio.dataAudio());
        if (cw) {
            radio.setCwDataOutputDevice(radio.noDevice());
            radio.setCwDataInputDevice(radio.noDevice());
        } else {
            radio.setDataOutputDevice(radio.noDevice());
            radio.setDataInputDevice(radio.noDevice());
        }
        QVERIFY(radio.audio() != nullptr); // the audio still runs, only into no card
        QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.noDevice());
        QCOMPARE(radio.audioDevice(), QString());
        tx->setPtt(true);
        QVERIFY(!tx->ptt());
        QVERIFY2(tx->note().contains(QStringLiteral("Kein Kabel")), qPrintable(tx->note()));
        // A TCI program brings its own audio.
        QVERIFY(tx->startStream());
        QVERIFY(tx->ptt());
        tx->stopStream();
        QTRY_VERIFY_WITH_TIMEOUT(!tx->onAir(), 5000);
    }
    // Back to voice: speaker and microphone as before.
    radio.setMode(QStringLiteral("USB"));
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.outputDevice());
    tx->setPtt(true);
    QVERIFY(tx->ptt());
    tx->setPtt(false);
    QTRY_VERIFY_WITH_TIMEOUT(!tx->onAir(), 5000);
    radio.close();
    clean();
}

// USB-D/LSB-D use their own sound cards and bypass the processing. With null devices:
// the path is what is checked.
void TstApp::dataModesUseTheirOwnAudio() {
    QSettings().remove(QStringLiteral("radio"));
    QSettings().remove(QStringLiteral("audio"));
    app::Radio radio(synthConfig(), {true, false, true});
    radio.setDataOutputDevice(QStringLiteral("Datenkabel aus"));
    radio.setDataInputDevice(QStringLiteral("Datenkabel ein"));
    QVERIFY(!radio.dataAudio()); // closed: no path yet
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    radio.setMode(QStringLiteral("USB"));
    QVERIFY(!radio.dataAudio());
    QVERIFY(!radio.transmit()->dataMode());
    QVERIFY(radio.audio() != nullptr);
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.outputDevice());
    radio.setMuted(true);
    QVERIFY(radio.audio()->muted());
    radio.setMode(QStringLiteral("USB-D"));
    QVERIFY(radio.dataAudio());
    QVERIFY(radio.transmit()->dataMode());
    QVERIFY(radio.audio() != nullptr);
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Datenkabel aus"));
    QVERIFY2(!radio.audio()->muted(), "der Datenweg ist stumm");
    radio.setMode(QStringLiteral("LSB-D"));
    QVERIFY(radio.dataAudio());
    // CW-D and CW-R-D: data path with their own sound cards. Without an own choice like the
    // speaker, not like USB-D.
    radio.setMode(QStringLiteral("CW-D"));
    QVERIFY(radio.dataAudio());
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.outputDevice());
    radio.setCwDataOutputDevice(QStringLiteral("CW-Kabel aus"));
    radio.setCwDataInputDevice(QStringLiteral("CW-Kabel ein"));
    for (const QString& mode : {QStringLiteral("CW-D"), QStringLiteral("CW-R-D")}) {
        radio.setMode(mode);
        QCOMPARE(radio.mode(), mode);
        QVERIFY(radio.dataAudio());
        QVERIFY(radio.transmit()->dataMode());
        QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("CW-Kabel aus"));
        QCOMPARE(QString::fromStdString(radio.transmit()->wantedMicName()), QStringLiteral("CW-Kabel ein"));
    }
    radio.setMode(QStringLiteral("USB-D")); // data path stays on, sound cards change
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Datenkabel aus"));
    QCOMPARE(QString::fromStdString(radio.transmit()->wantedMicName()), QStringLiteral("Datenkabel ein"));
    radio.setMode(QStringLiteral("CW-R-D"));
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("CW-Kabel aus"));
    radio.setMode(QStringLiteral("CW"));
    QVERIFY(!radio.dataAudio());
    radio.setMode(QStringLiteral("LSB"));
    QVERIFY(!radio.dataAudio());
    QVERIFY(!radio.transmit()->dataMode());
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.outputDevice());
    QVERIFY(radio.audio()->muted()); // back at the speaker, muted again
    radio.setMuted(false);
    // Without own devices: data runs over speaker and microphone.
    radio.setDataOutputDevice(QString());
    radio.setDataInputDevice(QString());
    radio.setMode(QStringLiteral("USB-D"));
    QVERIFY(radio.dataAudio());
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), radio.outputDevice());
    radio.setMode(QStringLiteral("USB"));
    // Two AF sets: set 1 under the old keys, the buttons under AF switch speaker and
    // microphone together.
    QCOMPARE(radio.afSet(), 1);
    radio.setOutputDevice1(QStringLiteral("Set1 aus"));
    radio.setInputDevice1(QStringLiteral("Set1 ein"));
    radio.setOutputDevice2(QStringLiteral("Set2 aus"));
    radio.setInputDevice2(QStringLiteral("Set2 ein"));
    QCOMPARE(QSettings().value(QStringLiteral("audio/output")).toString(), QStringLiteral("Set1 aus"));
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Set1 aus"));
    QCOMPARE(QString::fromStdString(radio.transmit()->wantedMicName()), QStringLiteral("Set1 ein"));
    radio.setAfSet(2);
    QCOMPARE(radio.afSet(), 2);
    QCOMPARE(radio.outputDevice(), QStringLiteral("Set2 aus"));
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Set2 aus"));
    QCOMPARE(QString::fromStdString(radio.transmit()->wantedMicName()), QStringLiteral("Set2 ein"));
    radio.setMode(QStringLiteral("USB-D")); // data path without own cards follows the set
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Set2 aus"));
    radio.setMode(QStringLiteral("USB"));
    radio.setOutputDevice1(QStringLiteral("Set1 neu")); // inactive set: nothing is reopened
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Set2 aus"));
    radio.setAfSet(1);
    QCOMPARE(QString::fromStdString(radio.audio()->wantedDevice()), QStringLiteral("Set1 neu"));
    QCOMPARE(QString::fromStdString(radio.transmit()->wantedMicName()), QStringLiteral("Set1 ein"));
    // Audio area per AF set: set 2 starts the first time with the values of set 1, after
    // that each set has its own - also RX mute in the rig.
    QSettings().remove(QStringLiteral("af_set1"));
    QSettings().remove(QStringLiteral("af_set2"));
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(tx->available(), 5000);
    tx->setMicGainDb(5.0);
    tx->setMicBoost(true);
    tx->setMicNr(true);
    tx->setVoxThresholdDbfs(-30.0);
    tx->setEqOn(true);
    tx->setEqGain(0, 4.0);
    tx->setTx(QStringLiteral("tx_rx_mute_depth"), 70);
    radio.setRx(QStringLiteral("af_gain"), 60);
    radio.setAfSet(2);
    QCOMPARE(tx->micGainDb(), 5.0);
    QVERIFY(tx->micBoost());
    // AF per set: set 2 starts with the volume of set 1.
    QCOMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 60);
    radio.setRx(QStringLiteral("af_gain"), 140);
    tx->setMicGainDb(12.0);
    tx->setMicBoost(false);
    tx->setMicNr(false);
    tx->setVoxThresholdDbfs(-50.0);
    tx->setEqOn(false);
    tx->setEqGain(0, -6.0);
    tx->setTx(QStringLiteral("tx_rx_mute_depth"), 40);
    radio.setAfSet(1);
    QTRY_COMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 60);
    QCOMPARE(QSettings().value(QStringLiteral("rx_settings/af_gain")).toInt(), 60);
    QCOMPARE(tx->micGainDb(), 5.0);
    QVERIFY(tx->micBoost());
    QVERIFY(tx->micNr()); // Mic NR per AF set
    QCOMPARE(tx->voxThresholdDbfs(), -30.0);
    QVERIFY(tx->eqOn());
    QCOMPARE(tx->eqGains().value(0).toDouble(), 4.0);
    QTRY_COMPARE(tx->settings().value(QStringLiteral("tx_rx_mute_depth")).toInt(), 70);
    radio.setAfSet(2);
    QTRY_COMPARE(radio.rx().value(QStringLiteral("af_gain")).toInt(), 140);
    QCOMPARE(tx->micGainDb(), 12.0);
    QVERIFY(!tx->micBoost());
    QVERIFY(!tx->micNr());
    QCOMPARE(tx->voxThresholdDbfs(), -50.0);
    QVERIFY(!tx->eqOn());
    QCOMPARE(tx->eqGains().value(0).toDouble(), -6.0);
    QTRY_COMPARE(tx->settings().value(QStringLiteral("tx_rx_mute_depth")).toInt(), 40);
    radio.setAfSet(1);
    QSettings().remove(QStringLiteral("af_set1"));
    QSettings().remove(QStringLiteral("af_set2"));
    QSettings().remove(QStringLiteral("mic"));
    QSettings().remove(QStringLiteral("vox"));
    radio.close();
    QVERIFY(!radio.dataAudio());
    QSettings().remove(QStringLiteral("radio"));
    QSettings().remove(QStringLiteral("audio"));
}

// New version on GitHub: compare versions and take the highest one from the /releases
// answer together with the file for the platform.
void TstApp::updateCheckPicksNewestRelease() {
    using app::updates::compareVersions;
    QVERIFY(compareVersions(QStringLiteral("0.7.0b83"), QStringLiteral("v0.7.0b84")) < 0);
    QVERIFY(compareVersions(QStringLiteral("0.7.0b100"), QStringLiteral("0.7.0b99")) > 0);
    QCOMPARE(compareVersions(QStringLiteral("v0.7.0b83"), QStringLiteral("0.7.0b83")), 0);
    QVERIFY(compareVersions(QStringLiteral("0.7.0"), QStringLiteral("0.7.0b99")) > 0); // full version > beta
    QVERIFY(compareVersions(QStringLiteral("0.8.0b1"), QStringLiteral("0.7.0")) > 0);
    QVERIFY(compareVersions(QStringLiteral("Unsinn"), QStringLiteral("0.0.1b1")) < 0);

    const QByteArray json = R"([
      {"tag_name":"v0.7.0b90","draft":true,"html_url":"x","assets":[]},
      {"tag_name":"v0.7.0b82","draft":false,"prerelease":true,"html_url":"https://github.com/DL1EGL/StyXmtr/releases/tag/v0.7.0b82",
       "assets":[{"name":"StyXmtr-0.7.0b82-win64-setup.exe","size":3,"browser_download_url":"https://example.invalid/w",
                  "digest":"sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
                 {"name":"StyXmtr-0.7.0b82-macos-arm64.zip","size":5,"browser_download_url":"https://example.invalid/m"}]},
      {"tag_name":"v0.7.0b76","draft":false,"html_url":"y","assets":[]},
      {"tag_name":"kaputt","draft":false,"assets":[]}
    ])";
    const auto win = app::updates::pickRelease(json, QStringLiteral("-win64-setup.exe"));
    QVERIFY(win.has_value());
    QCOMPARE(win->version, QStringLiteral("0.7.0b82")); // draft b90 does not count
    QCOMPARE(win->assetName, QStringLiteral("StyXmtr-0.7.0b82-win64-setup.exe"));
    QCOMPARE(win->assetSize, qint64(3));
    QCOMPARE(win->sha256, QCryptographicHash::hash("abc", QCryptographicHash::Sha256));
    const auto mac = app::updates::pickRelease(json, QStringLiteral("-macos-arm64.zip"));
    QVERIFY(mac && mac->assetUrl == QStringLiteral("https://example.invalid/m") && mac->sha256.isEmpty());
    const auto none = app::updates::pickRelease(json, QStringLiteral("-linux-arm64.tar.gz"));
    QVERIFY(none && none->assetName.isEmpty());
    const auto noneX64 = app::updates::pickRelease(json, QStringLiteral("-linux-x64.tar.gz"));
    QVERIFY(noneX64 && noneX64->assetName.isEmpty());
    QVERIFY(!app::updates::pickRelease("{}", QStringLiteral("x")).has_value());
    // Linux x64 with and without its own Qt: each takes its own kind of archive.
    const QByteArray linuxJson = R"([{"tag_name":"v0.8.0b40","draft":false,"html_url":"z","assets":[
      {"name":"StyXmtr-0.8.0b40-linux-x64-qt.tar.gz","size":7,"browser_download_url":"https://example.invalid/q"},
      {"name":"StyXmtr-0.8.0b40-linux-x64.tar.gz","size":2,"browser_download_url":"https://example.invalid/s"}]}])";
    const auto system = app::updates::pickRelease(linuxJson, QStringLiteral("-linux-x64.tar.gz"));
    QVERIFY(system && system->assetName == QStringLiteral("StyXmtr-0.8.0b40-linux-x64.tar.gz"));
    const auto ownQt = app::updates::pickRelease(linuxJson, QStringLiteral("-linux-x64-qt.tar.gz"));
    QVERIFY(ownQt && ownQt->assetName == QStringLiteral("StyXmtr-0.8.0b40-linux-x64-qt.tar.gz"));

    // Newer than the own version: available; equally old: not.
    app::UpdateCheck check;
    check.setCurrentVersion(QStringLiteral("0.7.0b82"));
    QVERIFY(!check.state().value(QStringLiteral("available")).toBool());

    // Against the real GitHub only on request (STYXMTR_LIVE_UPDATE=1): check, download,
    // checksum, file removed again afterwards.
    if (!qEnvironmentVariableIsSet("STYXMTR_LIVE_UPDATE"))
        return;
    check.setCurrentVersion(QStringLiteral("0.7.0b1"));
    check.check();
    QTRY_VERIFY_WITH_TIMEOUT(!check.state().value(QStringLiteral("checking")).toBool(), 20000);
    QVariantMap s = check.state();
    QVERIFY2(s.value(QStringLiteral("error")).toString().isEmpty(),
             qPrintable(s.value(QStringLiteral("error_detail")).toString()));
    QVERIFY(s.value(QStringLiteral("available")).toBool());
    QVERIFY(s.value(QStringLiteral("asset_name")).toString().endsWith(app::updates::platformSuffix()));
    qInfo() << "GitHub:" << s.value(QStringLiteral("latest")) << s.value(QStringLiteral("asset_name"))
            << s.value(QStringLiteral("asset_size"));
    // If the file is already in the download folder, it belongs to the user: do not touch.
    const QString existing = QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation))
                                 .filePath(s.value(QStringLiteral("asset_name")).toString());
    if (QFile::exists(existing))
        QSKIP("Datei liegt schon im Download-Ordner");
    check.download();
    QTRY_VERIFY_WITH_TIMEOUT(!check.state().value(QStringLiteral("downloading")).toBool(), 300000);
    s = check.state();
    QVERIFY2(s.value(QStringLiteral("error")).toString().isEmpty(),
             qPrintable(s.value(QStringLiteral("error")).toString()));
    const QString saved = s.value(QStringLiteral("saved_path")).toString();
    QVERIFY(QFileInfo(saved).size() == s.value(QStringLiteral("asset_size")).toLongLong());
    qInfo() << "Gespeichert:" << saved;
    QFile::remove(saved);
}

// First setup: maximum power 0 dBm, transmit buffer 300 ms, sample rate 0.768 MS/s.
// Only once: a field cleared afterwards stays empty, and what is already remembered
// stays as it is.
void TstApp::firstRunDefaults() {
    const QStringList keys = {QStringLiteral("setup/first_run_defaults"), QStringLiteral("tx/power_max_dbm"),
                              QStringLiteral("tx/buffer_ms"), QStringLiteral("rig/sample_rate_hz")};
    for (const QString& key : keys)
        QSettings().remove(key);
    QSettings().setValue(QStringLiteral("tx/buffer_ms"), 200.0); // already remembered
    {
        app::Radio radio(synthConfig(), {true, false, true});
        QCOMPARE(radio.powerMaxDbm().toDouble(), 0.0); // previously -12
        QCOMPARE(radio.txBufferMs().toDouble(), 200.0);
        QCOMPARE(radio.sampleRateHz().toDouble(), 768'000.0);
        radio.setPowerMaxDbm(std::numeric_limits<double>::quiet_NaN());
    }
    {
        app::Radio radio(synthConfig(), {true, false, true});
        QVERIFY(!radio.powerMaxDbm().isValid()); // not set a second time
    }
    QSettings().remove(QStringLiteral("tx/buffer_ms"));
    QSettings().remove(QStringLiteral("rig/sample_rate_hz"));
    {
        QSettings().remove(QStringLiteral("setup/first_run_defaults"));
        app::Radio radio(synthConfig(), {true, false, true});
        QCOMPARE(radio.txBufferMs().toDouble(), 300.0);
    }
    for (const QString& key : keys.mid(1))
        QSettings().remove(key);
    QSettings().setValue(QStringLiteral("setup/first_run_defaults"), true);
}

// The messages after "Übernehmen" of a registration key come from C++ (licensing.cpp,
// Radio::installKey) and reach the user translated: the contexts in the .qm files must
// be the ones the program asks with.
void TstApp::keyMessagesAreTranslated() {
    QTranslator english;
    QVERIFY(english.load(QStringLiteral(":/i18n/styxmtr_en.qm")));
    QCOMPARE(english.translate("licensing", "Der Schlüssel ist beschädigt."), QStringLiteral("The key is damaged."));
    QCOMPARE(english.translate("licensing", "Die Unterschrift des Schlüssels ist ungültig."),
             QStringLiteral("The key’s signature is not valid."));
    QCOMPARE(english.translate(styxmtr::app::Radio::staticMetaObject.className(), "Der Schlüssel gilt hier nicht."),
             QStringLiteral("The key is not valid here."));
    // A real wrong key: the German text from licensing.cpp is the source text.
    try {
        styxmtr::licensing::parseKey("PT1-kaputt.!!");
        QFAIL("no exception");
    } catch (const styxmtr::licensing::InvalidKey& error) {
        QVERIFY2(!english.translate("licensing", error.what()).isEmpty(), error.what());
    }
}
