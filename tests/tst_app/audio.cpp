// tst_app: Voice keyer, microphone, transmit panel and the audio output.
#include "tst_app.h"

#include <map>

// Save text of the transcription: the file is made at the first line, in the
// folder, named like a recording, and every line follows at once.
void TstApp::transcriptFileNamedLikeARecording() {
    QTemporaryDir dir;
    const QString folder = dir.filePath(QStringLiteral("Aufnahmen"));
    const QDateTime utc(QDate(2026, 12, 13), QTime(9, 26, 8), QTimeZone::UTC);
    app::TranscriptFile file;
    QVERIFY(!file.open());
    QCOMPARE(file.write(folder, utc, 10'489'850'000.0, QStringLiteral("fr"), QStringLiteral("Ok, ici F5DMD.")),
             QString());
    QVERIFY(file.open());
    QCOMPARE(QFileInfo(file.path()).fileName(), QStringLiteral("20261213_092608UTC_10489850kHz.txt"));
    QCOMPARE(file.write(folder, utc.addSecs(65), 10'489'850'000.0, QStringLiteral("de"), QStringLiteral("Grüße")),
             QString());
    // A translation in the line below, under the text, with its language.
    QCOMPARE(file.write(folder, utc.addSecs(70), 10'489'850'000.0, QStringLiteral("fr"), QStringLiteral("Merci."),
                        QStringLiteral("de"), QStringLiteral("Danke.")),
             QString());
    const QString path = file.path();
    file.close();
    QFile written(path);
    QVERIFY(written.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(written.readAll()),
             QStringLiteral("09:26:08  10489850.00 kHz  FR  Ok, ici F5DMD.\n09:27:13  10489850.00 kHz  DE  Grüße\n"
                            "09:27:18  10489850.00 kHz  FR  Merci.\n"
                            "                           DE  Danke.\n"));
    // A folder that cannot be made gives a reason and no file.
    app::TranscriptFile bad;
    QVERIFY(!bad.write(QString(), utc, 0.0, QStringLiteral("de"), QStringLiteral("x")).isEmpty());
    QVERIFY(!bad.open());
}

namespace {

// A small HTTP server for the downloads: path -> (status, body).
class FileServer : public QTcpServer {
public:
    std::map<QString, std::pair<int, QByteArray>> files;
    FileServer() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* s = nextPendingConnection()) {
                connect(s, &QTcpSocket::readyRead, s, [this, s] {
                    const QByteArray head = s->readAll();
                    const QString path = QString::fromLatin1(head.split(' ').value(1));
                    const auto it = files.find(path);
                    const int status = it == files.end() ? 404 : it->second.first;
                    const QByteArray body = it == files.end() ? QByteArray("nope") : it->second.second;
                    s->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: " +
                             QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    s->disconnectFromHost();
                });
            }
        });
    }
    QUrl url(const QString& path) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(serverPort()).arg(path));
    }
};

app::ModelDownload::File fileFor(const FileServer& server, const QString& path, const QByteArray& content) {
    return {path, server.url(QLatin1Char('/') + path), content.size(),
            QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex()};
}

} // namespace

