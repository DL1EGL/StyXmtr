// The first user interface, tested without a screen and without a sound card.
//
// This tests the operating logic behind QML: ring buffer and audio output, the radio on
// the synthetic transponder, the mapping column <-> frequency in the waterfall, and that
// the main window loads without warnings. The appearance is checked by a screenshot
// (styxmtr --screenshot), not by this test.
//
// Shared by all files in tests/tst_app/: the includes, the helpers and the
// test class. Each file holds the tests of one area; the run order is the
// order of the slots below.
#pragma once

#include <QtTest>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QJSValue>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickStyle>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <limits>
#include <QQuickWindow>
#include <QProcess>
#include <QFile>
#include <QFileInfo>
#include <QTcpServer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QImage>
#include <QSettings>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QTimeZone>
#include <QClipboard>
#include <QtQml/QQmlExtensionPlugin>
#include <atomic>
#include <memory>
#include <functional>
#include <cmath>
#include <csignal>
#include <filesystem>
#include <numbers>
#include <thread>
#include "app/audio_in.h"
#include "app/audio_watch.h"
#include "app/model_download.h"
#include "app/audio_out.h"
#include "app/diagnostics.h"
#include "app/machine_info.h"
#include "app/ptt_key.h"
#include "app/quit_signal.h"
#include "app/render_choice.h"
#include "dsp/mic_denoiser.h"
#include "app/audio_file.h"
#include "app/radio.h"
#include "app/recorder.h"
#include "app/transcriber.h"
#include "app/cw_reader.h"
#include "app/settings_file.h"
#include "app/single_instance.h"
#include "app/link_check.h"
#include "app/update_check.h"
#include "app/transmit.h"
#include "app/rig_client.h"
#include "app/midi.h"
#include "app/midi_map.h"
#include "app/vfo_dyn.h"
#include "app/options_plus.h"
#include "app/rigctld.h"
#include "app/cw_keyer_input.h"
#include "app/cw_paddle_input.h"
#include "device/cwkeyer.h"
#include "app/tcp_link.h"
#include "app/voice_keyer.h"
#include "app/spsc_ring.h"
#include <QPainter>
#include <QWebSocket>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>
#include "app/hsmodem_feed.h"
#include "app/mm_page.h"
#include "app/scope_colors.h"
#include "app/scope_schemes.h"
#include "app/trace_item.h"
#include "app/waterfall_item.h"
#include "core/bands.h"
#include "core/qo100.h"
#include "base/log.h"
#include "service/server.h"
#include "wire/json.h"

using namespace styxmtr;

inline wire::Value synthConfig() {
    wire::Value config = wire::Value::map();
    config.set("uri", wire::Value::string("synth:"));
    return config;
}

// Search the visible tree: findChild finds nothing that a Repeater creates.
// The tests' own layout "Test": the windows start with the factory values. A standard
// layout (Layout StyXmtr Def#1 ...) would apply its fixed values at the start.
inline void useTestLayout() {
    QSettings().setValue(QStringLiteral("ui/ownLayouts"),
                         QStringLiteral("[{\"name\":\"Test\",\"values\":{\"layout\":1}}]"));
    QSettings().setValue(QStringLiteral("ui/layoutName"), QStringLiteral("Test"));
}

// All settings of the user interface back to the factory values, in the layout "Test".
inline void resetUiSettings() {
    QSettings().remove(QStringLiteral("ui"));
    useTestLayout();
}

inline QQuickItem* findItemIn(QQuickItem* from, const QString& name) {
    if (from == nullptr) {
        return nullptr;
    }
    if (from->objectName() == name) {
        return from;
    }
    for (QQuickItem* child : from->childItems()) {
        if (QQuickItem* hit = findItemIn(child, name)) {
            return hit;
        }
    }
    return nullptr;
}

