#pragma once

// Colour schemes of the band scope displays: band scope, Detail, AF, beacon
// waterfall; S-Plot and MM beacon (LinePlot.qml) follow the same name. "default"
// is the PlutoTRX palette, "heat" the colour bar of a classic spectrogram
// (black - violet - red - orange - yellow - white).

#include <QColor>
#include <QRgb>
#include <QString>

namespace styxmtr::app {

enum class ScopeColors { Default, Heat };

// Unknown names count as "default".
ScopeColors scopeColorsOf(const QString& name);

// Colour at position t (0..1) of the colormap, linear in RGB between the support points.
QRgb scopePaletteAt(double t, ScopeColors colors);

// Curve of the spectrum; fill and grid are derived from it.
QColor scopeCurveColor(ScopeColors colors);

} // namespace styxmtr::app
