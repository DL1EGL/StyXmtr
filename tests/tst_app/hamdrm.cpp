// Digital SSTV in the program (app/hamdrm.h) and its panel.
#include "app/hamdrm.h"

#include <QTemporaryDir>
#include <cstring>

#include "tst_app.h"

namespace {

// A recording from tests/data/hamdrm (8 bit, 8 kHz) as receive audio: 16 bit, 48 kHz,
// with two seconds of silence behind it.
std::string receiveAudio(const char* name) {
    QFile file(QStringLiteral(STYXMTR_TEST_DIR "/data/hamdrm/") + QLatin1String(name));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray raw = file.readAll().mid(44);
    std::string pcm;
    const auto put = [&pcm](double value) {
        const auto sample = std::int16_t(value);
        char bytes[2];
        std::memcpy(bytes, &sample, 2);
        pcm.append(bytes, 2);
    };
    for (qsizetype i = 0; i + 1 < raw.size(); ++i) {
        const double a = (double(static_cast<unsigned char>(raw[i])) - 128.0) * 128.0;
        const double b = (double(static_cast<unsigned char>(raw[i + 1])) - 128.0) * 128.0;
        for (int k = 0; k < 6; ++k) {
            put(a + (b - a) * k / 6.0);
        }
    }
    pcm.append(std::size_t(2) * 2 * 48'000, '\0');
    return pcm;
}

// In blocks of 20 ms, faster than real time but never more than the queue holds.
void play(app::HamDrm& hamdrm, const std::string& pcm) {
    constexpr std::size_t kBlock = 1'920;
    for (std::size_t at = 0; at < pcm.size(); at += kBlock) {
        hamdrm.feed(pcm.substr(at, kBlock));
        if (at / kBlock % 50 == 49) { // every second of audio
            QTest::qWait(60);
        }
    }
}

QStringList picturesIn(const QTemporaryDir& dir) {
    return QDir(dir.filePath(QStringLiteral("HAMDRM"))).entryList(QDir::Files);
}

} // namespace

// From the receive audio to the file on the disk, segments shown on the way.
void TstApp::hamdrmReceivesAPicture() {
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    hamdrm.setFrequencySource([] { return 10'489'980'000.0; });
    hamdrm.setFolderSource([&] { return dir.path(); });
    const std::string pcm = receiveAudio("a25q64n_rs2.wav");
    QVERIFY(!pcm.empty());
    // Off: nothing is taken in.
    hamdrm.feed(pcm.substr(0, 1'920));
    QCOMPARE(hamdrm.state().value(QStringLiteral("running")).toBool(), false);

    QStringList strips;
    connect(&hamdrm, &app::HamDrm::stateChanged, &hamdrm, [&] {
        const QString strip = hamdrm.state().value(QStringLiteral("segments")).toString();
        if (!strip.isEmpty() && (strips.isEmpty() || strips.last() != strip)) {
            strips << strip;
        }
    });
    hamdrm.start();
    play(hamdrm, pcm);
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm.received().size(), 1, 20'000);
    QCOMPARE(hamdrm.picture().size(), QSize(320, 240));
    QCOMPARE(hamdrm.pictureInfo().value(QStringLiteral("error")).toString(), QString());
    QVERIFY(!hamdrm.pictureInfo().value(QStringLiteral("partial")).toBool());
    QCOMPARE(hamdrm.state().value(QStringLiteral("droppedS")).toDouble(), 0.0);
    QCOMPARE(hamdrm.state().value(QStringLiteral("mode")).toString(), QStringLiteral("A"));
    // The strip grew: fewer received at the beginning than at the end.
    QVERIFY(strips.size() >= 3);
    QVERIFY(strips.first().count(QLatin1Char('1')) < strips.last().count(QLatin1Char('1')));

    // Named by us, content as sent, in the list under the same path.
    const QStringList files = picturesIn(dir);
    QCOMPARE(files.size(), 1);
    static const QRegularExpression name(QStringLiteral("^\\d{8}_\\d{6}UTC_10489980kHz(_[A-Z0-9-]+)?\\.jp2$"));
    QVERIFY2(name.match(files.first()).hasMatch(), qPrintable(files.first()));
    QFile saved(dir.filePath(QStringLiteral("HAMDRM/")) + files.first());
    QFile sent(QStringLiteral(STYXMTR_TEST_DIR "/data/sstv/received.jp2"));
    QVERIFY(saved.open(QIODevice::ReadOnly) && sent.open(QIODevice::ReadOnly));
    QCOMPARE(saved.readAll(), sent.readAll());
    const QVariantMap entry = hamdrm.received().first().toMap();
    QCOMPARE(entry.value(QStringLiteral("path")), hamdrm.pictureInfo().value(QStringLiteral("path")));
    QVERIFY(std::abs(entry.value(QStringLiteral("utc")).toDateTime().secsTo(QDateTime::currentDateTimeUtc())) < 60);

    // From the list, and a damaged file there does no harm.
    QFile broken(dir.filePath(QStringLiteral("HAMDRM/20200101_000000UTC_14233kHz_DL1EGL.jp2")));
    QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("no picture") > 0);
    broken.close();
    hamdrm.refresh();
    QCOMPARE(hamdrm.received().size(), 2);
    const QVariantMap old = hamdrm.received().last().toMap();
    QCOMPARE(old.value(QStringLiteral("callsign")).toString(), QStringLiteral("DL1EGL"));
    hamdrm.show(old.value(QStringLiteral("path")).toString());
    QTRY_COMPARE(hamdrm.pictureInfo().value(QStringLiteral("error")).toString(), QStringLiteral("damaged"));
    QVERIFY(hamdrm.pictureInfo().value(QStringLiteral("empty")).toBool());
    hamdrm.show(entry.value(QStringLiteral("path")).toString());
    QTRY_COMPARE(hamdrm.picture().size(), QSize(320, 240));
    hamdrm.stop();
    QVERIFY(!hamdrm.running());
}

// What is no picture is not kept; the own transmission does not go in at all.
void TstApp::hamdrmKeepsOnlyPicturesOfOthers() {
    const QTemporaryDir dir;
    app::HamDrm hamdrm;
    hamdrm.setFolderSource([&] { return dir.path(); });
    hamdrm.start();
    hamdrm.setTransmitting(true);
    play(hamdrm, receiveAudio("a25q64n_rs2.wav"));
    QTest::qWait(500);
    QCOMPARE(hamdrm.received().size(), 0);
    QCOMPARE(hamdrm.state().value(QStringLiteral("segments")).toString(), QString());
    hamdrm.setTransmitting(false);
    QTest::qWait(int(app::HamDrm::kAfterTxS * 1000) + 100);

    play(hamdrm, receiveAudio("b25q64n_s.wav"));
    QTRY_COMPARE_WITH_TIMEOUT(hamdrm.state().value(QStringLiteral("rejected")).toString(),
                              QStringLiteral("b25q64n_s.bin"), 20'000);
    QVERIFY(picturesIn(dir).isEmpty());
}

// Nothing from the air gets into a path.
void TstApp::hamdrmNamesFilesItself() {
    const QDateTime utc(QDate(2026, 12, 23), QTime(14, 5, 9), QTimeZone::UTC);
    using Format = app::sstvimage::Format;
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QStringLiteral("dl1egl/p"), Format::Jpeg),
             QStringLiteral("20261223_140509UTC_14233kHz_DL1EGL-P.jpg"));
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QStringLiteral("..\\..\\x:y"), Format::Png),
             QStringLiteral("20261223_140509UTC_14233kHz_X-Y.png"));
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QString(), Format::Jpeg2000),
             QStringLiteral("20261223_140509UTC_14233kHz.jp2"));
    QCOMPARE(app::HamDrm::fileName(utc, 14'233'000.0, QStringLiteral("DL1EGL"), Format::Unknown), QString());
}

