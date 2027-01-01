#include "app/diagnostics.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSGRendererInterface>
#include <QScreen>
#include <QSettings>
#include <QStorageInfo>
#include <QSysInfo>

#include <exception>

#include "app/machine_info.h"
#include "app/settings_file.h"
#include "core/config.h"
#include "device/iio_backend.h"
#include "device/airspyhf_backend.h"
#include "device/rtl_backend.h"
#include "dsp/rade.h"
#include "base/log.h"
#include "wire/json.h"

namespace styxmtr::app::diagnostics {

namespace {

const std::string kLog = "styxmtr.qt";
// Beyond this length an INI value rarely matters (memory slots, MIDI mapping as JSON).
constexpr int kValueChars = 160;

QString line(const QString& name, const QString& value) {
    return name + QStringLiteral(": ") + (value.isEmpty() ? QStringLiteral("–") : value) + QLatin1Char('\n');
}

QString yesNo(bool value) {
    return value ? QStringLiteral("ja") : QStringLiteral("nein");
}

QString native(const QString& path) {
    return QDir::toNativeSeparators(path);
}

// Folder: path, whether it exists, whether it is writable.
QString folderState(const QString& path) {
    const QFileInfo info(path);
    if (!info.exists()) {
        return native(path) + QStringLiteral(" (fehlt)");
    }
    return native(path) +
           (info.isWritable() ? QStringLiteral(" (beschreibbar)") : QStringLiteral(" (NICHT beschreibbar)"));
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api) {
    switch (api) {
    case QSGRendererInterface::Software:
        return QStringLiteral("Software");
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Direct3D11:
        return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Direct3D12:
        return QStringLiteral("Direct3D 12");
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    case QSGRendererInterface::Metal:
        return QStringLiteral("Metal");
    case QSGRendererInterface::Null:
        return QStringLiteral("Null");
    default:
        return QStringLiteral("unbekannt (%1)").arg(int(api));
    }
}

// Keys whose value does not belong in an e-mail.
bool secretKey(const QString& key) {
    static const QRegularExpression pattern(QStringLiteral("(token|passw|secret|key$)"),
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(key.section(QLatin1Char('/'), -1)).hasMatch();
}

QString valueText(const QVariant& value) {
    QString text = value.typeId() == QMetaType::QStringList ? value.toStringList().join(QStringLiteral(", "))
                                                            : value.toString();
    text.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    // Binary data (on the Mac e.g. an embedded plist) does not belong in an e-mail.
    for (const QChar c : text) {
        if (c.unicode() < 0x20 && c != QLatin1Char('\t')) {
            return QStringLiteral("(binär, %1 Zeichen)").arg(text.size());
        }
    }
    if (text.size() > kValueChars) {
        text = text.left(kValueChars) + QStringLiteral("… (%1 Zeichen)").arg(text.size());
    }
    return text;
}

QStringList lastLines(const QString& path, int count) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    // The log is at most 1 MB; reading it completely is cheap.
    QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty()) {
        lines.removeLast();
    }
    return lines.mid(qMax(0, int(lines.size()) - count));
}

void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    int level = log::Info;
    switch (type) {
    case QtDebugMsg:
        level = log::Debug;
        break;
    case QtInfoMsg:
        level = log::Info;
        break;
    case QtWarningMsg:
        level = log::Warning;
        break;
    case QtCriticalMsg:
    case QtFatalMsg:
        level = log::Error;
        break;
    }
    QString text = message;
    if (context.file != nullptr && !QString::fromUtf8(context.file).isEmpty() &&
        !message.contains(QStringLiteral("qrc:"))) {
        text += QStringLiteral(" (%1:%2)").arg(QString::fromUtf8(context.file)).arg(context.line);
    }
    log::write(level,
               context.category != nullptr && std::string(context.category) != "default" ? kLog + "." + context.category
                                                                                         : kLog,
               text.toStdString());
    if (type == QtFatalMsg) {
        log::shutdown(); // get the last line into the file before Qt aborts
    }
}

} // namespace

