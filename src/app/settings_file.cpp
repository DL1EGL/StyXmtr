#include "app/settings_file.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

#include <string>

#include "base/log.h"

namespace styxmtr::app {

namespace {

// Qt creates the file under <path>/<organisation>/<application>.ini: with the
// home folder as path and both names "StyXmtr", this becomes ~/StyXmtr/StyXmtr.ini.
const QString kName = QStringLiteral("StyXmtr");

} // namespace

// The folder in which StyXmtr/StyXmtr.ini lives: the user folder, or
// STYXMTR_HOME (for tests and test runs: on Windows QDir::homePath() asks the
// system, not USERPROFILE).
QString settingsBase() {
    const QByteArray env = qgetenv("STYXMTR_HOME");
    return env.isEmpty() ? QDir::homePath() : QString::fromLocal8Bit(env);
}

QString settingsFolder() {
    return QDir(settingsBase()).filePath(kName);
}

QString voiceKeyerFolder() {
    return QDir(settingsFolder()).filePath(QStringLiteral("VoiceKeyer"));
}

bool isNewInstall(const QSettings& file) {
    const QStringList keys = file.allKeys();
    return std::all_of(keys.begin(), keys.end(),
                       [](const QString& key) { return key == QLatin1String("ui/language"); });
}

void applyNewInstallDefaults(QSettings& to) {
    const QString key = QStringLiteral("tx/buffer_ms");
    if (!to.contains(key)) {
        to.setValue(key, 300.0);
    }
    // Sample rate 0.768 MS/s: on a Pluto with a USB network adapter even
    // 2.304 MS/s did not arrive completely, and a user's LibreSDR did not quite
    // manage 1.344 MS/s. The small rate works everywhere; whoever wants more
    // chooses it in the settings.
    const QString rate = QStringLiteral("rig/sample_rate_hz");
    if (!to.contains(rate)) {
        to.setValue(rate, 768'000.0);
    }
    // Layout 2 on a new installation (requested by the author, 19 Dec 2026);
    // an existing installation keeps what it has, also layout 1 by default.
    const QString layout = QStringLiteral("ui/layout");
    if (!to.contains(layout)) {
        to.setValue(layout, 2);
    }
    to.sync();
}

// Until b12 some folders next to StyXmtr.ini began with a small letter, others
// with a capital (author, 19 Dec 2026: all with a capital). Renamed once; on
// Windows and macOS, which ignore case, by way of a temporary name.
const std::pair<const char*, const char*> kCapitalized[] = {
    {"console", "Console"}, {"midi", "MIDI"}, {"qtoc", "QTOC"}, {"voicekeyer", "VoiceKeyer"},
    {"pluto-service", "PlutoService"}};

void capitalizeFolders(const QString& folder) {
    QDir dir(folder);
    const QStringList present = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto& [oldName, newName] : kCapitalized) {
        const QString from = QString::fromLatin1(oldName);
        const QString to = QString::fromLatin1(newName);
        if (!present.contains(from) || present.contains(to)) {
            continue; // nothing to do, or both exist (case-sensitive system): leave them
        }
        const QString step = from + QStringLiteral(".umbenennen");
        if (dir.rename(from, step) && dir.rename(step, to)) {
            log::info("styxmtr.settings", "Ordner umbenannt: " + from.toStdString() + " -> " + to.toStdString());
        } else {
            dir.rename(step, from);
            log::warning("styxmtr.settings", "Ordner " + from.toStdString() + " ließ sich nicht umbenennen");
        }
    }
}

void useSettingsFile() {
    QCoreApplication::setOrganizationName(kName);
    QCoreApplication::setApplicationName(kName);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsBase());
    capitalizeFolders(settingsFolder());
    QSettings file;
    if (isNewInstall(file)) {
        applyNewInstallDefaults(file);
        log::info("styxmtr.settings", "Neuinstallation: Sendepuffer 300 ms, Abtastrate 0,768 MS/s und Layout 2 vorgegeben");
    }
}

} // namespace styxmtr::app
