#include "app/settings_file.h"

#include <algorithm>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>

#include <string>

#include "base/log.h"

namespace styxmtr::app {

namespace {

// Qt creates the file under <path>/<organisation>/<application>.ini: with the
// home folder as path and both names "StyXmtr", this becomes ~/StyXmtr/StyXmtr.ini.
const QString kName = QStringLiteral("StyXmtr");

bool receiver = false;
QString firstWindowFile; // StyXmtr.ini of the window without --rtl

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

void useReceiverProfile() {
    if (receiver) {
        return;
    }
    const QDir folder(settingsFolder());
    firstWindowFile = folder.filePath(kName + QStringLiteral(".ini"));
    const QString home = folder.filePath(QStringLiteral("RTL"));
    QDir().mkpath(home);
    qputenv("STYXMTR_HOME", home.toLocal8Bit());
    if (!qEnvironmentVariableIsSet("STYXMTR_RTLSDR_DIR")) {
        qputenv("STYXMTR_RTLSDR_DIR", home.toLocal8Bit());
    }
    receiver = true;
}

bool receiverProfile() {
    return receiver;
}

void applyReceiverDefaults(QSettings& to, const QString& language) {
    to.setValue(QStringLiteral("connection/last"), QStringLiteral("local"));
    to.setValue(QStringLiteral("local/uri"), QStringLiteral("rtl:0"));
    to.setValue(QStringLiteral("console/enabled"), false);
    if (!language.isEmpty() && !to.contains(QStringLiteral("ui/language"))) {
        to.setValue(QStringLiteral("ui/language"), language);
    }
    to.sync();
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

SettingsBackup backupSettingsFile(const QString& file) {
    if (!QFileInfo(file).isFile() || QFileInfo(file).size() == 0) {
        return SettingsBackup::Nothing;
    }
    const QString backup = file + QStringLiteral(".bak");
    const qsizetype now = QSettings(file, QSettings::IniFormat).allKeys().size();
    const qsizetype before =
        QFileInfo::exists(backup) ? QSettings(backup, QSettings::IniFormat).allKeys().size() : 0;
    if (now == 0) {
        return SettingsBackup::Nothing;
    }
    if (2 * now < before) {
        log::warning("styxmtr.settings", "StyXmtr.ini hat nur " + std::to_string(now) +
                                             " Einträge, die Sicherung StyXmtr.ini.bak " + std::to_string(before) +
                                             ": die Sicherung bleibt, wie sie ist");
        return SettingsBackup::KeptOlder;
    }
    // Copy first, then replace: a failed copy leaves the old backup.
    const QString fresh = backup + QStringLiteral(".neu");
    QFile::remove(fresh);
    if (!QFile::copy(file, fresh)) {
        log::warning("styxmtr.settings", "StyXmtr.ini ließ sich nicht sichern");
        return SettingsBackup::Nothing;
    }
    QFile::remove(backup);
    if (!QFile::rename(fresh, backup)) {
        log::warning("styxmtr.settings", "StyXmtr.ini.bak ließ sich nicht ersetzen");
        return SettingsBackup::Nothing;
    }
    log::info("styxmtr.settings", "Einstellungen gesichert: " + std::to_string(now) + " Einträge in StyXmtr.ini.bak");
    return SettingsBackup::Written;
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
        if (receiver) {
            applyReceiverDefaults(file, QSettings(firstWindowFile, QSettings::IniFormat)
                                            .value(QStringLiteral("ui/language"))
                                            .toString());
        }
        log::info("styxmtr.settings", "Neuinstallation: Sendepuffer 300 ms, Abtastrate 0,768 MS/s und Layout 2 (Layout StyXmtr Def#2) vorgegeben");
    }
    backupSettingsFile(file.fileName());
}

} // namespace styxmtr::app