QString logPath() {
    return QDir(settingsFolder()).filePath(QStringLiteral("StyXmtr.log"));
}

QString reportPath() {
    return QDir(settingsFolder()).filePath(QStringLiteral("StyXmtr-Diagnose.txt"));
}

void installQtMessageHandler() {
    qInstallMessageHandler(messageHandler);
}

QString systemText() {
    QString out;
    out += line(QStringLiteral("StyXmtr"), QStringLiteral(STYXMTR_VERSION));
    out += line(QStringLiteral("System"), QSysInfo::prettyProductName());
    out += line(QStringLiteral("Kernel"), QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion());
    out += line(QStringLiteral("Prozessor"),
                QSysInfo::currentCpuArchitecture() + QStringLiteral(", gebaut für ") + QSysInfo::buildAbi());
    const machine::Info host = machine::info();
    out += line(QStringLiteral("CPU"), host.cpu);
    QString cores = host.cores > 0 ? QStringLiteral("%1 Kerne").arg(host.cores) : QString();
    if (host.efficiencyCores > 0) {
        cores += QStringLiteral(" (davon %1 Effizienzkerne)").arg(host.efficiencyCores);
    }
    out += line(QStringLiteral("Kerne"),
                cores + (cores.isEmpty() ? QString() : QStringLiteral(", ")) + QStringLiteral("%1 Threads").arg(host.threads));
    out += line(QStringLiteral("Arbeitsspeicher"),
                host.memoryTotal == 0 ? QString()
                                      : machine::gigabytes(host.memoryTotal) +
                                            (host.memoryAvailable > 0
                                                 ? QStringLiteral(", frei ") + machine::gigabytes(host.memoryAvailable)
                                                 : QString()));
    if (!host.power.isEmpty()) {
        out += line(QStringLiteral("Stromversorgung"), host.power);
    }
    out += machine::loadText();
    out += line(QStringLiteral("Qt"), QString::fromLatin1(qVersion()));
    out += line(QStringLiteral("Sprache des Systems"), QLocale::system().name());
    out += line(QStringLiteral("RADE"), yesNo(dsp::rade::available()));
    if (qGuiApp != nullptr) {
        out += line(QStringLiteral("Grafik"), QGuiApplication::platformName() + QStringLiteral(", ") +
                                                  graphicsApiName(QQuickWindow::graphicsApi()));
        const QList<QScreen*> screens = QGuiApplication::screens();
        for (int i = 0; i < screens.size(); ++i) {
            const QScreen* screen = screens.at(i);
            out += line(QStringLiteral("Bildschirm %1").arg(i + 1), QStringLiteral("%1 x %2, Skalierung %3, %4")
                                                                        .arg(screen->size().width())
                                                                        .arg(screen->size().height())
                                                                        .arg(screen->devicePixelRatio())
                                                                        .arg(screen->name()));
        }
    }
    out += line(QStringLiteral("Programm"), native(QCoreApplication::applicationFilePath()));
    out += line(QStringLiteral("Einstellungen"), folderState(settingsFolder()));
    out += line(QStringLiteral("Datenordner"), folderState(QString::fromStdString(core::configDir())));
    const QStorageInfo storage(settingsFolder());
    if (storage.isValid()) {
        out += line(QStringLiteral("Freier Platz"), QStringLiteral("%1 MB").arg(storage.bytesAvailable() / 1'000'000));
    }
    for (const char* name :
         {"PLUTOTRX_LIBIIO_DIR", "STYXMTR_HOME", "QT_QPA_PLATFORM", "QT_SCALE_FACTOR", "XDG_SESSION_TYPE"}) {
        const QByteArray value = qgetenv(name);
        if (!value.isEmpty()) {
            out += line(QString::fromLatin1(name), QString::fromLocal8Bit(value));
        }
    }
    return out;
}