// The panel: mode, the pictures to send with Repeat, the lists and the large window.
void TstApp::hamdrmPanelShowsLists() {
    resetUiSettings();
    QSettings().remove(QStringLiteral("hamdrm"));
    const QTemporaryDir dir;
    app::Radio radio(synthConfig(), {true, false, true});
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    engine.loadFromModule("StyxMTR", "Main");
    QCOMPARE(engine.rootObjects().size(), qsizetype(1));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window != nullptr);
    window->resize(1600, 1000);
    app::HamDrm* hamdrm = radio.hamdrm();
    hamdrm->setFolderSource([&] { return dir.path(); });
    QQuickItem* section = findItem(window->contentItem(), QStringLiteral("hamdrmSection"));
    QVERIFY(section != nullptr);
    QMetaObject::invokeMethod(section, "toggled", Q_ARG(bool, true));
    QTRY_VERIFY(section->isVisible());
    QQuickItem* panel = findItem(section, QStringLiteral("hamdrmPanel"));
    QVERIFY(panel != nullptr);
    const auto item = [&](const char* name) { return findItem(panel, QLatin1String(name)); };

    // Two pictures to send, the second one unticked; everything is remembered.
    QCOMPARE(hamdrm->txMode(), QStringLiteral("A"));
    const QUrl first = QUrl::fromLocalFile(dir.filePath(QStringLiteral("QSL-Card.jpg")));
    const QUrl second = QUrl::fromLocalFile(dir.filePath(QStringLiteral("Testbild.png")));
    hamdrm->addSendFiles({first, second, first});
    QTRY_COMPARE(item("hamdrmSendList")->property("count").toInt(), 2);
    hamdrm->setSendChecked(1, false);
    hamdrm->setTxMode(QStringLiteral("E"));
    QVERIFY(!item("hamdrmRepeatMinutes")->isEnabled());
    hamdrm->setRepeat(true);
    hamdrm->setRepeatMinutes(10);
    QTRY_VERIFY(item("hamdrmRepeatMinutes")->isEnabled());
    {
        const app::HamDrm again;
        QCOMPARE(again.txMode(), QStringLiteral("E"));
        QVERIFY(again.repeat());
        QCOMPARE(again.repeatMinutes(), 10);
        QCOMPARE(again.sendFiles().size(), 2);
        QVERIFY(again.sendFiles().first().toMap().value(QStringLiteral("checked")).toBool());
        QVERIFY(!again.sendFiles().last().toMap().value(QStringLiteral("checked")).toBool());
    }

    // Receive starts and shows the picture in the panel and in the large window.
    QVERIFY(item("hamdrmPictureNote")->isVisible());
    QMetaObject::invokeMethod(item("hamdrmReceive"), "clicked");
    QTRY_VERIFY(hamdrm->running());
    const std::string pcm = receiveAudio("a25q64n_rs2.wav");
    play(*hamdrm, pcm.substr(0, pcm.size() / 2));
    QTRY_VERIFY(item("hamdrmSegments")->property("segments").toString().contains(QLatin1Char('1')));
    QTRY_VERIFY(item("hamdrmFileNote")->property("text").toString().contains(QStringLiteral("Segment")));
    const QString shots = qEnvironmentVariable("STYXMTR_SHOT_DIR");
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/hamdrm_receiving.png"));
    }
    play(*hamdrm, pcm.substr(pcm.size() / 2));
    QTRY_COMPARE_WITH_TIMEOUT(item("hamdrmReceivedList")->property("count").toInt(), 1, 20'000);
    QTRY_VERIFY(!item("hamdrmPictureNote")->isVisible());
    auto* large = window->findChild<QQuickWindow*>(QStringLiteral("hamdrmWindow"));
    QVERIFY(large != nullptr && !large->isVisible());
    QMetaObject::invokeMethod(item("hamdrmLarge"), "clicked");
    QTRY_VERIFY(large->isVisible());
    if (!shots.isEmpty()) {
        QTest::qWait(400);
        window->grabWindow().save(shots + QStringLiteral("/hamdrm.png"));
        large->grabWindow().save(shots + QStringLiteral("/hamdrm_window.png"));
    }
    large->close();
    QVERIFY(hamdrm->running()); // the window is only a view
    hamdrm->stop();
}