// First in the given tree, then in the other windows: the settings are a window of
// their own.
inline QQuickItem* findItem(QQuickItem* from, const QString& name) {
    if (QQuickItem* hit = findItemIn(from, name)) {
        return hit;
    }
    for (QWindow* top : QGuiApplication::topLevelWindows()) {
        auto* quick = qobject_cast<QQuickWindow*>(top);
        if (quick != nullptr && (from == nullptr || quick != from->window())) {
            if (QQuickItem* hit = findItemIn(quick->contentItem(), name)) {
                return hit;
            }
        }
    }
    return nullptr;
}

// findChild, and else the visible tree: since 17 Dec 2026 the groups of the two
// columns are loaded per place (Loader in a Repeater), which findChild does not see.
template <typename T>
inline T* findIn(QObject* window, const QString& name) {
    if (T* hit = window->findChild<T*>(name)) {
        return hit;
    }
    auto* quick = qobject_cast<QQuickWindow*>(window);
    return quick != nullptr ? qobject_cast<T*>(findItem(quick->contentItem(), name)) : nullptr;
}

// Mean level of the columns between two frequencies in the last row.
inline double meanLevel(const app::WaterfallItem& item, double fromHz, double toHz) {
    const double x0 = item.xOf(fromHz);
    const double x1 = item.xOf(toHz);
    double sum = 0.0;
    int count = 0;
    for (double x = std::min(x0, x1); x <= std::max(x0, x1); x += 1.0) {
        sum += item.levelAt(x);
        ++count;
    }
    return count > 0 ? sum / count : -1.0;
}

// A PlutoTRX service on the network as a separate process, on a free port of
// 127.0.0.1. `program` and `arguments` come before the network switches.
class NetService {
public:
    NetService(const QString& program, const QStringList& arguments) {
        QFile file(dir.filePath(QStringLiteral("schluessel.txt")));
        // Without the key the service rejects every client; better stop here than
        // fail later with a puzzling refusal.
        if (!file.open(QIODevice::WriteOnly)) {
            qFatal("Schluesseldatei nicht anlegbar: %s", qPrintable(file.fileName()));
        }
        file.write(token.toUtf8());
        file.close();
        // stderr into a file: an unread channel would fill up and stall the service (seen in
        // LogRunner).
        process.setStandardErrorFile(dir.filePath(QStringLiteral("dienst.log")));
        process.start(program, arguments + QStringList{QStringLiteral("--net"), QStringLiteral("--listen"),
                                                       QStringLiteral("127.0.0.1:0"), QStringLiteral("--token-file"),
                                                       file.fileName(), QStringLiteral("--no-announce"),
                                                       // Without a file of its own the service would
                                                       // write into LogRunner's
                                                       // ~/LogRunner/pluto-service/dienst.log - on the
                                                       // Pi right into the log of the real service.
                                                       QStringLiteral("--log-file"),
                                                       dir.filePath(QStringLiteral("protokoll.log"))});
    }
    ~NetService() { stop(); }

