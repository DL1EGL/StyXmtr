// Own colour schemes for the band scope displays, one file each in
// ~/StyXmtr/ColorSchemes (no registry). The format follows SDR++ colormaps:
//
//   { "name": "Night", "author": "...", "map": ["#060a1a", ..., "#ffffeb"],
//     "curve": "#78d2eb", "fill": "gradient" }
//
// "map" holds 2 to 16 colours at equal spacing, "curve" the trace of the
// spectrum (free choice; missing means the colour at 0.75 of the map), "fill"
// the area under it: "gradient", "solid" or "line" (own addition to the SDR++
// format; missing means "gradient").
// SDR++ colormaps (JSON) and WSJT-X/JS8Call palettes (.pal, "R;G;B" per line)
// can be imported.
//
// The choice in Bandscope > Colors is "def1", "def2", "def3", "spectravue" or
// "user:<name>"; palette() turns it into colours and falls back to "def1". While the page
// "Farbschemata" of the settings edits a scheme, the displays show the choice
// "preview": the edited colours, not stored.
#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <optional>
#include <vector>

#include "app/scope_colors.h"

class QQmlEngine;
class QPainter;
class QLinearGradient;
class QLineF;
class QJSEngine;

namespace styxmtr::app {

class ScopeSchemes : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The own schemes, sorted by name (case does not matter).
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    // The folder of the files, shown on the page "Farbschemata".
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    // The built-in schemes for the lists: [{value: id, text: name}, ...].
    Q_PROPERTY(QVariantList builtins READ builtins CONSTANT)
    // True while the page "Farbschemata" shows an edited scheme.
    Q_PROPERTY(bool previewing READ previewing NOTIFY previewChanged)

public:
    static ScopeSchemes* instance();
    static ScopeSchemes* create(QQmlEngine*, QJSEngine*);

    // Another folder (tests); reads it on the next access.
    void setFolder(const QString& folder);
    QString folder() const;

    QStringList names() const;
    QVariantList builtins() const;
    // The choice of Bandscope > Colors for an own scheme.
    static QString choiceOf(const QString& name) { return QStringLiteral("user:") + name; }
    // Choices whose colours can change without a new choice: own schemes and
    // the preview. Displays showing one of them repaint on changed() and
    // previewChanged().
    static bool followsSchemes(const QString& choice) {
        return choice.startsWith(QStringLiteral("user:")) || choice == QStringLiteral("preview");
    }

    ScopePalette palette(const QString& choice) const;
    Q_INVOKABLE QColor curve(const QString& choice) const { return palette(choice).curve; }
    Q_INVOKABLE QColor plotCurve(const QString& choice) const { return palette(choice).plotCurve; }
    Q_INVOKABLE QColor plotArea(const QString& choice) const { return palette(choice).plotArea; }
    // The area under the spectrum: "gradient", "solid" or "line" (the S-Plot follows it).
    Q_INVOKABLE QString fill(const QString& choice) const { return palette(choice).fill; }

    // {name, author, map: ["#rrggbb", ...], curve: "#rrggbb"}; empty if unknown.
    Q_INVOKABLE QVariantMap scheme(const QString& name) const;
    // As scheme(), for a choice of Bandscope > Colors, the built-in ones
    // included; plus builtin: true/false. Unknown choices give Default.
    Q_INVOKABLE QVariantMap schemeOf(const QString& choice) const;
    // The return value is an error text; empty means done.
    // Saves under scheme.name; an own scheme of the same name is overwritten.
    Q_INVOKABLE QString save(const QVariantMap& scheme);
    // Saves the scheme that was called original until now (empty: a new one,
    // whose name must be free); a new name renames its file.
    Q_INVOKABLE QString update(const QString& original, const QVariantMap& scheme);
    Q_INVOKABLE QString rename(const QString& from, const QString& to);
    Q_INVOKABLE QString remove(const QString& name);
    // {name, error}: name of the new scheme; on a clash with an existing name
    // " (2)", " (3)" ... is appended.
    Q_INVOKABLE QVariantMap importFile(const QString& path);
    Q_INVOKABLE QString exportFile(const QString& name, const QString& path) const;
    // The same with the URL of a file dialog.
    Q_INVOKABLE QVariantMap importUrl(const QUrl& url) { return importFile(url.toLocalFile()); }
    Q_INVOKABLE QString exportUrl(const QString& name, const QUrl& url) const {
        return exportFile(name, url.toLocalFile());
    }
    // Read the folder again.
    Q_INVOKABLE void reload();
    // The schemes that come with StyXmtr (resource :/colorschemes): each one is
    // copied into the folder once, the first time this installation sees it,
    // unless an own scheme of that name is already there. One the user deletes
    // stays deleted: the names offered so far are kept in the settings
    // (colorschemes/shipped). Returns the names copied.
    QStringList installShipped();

    // The edited colours for all displays (choice "preview"); invalid colours
    // are left out, fewer than two give Default. clearPreview() ends it.
    Q_INVOKABLE void setPreview(const QStringList& map, const QString& curve,
                                const QString& fill = QStringLiteral("gradient"));
    Q_INVOKABLE void clearPreview();
    bool previewing() const { return previewing_; }

Q_SIGNALS:
    void changed();
    void previewChanged();

private:
    struct Entry {
        QString name;
        QString author;
        std::vector<QRgb> map;
        QColor curve; // invalid: derived from the map
        QString fill = QStringLiteral("gradient"); // missing in a file: gradient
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
    bool previewing_ = false;
    ScopePalette preview_;
};

// Fills the area under a spectrum curve (vertical strokes, one per pixel) as the
// scheme's fill says: the gradient, evenly in the curve colour, or not at all.
void paintCurveFill(QPainter* painter, const QList<QLineF>& strokes, const QLinearGradient& gradient,
                    const QColor& curve, const QString& fill);

} // namespace styxmtr::app
