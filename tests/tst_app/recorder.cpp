// tst_app: Recording of audio and I/Q.
#include "tst_app.h"

// Recording: Record records the receive audio, raises it like LogRunner to -1 dBFS and
// stores it under date, UTC time and frequency; Play transmits it with PTT like the
// voice keyer.
// Recording, row I/Q: record and play back on the emulated transponder.
// While transmitting, Recording also records the microphone: 16 kHz brought to 48 kHz
// and added to the receive audio without anything being lost.
void TstApp::recorderMixesTheMicrophone() {
    QTemporaryDir dir;
    app::Recorder recorder;
    recorder.setFolder(dir.path());
    recorder.setFormat(QStringLiteral("wav"));
    recorder.feedMic(std::vector<float>(320, 0.5f)); // without recording: nothing
    recorder.toggleRecord();
    QVERIFY(recorder.recordingNow());
    const std::string silence(2 * 480, '\0'); // 10 ms of receive audio, silent
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    std::size_t micValues = 0;
    for (int chunk = 0; chunk < 100; ++chunk) { // 2 s of receive audio, the first 0.4 s transmitted
        if (chunk < 20) {
            std::vector<float> tone(320);
            for (float& v : tone) {
                v = float(0.5 * std::sin(kTwoPi * 1000.0 * double(micValues++) / 16'000.0));
            }
            recorder.feedMic(tone);
        }
        recorder.feed(silence);
        recorder.feed(silence);
        QTest::qWait(chunk % 10 == 0 ? 15 : 0); // the writer thread takes it in several bites
    }
    recorder.toggleRecord();
    QTRY_VERIFY_WITH_TIMEOUT(
        recorder.state().value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Gespeichert")), 5000);
    const QString file = recorder.state().value(QStringLiteral("file_path")).toString();
    app::audiofile::Reader reader;
    QCOMPARE(QString::fromStdString(reader.open(file.toStdU16String(), 48'000)), QString());
    std::vector<std::int16_t> values(2 * 96'000);
    values.resize(reader.read(values.data(), values.size()));
    QCOMPARE(values.size(), std::size_t(96'000)); // as long as the receive audio
    int loud = 0;
    int peak = 0;
    for (const std::int16_t v : values) {
        loud += std::abs(int(v)) > 8000 ? 1 : 0;
        peak = std::max(peak, std::abs(int(v)));
    }
    // 0.4 s of tone at 0.5: a good half of the values lies above 8000.
    QVERIFY2(loud > 9'000 && loud < 14'000, qPrintable(QString::number(loud)));
    QVERIFY2(peak > 15'500 && peak < 17'500, qPrintable(QString::number(peak)));
}

void TstApp::iqRecorderRecordsAndPlays() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings().remove(QStringLiteral("recording"));
    app::Radio radio(synthConfig(), {true, false, true});
    app::IqRecorder* iq = radio.iqRecorder();
    QVERIFY(iq != nullptr);
    QVERIFY(!iq->state().value(QStringLiteral("available")).toBool());
    radio.recorder()->setFolder(dir.path());
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(iq->state().value(QStringLiteral("available")).toBool(), 3000);

    // Playing without a recording says what is missing.
    iq->play();
    QVERIFY(iq->state().value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Noch keine")));

    iq->setBits(16);
    iq->setSplitMb(0);
    iq->toggleRecord();
    QTRY_VERIFY_WITH_TIMEOUT(iq->state().value(QStringLiteral("recording")).toBool(), 2000);
    QTest::qWait(800);
    QVERIFY(iq->state().value(QStringLiteral("size")).toString().endsWith(QStringLiteral("MB")));
    iq->toggleRecord();
    QTRY_VERIFY_WITH_TIMEOUT(!iq->state().value(QStringLiteral("recording")).toBool(), 3000);
    const QStringList files = QDir(dir.path()).entryList({QStringLiteral("*_IQ.wav")}, QDir::Files);
    QCOMPARE(files.size(), 1);
    QVERIFY2(
        QRegularExpression(QStringLiteral(R"(^\d{8}_\d{6}UTC_[\d.]+kHz_IQ\.wav$)")).match(files.first()).hasMatch(),
        qPrintable(files.first()));
    QCOMPARE(iq->state().value(QStringLiteral("target")).toString(), files.first());

    // Playing: the frequency stays, transmitting is locked, the end comes by itself.
    const double before = radio.frequencyHz();
    iq->play();
    QTRY_VERIFY_WITH_TIMEOUT(iq->state().value(QStringLiteral("playing")).toBool(), 2000);
    QVERIFY(iq->state().value(QStringLiteral("length_s")).toDouble() > 0.5);
    QCOMPARE(radio.frequencyHz(), before);
    QTRY_VERIFY_WITH_TIMEOUT(!iq->state().value(QStringLiteral("playing")).toBool(), 5000);
    QCOMPARE(iq->state().value(QStringLiteral("note")).toString(), QStringLiteral("Wiedergabe zu Ende"));

    // A selected file, ended early with a second click.
    iq->choose(QUrl::fromLocalFile(dir.filePath(files.first())));
    QVERIFY(iq->state().value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Gewählt")));
    iq->play();
    QTRY_VERIFY_WITH_TIMEOUT(iq->state().value(QStringLiteral("playing")).toBool(), 2000);
    iq->play();
    QTRY_VERIFY_WITH_TIMEOUT(!iq->state().value(QStringLiteral("playing")).toBool(), 2000);

    radio.close();
    QTRY_VERIFY_WITH_TIMEOUT(!iq->state().value(QStringLiteral("available")).toBool(), 2000);
    QSettings().remove(QStringLiteral("recording"));
}

void TstApp::recorderRecordsAndPlays() {
    // File name: date and time in UTC, frequency in kHz (to 10 Hz).
    const QDateTime when(QDate(2026, 11, 25), QTime(7, 12, 30), QTimeZone::UTC);
    QCOMPARE(app::Recorder::baseName(when, 10'489'750'010.0), QStringLiteral("20261125_071230UTC_10489750.01kHz"));
    QCOMPARE(app::Recorder::baseName(when, 144'300'000.0), QStringLiteral("20261125_071230UTC_144300kHz"));
    QCOMPARE(app::audiofile::gainForPeak(0), 0.0);
    QCOMPARE(app::audiofile::gainForPeak(32767), 0.0);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings().remove(QStringLiteral("recording"));
    app::Recorder recorder;
    recorder.setFolder(dir.path());
    recorder.setFormat(QStringLiteral("wav"));
    recorder.setFrequencySource([] { return 10'489'750'000.0; });
    std::string allowed;
    recorder.setPlayCheck([&allowed] { return allowed; });

    // One second of 1 kHz at -20 dBFS, in chunks as from the rig.
    const auto tone = [](int rate, double seconds, double amplitude) {
        std::string pcm;
        for (int i = 0; i < int(rate * seconds); ++i) {
            const auto v = std::int16_t(
                std::lround(amplitude * 32767.0 * std::sin(2.0 * std::numbers::pi * 1000.0 * i / rate)));
            pcm.push_back(char(v & 0xFF));
            pcm.push_back(char((std::uint16_t(v) >> 8) & 0xFF));
        }
        return pcm;
    };
    const auto recordOnce = [&]() -> QString {
        recorder.toggleRecord();
        if (!recorder.state().value(QStringLiteral("recording")).toBool()) {
            return {};
        }
        const std::string pcm = tone(48'000, 1.0, 0.1);
        for (std::size_t at = 0; at < pcm.size(); at += 1920) {
            recorder.feed(pcm.substr(at, 1920));
        }
        recorder.toggleRecord();
        for (int i = 0; i < 200; ++i) {
            const QVariantMap st = recorder.state();
            if (!st.value(QStringLiteral("saving")).toBool() &&
                st.value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Gespeichert"))) {
                return st.value(QStringLiteral("file_path")).toString();
            }
            QTest::qWait(50);
        }
        return {};
    };

    const QString wav = recordOnce();
    QVERIFY2(QRegularExpression(QStringLiteral(R"(^\d{8}_\d{6}UTC_10489750kHz\.wav$)"))
                 .match(QFileInfo(wav).fileName())
                 .hasMatch(),
             qPrintable(wav));
    QVERIFY(QDir(dir.path()).entryList({QStringLiteral("*.part.wav")}, QDir::Files).isEmpty());
    {
        app::audiofile::Reader reader;
        QCOMPARE(QString::fromStdString(reader.open(std::filesystem::path(wav.toStdU16String()), 48'000)), QString());
        QCOMPARE(reader.length(), std::uint64_t(48'000));
        std::vector<std::int16_t> values(48'000);
        QCOMPARE(reader.read(values.data(), values.size()), std::size_t(48'000));
        int peak = 0;
        for (std::int16_t v : values) {
            peak = std::max(peak, std::abs(int(v)));
        }
        // As it came: -20 dBFS stays -20 dBFS, nothing raised.
        QVERIFY2(peak >= 3270 && peak <= 3280, qPrintable(QString::number(peak)));
    }

    if (recorder.mp3Available()) {
        recorder.setFormat(QStringLiteral("mp3"));
        QTest::qWait(1100); // new second, new name
        const QString mp3 = recordOnce();
        QVERIFY2(mp3.endsWith(QStringLiteral(".mp3")), qPrintable(mp3));
        app::audiofile::Reader reader;
        QCOMPARE(QString::fromStdString(reader.open(std::filesystem::path(mp3.toStdU16String()), 16'000)), QString());
        std::vector<std::int16_t> values(40'000);
        const std::size_t got = reader.read(values.data(), values.size());
        QVERIFY2(got > 15'500 && got < 17'500, qPrintable(QString::number(got)));
        recorder.setFormat(QStringLiteral("wav"));
    } else {
        qWarning("LAME fehlt hier - MP3 nicht geprueft");
    }

    // Play: PTT on, the recording instead of the microphone, PTT off after the end.
    recorder.choose(QUrl::fromLocalFile(wav));
    allowed = "gesperrt";
    recorder.play();
    QVERIFY(!recorder.playing());
    QCOMPARE(recorder.state().value(QStringLiteral("note")).toString(), QStringLiteral("gesperrt"));
    allowed.clear();
    recorder.play();
    QVERIFY(recorder.playing());
    app::VoiceKeyer::Ptt ptt = app::VoiceKeyer::Ptt::Keep;
    auto chunk = recorder.step(320, ptt);
    QVERIFY(chunk && chunk->size() == 320);
    QVERIFY(ptt == app::VoiceKeyer::Ptt::On);
    std::size_t sent = 320;
    int offs = 0;
    for (int i = 0; i < 200 && recorder.playing(); ++i) {
        chunk = recorder.step(320, ptt);
        sent += 320;
        offs += ptt == app::VoiceKeyer::Ptt::Off ? 1 : 0;
        QVERIFY(ptt != app::VoiceKeyer::Ptt::On);
    }
    QVERIFY(!recorder.playing());
    QCOMPARE(offs, 1);
    // One second at 16 kHz and the tail of 0.4 s.
    QVERIFY2(sent >= 16'000 + 6'400 && sent <= 16'000 + 6'400 + 640, qPrintable(QString::number(sent)));

    // A second click aborts: PTT off in the next tick, no more audio.
    recorder.play();
    recorder.step(320, ptt);
    recorder.play();
    QVERIFY(!recorder.step(320, ptt));
    QVERIFY(ptt == app::VoiceKeyer::Ptt::Off);
    QVERIFY(!recorder.playing());
    // Own keying aborts without touching PTT.
    recorder.play();
    recorder.step(320, ptt);
    recorder.cancelPlayback();
    QVERIFY(!recorder.step(320, ptt));
    QVERIFY(ptt == app::VoiceKeyer::Ptt::Keep);
    QSettings().remove(QStringLiteral("recording"));
}