// The catalog names every model with size and checksum; a download writes a file
// only when both are right, and a broken or missing one leaves nothing behind.
void TstApp::modelDownloadChecksEveryFile() {
    const QList<app::ModelDownload::Pack> packs = app::ModelDownload::catalog();
    QStringList ids;
    for (const auto& p : packs) {
        ids << p.id;
        QVERIFY(!p.files.isEmpty());
        for (const auto& f : p.files) {
            QVERIFY2(f.size > 0 && f.sha256.size() == 64 && f.url.scheme() == QLatin1String("https"),
                     qPrintable(f.path));
        }
    }
    QCOMPARE(ids, (QStringList{"turbo", "small", "translate-de", "translate-en"}));
    QCOMPARE(app::ModelDownload::hosts(app::ModelDownload::pack(QStringLiteral("turbo")).files),
             QStringLiteral("huggingface.co"));
    QCOMPARE(app::ModelDownload::hosts(app::ModelDownload::pack(QStringLiteral("translate-de")).files),
             QStringLiteral("github.com"));

    FileServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    const QByteArray good = QByteArray("model ").repeated(5000);
    server.files[QStringLiteral("/opus-mt/xx-yy/a.onnx")] = {200, good};
    server.files[QStringLiteral("/b.bin")] = {200, good};
    QTemporaryDir dir;
    app::ModelDownload download;
    QSignalSpy finished(&download, &app::ModelDownload::finished);

    // Right: the file is there under its name, the folders are made.
    app::ModelDownload::Pack pack{QStringLiteral("t"), {fileFor(server, QStringLiteral("opus-mt/xx-yy/a.onnx"), good)}};
    QCOMPARE(app::ModelDownload::missing(pack, {dir.path()}).size(), 1);
    download.start(dir.path(), pack.files);
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.last().first().toBool(), true);
    QFile saved(dir.filePath(QStringLiteral("opus-mt/xx-yy/a.onnx")));
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), good);
    QCOMPARE(app::ModelDownload::missing(pack, {dir.path()}).size(), 0);
    QCOMPARE(download.doneBytes(), qint64(good.size()));

    // Wrong checksum: an error, and neither the file nor a .part.
    app::ModelDownload::File bad = fileFor(server, QStringLiteral("b.bin"), good);
    bad.sha256 = QByteArray(64, 'a');
    download.start(dir.path(), {bad});
    QTRY_COMPARE(finished.size(), 2);
    QCOMPARE(finished.last().first().toBool(), false);
    QVERIFY2(download.error().contains(QStringLiteral("beschädigt")), qPrintable(download.error()));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("b.bin"))));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("b.bin.part"))));

    // Not on the server: the HTTP status as the reason.
    download.start(dir.path(), {fileFor(server, QStringLiteral("c.bin"), good)});
    QTRY_COMPARE(finished.size(), 3);
    QVERIFY2(download.error().contains(QStringLiteral("404")), qPrintable(download.error()));
    QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("c.bin.part"))));
}

// Against the real sources, only with STYXMTR_LIVE_DOWNLOAD=1: one small file
// from Hugging Face and one from the GitHub release, both behind redirects.
void TstApp::modelDownloadLive() {
    if (qgetenv("STYXMTR_LIVE_DOWNLOAD") != "1") {
        QSKIP("nur mit STYXMTR_LIVE_DOWNLOAD=1 (geht ins Netz)");
    }
    QList<app::ModelDownload::File> files;
    for (const auto& f : app::ModelDownload::pack(QStringLiteral("small")).files) {
        if (f.path.contains(QStringLiteral("silero"))) {
            files << f;
        }
    }
    for (const auto& f : app::ModelDownload::pack(QStringLiteral("translate-de")).files) {
        if (f.path == QLatin1String("opus-mt/fr-de/model.json")) {
            files << f;
        }
    }
    QCOMPARE(files.size(), 2);
    QTemporaryDir dir;
    app::ModelDownload download;
    QSignalSpy finished(&download, &app::ModelDownload::finished);
    download.start(dir.path(), files);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 120000);
    QVERIFY2(finished.last().first().toBool(), qPrintable(download.error()));
    QCOMPARE(app::ModelDownload::missing({QStringLiteral("x"), files}, {dir.path()}).size(), 0);
}

