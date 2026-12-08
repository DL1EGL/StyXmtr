#include "app/scope_colors.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace styxmtr::app {

namespace {

// The PlutoTRX palette (LogRunner scopePalette.js): night blue - blue -
// turquoise - yellow - almost white, five colours 0.25 apart.
const std::vector<QRgb> kDefaultMap = {
    qRgb(6, 10, 26), qRgb(14, 46, 120), qRgb(26, 140, 170), qRgb(232, 200, 60), qRgb(255, 255, 235),
};

// Heat: measured from the colour bar of a reference image, eleven colours
// 0.1 apart (deviation at most 19 per channel).
const std::vector<QRgb> kHeatMap = {
    qRgb(0, 0, 0),      qRgb(0, 0, 66),      qRgb(46, 0, 110),    qRgb(110, 0, 128),
    qRgb(166, 0, 110),  qRgb(210, 0, 64),    qRgb(240, 0, 0),     qRgb(254, 124, 0),
    qRgb(255, 216, 23), qRgb(255, 254, 134), qRgb(255, 255, 255),
};

// Spectravue: the SpectraVue palette as posted in the SatNOGS thread
// "Waterfall gradients" (2017), nine colours 0.125 apart.
const std::vector<QRgb> kSpectravueMap = {
    qRgb(0, 0, 0),     qRgb(0, 0, 231),   qRgb(0, 148, 255), qRgb(0, 255, 184), qRgb(46, 255, 0),
    qRgb(255, 255, 0), qRgb(255, 136, 0), qRgb(255, 0, 0),   qRgb(255, 0, 124),
};

int mix(int a, int b, double f) {
    return int(std::lround(a + f * (b - a)));
}

} // namespace

const std::vector<BuiltinScheme>& builtinSchemes() {
    static const std::vector<BuiltinScheme> schemes = {
        {QStringLiteral("default"), QStringLiteral("StyXmtr Default")},
        {QStringLiteral("heat"), QStringLiteral("StyXmtr Heat")},
        {QStringLiteral("spectravue"), QStringLiteral("Spectravue")},
    };
    return schemes;
}

ScopePalette builtinPalette(const QString& id) {
    if (id == QStringLiteral("spectravue")) {
        // Trace: the orange at 0.75.
        return {kSpectravueMap, QColor(255, 136, 0), QColor(255, 136, 0), QColor(255, 136, 0, 69)};
    }
    if (id == QStringLiteral("heat")) {
        // Trace: the orange at 0.7.
        return {kHeatMap, QColor(254, 124, 0), QColor(254, 124, 0), QColor(254, 124, 0, 69)};
    }
    // Trace of PlutoTRX (--scope-curve); the time plots keep their blue.
    return {kDefaultMap, QColor(120, 210, 235), QColor(120, 210, 255), QColor(40, 140, 220, 69)};
}

ScopePalette userPalette(std::vector<QRgb> map, QColor curve) {
    if (map.size() < 2) {
        map = kDefaultMap;
    }
    if (!curve.isValid()) {
        curve = QColor::fromRgb(mapAt(map, 0.75));
    }
    curve.setAlpha(255);
    QColor area = curve;
    area.setAlpha(69);
    return {std::move(map), curve, curve, area};
}

QRgb mapAt(const std::vector<QRgb>& map, double t) {
    if (map.empty()) {
        return qRgb(0, 0, 0);
    }
    if (map.size() == 1 || !(t > 0.0)) {
        return map.front();
    }
    if (t >= 1.0) {
        return map.back();
    }
    // Positions i / (n - 1) and the fraction within the segment computed as in
    // the colour tables of design/tokens.json, so the rounding stays the same.
    const double last = double(map.size() - 1);
    std::size_t i = 1;
    while (i < map.size() - 1 && t > double(i) / last) {
        ++i;
    }
    const double from = double(i - 1) / last;
    const double f = (t - from) / (double(i) / last - from);
    const QRgb a = map[i - 1];
    const QRgb b = map[i];
    return qRgb(mix(qRed(a), qRed(b), f), mix(qGreen(a), qGreen(b), f), mix(qBlue(a), qBlue(b), f));
}

std::vector<QRgb> condensed(const std::vector<QRgb>& map) {
    if (map.size() <= kMaxSchemeColors) {
        return map;
    }
    std::vector<QRgb> out;
    out.reserve(kMaxSchemeColors);
    for (std::size_t i = 0; i < kMaxSchemeColors; ++i) {
        out.push_back(mapAt(map, double(i) / double(kMaxSchemeColors - 1)));
    }
    return out;
}

} // namespace styxmtr::app