QString configText() {
    const QString path = QString::fromStdString(core::configPath());
    QString out = line(QStringLiteral("Datei"), native(path));
    QFile file(path);
    if (!file.exists()) {
        return out + QStringLiteral("Nicht vorhanden: Es gilt die Werkseinstellung.\n");
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return out + QStringLiteral("Vorhanden, aber nicht lesbar: ") + file.errorString() + QLatin1Char('\n');
    }
    const QByteArray bytes = file.readAll();
    out += line(QStringLiteral("Größe"), QStringLiteral("%1 Byte").arg(bytes.size()));
    try {
        const wire::Value config = wire::parseJson(bytes.toStdString());
        const wire::Value& uri = config.get("uri");
        out += line(QStringLiteral("Lesbar"), QStringLiteral("ja"));
        if (uri.kind() == wire::Value::Kind::String) {
            out += line(QStringLiteral("uri darin"), QString::fromStdString(uri.asString()));
        }
        const wire::Value& dir = config.get("libiio_dir");
        if (dir.kind() == wire::Value::Kind::String && !dir.asString().empty()) {
            out += line(QStringLiteral("libiio_dir"), QString::fromStdString(dir.asString()));
        }
    } catch (const std::exception& error) {
        out += line(QStringLiteral("Lesbar"), QStringLiteral("NEIN - ") + QString::fromUtf8(error.what()));
    }
    return out;
}

QString deviceText(const std::string& probeUri, const std::string& libiioDir) {
    QString out = line(QStringLiteral("libiio"), QString::fromStdString(device::IioBackend::libraryVersion(libiioDir)));
    // USB only: searching the network (mDNS) takes time and can trigger a firewall prompt.
    try {
        const auto found = device::IioBackend::scan("usb", libiioDir);
        if (found.empty()) {
            out += line(QStringLiteral("An USB gefunden"), QStringLiteral("nichts"));
        }
        for (const auto& [uri, text] : found) {
            out += line(QStringLiteral("An USB gefunden"), QString::fromStdString(uri + "  " + text));
        }
    } catch (const std::exception& error) {
        out += line(QStringLiteral("An USB gefunden"), QString::fromUtf8(error.what()));
    }
    if (probeUri.empty()) {
        return out;
    }
    const QString target = QString::fromStdString(probeUri);
    if (probeUri.rfind("synth:", 0) == 0) {
        return out + line(QStringLiteral("Probe"), target + QStringLiteral(": nachgebaut, kein Gerät"));
    }
    if (device::isRtlUri(probeUri) || device::isAirspyHfUri(probeUri)) {
        const bool airspy = device::isAirspyHfUri(probeUri);
        out += airspy
                   ? line(QStringLiteral("libairspyhf"), QString::fromStdString(device::AirspyHfBackend::libraryText()))
                   : line(QStringLiteral("librtlsdr"), QString::fromStdString(device::RtlBackend::libraryText()));
        try {
            const auto receiver = device::openBackend(probeUri, 3.0, libiioDir);
            out +=
                line(QStringLiteral("Probe"), QString::fromStdString(receiver->describe()) + QStringLiteral(": antwortet"));
        } catch (const std::exception& error) {
            out += line(QStringLiteral("Probe"), target + QStringLiteral(": ") + QString::fromUtf8(error.what()));
        }
        return out;
    }
    try {
        const auto backend = device::IioBackend::open(probeUri, 3.0, libiioDir);
        out += line(QStringLiteral("Probe"), target + QStringLiteral(": antwortet"));
        for (const auto& [key, value] : backend->contextAttrs()) {
            out += QStringLiteral("  ") + QString::fromStdString(key) + QStringLiteral(" = ") +
                   QString::fromStdString(value) + QLatin1Char('\n');
        }
        const std::vector<std::string> state = backend->stateLines();
        out += QStringLiteral("Zustand des Pluto (nur gelesen, %1 Werte):\n").arg(state.size());
        for (const std::string& entry : state) {
            out += QStringLiteral("  ") + QString::fromStdString(entry) + QLatin1Char('\n');
        }
        backend->close();
    } catch (const std::exception& error) {
        out += line(QStringLiteral("Probe"), target + QStringLiteral(": ") + QString::fromUtf8(error.what()));
    }
    return out;
}

