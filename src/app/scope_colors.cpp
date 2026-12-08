#include "app/scope_colors.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace styxmtr::app {

namespace {

struct Stop {
    double at;
    int r, g, b;
};

// The PlutoTRX palette (LogRunner scopePalette.js): night blue - blue -
// turquoise - yellow - almost white.
const Stop kDefaultStops[] = {
    {0.00, 6, 10, 26}, {0.25, 14, 46, 120}, {0.50, 26, 140, 170}, {0.75, 232, 200, 60}, {1.00, 255, 255, 235},
};

// Heat: measured from the colour bar of a reference image, eleven support points
// spaced 0.1 apart (deviation at most 19 per channel).
const Stop kHeatStops[] = {
    {0.0, 0, 0, 0},      {0.1, 0, 0, 66},      {0.2, 46, 0, 110},    {0.3, 110, 0, 128},
    {0.4, 166, 0, 110},  {0.5, 210, 0, 64},    {0.6, 240, 0, 0},     {0.7, 254, 124, 0},
    {0.8, 255, 216, 23}, {0.9, 255, 254, 134}, {1.0, 255, 255, 255},
};

template <std::size_t N>
QRgb lookup(const Stop (&stops)[N], double t) {
    t = std::clamp(t, 0.0, 1.0);
    for (std::size_t i = 1; i < N; ++i) {
        if (t <= stops[i].at) {
            const Stop& a = stops[i - 1];
            const Stop& b = stops[i];
            const double f = (t - a.at) / (b.at - a.at);
            return qRgb(int(std::lround(a.r + f * (b.r - a.r))), int(std::lround(a.g + f * (b.g - a.g))),
                        int(std::lround(a.b + f * (b.b - a.b))));
        }
    }
    const Stop& last = stops[N - 1];
    return qRgb(last.r, last.g, last.b);
}

} // namespace

ScopeColors scopeColorsOf(const QString& name) {
    return name == QStringLiteral("heat") ? ScopeColors::Heat : ScopeColors::Default;
}

QRgb scopePaletteAt(double t, ScopeColors colors) {
    return colors == ScopeColors::Heat ? lookup(kHeatStops, t) : lookup(kDefaultStops, t);
}

QColor scopeCurveColor(ScopeColors colors) {
    // Default: curve colour of PlutoTRX (--scope-curve); Heat: the orange at 0.7.
    return colors == ScopeColors::Heat ? QColor(254, 124, 0) : QColor(120, 210, 235);
}

} // namespace styxmtr::app
