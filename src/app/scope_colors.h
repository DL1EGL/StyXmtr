#pragma once

// Colour schemes of the band scope displays: band scope, Detail, AF, beacon
// waterfall; S-Plot and MM beacon (LinePlot.qml) follow the same choice.
// Built in are "def1", "def2" and "def3" (StyXmtr Def#1 to Def#3: the PlutoTRX
// palette with a yellow trace, the area under the spectrum a line, solid or a
// gradient; Def#1 is the default) and "spectravue" (the SpectraVue palette:
// black - blue - cyan - green - yellow - red - pink). Own schemes come from files
// (scope_schemes.h).

#include <QColor>
#include <QRgb>
#include <QString>

#include <cstddef>
#include <vector>

namespace styxmtr::app {

// Most colours a scheme keeps; longer lists (import) are sampled down.
inline constexpr std::size_t kMaxSchemeColors = 16;

// A colour scheme: the colormap as colours at equal spacing from 0 to 1 (at
// least two), the trace of the spectrum (grid and fill are derived from it),
// and trace and fill of the time plots in scope style. fill: how the area under
// the spectrum trace is drawn, "gradient", "solid" or "line".
struct ScopePalette {
    std::vector<QRgb> map;
    QColor curve;
    QColor plotCurve;
    QColor plotArea;
    QString fill = QStringLiteral("gradient");
};

// "gradient", "solid" or "line".
inline bool knownFill(const QString& fill) {
    return fill == QLatin1String("gradient") || fill == QLatin1String("solid") || fill == QLatin1String("line");
}

// "def1", "def2", "def3" or "spectravue"; any other name counts as "def1".
ScopePalette builtinPalette(const QString& id);

// The built-in schemes in the order of the lists: the id stored as the choice
// and the name shown (fixed English, like all choices of the main window).
struct BuiltinScheme {
    QString id;
    QString name;
};
const std::vector<BuiltinScheme>& builtinSchemes();

// An own scheme: the time plots take the trace colour, the fill with alpha 0x45
// as in Def#1. An invalid curve colour becomes the colour at 0.75 of the map.
ScopePalette userPalette(std::vector<QRgb> map, QColor curve);

// Colour at t (0..1), linear in RGB between neighbouring colours, rounded per channel.
QRgb mapAt(const std::vector<QRgb>& map, double t);
inline QRgb paletteAt(const ScopePalette& palette, double t) {
    return mapAt(palette.map, t);
}

// At most kMaxSchemeColors colours: a longer list is sampled evenly along its
// own gradient, so first and last colour stay.
std::vector<QRgb> condensed(const std::vector<QRgb>& map);

} // namespace styxmtr::app
