// StyXmtr - the application with a user interface.
//
//   styxmtr [--uri <uri>] [--config <file.json>]
//            [--remote <host[:port]> [--token <t> | --token-file <file>]]
//            [--null-audio | --no-audio] [--muted] [--no-tx]
//            [--rigctld | --rigctld-port <port>] [--tci | --tci-port <port>]
//            [--share | --share-port <port>] [--share-lan]
//            [--screenshot <file.png> [--after <s>]]
//   styxmtr --diagnose
//
// Without --uri and --remote, StyXmtr connects as it did last time (Pluto,
// service on the network, or the synthetic transponder "synth:"); the factory
// default is the synthetic transponder. With --remote, a PlutoTRX service on
// the network does the processing (Pi in the case); it opens the uri from --uri
// or --config, and without either its own default. The configuration has the
// same keys as LogRunner's [pluto] section (Config.to_dict).
//
// --diagnose writes the diagnostic report to ~/StyXmtr/StyXmtr-Diagnose.txt,
// opens it in the text editor and exits - without a user interface and without
// opening the Pluto, for the case that StyXmtr does not come up at all.
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSysInfo>
#include <QtQml/QQmlExtensionPlugin>
#include <QTimer>
#include <QUrl>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include <clocale>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/numtext.h"
#include "app/diagnostics.h"
#include "app/machine_info.h"
#include "app/ptt_key.h"
#include "app/quit_signal.h"
#include "app/radio.h"
#include "app/render_choice.h"
#include "app/scope_schemes.h"
#include "app/settings_file.h"
#include "app/single_instance.h"
#include "app/transmit.h"
#include "app/translations.h"
#include "base/log.h"
#include "base/threads.h"
#include "wire/json.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// windows.h first
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif

Q_IMPORT_QML_PLUGIN(StyxMTRPlugin)

using namespace styxmtr;

namespace {

std::string option(const std::vector<std::string>& args, const std::string& name) {
    for (std::size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == name) {
            return args[i + 1];
        }
    }
    return {};
}

bool flag(const std::vector<std::string>& args, const std::string& name) {
    for (const std::string& arg : args) {
        if (arg == name) {
            return true;
        }
    }
    return false;
}

// When StyXmtr ends through abort() (an exception nobody caught, in any
// thread), Windows only reports "0xc0000409 in ucrtbase". The handler writes
// the exception and the call chain into the log first (17 Dec 2026: crash after
// a LNB entered 324 kHz off, otherwise not to be found).
std::string abortTrace() {
    std::string text;
#ifdef _WIN32
    void* frames[48];
    const USHORT count = CaptureStackBackTrace(1, 48, frames, nullptr);
    const HANDLE process = GetCurrentProcess();
    static bool symbols = SymInitialize(process, nullptr, TRUE) != FALSE;
    alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 256];
    for (USHORT i = 0; i < count; ++i) {
        const auto address = reinterpret_cast<DWORD64>(frames[i]);
        std::string line = "\n  ";
        HMODULE module = nullptr;
        char moduleName[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(frames[i]), &module)) {
            GetModuleFileNameA(module, moduleName, MAX_PATH);
        }
        const char* base = std::strrchr(moduleName, '\\');
        char offset[32];
        std::snprintf(offset, sizeof offset, "+0x%llx",
                      static_cast<unsigned long long>(address - reinterpret_cast<DWORD64>(module)));
        line += std::string(base ? base + 1 : moduleName) + offset;
        if (symbols) {
            auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;
            DWORD64 displacement = 0;
            if (SymFromAddr(process, address, &displacement, symbol)) {
                line += std::string(" ") + symbol->Name;
            }
            IMAGEHLP_LINE64 source{};
            source.SizeOfStruct = sizeof source;
            DWORD column = 0;
            if (SymGetLineFromAddr64(process, address, &column, &source)) {
                const char* file = std::strrchr(source.FileName, '\\');
                line += std::string(" (") + (file ? file + 1 : source.FileName) + ":" +
                        std::to_string(source.LineNumber) + ")";
            }
        }
        text += line;
    }
#endif
    return text;
}

