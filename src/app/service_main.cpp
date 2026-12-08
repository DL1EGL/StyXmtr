// styxmtr-service: the same service as `LogRunner --pluto-service`, in C++.
//
//   styxmtr-service [--pluto-service]            own process: key on
//                                                 stdin, "PORT n" on stdout
//   styxmtr-service --net [--listen h:p]         on the network (default 0.0.0.0:52100)
//                    [--token-file f] [--log-file f] [--no-announce]
//   --fake                                        every uri as a stub
//   --probe <uri>                                 look at the Pluto read-only
//   --mqtt-status <host>                          status of the PlutoDVB2 firmware, read-only
//   --version
//
// The switches are those of LogRunner's service, so that LogRunner's tests can
// start this program the same way with `pytest --service-exe=...`.
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSocketNotifier>
#include <QTimer>

#include <clocale>
#include <csignal>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "device/fir.h"
#include "device/iio_backend.h"
#include "device/mqtt.h"
#include "device/safety.h"
#include "service/announce.h"
#include "base/log.h"
#include "service/server.h"
#include "service/token.h"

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

// "host:port" like _parse in pluto_service.py: empty parts keep the default.
void parseListen(const std::string& text, QHostAddress& host, quint16& port) {
    if (text.empty()) {
        return;
    }
    const std::size_t colon = text.rfind(':');
    const std::string hostText = colon == std::string::npos ? "" : text.substr(0, colon);
    const std::string portText = colon == std::string::npos ? text : text.substr(colon + 1);
    if (!hostText.empty()) {
        host = QHostAddress(QString::fromStdString(hostText));
    }
    if (!portText.empty()) {
        port = static_cast<quint16>(std::stoi(portText));
    }
}

// Quitting via SIGTERM (systemd) or Ctrl+C should clean up: release PTT, close the device.
QObject* quitTarget = nullptr;
void requestQuit() {
    if (quitTarget != nullptr) {
        QMetaObject::invokeMethod(quitTarget, "quitRequested", Qt::QueuedConnection);
    }
}

#ifdef _WIN32
BOOL WINAPI consoleHandler(DWORD) {
    requestQuit();
    return TRUE;
}
#else
int signalPipe[2] = {-1, -1};
void onSignal(int) {
    const char byte = 1;
    [[maybe_unused]] auto written = ::write(signalPipe[1], &byte, 1);
}
#endif

class Quitter : public QObject {
    Q_OBJECT

public:
    Quitter(service::Server* server, service::Announcement* announcement)
        : server_(server), announcement_(announcement) {}

public Q_SLOTS:
    void quitRequested() {
        if (done_) {
            return;
        }
        done_ = true;
        log::info(log::kService, "PlutoTRX-Dienst wird beendet");
        if (announcement_ != nullptr) {
            announcement_->stop();
        }
        connect(server_, &service::Server::idle, qApp, [] { QCoreApplication::exit(0); });
        connect(server_, &service::Server::sessionEnded, qApp, [] { QCoreApplication::exit(0); });
        server_->stop();
        QTimer::singleShot(5000, qApp, [] { QCoreApplication::exit(0); });
    }

private:
    service::Server* server_;
    service::Announcement* announcement_;
    bool done_ = false;
};

