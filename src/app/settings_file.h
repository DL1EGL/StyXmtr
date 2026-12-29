// The settings of the user interface as a file: ~/StyXmtr/StyXmtr.ini on all
// three systems. Visible, easy to back up, to copy and to attach to a bug report.
//
// StyXmtr does not use the registry, nor the plist on the Mac.
#pragma once

#include <QString>

class QSettings;

namespace styxmtr::app {

// The folder of the file: ~/StyXmtr, or $STYXMTR_HOME/StyXmtr (tests, test runs).
QString settingsFolder();

// The second window for an RTL-SDR stick (--rtl): from here on everything lives in
// <settingsFolder()>/RTL, a settings folder of its own, so that it runs next to
// the window with the Pluto. Before anything reads a setting. A stick's library
// (librtlsdr) is looked for there as well.
void useReceiverProfile();
bool receiverProfile();

// The voice keyer's recordings m1.wav ... m8.wav and its settings.json:
// <settingsFolder()>/voicekeyer.
QString voiceKeyerFolder();

// Renames the folders that began with a small letter (console, midi, qtoc,
// voicekeyer, pluto-service) to Console, MIDI, QTOC, VoiceKeyer, PlutoService.
void capitalizeFolders(const QString& folder);

// Before the first QSettings: set names, format and location. After that every
// QSettings() (also Settings {} in QML) writes to the file.
void useSettingsFile();

// A fresh installation: the file contains at most the language that the
// installer enters.
bool isNewInstall(const QSettings& file);

// The backup at every start: StyXmtr.ini is copied to StyXmtr.ini.bak next to it.
// On 19 Dec 2026 the file lost almost all its keys during a session, cause
// unknown; with the backup at most one session is lost. A file with fewer than
// half the keys of the backup already there does not replace it: the backup
// stays and the log names both counts.
enum class SettingsBackup { Written, KeptOlder, Nothing };
SettingsBackup backupSettingsFile(const QString& file);

// What a fresh installation defaults to differently from the configuration:
// transmit buffer 300 ms instead of 120 ms, sample rate 0.768 MS/s instead of
// 1.344 MS/s. Whatever is already set stays.
void applyNewInstallDefaults(QSettings& to);

// The same for the window of the RTL-SDR stick: the first stick instead of the
// simulated transponder, the language of the first window, and the console stays
// with the window that has it.
void applyReceiverDefaults(QSettings& to, const QString& language);

} // namespace styxmtr::app
