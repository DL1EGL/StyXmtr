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

// What a fresh installation defaults to differently from the configuration:
// transmit buffer 300 ms instead of 120 ms, sample rate 0.768 MS/s instead of
// 1.344 MS/s. Whatever is already set stays.
void applyNewInstallDefaults(QSettings& to);

} // namespace styxmtr::app