// Recording, transmitting, tail and repeat with pause - in the rhythm of the
// microphone chunks.
void TstApp::voiceKeyerRecordsAndSends() {
    QTemporaryDir dir;
    app::VoiceKeyer keyer(std::filesystem::path(dir.path().toStdWString()));
    std::vector<std::int16_t> tone(app::AudioIn::kChunk);
    for (std::size_t i = 0; i < tone.size(); ++i) {
        tone[i] = std::int16_t(10'000.0 * std::sin(2.0 * std::numbers::pi * 700.0 * double(i) / 16'000.0));
    }
    app::VoiceKeyer::Ptt ptt = app::VoiceKeyer::Ptt::Keep;
    // Too short is not stored.
    QVERIFY(keyer.record(1).empty());
    for (int i = 0; i < 5; ++i) {
        keyer.step(tone, ptt);
    }
    QVERIFY(keyer.record(1).empty());
    QVERIFY(!keyer.state().slots[0].filled);
    // 0.6 s into M1.
    QVERIFY(keyer.record(1).empty());
    for (int i = 0; i < 30; ++i) {
        QVERIFY(!keyer.step(tone, ptt).has_value()); // nothing is replaced during recording
    }
    QVERIFY(keyer.record(1).empty());
    QVERIFY(keyer.state().slots[0].filled);
    QCOMPARE(keyer.state().slots[0].seconds, 0.6);
    const auto stored = app::VoiceKeyer::readWav(std::filesystem::path(dir.path().toStdWString()) / "m1.wav");
    QVERIFY(stored.has_value());
    QCOMPARE(stored->size(), std::size_t(9600));
    QVERIFY(std::equal(tone.begin(), tone.end(), stored->begin()));
    // A file in another format (here 48 kHz stereo) is empty in the list and when playing.
    {
        std::string foreign = "RIFF";
        const auto put = [&foreign](std::uint32_t v, int bytes) {
            for (int i = 0; i < bytes; ++i) {
                foreign += char((v >> (8 * i)) & 0xff);
            }
        };
        put(36 + 4000, 4);
        foreign += "WAVEfmt ";
        put(16, 4);
        put(1, 2);
        put(2, 2);
        put(48'000, 4);
        put(48'000 * 4, 4);
        put(4, 2);
        put(16, 2);
        foreign += "data";
        put(4000, 4);
        foreign.append(4000, '\0');
        QFile file(dir.filePath(QStringLiteral("m4.wav")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(foreign.data(), qint64(foreign.size()));
    }
    QVERIFY(!keyer.state().slots[3].filled);
    QCOMPARE(keyer.state().slots[3].seconds, 0.0);
    QVERIFY(!keyer.play(4).empty());
    // Taking over the old folder: once, only as long as the new one does not exist,
    // and the old one stays.
    {
        QTemporaryDir other;
        const std::filesystem::path from(dir.path().toStdWString());
        const std::filesystem::path to = std::filesystem::path(other.path().toStdWString()) / "voicekeyer";
        QCOMPARE(app::VoiceKeyer::takeOver(from, to), 2); // m1.wav, m4.wav
        QVERIFY(app::VoiceKeyer::readWav(to / "m1.wav") == stored);
        QVERIFY(std::filesystem::exists(from / "m1.wav"));
        QCOMPARE(app::VoiceKeyer::takeOver(from, to), -1);
        QCOMPARE(app::VoiceKeyer::takeOver(from / "missing", to / "elsewhere"), -1);
    }
    // An empty memory and another memory while transmitting are rejected.
    QVERIFY(!keyer.play(3).empty());
    QVERIFY(keyer.play(1).empty());
    QVERIFY(!keyer.play(2).empty());
    // Transmit: first PTT on and the recording instead of the microphone.
    const std::vector<std::int16_t> silence(app::AudioIn::kChunk, 0);
    auto out = keyer.step(silence, ptt);
    QVERIFY(out.has_value());
    QCOMPARE(int(ptt), int(app::VoiceKeyer::Ptt::On));
    QVERIFY(*out == tone);
    int chunks = 1;
    while (keyer.active() && chunks < 200) {
        keyer.step(silence, ptt);
        ++chunks;
        if (ptt == app::VoiceKeyer::Ptt::Off) {
            break;
        }
    }
    // 30 chunks of recording and 0.4 s tail (20 chunks).
    QCOMPARE(chunks, 50);
    QCOMPARE(int(ptt), int(app::VoiceKeyer::Ptt::Off));
    QVERIFY(!keyer.active());
    // Repeat with 1 s pause: receive during the pause, then transmit again.
    keyer.setOptions(true, 1.0);
    QVERIFY(keyer.play(1).empty());
    int offAt = -1;
    int onAgainAt = -1;
    for (int i = 0; i < 200 && onAgainAt < 0; ++i) {
        keyer.step(silence, ptt);
        if (ptt == app::VoiceKeyer::Ptt::Off) {
            offAt = i;
        } else if (ptt == app::VoiceKeyer::Ptt::On && offAt >= 0) {
            onAgainAt = i;
        }
    }
    QCOMPARE(onAgainAt - offAt, 50); // 1 s = 50 chunks
    QCOMPARE(keyer.state().phase, std::string("tx"));
    QVERIFY(keyer.play(1).empty()); // one more click aborts
    QVERIFY(!keyer.active());
    // The settings survive a restart.
    app::VoiceKeyer again(std::filesystem::path(dir.path().toStdWString()));
    QVERIFY(again.state().repeat);
    QCOMPARE(again.state().pauseS, 1.0);
}

// Windows renumbers USB devices when they reappear (reported by OH8EJW).
void TstApp::micNameIgnoresWindowsNumber() {
    QCOMPARE(app::withoutWindowsNumber("Line (3- ZOOM L6max Audio)"), std::string("Line (ZOOM L6max Audio)"));
    QCOMPARE(app::withoutWindowsNumber("Headset Microphone (2- microHAM CODEC)"),
             std::string("Headset Microphone (microHAM CODEC)"));
    QCOMPARE(app::withoutWindowsNumber("Line (ZOOM L6max Audio)"), std::string("Line (ZOOM L6max Audio)"));
    QCOMPARE(app::withoutWindowsNumber("Mic (12 Kanal)"), std::string("Mic (12 Kanal)"));
    QCOMPARE(app::withoutWindowsNumber("USB Audio"), std::string("USB Audio"));
}

// Sound cards plugged in or out while running (16 Dec 2026): the lists follow,
// the status bar says so, a lost microphone releases the PTT, and the paths
// reopen when the chosen device is back.
void TstApp::audioDevicesFollowPlugging() {
    {
        app::AudioDevices now;
        now.playback = {"Lautsprecher (Realtek)", "Line (3- ZOOM L6max Audio)"};
        now.capture = {"Mikrofon (Realtek)", "Line (3- ZOOM L6max Audio)"};
        // The open, chosen card is gone: speaker to the system default, microphone lost.
        app::AudioRouteCheck check = app::checkAudioRoute(now, "Line (USB CODEC)", true, "Line (USB CODEC)",
                                                          "Line (USB CODEC)", true, "Line (USB CODEC)");
        QVERIFY(check.restartSpeaker);
        QVERIFY(check.micLost);
        QVERIFY(check.reopenMic);
        // The chosen card is back, renumbered by Windows: both return to it.
        check = app::checkAudioRoute(now, "Line (ZOOM L6max Audio)", true, "Lautsprecher (Realtek)",
                                     "Line (ZOOM L6max Audio)", false, "");
        QVERIFY(check.restartSpeaker);
        QVERIFY(check.reopenMic);
        QVERIFY(!check.micLost);
        // Nothing open has changed: nothing happens.
        check = app::checkAudioRoute(now, "", true, "Lautsprecher (Realtek)", "", true, "Mikrofon (Realtek)");
        QVERIFY(!check.restartSpeaker && !check.reopenMic && !check.micLost);
        // The chosen microphone is still missing: it stays closed, no fallback.
        check = app::checkAudioRoute(now, "", true, "Lautsprecher (Realtek)", "Line (USB CODEC)", false, "");
        QVERIFY(!check.reopenMic);
    }
    {
        // The watch reports the first list and then only real changes.
        std::mutex mutex;
        std::vector<app::AudioDevices> seen;
        std::atomic<int> step{0};
        app::AudioWatch watch(
            [&](const app::AudioDevices& devices) {
                std::lock_guard lock(mutex);
                seen.push_back(devices);
            },
            [&] {
                app::AudioDevices devices;
                devices.playback = step == 0   ? std::vector<std::string>{"A", "B"}
                                   : step == 1 ? std::vector<std::string>{"B", "A"}
                                               : std::vector<std::string>{"A"};
                return devices;
            },
            20);
        const auto count = [&] {
            std::lock_guard lock(mutex);
            return seen.size();
        };
        watch.start();
        QTRY_COMPARE_WITH_TIMEOUT(count(), std::size_t(1), 2000);
        step = 1; // only the order changes
        QTest::qWait(150);
        QCOMPARE(count(), std::size_t(1));
        step = 2;
        QTRY_COMPARE_WITH_TIMEOUT(count(), std::size_t(2), 2000);
        watch.stop();
        QCOMPARE(seen.back().playback, std::vector<std::string>{"A"});
    }
    // In the radio, with the null devices of miniaudio.
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QTRY_VERIFY_WITH_TIMEOUT(!tx->micDevice().isEmpty(), 3000);
    const QString mic = tx->micDevice();
    app::AudioDevices all;
    all.playback = {radio.audioDevice().toStdString()};
    all.capture = {mic.toStdString()};
    radio.onAudioDevices(all);
    QVERIFY(radio.deviceNotice().isEmpty()); // the first list is no news
    QCOMPARE(radio.outputDevices(), QStringList{radio.audioDevice()});
    tx->setPtt(true);
    QTRY_VERIFY_WITH_TIMEOUT(tx->ptt(), 3000);
    app::AudioDevices without = all;
    without.capture.clear();
    radio.onAudioDevices(without);
    QVERIFY(!tx->ptt());
    QVERIFY2(tx->note().contains(QStringLiteral("abgezogen")), qPrintable(tx->note()));
    QCOMPARE(radio.deviceNotice().value(QStringLiteral("gone")).toStringList(), QStringList{mic});
    QVERIFY(radio.inputDevices().isEmpty());
    radio.onAudioDevices(all);
    QCOMPARE(radio.deviceNotice().value(QStringLiteral("back")).toStringList(), QStringList{mic});
    QVERIFY(radio.deviceNotice().value(QStringLiteral("gone")).toStringList().isEmpty());
    QCOMPARE(radio.inputDevices(), QStringList{mic});
    QVERIFY(!tx->micDevice().isEmpty());
    radio.close();
}

// Without --allow-tx the transmit area stays locked; with it the voice keyer transmits
// via the emulated transponder, and PTT drops by itself.
void TstApp::transmitPanelSendsOnlyWhenAllowed() {
    {
        app::Radio radio(synthConfig(), {true, false, false});
        radio.open();
        QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
        QVERIFY(!radio.transmit()->available());
        radio.transmit()->setPtt(true);
        QVERIFY(!radio.transmit()->ptt());
        QVERIFY(radio.transmit()->note().contains(QStringLiteral("--allow-tx")));
        radio.close();
    }
    const auto folder = std::filesystem::path(app::voiceKeyerFolder().toStdWString());
    std::vector<std::int16_t> speech(16'000); // 1 s of tone as recording
    for (std::size_t i = 0; i < speech.size(); ++i) {
        speech[i] = std::int16_t(12'000.0 * std::sin(2.0 * std::numbers::pi * 1'000.0 * double(i) / 16'000.0));
    }
    QVERIFY(app::VoiceKeyer::writeWav(folder / "m2.wav", speech));

    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    app::Transmit* tx = radio.transmit();
    QVERIFY(tx->available());
    // Defaults on first start.
    const QVariantMap first = tx->settings();
    QCOMPARE(first.value(QStringLiteral("tbw")).toString(), QStringLiteral("wide"));
    QCOMPARE(first.value(QStringLiteral("compressor")).toBool(), true);
    QCOMPARE(first.value(QStringLiteral("comp_level")).toDouble(), 6.0);
    QCOMPARE(first.value(QStringLiteral("tx_clip")).toDouble(), 6.0);
    QCOMPARE(first.value(QStringLiteral("tx_clip_envelope")).toBool(), true);
    QCOMPARE(first.value(QStringLiteral("tx_presence")).toDouble(), 6.0);
    QCOMPARE(first.value(QStringLiteral("tx_highpass")).toString(), QStringLiteral("150"));
    tx->setTx(QStringLiteral("rf_power"), 40.0);
    QCOMPARE(tx->settings().value(QStringLiteral("rf_power")).toDouble(), 40.0);
    QVERIFY(tx->keyer().value(QStringLiteral("slots")).toList().at(1).toMap().value(QStringLiteral("filled")).toBool());
    tx->keyerPlay(2);
    QTRY_VERIFY_WITH_TIMEOUT(tx->ptt(), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(tx->meter().value(QStringLiteral("peak")).toDouble() > 0.1, 3000);
    // 1 s of recording plus tail, then PTT drops by itself.
    QTRY_VERIFY_WITH_TIMEOUT(!tx->ptt(), 5000);
    QCOMPARE(tx->keyer().value(QStringLiteral("playing")).toInt(), 0);
    // Own keying and release.
    tx->setPtt(true);
    QVERIFY(tx->ptt());
    tx->setPtt(false);
    QVERIFY(!tx->ptt());

    // Recording: record the receive audio and transmit it the voice keyer's way; PTT drops
    // by itself at the end.
    QTemporaryDir recordings;
    app::Recorder* recorder = radio.recorder();
    recorder->setFolder(recordings.path());
    recorder->setFormat(QStringLiteral("wav"));
    recorder->toggleRecord();
    QVERIFY(recorder->recordingNow());
    QTest::qWait(1500);
    recorder->toggleRecord();
    QTRY_VERIFY_WITH_TIMEOUT(
        recorder->state().value(QStringLiteral("note")).toString().startsWith(QStringLiteral("Gespeichert")), 5000);
    const QString file = recorder->state().value(QStringLiteral("file_path")).toString();
    QVERIFY2(QFileInfo(file).size() > 44 + 2 * 48'000, qPrintable(file)); // more than one second of receive audio
    recorder->play();
    QTRY_VERIFY_WITH_TIMEOUT(tx->ptt(), 3000);
    QVERIFY(recorder->playing());
    tx->keyerPlay(2); // not while Recording transmits
    QCOMPARE(tx->keyer().value(QStringLiteral("playing")).toInt(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!tx->ptt(), 6000);
    QVERIFY(!recorder->playing());
    // Own keying aborts playback.
    recorder->play();
    QTRY_VERIFY_WITH_TIMEOUT(tx->ptt(), 3000);
    tx->setPtt(true);
    QVERIFY(!recorder->playing());
    tx->setPtt(false);
    QVERIFY(!tx->ptt());
    QSettings().remove(QStringLiteral("recording"));
    radio.close();
    QVERIFY(!tx->available());
}

void TstApp::ringKeepsOrderAndDropsOverflow() {
    app::SpscRing<int> ring(5);
    QCOMPARE(ring.capacity(), std::size_t(5));
    const int first[] = {1, 2, 3};
    QCOMPARE(ring.push(first, 3), std::size_t(3));
    int out[8] = {};
    QCOMPARE(ring.pop(out, 2), std::size_t(2));
    QCOMPARE(out[0], 1);
    QCOMPARE(out[1], 2);
    // Across the end of the buffer, and more than there is room for.
    const int second[] = {4, 5, 6, 7, 8};
    QCOMPARE(ring.push(second, 5), std::size_t(4));
    QCOMPARE(ring.size(), std::size_t(5));
    QCOMPARE(ring.pop(out, 8), std::size_t(5));
    const int expected[] = {3, 4, 5, 6, 7};
    for (int i = 0; i < 5; ++i) {
        QCOMPARE(out[i], expected[i]);
    }
    QCOMPARE(ring.pop(out, 1), std::size_t(0));
    // Discarding across the end of the buffer, at most what is there.
    const int third[] = {9, 10, 11, 12};
    QCOMPARE(ring.push(third, 4), std::size_t(4));
    QCOMPARE(ring.skip(3), std::size_t(3));
    QCOMPARE(ring.pop(out, 8), std::size_t(1));
    QCOMPARE(out[0], 12);
    QCOMPARE(ring.skip(2), std::size_t(0));
}

void TstApp::audioPlaysWhatComesAndFillsGapsWithSilence() {
    // A source with 1 kHz in step with the clock, which falls silent after 0.6 s.
    const auto start = std::chrono::steady_clock::now();
    std::atomic<std::int64_t> produced{0};
    app::AudioOut out(
        [&](double timeoutS) {
            std::this_thread::sleep_for(std::chrono::duration<double>(std::min(timeoutS, 0.02)));
            const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (elapsed > 0.6) {
                return std::string();
            }
            const auto due = static_cast<std::int64_t>(elapsed * app::AudioOut::kRateHz);
            std::string pcm;
            for (std::int64_t i = produced; i < due; ++i) {
                const auto v = static_cast<std::int16_t>(
                    8000.0 * std::sin(2.0 * std::numbers::pi * 1000.0 * double(i) / app::AudioOut::kRateHz));
                pcm.push_back(static_cast<char>(v & 0xff));
                pcm.push_back(static_cast<char>((v >> 8) & 0xff));
            }
            produced = due;
            return pcm;
        },
        true);
    out.start();
    QVERIFY(out.running());
    QTest::qWait(1200);
    const app::AudioOut::Stats stats = out.stats();
    out.stop();
    // What came was played - except for the rest below the reserve.
    QVERIFY2(stats.played > produced - 48'000 / 4 && stats.played <= produced,
             qPrintable(QStringLiteral("gespielt %1 von %2").arg(stats.played).arg(produced.load())));
    QCOMPARE(stats.dropped, std::int64_t(0));
    // The end of the source is exactly one gap.
    QCOMPARE(stats.underruns, std::int64_t(1));

    // The null device calls render; silence as long as the reserve is missing.
    app::AudioOut silent([](double) { return std::string(); }, true);
    std::int16_t buffer[64];
    std::fill(std::begin(buffer), std::end(buffer), std::int16_t{123});
    silent.render(buffer, 64);
    for (std::int16_t v : buffer) {
        QCOMPARE(v, std::int16_t{0});
    }
    QCOMPARE(silent.stats().played, std::int64_t(0));
    // Unplayed silence also arrives at the tap for the anti-VOX: 64 values at 48 kHz are
    // 21 values at 16 kHz.
    std::int16_t monitor[64];
    QCOMPARE(silent.takeMonitor(monitor, 64), std::size_t(21));
}

// The tap for the anti-VOX delivers what played on the speaker - at 16 kHz, as the mean
// of every three values. A 1 kHz tone arrives at almost its full level (averaging over 3
// values at 48 kHz attenuates 1 kHz by 0.05 dB).
void TstApp::speakerMonitorFollowsWhatPlays() {
    app::AudioOut out([](double) { return std::string(); }, true);
    std::vector<std::int16_t> pcm(48'000 / 2);
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        pcm[i] = static_cast<std::int16_t>(8000.0 * std::sin(2.0 * std::numbers::pi * 1000.0 * double(i) / 48'000.0));
    }
    // Like the sound card: render in chunks of 480; fill the ring before that.
    std::vector<std::int16_t> played;
    {
        app::AudioOut tone(
            [&, sent = false](double) mutable {
                if (sent) {
                    return std::string();
                }
                sent = true;
                return std::string(reinterpret_cast<const char*>(pcm.data()), pcm.size() * 2);
            },
            true, 0, 1000);
        tone.start();
        QTest::qWait(700);
        tone.stop();
        std::vector<std::int16_t> m(8000);
        const std::size_t n = tone.takeMonitor(m.data(), m.size());
        QVERIFY2(n >= 4000, qPrintable(QString::number(n)));
        m.resize(n);
        played = m;
    }
    double peak = 0.0;
    for (std::int16_t v : played) {
        peak = std::max(peak, std::abs(double(v)));
    }
    QVERIFY2(peak > 7500.0 && peak < 8100.0, qPrintable(QString::number(peak)));
}

// On the Pi the ring filled up at start and then crackled once per second. The guard
// trims to the prefill when playback starts, and during playback only once the reserve
// has stood too high for long enough.
void TstApp::fillGuardTrimsAtStartAndResetsWhenFull() {
    app::FillGuard guard(100, 200, 900, 1000);
    QCOMPARE(guard.highWater(), std::size_t(300));
    QCOMPARE(guard.atStart(450), std::size_t(350));
    QCOMPARE(guard.atStart(100), std::size_t(0));
    QCOMPARE(guard.atStart(60), std::size_t(0));
    // Without prefill nothing is ever trimmed.
    app::FillGuard none(0, 200, 900, 1000);
    QCOMPARE(none.atStart(500), std::size_t(0));
    // Below or at the mark: nothing, not even after a long time.
    for (int i = 0; i < 50; ++i) {
        QVERIFY(!guard.whilePlaying(300, 100));
    }
    // Above it only after 1000 values in a row.
    for (int i = 0; i < 9; ++i) {
        QVERIFY(!guard.whilePlaying(301, 100));
    }
    QVERIFY(guard.whilePlaying(301, 100));
    // After that the count starts again.
    QVERIFY(!guard.whilePlaying(400, 100));
    // A fetch below the mark resets it: a burst triggers nothing.
    for (int i = 0; i < 8; ++i) {
        QVERIFY(!guard.whilePlaying(400, 100));
    }
    QVERIFY(!guard.whilePlaying(250, 100));
    for (int i = 0; i < 9; ++i) {
        QVERIFY(!guard.whilePlaying(400, 100));
    }
    QVERIFY(guard.whilePlaying(400, 100));
    // After underruns the prefill grows, and the mark with it, up to the limit.
    guard.grow(60, 250);
    QCOMPARE(guard.target(), std::size_t(160));
    QCOMPARE(guard.highWater(), std::size_t(360));
    guard.grow(60, 250);
    guard.grow(60, 250);
    QCOMPARE(guard.target(), std::size_t(250));
    QCOMPARE(guard.highWater(), std::size_t(500));
    // The mark stays below the ceiling.
    app::FillGuard big(500, 200, 900, 1000);
    QCOMPARE(big.highWater(), std::size_t(900));
}

// If 400 ms arrive at once at start, the card plays only the prefill (120 ms); the rest
// is dropped before the first tone instead of filling the ring.
void TstApp::audioBurstAtStartKeepsOnlyThePrebuffer() {
    std::vector<std::int16_t> pcm(48'000 * 4 / 10, std::int16_t{1000});
    app::AudioOut out(
        [&, sent = false](double timeoutS) mutable {
            if (sent) {
                std::this_thread::sleep_for(std::chrono::duration<double>(std::min(timeoutS, 0.02)));
                return std::string();
            }
            sent = true;
            return std::string(reinterpret_cast<const char*>(pcm.data()), pcm.size() * 2);
        },
        true);
    out.start();
    QTest::qWait(700);
    const app::AudioOut::Stats stats = out.stats();
    out.stop();
    QCOMPARE(stats.trimmed, std::int64_t(48'000 * 28 / 100));
    QCOMPARE(stats.played, std::int64_t(48'000 * 12 / 100));
    QCOMPARE(stats.dropped, std::int64_t(0));
    QCOMPARE(stats.resets, std::int64_t(0));
}

// Does the transmit rate arrive (reported by IT9JVF)? The service reports the consumed
// transmit samples; on the emulated Pluto they run at the rate.
void TstApp::txSamplesAreCounted() {
    app::Radio radio(synthConfig(), {true, false, true});
    radio.open();
    QTRY_VERIFY_WITH_TIMEOUT(radio.connected(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(radio.status().contains(QStringLiteral("tx_samples")), 5000);
    // The status comes in bursts: compare transmit against receive samples from the same
    // states. The receive side of the emulated Pluto runs at full rate.
    const auto count = [&radio](const char* key) {
        return radio.status().value(QString::fromLatin1(key)).toLongLong();
    };
    const qint64 tx0 = count("tx_samples");
    const qint64 rx0 = count("rx_samples");
    QTRY_VERIFY_WITH_TIMEOUT(
        count("rx_samples") - rx0 > 2 * radio.status().value(QStringLiteral("rate_hz")).toLongLong(), 10000);
    const double share = double(count("tx_samples") - tx0) / double(count("rx_samples") - rx0);
    qInfo() << "Sendewerte" << share * 100.0 << "% der Empfangswerte";
    QVERIFY2(share > 0.9 && share < 1.1, qPrintable(QString::number(share)));
    QVERIFY(!radio.link().value(QStringLiteral("tx_slow")).toBool());
    radio.close();
}