QString settingsText(QSettings& settings) {
    QString out = line(QStringLiteral("Datei"), native(settings.fileName()));
    QStringList keys = settings.allKeys();
    keys.sort();
    for (const QString& key : keys) {
        out += key + QStringLiteral(" = ") +
               (secretKey(key) ? QStringLiteral("(verborgen)") : valueText(settings.value(key))) + QLatin1Char('\n');
    }
    if (keys.isEmpty()) {
        out += QStringLiteral("(leer)\n");
    }
    return out;
}

QString logTail(const QString& path, int maxLines) {
    QStringList lines = lastLines(path, maxLines);
    if (lines.size() < maxLines) {
        QStringList older = lastLines(path + QStringLiteral(".1"), maxLines - int(lines.size()));
        if (!older.isEmpty()) {
            lines = older + lines;
        }
    }
    if (lines.isEmpty()) {
        return native(path) + QStringLiteral(": kein Protokoll vorhanden\n");
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

QString compose(const QList<Section>& sections) {
    const QDateTime now = QDateTime::currentDateTime();
    QString out = QStringLiteral("StyXmtr-Fehlerbericht, erstellt %1 (UTC %2)\n")
                      .arg(now.toString(QStringLiteral("yyyy-MM-dd HH:mm")),
                           now.toUTC().toString(QStringLiteral("HH:mm")));
    for (const Section& section : sections) {
        out += QStringLiteral("\n== ") + section.first + QStringLiteral(" ==\n") + section.second;
    }
    return out;
}

QString standaloneReport() {
    QSettings settings;
    // Without UI: the radio last in use; its address lies under the usual keys.
    const QString active = settings.value(QStringLiteral("radios/active"), QStringLiteral("synth")).toString();
    const QString last = settings.value(QStringLiteral("radios/%1/link").arg(active)).toString();
    QString connection = line(QStringLiteral("Radio"), last.isEmpty() ? QStringLiteral("synth (ab Werk)") : last);
    std::string probe;
    if (last == QLatin1String("usb") || last == QLatin1String("ethernet")) {
        probe = device::IioBackend::normalizeUri(
            settings.value(QStringLiteral("local/uri"), QStringLiteral("ip:192.168.2.1")).toString().toStdString());
    } else if (last == QLatin1String("bridge")) {
        connection += line(QStringLiteral("StyXmtr-Bridge"),
                           settings.value(QStringLiteral("remote/address")).toString());
    } else if (last == QLatin1String("web")) {
        connection += line(QStringLiteral("Web-SDR"), settings.value(QStringLiteral("local/uri")).toString());
    }
    std::string libiioDir;
    QFile file(QString::fromStdString(core::configPath()));
    if (file.open(QIODevice::ReadOnly)) {
        try {
            const wire::Value config = wire::parseJson(file.readAll().toStdString());
            const wire::Value& dir = config.get("libiio_dir");
            if (dir.kind() == wire::Value::Kind::String) {
                libiioDir = dir.asString();
            }
        } catch (const std::exception&) {
            // already reported under Configuration
        }
    }
    return compose({
        {QStringLiteral("System"), systemText()},
        {QStringLiteral("Verbindung"), QStringLiteral("Ohne Oberfläche erstellt (--diagnose).\n") + connection},
        {QStringLiteral("Pluto und libiio"), deviceText(probe, libiioDir)},
        {QStringLiteral("Konfiguration"), configText()},
        {QStringLiteral("Einstellungen"), settingsText(settings)},
        {QStringLiteral("Protokoll (letzte %1 Zeilen)").arg(kLogLines), logTail(logPath(), kLogLines)},
    });
}

QString save(const QString& text, const QString& path) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return file.errorString();
    }
    const QByteArray bytes = text.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        return file.errorString();
    }
    return {};
}

} // namespace styxmtr::app::diagnostics