// Only read, write nothing: libiio, context, TX power, clock, FIR, rate.
// For the first contact with a Pluto that someone else may be working on right
// now - a read does not disturb a running stream.
int probe(const std::string& uri, const std::string& libiioDir) {
    QCoreApplication::setApplicationName(QStringLiteral("plutotrx-probe"));
    log::setup({}, true, log::Format::Plain);
    std::printf("libiio: %s\n", device::IioBackend::libraryVersion(libiioDir).c_str());
    if (uri.empty()) {
        log::shutdown();
        return 0;
    }
    int code = 0;
    try {
        auto backend = device::IioBackend::open(uri, 5.0, libiioDir);
        for (const auto& [key, value] : backend->contextAttrs()) {
            std::printf("  %s = %s\n", key.c_str(), value.c_str());
        }
        std::string devices;
        for (const std::string& name : backend->listDevices()) {
            devices += (devices.empty() ? "" : ", ") + name;
        }
        std::printf("Geraete: %s\n", devices.c_str());
        auto show = [](const char* what, auto read) {
            try {
                std::printf("%-26s %s\n", what, read().c_str());
            } catch (const std::exception& error) {
                std::printf("%-26s <%s>\n", what, error.what());
            }
        };
        show("TX hardwaregain", [&] { return device::fixed(backend->txHardwaregainDb(), 2) + " dB"; });
        show("RX hardwaregain", [&] { return device::fixed(backend->rxHardwaregainDb(), 2) + " dB"; });
        show("Abtastrate RX", [&] { return device::fixed(backend->sampleRateHz(false), 0) + " Hz"; });
        show("RX-LO", [&] { return device::fixed(backend->loHz(false) / 1e6, 6) + " MHz"; });
        show("TX-LO", [&] { return device::fixed(backend->loHz(true) / 1e6, 6) + " MHz"; });
        show("TX-LO aus", [&] { return std::string(backend->txLoPowerdown() ? "ja" : "nein"); });
        show("ensm_mode", [&] { return backend->readAttr(device::kPhy, "ensm_mode"); });
        show("FIR", [&] {
            const auto state = device::fir::readState(*backend);
            return state.summary.value_or("?") + ", ein: " + (state.enabled ? (*state.enabled ? "ja" : "nein") : "?");
        });
        show("Temperatur AD9361", [&] { return device::fixed(backend->rfTemperatureC(), 1) + " C"; });
        show("Temperatur Zynq", [&] { return device::fixed(backend->fpgaTemperatureC(), 1) + " C"; });
        show("Takt", [&] { return device::readClockEvidence(*backend).note; });
        backend->close();
    } catch (const std::exception& error) {
        std::printf("Fehler: %s\n", error.what());
        code = 1;
    }
    log::shutdown();
    return code;
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (flag(args, "--version")) {
        std::printf("styxmtr-service %s\n", STYXMTR_VERSION);
        return 0;
    }
    if (flag(args, "--probe")) {
        return probe(option(args, "--probe"), option(args, "--libiio-dir"));
    }
    if (flag(args, "--mqtt-status")) {
        // Only listen (dt/#), never publish.
        log::setup({}, true, log::Format::Plain);
        int code = 0;
        try {
            const auto status = device::mqtt::readStatus(option(args, "--mqtt-status"));
            std::printf("%s\n", status.text().c_str());
        } catch (const std::exception& error) {
            std::printf("Fehler: %s\n", error.what());
            code = 1;
        }
        log::shutdown();
        return code;
    }
    const bool net = flag(args, "--net");

    // In its own process: the first line on stdin is the key - and stdin is
    // never read again afterwards (on Windows, a thread on stdin in the Python
    // service blocked the loading of DLLs).
    std::string localToken;
    if (!net) {
        std::getline(std::cin, localToken);
        while (!localToken.empty() && (localToken.back() == '\r' || localToken.back() == ' ')) {
            localToken.pop_back();
        }
    }

    QCoreApplication app(argc, argv);
    // On Linux, Qt also adopts the system language for numbers -
    // reset to "C" (see core/numtext.h).
    std::setlocale(LC_NUMERIC, "C");
    Q_INIT_RESOURCE(fake_defaults);
    Q_INIT_RESOURCE(core_resources);

    service::ServerSettings settings;
    settings.net = net;
    settings.forceFake = flag(args, "--fake");
    settings.filesDir = service::multimediaDir();

    std::string tokenFile;
    if (net) {
        const std::string folder = service::serviceDir();
        tokenFile = option(args, "--token-file");
        if (tokenFile.empty()) {
            tokenFile = QDir(QString::fromStdString(folder)).filePath(QStringLiteral("schluessel.txt")).toStdString();
        }
        std::string logFile = option(args, "--log-file");
        if (logFile.empty()) {
            logFile = QDir(QString::fromStdString(folder)).filePath(QStringLiteral("dienst.log")).toStdString();
        }
        log::setup(logFile, true, log::Format::Timestamp);
        try {
            auto [token, fresh] = token::loadOrCreate(tokenFile);
            settings.token = token;
            if (fresh) {
                log::info(log::kService, "PlutoTRX-Dienst: neuer Schluessel in " + tokenFile);
            }
        } catch (const std::exception& error) {
            log::error(log::kService, error.what());
            log::shutdown();
            return 2;
        }
        settings.host = QHostAddress::AnyIPv4;
        settings.port = service::kNetPort;
    } else {
        log::setup({}, true, log::Format::Plain);
        if (localToken.empty()) {
            log::error(log::kService, "PlutoTRX-Dienst: kein Schluessel auf der Standardeingabe");
            log::shutdown();
            return 2;
        }
        settings.token = localToken;
    }
    parseListen(option(args, "--listen"), settings.host, settings.port);

    service::Server server(settings);
    QString error;
    const quint16 port = server.listen(&error);
    if (port == 0) {
        log::error(log::kService, "PlutoTRX-Dienst: " + settings.host.toString().toStdString() + ":" +
                                      std::to_string(settings.port) + " nicht frei: " + error.toStdString());
        log::shutdown();
        return 4;
    }
    std::printf("PORT %u\n", static_cast<unsigned>(port));
    std::fflush(stdout);

    service::Announcement announcement;
    if (net) {
        log::info(log::kService, "PlutoTRX-Dienst lauscht auf " + settings.host.toString().toStdString() + ":" +
                                     std::to_string(port) + ", Schluessel in " + tokenFile);
        if (!flag(args, "--no-announce")) {
            announcement.start(port, STYXMTR_VERSION);
        }
    }

    Quitter quitter(&server, net ? &announcement : nullptr);
    quitTarget = &quitter;
#ifdef _WIN32
    SetConsoleCtrlHandler(consoleHandler, TRUE);
#else
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, signalPipe) == 0) {
        auto* notifier = new QSocketNotifier(signalPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(notifier, &QSocketNotifier::activated, &app, [notifier] {
            char byte = 0;
            [[maybe_unused]] auto got = ::read(signalPipe[0], &byte, 1);
            notifier->setEnabled(false);
            requestQuit();
        });
        std::signal(SIGTERM, onSignal);
        std::signal(SIGINT, onSignal);
    }
#endif

    int exitCode = 0;
    QObject::connect(&server, &service::Server::nobodyCame, &app, [] { QCoreApplication::exit(3); });
    if (!net) {
        // In its own process: end of the connection means end of the program.
        QObject::connect(&server, &service::Server::sessionEnded, &app, [] { QCoreApplication::exit(0); });
    }
    exitCode = app.exec();
    announcement.stop();
    log::shutdown();
    return exitCode;
}

#include "service_main.moc"
