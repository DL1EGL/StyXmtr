// The error report: everything needed when StyXmtr does not run on a user's
// machine, as one text to copy into an e-mail.
//
// There are two ways to get it. Settings > Error report in the running program,
// including the state of the connection, audio and MIDI (Radio::collectDiagnostics).
// And "styxmtr --diagnose" (Start menu entry "StyXmtr Fehlerbericht") for the
// case that the UI does not come up at all: then without Radio and without QML,
// only from system, configuration, libiio, settings and log.
//
// Secrets stay out: keys and tokens from the INI appear as "(verborgen)", and
// the license key is not stored there anyway. The user sees the whole text
// before sending it.
#pragma once

#include <QList>
#include <QPair>
#include <QString>

#include <string>

class QSettings;

namespace styxmtr::app::diagnostics {

using Section = QPair<QString, QString>; // heading, content

// Number of log lines included in the report.
constexpr int kLogLines = 300;

// ~/StyXmtr/StyXmtr.log: the log of the UI (rotates at 1 MB).
QString logPath();
// ~/StyXmtr/StyXmtr-Diagnose.txt: where "Save" and --diagnose write to.
QString reportPath();

// Qt messages (QML errors, warnings) go to the log instead of only to stderr,
// which nobody sees on Windows for a program with a window.
void installQtMessageHandler();

// Operating system, Qt, graphics, screens, folders and whether they are writable.
QString systemText();
// The configuration file: where it is, whether it exists, whether it is readable.
QString configText();
// libiio: which version is loaded, what is attached via USB, and whether the address
// probeUri answers (empty: no probe). If it answers, the whole device state
// follows (IioBackend::stateLines), read through a connection of its own, so
// that --diagnose also captures it while StyXmtr is connected. Can take
// seconds - do not call from the GUI thread.
QString deviceText(const std::string& probeUri, const std::string& libiioDir);
// All keys of the settings, secrets hidden, long values shortened.
QString settingsText(QSettings& settings);
// The last maxLines lines of the log; if the file is not long enough, the end
// of the previous one (.1) is put in front.
QString logTail(const QString& path, int maxLines);

// Combines header and sections into one text.
QString compose(const QList<Section>& sections);
// The report without the running program (--diagnose).
QString standaloneReport();
// Writes the text (UTF-8). Returns empty on success, otherwise the reason.
QString save(const QString& text, const QString& path);

} // namespace styxmtr::app::diagnostics
