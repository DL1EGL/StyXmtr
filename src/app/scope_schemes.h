// Own colour schemes for the band scope displays, one file each in
// ~/StyXmtr/ColorSchemes (no registry). The format follows SDR++ colormaps:
//
//   { "name": "Night", "author": "...", "map": ["#060a1a", ..., "#ffffeb"],
//     "curve": "#78d2eb" }
//
// "map" holds 2 to 16 colours at equal spacing, "curve" the trace of the
// spectrum (free choice; missing means the colour at 0.75 of the map).
// SDR++ colormaps (JSON) and WSJT-X/JS8Call palettes (.pal, "R;G;B" per line)
// can be imported.
//
// The choice in Bandscope > Colors is "default", "heat" or "user:<name>";
// palette() turns it into colours and falls back to "default".
#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <vector>

#include "app/scope_colors.h"

class QQmlEngine;
class QJSEngine;

namespace styxmtr::app {

class ScopeSchemes : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The own schemes, sorted by name (case does not matter).
    Q_PROPERTY(QStringList names READ names NOTIFY changed)

public:
    static ScopeSchemes* instance();
    static ScopeSchemes* create(QQmlEngine*, QJSEngine*);

    // Another folder (tests); reads it on the next access.
    void setFolder(const QString& folder);
    QString folder() const;

    QStringList names() const;
    // The choice of Bandscope > Colors for an own scheme.
    static QString choiceOf(const QString& name) { return QStringLiteral("user:") + name; }

    ScopePalette palette(const QString& choice) const;
    Q_INVOKABLE QColor plotCurve(const QString& choice) const { return palette(choice).plotCurve; }
    Q_INVOKABLE QColor plotArea(const QString& choice) const { return palette(choice).plotArea; }

    // {name, author, map: ["#rrggbb", ...], curve: "#rrggbb"}; empty if unknown.
    Q_INVOKABLE QVariantMap scheme(const QString& name) const;
    // The return value is an error text; empty means done.
    // Saves under scheme.name; an own scheme of the same name is overwritten.
    Q_INVOKABLE QString save(const QVariantMap& scheme);
    Q_INVOKABLE QString rename(const QString& from, const QString& to);
    Q_INVOKABLE QString remove(const QString& name);
    // {name, error}: name of the new scheme; on a clash with an existing name
    // " (2)", " (3)" ... is appended.
    Q_INVOKABLE QVariantMap importFile(const QString& path);
    Q_INVOKABLE QString exportFile(const QString& name, const QString& path) const;
    // Read the folder again.
    Q_INVOKABLE void reload();

Q_SIGNALS:
    void changed();

private:
    struct Entry {
        QString name;
        QString author;
        std::vector<QRgb> map;
        QColor curve; // invalid: derived from the map
        QString file;
    };

    ScopeSchemes();
    void ensureLoaded() const;
    void load() const;
    const Entry* find(const QString& name) const;
    QString nameError(const QString& name, const QString& except = {}) const;
    QString write(const Entry& entry) const;
    QString freeFile(const QString& name, const QString& except) const;
    void sortEntries() const;

    QString folder_;
    mutable bool loaded_ = false;
    mutable std::vector<Entry> entries_;
};

} // namespace styxmtr::app