void onAbort(int) {
    std::string what = "ohne Exception";
    if (const std::exception_ptr current = std::current_exception()) {
        try {
            std::rethrow_exception(current);
        } catch (const std::exception& error) {
            what = std::string("Exception: ") + error.what();
        } catch (...) {
            what = "unbekannte Exception";
        }
    }
    log::error("styxmtr", "StyXmtr bricht ab (" + what + "). Aufrufkette:" + abortTrace());
    log::shutdown();
}

// A message before StyXmtr gives up: into the log (on Windows that is all
// that remains) and to stderr.
int fail(const std::string& text) {
    log::error("styxmtr", text);
    log::shutdown();
    return 2;
}

// styxmtr --diagnose: the report without a user interface.
int runDiagnose(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    QGuiApplication::setApplicationVersion(QStringLiteral(STYXMTR_VERSION));
    // stderr only: otherwise a line in the file would itself end up in the report.
    log::setup({}, true, log::Format::Plain);
    app::useSettingsFile();
    const QString text = app::diagnostics::standaloneReport();
    QString path = app::diagnostics::reportPath();
    QString error = app::diagnostics::save(text, path);
    if (!error.isEmpty()) {
        // ~/StyXmtr is not writable: use the temp folder instead.
        path = QDir::temp().filePath(QStringLiteral("StyXmtr-Diagnose.txt"));
        error = app::diagnostics::save(text, path);
    }
    if (!error.isEmpty()) {
        std::fprintf(stderr, "Fehlerbericht nicht gespeichert: %s\n%s", error.toLocal8Bit().constData(),
                     text.toLocal8Bit().constData());
        log::shutdown();
        return 1;
    }
    std::printf("Fehlerbericht: %s\n", QDir::toNativeSeparators(path).toLocal8Bit().constData());
    // STYXMTR_NO_OPEN for test runs: then no editor opens.
    if (!qEnvironmentVariableIsSet("STYXMTR_NO_OPEN")) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
    log::shutdown();
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    if (flag(args, "--version")) {
        std::printf("StyXmtr %s\n", STYXMTR_VERSION);
        return 0;
    }
    if (flag(args, "--rtl")) {
        app::useReceiverProfile(); // the second window, before anything asks for the settings folder
    }
    if (flag(args, "--diagnose")) {
        Q_INIT_RESOURCE(core_resources); // here, not in the anonymous namespace (MSVC C5046)
        return runDiagnose(argc, argv);
    }

    // On the Raspberry Pi the software renderer (render_choice.h); before the first window.
    const bool softwareRenderer = app::applyRenderChoice();
    // The web view for the multimedia beacon (qo100info.html, .blt) needs this before the application.
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    // On Linux, Qt also adopts the system language for numbers - reset to
    // "C", as Qt recommends. The code itself no longer depends on it
    // (core/numtext.h); this is the second safety belt.
    std::setlocale(LC_NUMERIC, "C");
    Q_INIT_RESOURCE(core_resources);
    QGuiApplication::setApplicationVersion(QStringLiteral(STYXMTR_VERSION));
    // The logo as the icon of every window; on Windows the .exe carries it itself as well.
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/images/icon_256.png")));
    // The log also goes to the file ~/StyXmtr/StyXmtr.log: on Windows nobody
    // sees stderr of a GUI program, and a start that fails in particular should
    // leave a trace. Qt messages (QML) are included.
    log::setup(app::diagnostics::logPath().toStdString(), true, log::Format::Plain);
    app::diagnostics::installQtMessageHandler();
    std::signal(SIGABRT, onAbort);
    // Here and not only with the rig: over the bridge the audio runs in this process alone.
    threads::noPowerThrottling();
    app::machine::startLoadSampling();
    log::info("styxmtr", "StyXmtr " STYXMTR_VERSION " startet, " + QSysInfo::prettyProductName().toStdString() + " (" +
                             QSysInfo::currentCpuArchitecture().toStdString() + "), Qt " + qVersion());
    if (softwareRenderer) {
        log::info("styxmtr", "Grafik: Software-Renderer (Linux auf ARM; QSG_RHI_BACKEND=opengl schaltet zurück)");
    }
    {
        const app::machine::Info host = app::machine::info();
        log::info("styxmtr", "Rechner: " + (host.cpu.isEmpty() ? std::string("CPU unbekannt") : host.cpu.toStdString()) +
                                 ", " + std::to_string(host.threads) + " Threads, " +
                                 app::machine::gigabytes(host.memoryTotal).toStdString() + " RAM" +
                                 (host.power.isEmpty() ? std::string() : ", " + host.power.toStdString()));
    }
    // Only one StyXmtr per settings folder: a second start brings the running
    // window to the front and exits before it opens the Pluto.
    app::SingleInstance instance(app::settingsFolder());
    if (!instance.claim()) {
        const bool woken = instance.wakeOther();
        log::info("styxmtr", woken ? "StyXmtr läuft schon: dessen Fenster nach vorn, dieser Start endet"
                                   : "StyXmtr läuft schon, antwortet aber nicht: dieser Start endet");
        log::shutdown();
        return 0;
    }
    // Settings in ~/StyXmtr/StyXmtr.ini instead of the registry; sets organisation
    // and application and migrates once from the old location.
    app::useSettingsFile();
    // The saved language, before the QML.
    app::Translations::installSaved();
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    wire::Value config = wire::Value::map();
    const std::string configFile = option(args, "--config");
    if (!configFile.empty()) {
        QFile file(QString::fromStdString(configFile));
        if (!file.open(QIODevice::ReadOnly)) {
            return fail("Konfiguration " + configFile + " lässt sich nicht lesen");
        }
        try {
            config = wire::parseJson(file.readAll().toStdString());
        } catch (const std::exception& error) {
            return fail("Konfiguration " + configFile + ": " + error.what());
        }
    }
    if (configFile.empty()) {
        // Without --config, the configuration of plutotrx/LogRunner if it exists -
        // only read, never written. Its uri does not apply here: StyXmtr opens the
        // Pluto only when it is chosen in the connection window.
        QFile file(QString::fromStdString(core::configPath()));
        if (file.open(QIODevice::ReadOnly)) {
            try {
                config = wire::parseJson(file.readAll().toStdString());
                config.set("uri", wire::Value::string(""));
            } catch (const std::exception& error) {
                log::warning("styxmtr", "Konfiguration " + core::configPath() + ": " + error.what() +
                                            " - es gilt die Werkseinstellung");
                config = wire::Value::map();
            }
        }
    }
    const std::string uri = option(args, "--uri");
    if (!uri.empty()) {
        config.set("uri", wire::Value::string(uri));
    }
    std::string token = option(args, "--token");
    const std::string tokenFile = option(args, "--token-file");
    if (!tokenFile.empty()) {
        QFile file(QString::fromStdString(tokenFile));
        if (!file.open(QIODevice::ReadOnly)) {
            return fail("Schlüssel " + tokenFile + " lässt sich nicht lesen");
        }
        token = file.readAll().trimmed().toStdString();
    }

    app::Radio::Options options;
    options.nullAudio = flag(args, "--null-audio");
    options.noAudio = flag(args, "--no-audio");
    // Transmitting is enabled; --no-tx blocks it, and then the rig rejects
    // set_ptt. --allow-tx is still accepted and changes nothing.
    options.allowTx = !flag(args, "--no-tx") && !app::receiverProfile();
    // The rigctld output for WSJT-X: --rigctld starts it on 4532, --rigctld-port picks another port.
    if (flag(args, "--rigctld")) {
        options.rigctldPort = 4532;
    }
    if (const std::string port = option(args, "--rigctld-port"); !port.empty()) {
        options.rigctldPort = std::stoi(port);
    }
    // The TCI server for WSJT-X and others, with audio: likewise --tci and --tci-port.
    if (flag(args, "--tci")) {
        options.tciPort = app::tci::kDefaultPort;
    }
    if (const std::string port = option(args, "--tci-port"); !port.empty()) {
        options.tciPort = std::stoi(port);
    }
    // Share the rig so that LogRunner (process = "net") can join: --share on 52100.
    if (flag(args, "--share")) {
        options.sharePort = 52100;
    }
    if (const std::string port = option(args, "--share-port"); !port.empty()) {
        options.sharePort = std::stoi(port);
    }
    options.shareLan = flag(args, "--share-lan");
    app::Radio radio(config, options);
    // Muted at the sound card: the device runs, only nothing comes out.
    radio.setMuted(flag(args, "--muted"));
    const std::string remote = option(args, "--remote");
    if (!remote.empty()) {
        radio.setRemote(QString::fromStdString(remote), QString::fromStdString(token));
    } else if (uri.empty()) {
        // Without --uri and --remote, as last time: Pluto on this PC, service on
        // the network, or simulated.
        radio.restoreLastConnection();
    }

    // The colour schemes that come with StyXmtr, once into ~/StyXmtr/ColorSchemes.
    app::ScopeSchemes::instance()->installShipped();

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("radio"), QVariant::fromValue(&radio)}});
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("StyxMTR", "Main");
    if (engine.rootObjects().isEmpty()) {
        log::error("styxmtr", "Die Oberfläche ließ sich nicht laden (die Meldungen von Qt stehen darüber)");
        log::shutdown();
        return 1;
    }
    QObject::connect(&instance, &app::SingleInstance::activated, &app, [&engine] {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        if (window == nullptr) {
            return;
        }
        if ((window->windowStates() & Qt::WindowMinimized) != 0) {
            window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
        }
        window->show();
        window->raise();
        window->requestActivate();
    });
    // SIGTERM (shutdown, logout, kill) and SIGINT (Ctrl+C) end StyXmtr like Ctrl+Q after the
    // question: quitNow in Main.qml drops the PTT and closes the window, after exec()
    // radio.close() closes the rig. quit() as well, should the modal settings keep it open.
    app::QuitSignal quitSignal;
    QObject::connect(&quitSignal, &app::QuitSignal::requested, &app, [&engine, &radio](int signalNumber) {
        log::info("styxmtr", "Signal " + std::to_string(signalNumber) + ": StyXmtr wird beendet wie mit Strg+Q");
        QObject* root = engine.rootObjects().value(0);
        if (root == nullptr || !QMetaObject::invokeMethod(root, "quitNow")) {
            app::Transmit* tx = radio.transmit();
            if (tx != nullptr && tx->ptt()) {
                tx->setPtt(false);
            }
        }
        QCoreApplication::quit();
    });
    // ^ (the key left of 1) toggles between transmit and receive.
    app::PttKeyFilter pttKey([&radio] {
        app::Transmit* tx = radio.transmit();
        if (tx != nullptr && tx->available()) {
            tx->setPtt(!tx->ptt());
        }
    });
    app.installEventFilter(&pttKey);
    // Windows: before TranslateMessage, otherwise the dead key ^ holds back the first press.
    app.installNativeEventFilter(&pttKey);
    radio.open();

    // For screenshots and as a cross-check of the appearance.
    const std::string screenshot = option(args, "--screenshot");

    // New version on GitHub: check at startup if enabled.
    // "Install" starts the installer, then StyXmtr exits normally.
    QObject::connect(radio.updates(), &app::UpdateCheck::quitForInstall, &app, &QCoreApplication::quit,
                     Qt::QueuedConnection);
    // STYXMTR_PRETEND_VERSION for test runs: pretend an older version is running -
    // then the notice appears even if GitHub has nothing newer.
    const QString pretend = qEnvironmentVariable("STYXMTR_PRETEND_VERSION");
    if (!pretend.isEmpty()) {
        radio.updates()->setCurrentVersion(pretend);
        QTimer::singleShot(1000, radio.updates(), &app::UpdateCheck::check);
    } else if (screenshot.empty()) {
        radio.updates()->checkSoonIfWanted();
    }
    if (!screenshot.empty()) {
        const std::string after = option(args, "--after");
        const int ms = after.empty() ? 3000 : int(numtext::parseDouble(after) * 1000.0);
        QTimer::singleShot(ms, &app, [&engine, screenshot] {
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            const bool saved = window != nullptr && window->grabWindow().save(QString::fromStdString(screenshot));
            std::fprintf(stderr, "Bildschirmfoto %s: %s\n", screenshot.c_str(),
                         saved ? "gespeichert" : "fehlgeschlagen");
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }

    const int code = QGuiApplication::exec();
    radio.close();
    log::info("styxmtr", "StyXmtr beendet (" + std::to_string(code) + ")");
    log::shutdown();
    return code;
}