    // Waits for "PORT n"; 0 if none came.
    int port(int timeoutMs = 20000) {
        QElapsedTimer timer;
        timer.start();
        QByteArray out;
        while (timer.elapsed() < timeoutMs && process.state() != QProcess::NotRunning) {
            process.waitForReadyRead(100);
            out += process.readAllStandardOutput();
            for (const QByteArray& line : out.split('\n')) {
                if (line.startsWith("PORT ")) {
                    return line.mid(5).trimmed().toInt();
                }
            }
        }
        return 0;
    }
    QString log() const {
        QFile file(dir.filePath(QStringLiteral("dienst.log")));
        if (!file.open(QIODevice::ReadOnly)) {
            return QStringLiteral("(kein dienst.log: %1)").arg(file.errorString());
        }
        return QString::fromUtf8(file.readAll()).right(2000);
    }
    void stop() {
        if (process.state() != QProcess::NotRunning) {
#ifdef _WIN32
            // The whole tree: .venv\Scripts\python.exe is only a launcher, the actual service
            // runs as its child and would survive kill().
            QProcess::execute(QStringLiteral("taskkill"), {QStringLiteral("/PID"), QString::number(process.processId()),
                                                           QStringLiteral("/T"), QStringLiteral("/F")});
#endif
            process.kill();
            process.waitForFinished(5000);
        }
        // The Python service write-protects the key file - otherwise the folder would be
        // left behind.
        for (const QFileInfo& info : QDir(dir.path()).entryInfoList(QDir::Files)) {
            QFile::setPermissions(info.filePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        }
    }

    QTemporaryDir dir;
    QString token = QStringLiteral("0123456789abcdef0123456789abcdef");
    QProcess process;
};

// The stub from tools/make_rigctld_vectors.py: rejects 1 Hz and PKTFM, always keys.
class FakePort : public app::rigctld::RigPort {
public:
    bool connected = true;
    bool receiver = false;
    bool receiveOnly() const override { return receiver; }
    std::int64_t freqHz = 10'489'800'000;
    std::string mode = "USB";
    bool tx = false;
    app::rigctld::Reading reading() override {
        app::rigctld::Reading r;
        r.connected = connected;
        r.freqHz = freqHz;
        r.mode = mode;
        r.tx = tx;
        return r;
    }
    std::string setFrequency(std::int64_t hz) override {
        if (hz == 1) {
            return "abgelehnt";
        }
        freqHz = hz;
        return {};
    }
    // Receives nothing between 31 and 60 MHz.
    std::string turnTo(std::int64_t hz) override {
        return setFrequency(hz > 31'000'000 && hz < 60'000'000 ? (hz > freqHz ? 60'000'000 : 31'000'000) : hz);
    }
    std::string setMode(const std::string& m) override {
        if (m == "PKTFM") {
            return "FM-D gibt es hier nicht";
        }
        mode = m;
        return {};
    }
    std::string setPtt(bool on) override {
        tx = on;
        return {};
    }
    std::vector<int> tunedSteps; // steps reported with tunedByStep
    void tunedByStep(int stepHz) override { tunedSteps.push_back(stepHz); }
    std::vector<std::pair<bool, std::int64_t>> cwKeys; // CW key: edge, age in us
    std::string cwRefusal;
    std::mutex cwMutex; // the keyer thread calls cwKey
    std::string cwKey(bool down, std::int64_t ageUs) override {
        std::lock_guard lock(cwMutex);
        if (!cwRefusal.empty()) {
            return cwRefusal;
        }
        cwKeys.emplace_back(down, ageUs);
        return {};
    }
    std::size_t cwKeyCount() {
        std::lock_guard lock(cwMutex);
        return cwKeys.size();
    }
};

// LogRunner's dump_state plus what StyXmtr reports in addition: RIT and XIT up to
// 2500 Hz, the switches and levels, the VFO operations (rigctld.cpp).
inline std::string styxmtrDumpState(std::string text) {
    const std::string from = "\n0 0\n0\n0\n0\n0\n\n\n0x0\n0x0\n0x0\n0x0\n0x0\n0x0\nvfo_ops=0x0\n";
    const std::string to = "\n0 0\n2500\n2500\n0\n0\n\n\n0x8102030c\n0x8102030c\n0x4043313c\n0x0043313c\n0x0\n0x0\n"
                           "vfo_ops=0x11eb\n";
    const std::size_t at = text.find(from);
    if (at != std::string::npos) {
        text.replace(at, from.size(), to);
    }
    return text;
}

// The stub with setters: one store per key, button presses are recorded.
class ControlPort : public FakePort {
public:
    std::map<std::string, QVariant> values;
    std::vector<std::string> acted;
    std::string refuse; // this key is rejected
    QVariant control(const std::string& key) override {
        if (key == "radio/band#choices") {
            return QStringList{QStringLiteral("2m"), QStringLiteral("70cm"), QStringLiteral("qo100")};
        }
        const auto it = values.find(key);
        return it == values.end() ? QVariant() : it->second;
    }
    app::rigctld::Outcome setControl(const std::string& key, const QVariant& value) override {
        if (key == refuse) {
            return app::rigctld::Outcome::Rejected;
        }
        if (values.find(key) == values.end()) {
            return app::rigctld::Outcome::Unavailable;
        }
        values[key] = value;
        return app::rigctld::Outcome::Ok;
    }
    app::rigctld::Outcome act(const std::string& action, const std::string& argument) override {
        acted.push_back(argument.empty() ? action : action + " " + argument);
        return app::rigctld::Outcome::Ok;
    }
};

// Send a line and read until the answer is complete (ends with '\n').
inline QByteArray ask(QTcpSocket& socket, const QByteArray& line, int lines = 1) {
    socket.write(line + "\n");
    socket.flush();
    QByteArray reply;
    QElapsedTimer timer;
    timer.start();
    while (reply.count('\n') < lines && timer.elapsed() < 3000) {
        if (socket.waitForReadyRead(50) || socket.bytesAvailable() > 0) {
            reply += socket.readAll();
        }
        QCoreApplication::processEvents();
    }
    return reply;
}

// The main window for the mainWindow* steps (main_window.cpp).
struct MainWindow {
    std::unique_ptr<app::Radio> radio;
    QStringList warnings;
    std::unique_ptr<QQmlApplicationEngine> engine; // destroyed before the radio
    QQuickWindow* window = nullptr;
    app::WaterfallItem* waterfall = nullptr;
    QObject* afMute = nullptr;
    QObject* micMute = nullptr;
    QObject* theme = nullptr;
    QString shots;
    QObject* settings = nullptr;
};

class TstApp : public QObject {
    Q_OBJECT

private:
    QTemporaryDir configDir_;
    // Lives from mainWindowLoads to mainWindowWithoutWarnings.
    std::unique_ptr<MainWindow> mainWindow_;

private Q_SLOTS:
    void initTestCase();
    void init();
    void voiceKeyerRecordsAndSends();
    void transcriptFileNamedLikeARecording();
    void transcriptionWindowShowsLines();
    void modelDownloadChecksEveryFile();
    void modelDownloadLive();
    void transcriptionAsksBeforeDownloading();
    void transcriptionNotOnThePi();
    void cwReaderFindsCallsigns();
    void cwReaderBuildsLines();
    void cwReaderReadsTheAudio();
    void cwPanelShowsTheText();
    void toneReplacesTheInput();
    void hamdrmSendsPictures();
    void hamdrmReceivesAPicture();
    void hamdrmFillsGapsOnRequest();
    void hamdrmKeepsOnlyPicturesOfOthers();
    void hamdrmNamesFilesItself();
    void hamdrmMessageListFollows();
    void hamdrmMonitorsItself();
    void dataModesGreyOutTransmit();
    void hamdrmSendsLargePictures();
    void hamdrmSendsFiles();
    void hamdrmExchangesMessages();
    void hamdrmPanelShowsLists();
    void altModemFillsGapsOnRequest();
    void fileModemsAskForAWholeSeries_data();
    void fileModemsAskForAWholeSeries();
    void altModemTestsAWholeSeries();
    void messagesGoOutWithEnterOnAFreeFrequency();
    void fileModemsAnswerThemselves_data();
    void fileModemsAnswerThemselves();
    void altModemExchangesFilesAndMessages();
    void altModemRecommendsAStage();
    void fileModemsReceiveFromTheStart();
    void fileModemWaitsFitTogether();
    void altModemFreeAfterThePtt();
    void fileModemsSwitchToUsbD();
    void altModemPanel();
    void transmitPanelSendsOnlyWhenAllowed();
    void micNameIgnoresWindowsNumber();
    void audioDevicesFollowPlugging();
    void rogerPeepKeyKeepsQuindar();
    void pttNamesTail();
    void ringKeepsOrderAndDropsOverflow();
    void audioPlaysWhatComesAndFillsGapsWithSilence();
    void speakerMonitorFollowsWhatPlays();
    void fillGuardTrimsAtStartAndResetsWhenFull();
    void audioBurstAtStartKeepsOnlyThePrebuffer();
    void waterfallMapsColumnsToFrequency();
    void waterfallLineMatchesPen();
    void waterfallFollowsTuning();
    void waterfallDrawsCurrentRows();
    void waterfallHoldsPeaks();
    void waterfallLevels();
    void smoothingFollowsTime();
    void waterfallDragsS9();
    void traceLevels();
    void radioOpensAndFollowsCommands();
    void beaconStandsWhereItsFrequencySays();
    void mainWindowLoads();
    void mainWindowWaterfallRowsFollowHeight();
    void mainWindowMeterAndButtons();
    void mainWindowRitXitFillFromZero();
    void mainWindowSquelchChoice();
    void mainWindowLinkWarningAtTheSmallestRate();
    void mainWindowColumnsFitAtStartSize();
    void mainWindowBeaconSyncTab();
    void mainWindowVoiceKeyerRows();
    void mainWindowSMeterPlot();
    void mainWindowBandAndModeSideBySide();
    void mainWindowAreaButtonsAlphabetical();
    void mainWindowUserArea();
    void mainWindowNamedLayouts();
    void mainWindowAfMicRowAndMicMute();
    void mainWindowScaleBesideFrequency();
    void mainWindowMemoryMarkers();
    void mainWindowMemoryRxWindows();
    void mainWindowMemoryRxListens();
    void mainWindowMemoryRxCables();
    void mainWindowMemoryRxTci();
    void mainWindowMemoryRxToggle();
    void mainWindowLowLoadPreset();
    void mainWindowShowsDeviceNotice();
    void mainWindowFreedvMarker();
    void mainWindowSpecialFrequencies();
    void mainWindowDxSpotLines();
    void mainWindowSideBarValues();
    void mainWindowCentAndFix();
    void mainWindowZoom();
    void mainWindowScrollBars();
    void mainWindowDetailClickTunes();
    void mainWindowFineTuneGuides();
    void mainWindowPointerFrequency();
    void mainWindowFineTuneView();
    void mainWindowFrequencyEntryUnit();
    void mainWindowFrequencyEntryFormats();
    void mainWindowInstruments();
    void mainWindowInstrumentGroups();
    void mainWindowQuitAndFullScreen();
    void mainWindowFullScreenFromMaximized();
    void mainWindowFooterError();
    void mainWindowSidebarGroups();
    void mainWindowSidebarOrder();
    void mainWindowClock();
    void mainWindowSidebarToggle();
    void mainWindowAudioMixer();
    void mainWindowEqWheel();
    void mainWindowTuneButtons();
    void mainWindowPowerInDbm();
    void mainWindowVfoRow();
    void mainWindowBandPlans();
    void mainWindowScaleInSAndWaveform();
    void mainWindowDragS9Line();
    void traceAnchored();
    void mainWindowDragVfoLine();
    void mainWindowDesignsAndSettings();
    void mainWindowSettingsTrxControl();
    void mainWindowColorSchemeEditor();
    void mainWindowTciSwitch();
    void mainWindowRigMirror();
    void mainWindowReporter();
    void mainWindowFooterOpensTrxControl();
    void mainWindowRadioSelector();
    void mainWindowReceiver();
    void mainWindowStatusLine();
    void mainWindowFollowsLanguage();
    void mainWindowWithoutWarnings();
    void scopeSettingsComeBack();
    void instrumentsGetValues();
    void powerMaxSetsTheTop();
    void tuneButtonsTakeTurns();
    void txBufferReachesTheRig();
    void secondStartWakesTheFirst();
    void linkCheckSpotsMissingSamples();
    void updateCheckPicksNewestRelease();
    void firstRunDefaults();
    void txSamplesAreCounted();
    void settingsMoveIntoTheFile();
    void foldersGetCapitals();
    void settingsBackupAtStart();
    void keyMessagesAreTranslated();
    void diagnosticsHideSecretsAndKeepTheEnd();
    void diagnosticsNameTheMachineAndTheLoad();
    void caretKeyTogglesPtt();
    void quitSignalReachesTheEventLoop();
    void softwareRendererOnArmLinux();
    void scopeSpeedChangesRate();
    void micEqIsRemembered();
    void rigSettingsAreRemembered();
    void storedSwitchesFromIniStayOff();
    void dataModeKeepsItsDefaultsAfterRestart();
    void radeIsNotRemembered();
    void radeStartsOnCallingFrequency();
    void dataModesFixedLevelsNoRitSql();
    void rogerPeepAfterRelease();
    void dataModesUseTheirOwnAudio();
    void dataModesWithoutCable();
    void mmBeaconFilesShowSafely();
    void micEqReachesTheRig();
    void micNrPausesOnReceive();
    void micMonitorPlaysWithoutTransmitting();
    void traceRowsFollowHeight();
    void traceRowInPolish();
    void scopeColorsRecolor();
    void ownColorSchemes();
    void shippedColorSchemes();
    void spectrogramRunsRight();
    void waveformRunsRight();
    void radiosTakeOverTheSettings();
    void radiosKeepTheirValues();
    void radioInUseIsTheTarget();
    void radioReceiverNeverTransmits();
    void radioReceiverHasNoTransmitControls();
    void radioRangeOnlyNarrows();
    void radioStickIsAReceiver();
    void radioStickAtTheBridge();
    void stickOverTheService();
    void radioAirspyHasItsOwnReach();
    void radioWebSdr();
    void radioWebSdrNotOffered();
    void radioStartsWhereItsRangeBegins();
    void radioKeepsItsFrequency();
    void radioKeepsItsMode();
    void radioKeepsItsBeaconCorrection();
    void radioKeepsItsPinnedBeacon();
    void radioSimplexAndPttOutput();
    void lnbAndCalibrationAreKept();
    void bulletinsShowLikePlutoTrx();
    void hsmodemFeedServesPageAndData();
    void pagesRenderInWebEngine();
    void hostAndPortSplit();
    void remoteRigRunsAgainstTheService();
    void auxReceiversOverTheWire();
    void auxFeedSwapsTheSpeakerAudio();
    void auxFeedSharesWithTheCable();
    void audioOutRequiresTheDevice();
    void remoteRigAgainstPythonService();
    void wrongTokenIsRefused();
    void nothingListeningFailsFast();
    void lostLinkClosesTheRadio();
    void beaconReturnsAfterALostLink();
    void remoteSendsSavedPlutoAddress();
    void remoteRelaysGoToTheService();
    void calibrationRunsAtTheService();
    void oldServiceCannotCalibrate();
    void serviceKeyLivesWithStyXmtr();
    void rigctldSessionLikeLogRunner();
    void rigctldServesWsjtx();
    void rigctldControlsProtocol();
    void rigctldControlsReachTheRadio();
    void rigctldPttLease();
    void tciProtocol();
    void tciControls();
    void tciReceiverAndTune();
    void tciSplit();
    void tciSplitInTheRadio();
    void tciMeters();
    void tciReceiveOnly();
    void tciTuneInTheRadio();
    void tciReceiveAudio();
    void tciIqStream();
    void tciIqFromTheRadio();
    void tciTransmitsAndReleases();
    void tciInTheRadio();
    void rigMirrorReadsTheRadio();
    void reporterReadsTheRadio();
    void reporterWindowList();
    void reporterListLockedOnAir();
    void reporterLabels();
    void rigctldCwKey();
    void cwKeyerEinstellung();
    void cwPaddleAmFtdi();
    void midiReadsMessagesAndModes();
    void midiLearnsAndDrives();
    void midiDrivesTheRadio();
    void midiHoldsAndTunes();
    void midiLightsTheController();
    void midiTemplates();
    void consoleSetsUpLikeTheDevice();
    void consoleReadsRecordedReports();
    void consoleDrivesTheEngine();
    void consoleShowsPagesAndFaces();
    void consoleAssignsLearnsAndKeepsTemplates();
    void consoleVfoDynLikePlugin();
    void consoleYieldsToOptionsPlus();
    void sharedRigTakesGuests();
    void layoutTwo();
    void layoutTwoGrowsToFit();
    void frequencyKeypad();
    void recorderRecordsAndPlays();
    void recorderMixesTheMicrophone();
    void iqRecorderRecordsAndPlays();
    void sMeterStaysWhileLocked();
    void manualShots();
    void manualShotTranscription();
    void manualShotCwDecoder();
    void manualShotHamdrm();
    void manualShotAltModem();
};
